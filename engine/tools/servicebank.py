"""原生服务 ZIP 的签发、校验和 16 MiB 小智 S3 出厂镜像。私钥不进入任何输出。"""
from __future__ import annotations

import hashlib
import io
import struct
import zipfile
import zlib
from pathlib import Path

PUBLISHER = Path(__file__).resolve().parents[1] / 'modules' / 'publisher.der'
ABI = 1
TARGET = 0x33535A58  # XZS3
ADDRESS = (0x630000, 0x740000)
CAPACITY = (0x110000, 0x30000)
SHADOW = (((0x770000, 0x90000), (0xA40000, 0x80000)), ((0xAC0000, 0x30000),))
DIRECTORIES = (0xAF0000, 0xAF1000)
SECTOR = 4096
MANIFEST = struct.Struct('<4sHHIII32s32s')
SIGNATURE = struct.Struct('<72sI')
RECORD_BYTES = MANIFEST.size + SIGNATURE.size
INDEX = struct.Struct('<4sIIII160s160sI')
FILES = ('manifest.bin', 'signature.bin', 'service.bin')
ZIP_OVERHEAD = 22 + sum(76 + len(name) * 2 for name in FILES) + RECORD_BYTES
assert (RECORD_BYTES, INDEX.size, ZIP_OVERHEAD) == (160, 344, 482)


def _public_key():
    from cryptography.hazmat.primitives import serialization as ser
    from cryptography.hazmat.primitives.asymmetric import ec
    key = ser.load_der_public_key(PUBLISHER.read_bytes())
    if not isinstance(key, ec.EllipticCurvePublicKey) or not isinstance(key.curve, ec.SECP256R1):
        raise ValueError('需要 P-256 发行公钥')
    return key


def _zip(record: bytes, image: bytes) -> bytes:
    output = io.BytesIO()
    # 只接受本工具产生的固定三段布局，板端无需解压、路径解析或整包缓存。
    with zipfile.ZipFile(output, 'w', allowZip64=False) as z:
        for name, data in zip(FILES, (record[:MANIFEST.size], record[MANIFEST.size:], image)):
            info = zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0))
            info.create_system = 0
            info.external_attr = 32
            info.compress_type = zipfile.ZIP_STORED
            z.writestr(info, data)
    return output.getvalue()


def make_zip(plugin: int, image: bytes, build: bytes, key: Path, version: int = 0x040000) -> bytes:
    """由发行者签发一个与特定引擎构建绑定的插件。"""
    from cryptography.hazmat.primitives import serialization as ser, hashes
    from cryptography.hazmat.primitives.asymmetric import ec
    if plugin not in (0, 1) or not 0 < len(image) <= CAPACITY[plugin]:
        raise ValueError('未知插件或镜像大小超出本机插槽容量')
    if len(build) != 32 or not 0 < version <= 0xFFFFFF:
        raise ValueError('需要 32 字节引擎构建 ID 和有效的三段式版本号')
    signer = ser.load_pem_private_key(Path(key).read_bytes(), password=None)
    if signer.public_key() != _public_key():
        raise ValueError('签名密钥与引擎发行公钥不匹配')
    header = MANIFEST.pack(b'CVP1', ABI, plugin, TARGET, version, len(image), build, hashlib.sha256(image).digest())
    signature = signer.sign(header, ec.ECDSA(hashes.SHA256(), deterministic_signing=True))
    record = header + SIGNATURE.pack(signature, len(signature))
    result = _zip(record, image)
    inspect_zip(result, build)
    return result


def _inspect(record: bytes, image: bytes, build: bytes = None) -> dict:
    from cryptography.exceptions import InvalidSignature
    from cryptography.hazmat.primitives import hashes
    from cryptography.hazmat.primitives.asymmetric import ec
    if len(record) != RECORD_BYTES:
        raise ValueError('插件清单长度错误')
    magic, abi, plugin, target, version, size, engine, digest = MANIFEST.unpack_from(record)
    if magic != b'CVP1' or abi != ABI or plugin not in (0, 1) or target != TARGET:
        raise ValueError('不支持的插件、设备或 ABI')
    if build is not None and engine != build:
        raise ValueError('插件和引擎的构建 ID 不匹配')
    if not 0 < version <= 0xFFFFFF or not 0 < size <= CAPACITY[plugin] or len(image) != size:
        raise ValueError('插件版本或镜像长度错误')
    signature, n = SIGNATURE.unpack_from(record, MANIFEST.size)
    if not 0 < n <= len(signature) or any(signature[n:]):
        raise ValueError('插件签名格式错误')
    try:
        _public_key().verify(signature[:n], record[:MANIFEST.size], ec.ECDSA(hashes.SHA256()))
    except InvalidSignature as exc:
        raise ValueError('插件签名无效') from exc
    if digest != hashlib.sha256(image).digest():
        raise ValueError('插件镜像摘要错误')
    return dict(id=plugin, plugin=plugin, abi=abi, version=version, build=engine, size=size,
                sha256=digest, image=image, record=record)


