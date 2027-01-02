"""原生服务 ZIP 的签发、校验和 16 MiB 小智 S3 出厂镜像。私钥不进入任何输出。"""
from __future__ import annotations

import hashlib
import io
import json
import struct
import zipfile
import zlib
from pathlib import Path

PUBLISHER = Path(__file__).resolve().parents[1] / 'modules' / 'publisher.der'
ABI = 1
TARGET = 0x33535A58  # XZS3
SERVICES = ('voice', 'radio', 'calendar')
NAMES = tuple(name + '.zip' for name in SERVICES)
SLOTS_MARKER = b'CBXIP3S3'
LEGACY_MARKER4 = b'CBXIP4S2'
LEGACY_NAMES4 = NAMES + ('presence.zip',)
TTS_MARKER = b'CBXIP4T1'
RADIO_MARKER = b'CBRAD413'
RADIO_VERSION = 0x040D00
TTS_ABI = b'CBX-TTS1-XTENSA-S3-PCM16-ABI001\0'
TTS_NAMES = NAMES + ('tts.zip',)
LOCAL_SERVICES = ('asr', 'radio', 'calendar')
LOCAL_NAMES = ('asr.zip', *TTS_NAMES[1:])
MODEL_NAME = 'mn5q8-cn.zip'
MODEL_AT, MODEL_BYTES = 0x1e0000, 2207455
MODEL_DIGEST = '35f5621c4d1e3b9ecc674b8db3198466cb768edfcf52f2f5e58d75f60b8c26bc'


def offline(app):
    return TTS_MARKER in app and b'/asr-model' in app


def validate_model(data):
    if len(data) != MODEL_BYTES or hashlib.sha256(data).hexdigest() != MODEL_DIGEST:
        raise ValueError('MultiNet 中文模型与目标固件不符，请使用配套模型包')
    return data


def read_model(folder):
    file = Path(folder) / MODEL_NAME
    if not file.is_file() or file.stat().st_size != MODEL_BYTES:
        raise ValueError(f'请选择内含独立识别模型的完整发行目录，缺少 {file}')
    return validate_model(file.read_bytes())


def bundle_names(app):
    return LOCAL_NAMES if offline(app) else TTS_NAMES if TTS_MARKER in app else LEGACY_NAMES4

TTS_ADDRESS = 0x700000
TTS_LIMIT = (0xD0000, 0x10000, 0x10000, 0x40000)
# 旧原生第四槽与新版 TTS 使用不同的镜像位置、接口和签名标识。
ADDRESS = (0x630000, 0x740000, 0x750000, 0x760000)
CAPACITY = (0x110000, 0x10000, 0x10000, 0x10000)
SHADOW = (((0x770000, 0x90000), (0xA40000, 0x80000)),
          ((0xAC0000, 0x10000),), ((0xAD0000, 0x10000),), ((0xAE0000, 0x10000),))
# 4.13 起，ASR 使用原区前 576 KiB，电台占紧邻的 256 KiB。TTS 及日历未移动。
RADIO_LIMIT = (0x90000, 0x40000, TTS_LIMIT[2], TTS_LIMIT[3])
RADIO_ADDRESS = (ADDRESS[0], 0x6C0000, ADDRESS[2], TTS_ADDRESS)
RADIO_SHADOW = ((SHADOW[0][0],), ((0xA40000, 0x40000),), SHADOW[2], ((0xA80000, 0x40000),))
LEGACY_CAPACITY = (0x110000, 0x30000)
LEGACY_SHADOW = (SHADOW[0], ((0xAC0000, 0x30000),))
CALENDAR = (0xAF2000, 0xAF9000)
CAL_HEADER = struct.Struct('<4sIII')
CAL_BYTES = 0x7000
DIRECTORIES = (0xAF0000, 0xAF1000)
SECTOR = 4096
MANIFEST = struct.Struct('<4sHHIII32s32s')
SIGNATURE = struct.Struct('<72sI')
RECORD_BYTES = MANIFEST.size + SIGNATURE.size
LEGACY_INDEX = struct.Struct('<4sIIII160s160sI')
INDEX = struct.Struct('<4sIIII160s160s160s160sI')
FILES = ('manifest.bin', 'signature.bin', 'service.bin')
ZIP_OVERHEAD = 22 + sum(76 + len(name) * 2 for name in FILES) + RECORD_BYTES
assert (RECORD_BYTES, INDEX.size, ZIP_OVERHEAD) == (160, 664, 482)
assert LEGACY_INDEX.size == 344


