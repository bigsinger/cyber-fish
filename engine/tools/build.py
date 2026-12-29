"""在仓库外准备资源并编译 ESP32-S3 应用。不会打开串口或烧录。"""
import argparse
import hashlib
import os
from pathlib import Path
from boxpack import package as box_package
from skypack import build_sky
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib
import zopfli.zlib

ROOT = Path(__file__).resolve().parents[1]
APP_SIZE = 0x7F0000
THEME_SIZE = 18 * 240 * 240 * 2
GENERATED = {"sounddata.h", "reefdata.h", "packedart.h", "viewerdata.h", "spriteparts.h", "petdata.h", "webdata.h", "meadowdata.h", "scenes.h"}


def python(*args, cwd):
    env = dict(os.environ, PYTHONUTF8="1", PYTHONDONTWRITEBYTECODE="1")
    env.setdefault("PLATFORMIO_SETTING_ENABLE_TELEMETRY", "no")
    subprocess.run([sys.executable, *map(str, args)], cwd=cwd, env=env, check=True)


def workspace(path, mode):
    base = Path(os.getenv("TEMP") or tempfile.gettempdir())
    work = (path or base / "cyber-fish-s3" / mode).expanduser().resolve()
    if work == ROOT or ROOT in work.parents or work in ROOT.parents:
        raise ValueError("请用 --work 指定独立于仓库的构建目录。")
    work.mkdir(parents=True, exist_ok=True)
    marker = work / ".cyber-fish-work"
    if marker.is_file():
        if marker.read_text(encoding="utf-8").strip() != mode:
            raise ValueError("请为不同美术版本和屏幕接法指定独立的 --work 目录。")
    elif any(work.iterdir()):
        raise ValueError("为保护已有文件，首次使用 --work 请指定空目录或新目录。")
    else:
        marker.write_text(mode, encoding="utf-8")
    for folder in ("art", "bundles", "web", "web/themes", "web/viewer", "web/viewer/include", "viewer", "src", "preview", ".pio"):
        if work not in (work / folder).resolve().parents:
            raise ValueError("构建目录下的链接指向了外部位置。")
    if mode.startswith("public") and (work / "src/petdata.h").exists():
        raise ValueError("公开构建目录中发现本地 petdata.h，请另选空目录。")
    return work


def prepare(work, local, speaker=False, *, modules=False):
    paths = [Path(name) for name in ("platformio.ini", "partitions.csv", "src/main.cpp",
             "web/index.html", "web/pack.py", "web/pcyber.png", "web/meadow.png", "web/garden.png", "web/abyss.png", "web/lagoon.png", "web/ocean.png", "web/pond-atlas.png", "preview/preview.cpp")]
    paths += [Path("docs/prototype")/n for n in ("index.html","controls.js","space.js","icons.js","quiet.js","prototype.css")]
    paths += [Path("web")/n for n in ("box.py","box.js","box.css","resources.js","bundle.js","bundle.css","box.webp","boxframe.js","worldbase.js","scenepatch.js","worldlive.js","view.js","worldsync.js","fishlayer.js")]
    if speaker:
        paths.append(Path("web/speaker.js"))
        paths.append(Path("third_party/minimp3/minimp3.h"))
    paths.extend([Path("art/box.z"),Path("art/skytext.z")])
    paths += [f.relative_to(ROOT) for f in (ROOT / "src").glob("*.h")
              if f.name not in GENERATED]
    paths += [f.relative_to(ROOT) for f in (ROOT / "web/viewer").rglob("*") if f.is_file() and f.suffix in (".py", ".h", ".cpp")]
    # 可以使用个人工作目录中已生成的素材。新检出在独立副本中直接读取压缩包。
    bundled = {}
    if local:
        from art_archive import s3_art
        bundled = s3_art()
        paths += list(bundled)
        if all((ROOT / rel).is_file() for rel in bundled):
            bundled = {}
    missing = [str(p) for p in paths if p not in bundled and not (ROOT / p).is_file()]
    if missing:
        raise ValueError("缺少构建输入 " + ", ".join(missing))
    for rel in paths + [Path("src/webdata.h"), Path("src/meadowdata.h")]:
        target = work / rel
        if target.is_symlink() or work not in target.resolve().parents:
            raise ValueError(f"输出位置超出构建目录 {target}")
    for rel in paths:
        dest = work / rel
        dest.parent.mkdir(parents=True, exist_ok=True)
        if rel in bundled:
            dest.write_bytes(bundled[rel])
        else:
            shutil.copyfile(ROOT / rel, dest)
    from scene_lua import prepare as prepare_lua
    prepare_lua(work)
    if speaker:
        from soundpack import pack
        pack(ROOT / "art/speaker", work / "src/sounddata.h")
    if not local:
        python(ROOT / "art/free-art.py", "--out", work, cwd=work)
    themes = (work / "art/themes.bin").read_bytes()
    if len(themes) != THEME_SIZE:
        raise ValueError("主题包大小异常，应为 18 张 240 × 240 RGB565 图像。")
    python(ROOT / "art/reef_hd.py",work,"--ocean",cwd=work)
    build_sky(work)
    from worldpack import pack as pack_worlds
    from bundlepack import IDS, seed, official
    for rel in ["art/bundles-a.bin","art/bundles-b.bin",*(f"bundles/{k}.zip" for k in IDS)]:
        if (work/rel).is_symlink() or work not in (work/rel).resolve().parents:
            raise ValueError(f"输出位置超出构建目录 {rel}")
    from bundlepack import IMAGES
    tiles=pack_worlds(ROOT,work)
    seed(official(tiles,modules=modules),work)
    art_crc=",".join("{"+",".join(str(zlib.crc32(tiles[k]))+"u" for k in ids)+"}" for ids in IMAGES)
    packet=box_package(work/"art/box.z")
    if len(packet)>0xa0000 or len(theme_archive(themes))>0x60000:
        raise ValueError("基础美术超出原生包保留区，请勿烧录")
    (work/"art/box.bin").write_bytes(packet)
    (work/"src/boxversion.h").write_text("#pragma once\n#define BOX_CRC 0x%08xu\n"%zlib.crc32(packet[16:])+
        "static constexpr unsigned originalArtCrc[9][10]={"+art_crc+"};\n",encoding="ascii")
    python(work / "web/pack.py", cwd=work)
    python(work / "web/viewer/build.py", cwd=work)
    if modules:
        # 固件只保存构建号。WASM 必须与签名随包发布，不能重复编入程序镜像。
        import gzip
        package = ROOT.parent / "themes/modules/aquarium"
        if (gzip.decompress((package / "view.bin").read_bytes()) != (work / "viewer/viewer.wasm").read_bytes()
                or (package / "fish-ui.json").read_bytes() != (work / "viewer/fish-ui.json").read_bytes()):
            raise ValueError("鱼缸页面或预览已变更，请核对后重新签发鱼缸模块")
        header_path = work / "src/viewerdata.h"
        info = header_path.read_text("ascii").split("static const uint8_t module[]=", 1)[0]
        header_path.write_bytes((info+"}\n").encode())
    header = (work / "src/webdata.h").read_text(encoding="ascii")
    if f"artCrc=0x{zlib.crc32(themes):08x}" not in header:
        raise ValueError("网页头文件与主题包的 CRC 不一致。")
    return themes