def inspect_zip(data: bytes, build: bytes = None) -> dict:
    """严格复核 ZIP 结构、签名和镜像，不接受压缩流或额外文件。"""
    if not ZIP_OVERHEAD < len(data) <= ZIP_OVERHEAD + max(CAPACITY):
        raise ValueError('服务插件 ZIP 大小不符合要求')
    a = 30 + len(FILES[0])
    b = a + MANIFEST.size + 30 + len(FILES[1])
    c = b + SIGNATURE.size + 30 + len(FILES[2])
    record = data[a:a + MANIFEST.size] + data[b:b + SIGNATURE.size]
    image = data[c:c + len(data) - ZIP_OVERHEAD]
    if _zip(record, image) != data:
        raise ValueError('服务插件 ZIP 结构或校验错误')
    return _inspect(record, image, build)


def _directory(records, serial, auto, pending=0, purge=0):
    body = INDEX.pack(b'CVD1', serial, auto, pending, purge, *records, 0)[:-4]
    return (body + struct.pack('<I', zlib.crc32(body))).ljust(SECTOR, b'\xff')


def factory_segments(plugins: dict[int, bytes], build: bytes) -> dict[int, bytes]:
    """首次安装专用。传入插件编号到完整 ZIP 的映射，返回主区及镜像目录的刷写段。"""
    if len(build) != 32:
        raise ValueError('构建 ID 应为 32 字节')
    records = [b'', b'']
    segments = {}
    auto = 0
    for slot, package in plugins.items():
        info = inspect_zip(package, build)
        if slot != info['plugin']:
            raise ValueError('插件和插槽编号不匹配')
        records[slot] = info['record']
        segments[ADDRESS[slot]] = info['image']
        auto |= 1 << slot
    for serial, address in enumerate(DIRECTORIES, 1):
        segments[address] = _directory(records, serial, auto)
    return segments


def _read_index(raw: bytes):
    if len(raw) != 0x1000000:
        raise ValueError('请提供完整的 16 MiB Flash 快照')
    latest = None
    for offset in DIRECTORIES:
        header = raw[offset:offset + INDEX.size]
        magic, serial, auto, pending, purge, voice, radio, crc = INDEX.unpack(header)
        if (magic != b'CVD1' or crc != zlib.crc32(header[:-4]) or
                (auto | pending | purge) & ~3 or pending & purge):
            continue
        if latest is None or 0 < (serial - latest[0]) & 0xFFFFFFFF < 0x80000000:
            latest = serial, auto, pending, purge, (voice, radio)
    return latest


def snapshot(raw: bytes, build: bytes = None) -> dict[int, dict]:
    """只读复核已提交的插件，遇到中断的更新则读取备用区。"""
    index = _read_index(raw)
    if index is None:
        return {}
    serial, auto, pending, purge, records = index
    result = {}
    for i, record in enumerate(records):
        bit = 1 << i
        if not any(record) or purge & bit:
            continue
        size = MANIFEST.unpack_from(record)[5]
        if size > CAPACITY[i]:
            raise ValueError('插件清单中的镜像长度超出插槽容量')
        if pending & bit:
            image = b''.join(raw[start:start + length] for start, length in SHADOW[i])[:size]
        else:
            image = raw[ADDRESS[i]:ADDRESS[i] + size]
        info = _inspect(record, image, build)
        if info['id'] != i:
            raise ValueError('快照中插件与插槽不匹配')
        info.update(serial=serial, autostart=bool(auto & bit), pending=bool(pending & bit))
        result[i] = info
    return result