def _layout(slot, version, engine, count=4):
    """主地址、容量和备用页。读取旧快照时没有应用字节，依据服务自身的已签版本选择布局。"""
    if slot in (0, 1) and version >= RADIO_VERSION:
        if count == 2:
            raise ValueError('旧双槽目录不支持新版电台布局')
        return RADIO_ADDRESS[slot], RADIO_LIMIT[slot], RADIO_SHADOW[slot]
    if count == 2:
        return ADDRESS[slot], LEGACY_CAPACITY[slot], LEGACY_SHADOW[slot]
    if slot == 3 and engine == TTS_ABI:
        return TTS_ADDRESS, TTS_LIMIT[slot], RADIO_SHADOW[slot]
    return ADDRESS[slot], CAPACITY[slot], SHADOW[slot]


def _check_slots(services, application=None):
    # 不根据独立 TTS 提供者的版本推断本机布局。拒绝把旧的大语音槽和新电台同时装入。
    layouts = {v['version'] >= RADIO_VERSION for i, v in services.items() if i in (0, 1)}
    if len(layouts) > 1:
        raise ValueError('语音和电台的插槽布局不一致')
    modern = TTS_MARKER in application if application is not None else (
        3 in services and services[3]['build'] == TTS_ABI)
    if application is not None:
        wide = RADIO_MARKER in application
        if (wide and not modern) or (layouts and wide not in layouts):
            raise ValueError('原生插件布局与目标引擎不匹配')
        if 3 in services and modern != (services[3]['build'] == TTS_ABI):
            raise ValueError('不兼容的第四槽服务')
    if modern and 0 in services and services[0]['size'] > TTS_LIMIT[0]:
        raise ValueError('语音镜像与 TTS 插槽重叠')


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
    if (plugin not in range(4 if build == TTS_ABI else 3)
            or not 0 < len(image) <= _layout(plugin, version, build)[1]):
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


def _inspect(record: bytes, image: bytes, build: bytes = None, count=4) -> dict:
    from cryptography.exceptions import InvalidSignature
    from cryptography.hazmat.primitives import hashes
    from cryptography.hazmat.primitives.asymmetric import ec
    if len(record) != RECORD_BYTES:
        raise ValueError('插件清单长度错误')
    magic, abi, plugin, target, version, size, engine, digest = MANIFEST.unpack_from(record)
    if magic != b'CVP1' or abi != ABI or plugin not in range(count) or target != TARGET:
        raise ValueError('不支持的插件、设备或 ABI')
    if plugin == 3 and engine == TTS_ABI:
        if len(image) < 64:
            raise ValueError('TTS 接口不完整')
        tag, rate, scratch, samples, entry = struct.unpack_from('<5I', image)
        if (tag != 0x31535454 or not 8000 <= rate <= 32000 or scratch > 3*1024*1024 or
                not 0 < samples <= 480000 or not 0x42700040 <= entry < 0x42700000 + size):
            raise ValueError('TTS 镜像与目标接口不符')
    elif build is not None and engine != build:
        raise ValueError('插件和引擎的构建 ID 不匹配')
    if not 0 < version <= 0xFFFFFF or not 0 < size <= _layout(plugin, version, engine, count)[1] or len(image) != size:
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


