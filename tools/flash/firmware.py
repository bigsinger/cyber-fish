"""只读解析小智 S3 正式发行包，在内存中生成写入计划。仅依赖 Python 标准库。"""
import hashlib
import io
import json
import re
import stat
import struct
import zipfile
import zlib
from dataclasses import dataclass, field, replace
from pathlib import Path
from typing import Dict, List


@dataclass(frozen=True)
class Firmware:
    path: Path
    hardware: str
    layout: str
    app_size: int
    theme_count: int
    build: str
    can_expand: bool
    _digest: bytes = field(default=b"", repr=False)
    native_count: int = 0


@dataclass(frozen=True)
class Plan:
    mode: str
    # 保留升级也提供比对所需的完整原版分段。插件变化由工具在读回设备后单独规划。
    segments: Dict[int, bytes] = field(repr=False)
    hardware: str
    layout: str
    theme_count: int
    app_size: int
    plugins: Path = None
    preinstall: tuple = ()


_MIB = 1024 * 1024
_FLASH = 16 * _MIB
_PAGE = 4096
_A, _B = 0x860000, 0xBA0000
_FIRST, _SECOND = 0x1A0000, 0x160000
_NATIVE = ("aquarium", "fireworks", "farm", "pets", "grassland", "space", "market", "city", "faith")
_EXTRA = ("garden", "solar", "hearth", "clock", "cube")
_IMAGES = {
    "bootloader-0x000000.bin": (0, 0x8000),
    "partitions-0x008000.bin": (0x8000, 3072),
    "app-0x010000.bin": (0x10000, 0x3F0000),
    "resources-0x400000.bin": (0x400000, 0x400000),
    "themes-0x800000.bin": (0x800000, 0x60000),
    "bundles-a-0x860000.bin": (_A, _FIRST),
    "box-0xb00000.bin": (0xB00000, 0xA0000),
}
_DOCS = {"使用说明.html", "先读我.html", "清单.json", "LICENSE-Lua.txt",
         "LICENSE-ESP-SR.txt", "LICENSE-ESP-Audio-Codec.txt", "LICENSE-Apache-2.0.txt"}


def _check(condition, message):
    if not condition:
        raise ValueError(message)


def _read(path, limit):
    _check(path.is_file() and 0 < path.stat().st_size <= limit, f"文件缺失或大小超限：{path.name}")
    with path.open("rb") as f:
        data = f.read(limit + 1)
    _check(0 < len(data) <= limit, f"文件大小异常：{path.name}")
    return data


def _archive(raw, theme=False):
    """先限制中央目录、条目数和展开体积。绝不向磁盘解压或执行包内文件。"""
    limit = _MIB if theme else _FLASH
    _check(22 <= len(raw) <= limit and raw[:4] == b"PK\x03\x04", "不是完整 ZIP")
    magic, disk, start, here, count, size, pos, comment = struct.unpack_from("<4s4H2IH", raw, len(raw)-22)
    _check(magic == b"PK\x05\x06" and not (disk or start or comment) and here == count
           and 0 < count <= 48 and size <= 32768 and pos + size == len(raw)-22, "ZIP 目录异常")
    try:
        with zipfile.ZipFile(io.BytesIO(raw)) as z:
            entries = z.infolist()
            _check(len(entries) == count and sum(f.file_size for f in entries) <= limit,
                   "ZIP 展开长度或文件数超限")
            files, offset = {}, 0
            for f in entries:
                name = f.filename
                _check(name == f.orig_filename and name not in files and "\\" not in name
                       and ":" not in name and not set(name.split("/")) & {"", ".", ".."}
                       and stat.S_IFMT(f.external_attr >> 16) in (0, stat.S_IFREG)
                       and not f.flag_bits & ~0x800 and f.compress_type in (0, 8)
                       and 0 < f.file_size <= limit and f.compress_size <= len(raw),
                       "ZIP 含重复、加密或非法条目")
                # zipfile 通常只比较中央目录里的 CRC，正式包的本地头也不得矛盾。
                _check(f.header_offset == offset and offset + 30 <= pos, "ZIP 条目偏移错误")
                flags, method, _, crc, packed, plain, title, extra = struct.unpack_from(
                    "<HHIIIIHH", raw, offset + 6)
                _check((flags, method, crc, packed, plain) == (f.flag_bits, f.compress_type,
                       f.CRC, f.compress_size, f.file_size), "ZIP 本地头与目录不一致")
                offset += 30 + title + extra + packed
                if theme:
                    _check(not f.compress_type, "玩法必须使用未压缩 ZIP")
                else:
                    _check(name in _IMAGES or name in _DOCS, "正式包包含未知文件或错误的写入地址")
                    if name in _IMAGES:
                        _check(f.file_size <= _IMAGES[name][1], f"{name} 超出分区")
                files[name] = z.read(f)
                _check(len(files[name]) == f.file_size, "ZIP 文件截断")
            _check(offset == pos, "ZIP 含未登记的数据")
            return files
    except (zipfile.BadZipFile, NotImplementedError, EOFError, zlib.error, struct.error) as exc:
        raise ValueError("ZIP 损坏或压缩格式不支持") from exc