API_MARKER = b'CyberBox4Api:'
NAMES = ('voice.zip', 'radio.zip')


def build_id(application: bytes) -> bytes | None:
    """仅从已校验且去除了旧镜像残片的应用中取出 API 标识。"""
    at = application.find(API_MARKER)
    if at < 0:
        return None
    start = at + len(API_MARKER)
    if application.count(API_MARKER) != 1 or len(application) < start + 32:
        raise ValueError('引擎服务接口标识不完整或有歧义')
    return bytes(application[start:start + 32])


def migration_segments(raw: bytes, application: bytes) -> dict[int, bytes]:
    """换机只重建已签名的有效主区和自启动目录，不复制废弃镜像或未分配区。"""
    build = build_id(application)
    if build is None:
        return {}
    index = _read_index(raw)
    if not index:
        if all(any(b != 0xFF for b in raw[at:at + INDEX.size]) for at in DIRECTORIES):
            raise ValueError('插件双目录均无效，请先在源机修复')
        return {}
    serial, _, _, _, _ = index
    services = snapshot(raw, build)
    records = [b'', b'']
    segments = {}
    auto = 0
    for slot, info in services.items():
        records[slot] = info['record']
        segments[ADDRESS[slot]] = bytes(info['image'])
        if info['autostart']:
            auto |= 1 << slot
    for offset, at in enumerate(DIRECTORIES):
        segments[at] = _directory(records, (serial - 1 + offset) & 0xFFFFFFFF, auto)
    return segments


def upgrade_segments(raw: bytes, old_app: bytes, new_app: bytes, folder: Path) -> dict[int, bytes]:
    """保留升级。先准备配套服务备用区，首次启动由新引擎回读并事务激活。"""
    old = build_id(old_app)
    new = build_id(new_app)
    if old is None and new is None:
        return {}
    index = _read_index(raw)
    if old is not None:
        if not index:
            if all(any(b != 0xFF for b in raw[at:at + INDEX.size]) for at in DIRECTORIES):
                raise ValueError('插件双目录均无效，请先修复')
            return {}
        serial, auto, pending, purge, _ = index
        services = snapshot(raw, old)
        if old == new:
            return {}
        if pending or purge:
            raise ValueError('还有待生效的服务安装或移除，请先重新启动原引擎')
        if not services:
            return {}
        if new is None:
            raise ValueError('新固件不支持已安装的服务插件，不能保留升级')
        slots = sorted(services)
    else:
        if index is not None:
            raise ValueError('旧固件留有服务插件目录，请先核对源机版本')
        # 3.x 内置语音升级时保留能力，具体开关由原来的设置决定。
        slots = [0] if b'/voice' in old_app and b'speaker-v1' in old_app else []
        serial, auto = 0, int(bool(slots))
        if not slots:
            return {}
    records = [b'', b'']
    segments = {}
    mask = 0
    for slot in slots:
        path = Path(folder) / NAMES[slot]
        if not path.is_file() or path.stat().st_size > CAPACITY[slot] + ZIP_OVERHEAD:
            raise ValueError(f'请将配套插件放入 {path}')
        with path.open('rb') as fp:
            data = fp.read(CAPACITY[slot] + ZIP_OVERHEAD + 1)
        info = inspect_zip(data, new)
        if info['id'] != slot:
            raise ValueError(f'插件与目标插槽不符 {path}')
        records[slot] = info['record']
        image = info['image']
        mask |= 1 << slot
        for address, capacity in SHADOW[slot]:
            if not image:
                break
            chunk, image = image[:capacity], image[capacity:]
            segments[address] = chunk.ljust((len(chunk) + SECTOR - 1) // SECTOR * SECTOR, b'\xff')
    # 原主区不改动，先写无效目录或较旧目录，保留原目录用于掉电重试。
    target = DIRECTORIES[0]
    if index and _directory_is_current(raw, target, serial):
        target = DIRECTORIES[1]
    segments[target] = _directory(records, (serial + 1) & 0xFFFFFFFF, auto & mask, mask)
    return segments


def _directory_is_current(raw, at, serial):
    header = raw[at:at + INDEX.size]
    fields = INDEX.unpack(header)
    return fields[:2] == (b'CVD1', serial) and zlib.crc32(header[:-4]) == fields[-1]