def slots_for(application: bytes) -> int:
    if build_id(application) is None:
        return 0
    if TTS_MARKER in application:
        return 4
    if SLOTS_MARKER in application:
        return len(SERVICES)
    return 4 if LEGACY_MARKER4 in application else len(LEGACY_CAPACITY)


def _directory(records, serial, auto, pending=0, purge=0):
    if len(records) == 3:
        if (auto | pending | purge) >> 3:
            raise ValueError('新版原生目录只支持前三个插槽')
        records = (*records, b'')  # CVD2 保留第四条全零记录
    version = {2: (b'CVD1', LEGACY_INDEX), 4: (b'CVD2', INDEX)}
    magic, fmt = version[len(records)]
    body = fmt.pack(magic, serial, auto, pending, purge, *records, 0)[:-4]
    return (body + struct.pack('<I', zlib.crc32(body))).ljust(SECTOR, b'\xff')


def factory_segments(plugins: dict[int, bytes], build: bytes, count: int = len(SERVICES)) -> dict[int, bytes]:
    """全新安装时直接写入正式区，电台等自启动开关不会自动播放。"""
    if len(build) != 32 or count not in (2, 3, 4):
        raise ValueError('构建 ID 应为 32 字节，原生服务数应为 2、3 或 4')
    records = [b''] * count
    segments = {}
    auto = 0
    services = {}
    for slot, package in plugins.items():
        info = inspect_zip(package, build)
        if slot != info['plugin'] or slot >= count:
            raise ValueError('插件和插槽编号不匹配')
        records[slot] = info['record']
        services[slot] = info
        at = _layout(slot, info['version'], info['build'], count)[0]
        if any(start < at + info['size'] and start + len(blob) > at for start, blob in segments.items()):
            raise ValueError('插件镜像地址重叠')
        segments[at] = info['image']
        auto |= 1 << slot
    _check_slots(services)
    for serial, address in enumerate(DIRECTORIES, 1):
        segments[address] = _directory(records, serial, auto)
    return segments


def _index_at(raw, offset):
    # 首次 4.2 升级允许一页 CVD1、另一页 CVD2，以序号决定最新完整事务。
    magic = bytes(raw[offset:offset+4])
    fmt = {b'CVD1': LEGACY_INDEX, b'CVD2': INDEX}.get(magic)
    if fmt is None:
        return None
    header = raw[offset:offset + fmt.size]
    _, serial, auto, pending, purge, *records, crc = fmt.unpack(header)
    if (crc != zlib.crc32(header[:-4]) or (auto | pending | purge) >> len(records)
            or pending & purge):
        return None
    return serial, auto, pending, purge, tuple(records)


def _read_index(raw: bytes):
    if len(raw) != 0x1000000:
        raise ValueError('请提供完整的 16 MiB Flash 快照')
    latest = None
    for offset in DIRECTORIES:
        index = _index_at(raw, offset)
        if index and (latest is None or 0 < (index[0] - latest[0]) & 0xFFFFFFFF < 0x80000000):
            latest = index
    return latest


def _checked_index(raw, count):
    index = _read_index(raw)
    if index and len(index[-1]) != (4 if count == 3 else count):
        raise ValueError('原生服务目录与当前应用不匹配，请先核实来源版本')
    if index and count == 3 and (any(index[-1][3]) or (index[1] | index[2] | index[3]) >> 3):
        raise ValueError('新版目录中的保留位异常，请核对源机固件和插件')
    if not index and all(any(b != 0xFF for b in raw[at:at + INDEX.size]) for at in DIRECTORIES):
        raise ValueError('插件双目录均无效，请先修复原机')
    return index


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
        version, size, api = MANIFEST.unpack_from(record)[4:7]
        at, capacity, backup = _layout(i, version, api, len(records))
        if size > capacity:
            raise ValueError('插件清单中的镜像长度超出插槽容量')
        if pending & bit:
            image = b''.join(raw[start:start + length] for start, length in backup)[:size]
        else:
            image = raw[at:at + size]
        info = _inspect(record, image, build, len(records))
        if info['id'] != i:
            raise ValueError('快照中插件与插槽不匹配')
        info.update(serial=serial, autostart=bool(auto & bit), pending=bool(pending & bit))
        result[i] = info
    _check_slots(result)
    return result