def _partitions(offline=False):
    # 与 engine/tools/bank_release.py 的 N16R8 布局一致，连 NVS 和留言区也必须匹配。
    rows = ((1, 2, 0x9000, 0x6000, b"nvs"), (1, 1, 0xF000, 0x1000, b"phy_init"),
            (0, 0, 0x10000, 0x3F0000, b"factory"), (1, 0x43, 0x400000, 0x400000, b"resources"),
            (1, 0x41, 0x800000, 0x200000, b"themes"), (1, 0x40, 0xA00000, 0x40000, b"fishnotes"),
            (1, 0x42, 0xB00000, 0x500000, b"boxart"))
    if offline:
        rows = (*rows[:2], (0, 0, 0x10000, 0x1D0000, b"factory"),
                (1, 0x44, 0x1E0000, 0x220000, b"mnmodel"), *rows[3:])
    body = b"".join(struct.pack("<HBBII16sI", 0x50AA, *row, 0) for row in rows)
    return (body + b"\xeb\xeb" + b"\xff"*14 + hashlib.md5(body).digest()).ljust(3072, b"\xff")


def _image(raw):
    _check(len(raw) >= 56 and raw[0] == 0xE9 and 1 <= raw[1] <= 16 and raw[3] >> 4 == 4
           and raw[12:14] == b"\x09\x00" and raw[23] == 1, "需要 ESP32-S3 16 MiB 镜像")
    pos, check = 24, 0xEF
    for _ in range(raw[1]):
        _check(pos + 8 <= len(raw), "ESP 镜像缺少段头")
        length, = struct.unpack_from("<I", raw, pos + 4)
        pos += 8
        _check(not length % 4 and pos + length <= len(raw), "ESP 镜像段越界")
        for byte in memoryview(raw)[pos:pos+length]:
            check ^= byte
        pos += length
    end = (pos | 15) + 1
    _check(end + 32 == len(raw) and raw[end-1] == check
           and hashlib.sha256(raw[:end]).digest() == raw[end:], "ESP 镜像完整性校验失败")