def validate_partitions(part):
    layout = [
        (1, 2, 0x9000, 0x6000, b"nvs"),
        (1, 1, 0xf000, 0x1000, b"phy_init"),
        (0, 0, 0x10000, APP_SIZE, b"factory"),
        (1, 0x41, 0x800000, 0x200000, b"themes"),
        (1, 0x40, 0xa00000, 0x40000, b"fishnotes"),
        (1, 0x42, 0xb00000, 0x500000, b"boxart"),
    ]
    records = b"".join(struct.pack("<HBBII16sI", 0x50aa, *row, 0) for row in layout)
    md5 = b"\xeb\xeb" + b"\xff" * 14 + hashlib.md5(records).digest()
    if part != (records + md5).ljust(3072, b"\xff"):
        raise ValueError("S3 分区表与 16 MiB 布局不匹配")


def validate_app(image, chip=9, maximum=APP_SIZE):
    # ESP image header, segment headers, 16-byte aligned checksum and SHA-256.
    if not 56 <= len(image) <= maximum:
        raise ValueError("应用长度异常或超出指定应用分区。")
    if image[0] != 0xE9 or image[12:14] != struct.pack("<H",chip) or not 1 <= image[1] <= 16:
        raise ValueError("镜像头或芯片类型不符。")
    offset, checksum = 24, 0xEF
    for _ in range(image[1]):
        if offset + 8 > len(image):
            raise ValueError("镜像段头不完整。")
        length = struct.unpack_from("<I", image, offset + 4)[0]
        offset += 8
        if length % 4 or offset + length > len(image):
            raise ValueError("镜像段长度异常。")
        for byte in image[offset:offset + length]:
            checksum ^= byte
        offset += length
    end = (offset | 15) + 1
    if end + 32 != len(image) or image[end - 1] != checksum:
        raise ValueError("镜像段校验失败。")
    if image[23] != 1 or hashlib.sha256(image[:end]).digest() != image[end:]:
        raise ValueError("镜像 SHA-256 校验失败。")


def theme_archive(themes):
    """CFZ2。每张图独立压缩，前后两帧切换无需展开整个包。"""
    if len(themes) != THEME_SIZE:
        raise ValueError("主题包大小异常")
    index, blocks = bytearray(), bytearray()
    fmt = "<57600H"
    size = struct.calcsize(fmt)
    for start in range(0, len(themes), size):
        raw = themes[start:start + size]
        words = struct.unpack(fmt, raw)
        delta = struct.pack(fmt, *((x - y) & 65535 for x, y in zip(words, (0,) + words)))
        diff = len(zlib.compress(delta, 9)) < len(zlib.compress(raw, 9))
        data = zopfli.zlib.compress(delta if diff else raw, numiterations=8)
        index.extend(struct.pack("<II", len(data) | (int(diff) << 31), zlib.crc32(raw)))
        blocks.extend(data)
    body = index + blocks
    packet = struct.pack("<4sIII", b"CFZ2", len(body), zlib.crc32(themes), zlib.crc32(body)) + body
    if len(packet) >= THEME_SIZE:
        return themes
    if unpack_themes(packet) != themes:
        raise ValueError("背景包解压自检失败")
    return packet