API_MARKER = b'CyberBox4Api:'


def build_id(application: bytes) -> bytes | None:
    """仅从已校验且去除了旧镜像残片的应用中取出 API 标识。"""
    at = application.find(API_MARKER)
    if at < 0:
        return None
    start = at + len(API_MARKER)
    if application.count(API_MARKER) != 1 or len(application) < start + 32:
        raise ValueError('引擎服务接口标识不完整或有歧义')
    return bytes(application[start:start + 32])


def calendar_segments(raw: bytes) -> dict[int, bytes]:
    """带走两份有效的日历事务，不复制未使用的扇区或旧系统残片。"""
    segments = {}
    tagged = False
    for offset in CALENDAR:
        magic, _, n, crc = CAL_HEADER.unpack_from(raw, offset)
        if magic != b'CAL1':
            continue
        tagged = True
        start = offset + CAL_HEADER.size
        if not 0 < n <= 24256:  # 24,192 B 输入及 64 B 音频标识余量
            continue
        payload = raw[start:start + n]
        if zlib.crc32(payload) != crc:
            continue
        try:
            if not isinstance(json.loads(payload.decode('utf-8')), dict):
                continue
        except (ValueError, RecursionError):
            continue
        segments[offset] = bytes(raw[offset:start + n])
    if tagged and not segments:
        raise ValueError('日历数据校验失败，请在源机重新导入')
    return segments


def migration_segments(raw: bytes, application: bytes) -> dict[int, bytes]:
    """换机只重建已签名的有效主区和自启动目录，不复制废弃镜像或未分配区。"""
    build = build_id(application)
    if build is None:
        return {}
    count = slots_for(application)
    index = _checked_index(raw, count)
    segments = calendar_segments(raw) if count >= 3 else {}
    if not index:
        return segments
    serial, _, _, _, _ = index
    services = snapshot(raw, build)
    _check_slots(services, application)
    records = [b''] * count
    auto = 0
    for slot, info in services.items():
        records[slot] = info['record']
        at = _layout(slot, info['version'], info['build'], count)[0]
        segments[at] = bytes(info['image'])
        if info['autostart']:
            auto |= 1 << slot
    for offset, at in enumerate(DIRECTORIES):
        segments[at] = _directory(records, (serial - 1 + offset) & 0xFFFFFFFF, auto)
    return segments


def _bundle(folder, slot, app):
    modern = TTS_MARKER in app
    path = Path(folder) / bundle_names(app)[slot]
    limits = RADIO_LIMIT if RADIO_MARKER in app else TTS_LIMIT if modern else CAPACITY
    maximum = limits[slot] + ZIP_OVERHEAD
    if not path.is_file() or path.stat().st_size > maximum:
        raise ValueError(f'请将配套插件放入 {path}')
    with path.open('rb') as fp:
        data = fp.read(maximum + 1)
    info = inspect_zip(data)
    if info['id'] != slot:
        raise ValueError('插件和插槽编号不匹配')
    _check_slots({slot: info}, app)
    return data


def preinstall_segments(application, folder, chosen):
    count = slots_for(application)
    if not chosen:
        return {}
    if not folder or any(type(i) is not int or i not in range(count) for i in chosen):
        raise ValueError('设备或固件不支持所选原生插件')
    result = factory_segments({i: _bundle(folder, i, application) for i in chosen}, build_id(application), count)
    if 0 in chosen and offline(application):
        result[MODEL_AT] = read_model(Path(folder).parent / 'models')
    return result