def _resources(parts, speaker):
    bank, fish, box = parts[0x400000], parts[0x800000], parts[0xB00000]
    layout = "88b6bf4e" if speaker else "543b9e52"
    count = 62 if speaker else 49
    end = 32 + count * 8
    _check(len(bank) >= end and struct.unpack_from("<4s7I", bank) == (
        b"CBR1", 1, int(layout, 16), count, 0x1FF, len(bank),
        zlib.crc32(bank[32:]), zlib.crc32(bank[:28])), "CBR1 布局、硬件或校验不匹配")
    for i in range(count):
        at, size = struct.unpack_from("<II", bank, 32 + i * 8)
        _check(at == (end + 15) // 16 * 16 and size and at + size <= len(bank), "CBR1 资源越界")
        end = at + size
    _check(end == len(bank), "CBR1 长度异常")
    _check(len(fish) > 160 and fish[:8] == struct.pack("<4sI", b"CFZ2", len(fish)-16)
           and zlib.crc32(fish[16:]) == struct.unpack_from("<I", fish, 12)[0], "CFZ2 图集损坏")
    _check(len(box) > 2176 and struct.unpack_from("<4sIII", box) == (
        b"CBX1", len(box), zlib.crc32(box[16:]), 180), "CBX1 图集损坏")
    if 0x10000 in parts:
        _check(fish[8:12] in parts[0x10000] and box[8:12] in parts[0x10000], "固定图集与应用不匹配")
    return layout


def _theme(blob, key, app):
    files = _archive(blob, theme=True)
    native = key in _NATIVE
    info = json.loads(files.get("manifest.json", b"{}"))
    _check(isinstance(info, dict) and info.get("id") == ("cyber." if native else "studio.") + key
           and info.get("api") == 3 and info.get("renderer") == (key if native else "scene")
           and info.get("width") == info.get("height") == 240, f"{key} 玩法清单不匹配")
    if native:
        _check({"play.bin", "view.bin", "policy.bin"} <= files.keys()
               and hashlib.sha256(files["play.bin"]).digest() in app, f"{key} 模块与应用不匹配")
    else:
        _check(files.get("scene.bin", b"")[:4] == b"SCN3"
               and {"atlas.rgbz", "main.lua", "scenes/0.rgbz"} <= files.keys(), f"{key} 玩法不完整")
    for name, data in files.items():
        if name.endswith(".rgbz"):
            size = 524288 if name == "atlas.rgbz" else 240*240*2
            decoder = zlib.decompressobj()
            try:
                length = len(decoder.decompress(data, size + 1))
            except zlib.error as exc:
                raise ValueError(f"{key} 图像压缩流损坏") from exc
            _check(length == size and decoder.eof and not decoder.unused_data, f"{key} 图像尺寸异常")


def _seed(blobs):
    """与 engine/tools/bundlepack.py 的 seed_data 生成逐字节相同的 CBP2 初始目录。"""
    sizes, checks = [0]*17, [0]*17
    owners, pages = bytearray((_FIRST + _SECOND) // _PAGE - 2), bytearray()
    for i, blob in enumerate(blobs):
        size = len(blob)
        padded = (size + _PAGE - 1) // _PAGE * _PAGE
        _check(0 < size <= _MIB and len(pages) + padded <= len(owners)*_PAGE, "玩法库空间不足")
        sizes[i], checks[i] = size, zlib.crc32(blob)
        at = len(pages) // _PAGE
        owners[at:at+padded//_PAGE] = bytes([i+1]) * (padded//_PAGE)
        pages += blob.ljust(padded, b"\xff")
    head = (struct.pack("<4sII34I", b"CBP2", 2, 1, *sizes, *checks) + owners).ljust(1020, b"\0")
    return (head + struct.pack("<I", zlib.crc32(head))).ljust(8192, b"\xff") + pages


def _load(path):
    raw = _read(path, _FLASH)
    files = _archive(raw)
    _check(_IMAGES.keys() <= files.keys(), "缺少正式固件分段，请选择完整的出厂 ZIP")
    parts = {addr: files[name] for name, (addr, _) in _IMAGES.items()}
    app = parts[0x10000]
    offline = b"CBXIP4T1" in app and b"/asr-model" in app
    _check(parts[0x8000] == _partitions(offline), "分区表与引擎的模型布局不符")
    _check(not offline or len(app) <= 0x1D0000, "应用与识别模型重叠")
    _image(parts[0])
    _image(app)
    _check(app[32:36] == b"\x32\x54\xcd\xab" and b"XiaoZhi 1.54 ST7789" in app
           and b"CBP2-S3" in app and b"CBR1: install matching resources.bin" in app, "应用不适配小智一体屏")
    speaker = b"speaker-v1" in app
    hardware = "s3-speaker" if speaker else "s3-xiaozhi"
    layout = _resources(parts, speaker)
    _check(("CBR1-" + layout).encode() in app, "引擎和资源布局号不匹配")
    names = _NATIVE if speaker else _NATIVE[:1]
    if "清单.json" in files:
        info = json.loads(files["清单.json"])
        _check(isinstance(info, dict) and info.get("hardware") == hardware
               and info.get("layout") == layout and info.get("themes") == list(names)
               and info.get("total") == sum(map(len, parts.values())), "清单与固件内容不符")
    bank = parts[_A]
    _check(len(bank) >= 8192 and bank[:4] == b"CBP2", "玩法目录不完整")
    blobs, pos = [], 8192
    for i, key in enumerate(names):
        size, = struct.unpack_from("<I", bank, 12 + 4*i)
        _check(0 < size <= _MIB and pos + size <= len(bank), "玩法分段长度异常")
        blob = bank[pos:pos+size]
        _theme(blob, key, app)
        blobs.append(blob)
        pos += (size + _PAGE-1) // _PAGE * _PAGE
    _check(_seed(blobs) == bank, "CBP2 目录、页映射或校验不匹配")
    # live::build 是控制台预览构建号，与应用版本号不同。
    builds = re.findall(rb"(?<![0-9a-f])([0-9a-f]{16})\x00", app)
    tag = next((v.decode() for v in builds if v != b"0123456789abcdef"), "")
    native_count = 0
    if b"CyberBox4Api:" in app:
        native_count = 4 if b"CBXIP4T1" in app else 3 if b"CBXIP3S3" in app or b"CBXIP4S2" in app else 2
    fw = Firmware(path, hardware, layout, len(app), len(names), tag, False, hashlib.sha256(raw).digest(),
                  native_count)
    return fw, parts


def _expanded(fw, parts):
    """仅当同目录的发行清单、引擎、固定资源和九个原生包均匹配时，追加五个 Lua 包。"""
    _check(fw.hardware == "s3-speaker" and fw.path.name == "esp32-s3-bank-speaker.zip"
           and fw.path.parent.name == "firmware", "仅项目正式有声版可预装十四个玩法")
    root = fw.path.parent.parent
    catalog = json.loads(_read(root / "catalog.json", 256*1024))
    _check(isinstance(catalog, dict) and catalog.get("format") == "CBR1+CBP2"
           and catalog.get("flash") == _FLASH and isinstance(catalog.get("packages"), dict)
           and isinstance(catalog.get("audio"), dict), "项目发行目录不完整")
    audio = catalog["audio"]
    _check(audio.get("hardware") == fw.hardware and audio.get("layout") == fw.layout,
           "扩展目录与小智有声版不匹配")

    def record(data):
        return {"bytes": len(data), "sha256": hashlib.sha256(data).hexdigest()}

    def checked(name):
        data = _read(root / name, _FLASH)
        _check(record(data) == catalog["packages"].get(name), f"{name} 与项目清单不一致")
        return data

    engine, common = _archive(checked("engine-speaker.zip")), _archive(checked("common.zip"))
    _check(record(parts[0x400000]) == audio.get("bank") and all(
        (engine if addr < 0x400000 else common).get(key) == parts[addr]
        for key, (addr, _) in _IMAGES.items() if addr not in (0x400000, _A)), "固件与项目发行包不一致")
    blobs = [checked(f"themes/{key}.zip") for key in _NATIVE]
    _check(_seed(blobs) == parts[_A], "原生玩法与项目发行包不一致")
    for key in _EXTRA:
        blob = _read(root / "themes" / (key + ".zip"), _MIB)
        _theme(blob, key, parts[0x10000])
        blobs.append(blob)
    return _seed(blobs)


def inspect_package(path: Path) -> Firmware:
    try:
        fw, parts = _load(Path(path).resolve())
    except (OSError, RecursionError) as exc:
        raise ValueError("无法读取固件包或清单") from exc
    try:
        _expanded(fw, parts)
    except (OSError, ValueError, RecursionError):
        return fw  # 单独下载的正式包无需附带扩展目录。
    return replace(fw, can_expand=True)


def packages_in(root: Path) -> List[Path]:
    """仅查找项目正式发行目录。有声优先，同一机型按文件更新时间倒序。"""
    found = []
    for path in (Path(root) / "packages" / "firmware").glob("*.zip"):
        try:
            fw, _ = _load(path)
            found.append((fw.hardware != "s3-speaker", -path.stat().st_mtime_ns, path))
        except (ValueError, OSError, RecursionError):
            continue
    return [item[2] for item in sorted(found)]


def make_plan(fw: Firmware, mode: str, expand: bool = False, *, preinstall=()) -> Plan:
    _check(mode in ("upgrade", "factory"), "未知烧录方式")
    _check(not expand or mode == "factory" and fw.can_expand, "保留升级或非配套固件不能扩展玩法")
    try:
        current, parts = _load(fw.path)
        _check(current._digest == fw._digest, "固件包已变化，请重新选择")
        preinstall = tuple(preinstall)
        _check(not preinstall or (mode == "factory" and
               all(type(i) is int and 0 <= i < current.native_count for i in preinstall) and
               len(set(preinstall)) == len(preinstall)), "预装服务仅用于兼容的清除安装，插件编号不可重复")
        count = current.theme_count
        if expand:
            bank = _expanded(current, parts)
            parts[_A] = bank[:_FIRST]
            if len(bank) > _FIRST:
                parts[_B] = bank[_FIRST:]
            count += len(_EXTRA)
        return Plan(mode, parts, current.hardware, current.layout, count, current.app_size,
                    current.path.parent.parent / "plugins", preinstall)
    except (OSError, RecursionError) as exc:
        raise ValueError("读取失败，请重新选择固件并检查扩展目录") from exc