def unpack_themes(packet):
    """模拟板端按张解码并校验。供本机升级前复核。"""
    from itertools import accumulate
    tag, length, expected, check = struct.unpack_from("<4sIII", packet)
    if tag != b"CFZ2" or length != len(packet)-16 or zlib.crc32(packet[16:]) != check:
        raise ValueError("背景包头或校验不匹配")
    pos, result = 16 + 18 * 8, bytearray()
    for i in range(18):
        flags, crc = struct.unpack_from("<II", packet, 16+i*8)
        end = pos + (flags & 0x7fffffff)
        raw = zlib.decompress(packet[pos:end])
        if len(raw) != 115200:
            raise ValueError("单帧尺寸不匹配")
        if flags >> 31:
            words = struct.unpack("<57600H", raw)
            raw = struct.pack("<57600H", *(x & 65535 for x in accumulate(words)))
        if zlib.crc32(raw) != crc:
            raise ValueError("单帧像素校验失败")
        result.extend(raw)
        pos = end
    if pos != len(packet) or zlib.crc32(result) != expected:
        raise ValueError("背景包像素不匹配")
    return bytes(result)


def publish(work, mode, themes):
    out = work / ".pio/build/aquarium"
    app = (out / "firmware.bin").read_bytes()
    validate_app(app)
    partitions = (out / "partitions.bin").read_bytes()
    validate_partitions(partitions)
    release = ROOT / "firmware" / mode
    if release.resolve() != release:
        raise ValueError("输出目录不能指向仓库以外的位置。")
    release.mkdir(parents=True, exist_ok=True)
    files = {"app-0x10000.bin": app, "themes-0x800000.bin": theme_archive(themes),
             "partitions.bin": partitions, "box-0xb00000.bin": (work/"art/box.bin").read_bytes()}
    from bundlepack import checked_parts
    files.update(checked_parts(work,app,files["themes-0x800000.bin"],files["box-0xb00000.bin"]))
    files["LICENSE-Lua.txt"]=(ROOT/"third_party/lua/LICENSE").read_bytes()
    sums = "".join(f"{hashlib.sha256(data).hexdigest()}  {name}\n"
                   for name, data in files.items())
    files["SHA256SUMS"] = sums.encode("ascii")
    for name, data in files.items():
        target = release / name
        if target.is_symlink():
            raise ValueError(f"输出文件不能是链接 {target}")
        target.write_bytes(data)
        print(f"{target}  ({len(data)} B)")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--work", type=Path, help="独立构建目录，默认使用系统临时目录")
    parser.add_argument("--local-art", action="store_true", help="使用本机已生成的素材或仓库中的素材归档")
    parser.add_argument("--prepare-only", action="store_true", help="仅准备素材和预览源码")
    parser.add_argument("--panel", choices=("external", "xiaozhi-154"), default="external",
                        help="屏幕接法，默认使用八针外接屏。小智一体屏必须核对引脚")
    parser.add_argument("--speaker", action="store_true", help="包含小智一体屏的可选 I2S 扬声器和预置声效")
    args = parser.parse_args()
    if args.speaker and args.panel != "xiaozhi-154":
        parser.error("--speaker 只支持已核对引脚的小智 1.54 一体屏")
    mode = "local" if args.local_art else "public"
    if args.panel == "xiaozhi-154":
        mode += "-speaker-xiaozhi-154" if args.speaker else "-xiaozhi-154"
    work = workspace(args.work, mode)
    print(f"构建目录 ({mode})  {work}", flush=True)
    themes = prepare(work, args.local_art, args.speaker)
    if args.panel == "xiaozhi-154":
        ini = work / "platformio.ini"
        config = ini.read_text(encoding="utf-8")
        flag = "    -DCYBERBOX_S3=1"
        if config.count(flag) != 1:
            raise ValueError("未找到唯一的赛博盒子编译标记")
        flags = flag + "\n    -DCYBERBOX_XIAOZHI_154=1"
        if args.speaker:
            flags += "\n    -DCYBERBOX_SPEAKER=1"
        ini.write_bytes(config.replace(flag, flags).encode("utf-8"))
    print(f"预览源码  {work / 'preview/preview.cpp'}\n主题包  {work / 'art/themes.bin'}", flush=True)
    if args.prepare_only:
        return
    python("-m", "platformio", "run", "-d", work, "-j", "6", cwd=work)
    publish(work, mode, themes)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError) as err:
        sys.exit(f"构建失败。{err}")