def upgrade_segments(raw: bytes, old_app: bytes, new_app: bytes, folder: Path) -> dict[int, bytes]:
    """保留升级。先准备配套服务备用区，首次启动由新引擎回读并事务激活。"""
    old = build_id(old_app)
    new = build_id(new_app)
    old_count, count = slots_for(old_app), slots_for(new_app)
    # 旧四槽 → 新三槽沿用同一 CVD2 布局。反向不提供保留降级。
    if RADIO_MARKER in old_app and RADIO_MARKER not in new_app:
        raise ValueError('新版电台布局不支持保留降级')
    if offline(old_app) and not offline(new_app):
        raise ValueError("离线 ASR 布局不支持保留降级")
    was_tts, modern = TTS_MARKER in old_app, TTS_MARKER in new_app
    if (was_tts and not modern or old_count > count and (old_count, count) != (4, 3)
            or (old_count, count) == (3, 4) and not modern):
        raise ValueError('不可保留降级至不识别现有原生插件目录的引擎')
    if old is None and new is None:
        return {}
    index = _checked_index(raw, old_count) if old is not None else _read_index(raw)
    if old is not None:
        serial, auto, pending, purge, _ = index or (0, 0, 0, 0, ())
        services = snapshot(raw, old)
        _check_slots(services, old_app)
        if old == new and old_count == count and was_tts == modern:
            if (RADIO_MARKER in old_app) != (RADIO_MARKER in new_app):
                raise ValueError('相同构建标识的原生插件布局不一致')
            return {}
        if pending or purge:
            raise ValueError('还有待生效的服务安装或移除，请先重新启动原引擎')
        slots = [i for i in sorted(services) if i < count and (i != 3 or was_tts == modern)]
    else:
        if index is not None:
            raise ValueError('旧固件留有服务插件目录，请先核对源机版本')
        # 3.x 内置语音升级时保留能力，具体开关由原来的设置决定。
        slots = [0] if b'/voice' in old_app and b'speaker-v1' in old_app else []
        serial, auto = 0, int(bool(slots))
    # 4.2 起闹钟由日期时间服务执行。仅第一次迁移自动安装，之后沿用用户的卸载、停用选择。
    if old_count < 3 and count >= 3 and (old_count or b'speaker-v1' in old_app):
        slots.append(2)
        auto |= 1 << 2
    # 仅装了旧第四项的设备也要提交空目录，否则旧记录仍指向不兼容的构建。
    if not slots and not (old_count == 4 and (count == 3 or modern != was_tts) and index):
        return {}
    records = [b''] * count
    segments = {}
    mask = 0
    retained = 0
    for slot in slots:
        if slot == 3 and modern:
            if services[slot]['build'] != TTS_ABI:
                raise ValueError('源设备 TTS 服务不兼容')
            # 升级宿主不替换用户独立选装的提供者。
            records[slot] = services[slot]['record']
            retained |= 1 << slot
            continue
        info = inspect_zip(_bundle(folder, slot, new_app), new)
        if info['id'] != slot:
            raise ValueError('插件与目标插槽不符 ' + bundle_names(new_app)[slot])
        records[slot] = info['record']
        image = info['image']
        mask |= 1 << slot
        for address, capacity in _layout(slot, info['version'], info['build'], count)[2]:
            if not image:
                break
            chunk, image = image[:capacity], image[capacity:]
            segments[address] = chunk.ljust((len(chunk) + SECTOR - 1) // SECTOR * SECTOR, b'\xff')
        if image:
            raise ValueError('插件备用区空间不足')
    # 原主区不改动，先写无效目录或较旧目录，保留原目录用于掉电重试。
    target = DIRECTORIES[0]
    if index and _index_at(raw, target) == index:
        target = DIRECTORIES[1]
    segments[target] = _directory(records, (serial + 1) & 0xFFFFFFFF, auto & (mask | retained), mask)
    return segments
