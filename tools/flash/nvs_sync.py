"""离线合并赛博盒子应用配置。输入和输出均为明文 ESP-IDF NVS v2 分区。

只接受已稳定写完的分区。不猜测损坏、写入中或版本不支持的记录。
不读写设备或文件。未授权的配置只以完整二进制记录保留，不展示内容。
"""
import binascii
import re
import struct
import uuid

SIZE = 0x6000
PAGE = 4096
SLOTS = 126
BLANK = b'\xff' * SIZE
ACTIVE, FULL = 0xfffffffe, 0xfffffffc
U8, STR, BLOB, DATA, INDEX = 1, 0x21, 0x41, 0x42, 0x48
SCALAR = (1, 2, 4, 8, 0x11, 0x12, 0x14, 0x18)
APP = b'lagoon'
NETWORK = b'lagoonNet'
VOICE = b'voice-v1'
UUID = b'voice-uuid'

# 仅迁移固件能够读取的设置，包含旧版回退键。源端缺失代表使用默认值。
TYPES = {k: U8 for k in b'view reflect prism screenMode wifi-dot'.split()}
TYPES.update({k: 4 for k in b'layout2 layout3 periods'.split()})
# 与 plugins/radio/protocol.h 的 slotCount 保持一致，电台名称与地址同属一个字符串。
TYPES.update({f'radio{i}'.encode('ascii'): STR for i in range(20)})
TYPES.update({k: 8 for k in b'speaker-v1 alarm-v1'.split()})
TYPES.update({k: INDEX for k in (
    b'box1 box2 box3 box4 box5 cbp2 pets pets2 pets3 quiet-v1 widgets1 alarm-v2 '
    b'tips1 tips2 tips3 tips4 tipsPlay tipsPlay3 tipsPlay4 voice-map asr-local'
).split()})


def _plugin(name):
    # 热插件按 ID 的 FNV-1a 值独立存储。仅迁移设备使用的键格式，包含卸载时保留的设置。
    return re.fullmatch(b"plg[0-9a-f]{8}", name) is not None


def _check(ok, why):
    if not ok:
        raise ValueError(why)


def _crc(raw):
    return binascii.crc32(raw, 0xffffffff)


def _u32(raw, offset):
    return struct.unpack_from('<I', raw, offset)[0]


def _header(raw):
    return raw[:4] + struct.pack('<I', _crc(raw[:4] + raw[8:32])) + raw[8:]


def _namespace(name, number):
    return _header(bytes((0, U8, 1, 255)) + b'\xff' * 4 +
                   (name + b'\0').ljust(16, b'\0') + bytes((number,)) + b'\xff' * 7)


def _records(data):
    _check(isinstance(data, bytes) and len(data) == SIZE, '需要完整的 0x6000 字节 NVS')
    pages = {}
    for base in range(0, SIZE, PAGE):
        page = data[base:base + PAGE]
        if page == BLANK[:PAGE]:
            continue
        status, seq = struct.unpack_from('<II', page)
        _check(status in (ACTIVE, FULL) and page[8] == 254, '不支持的页面状态或 NVS 版本')
        _check(seq not in pages and _crc(page[4:28]) == _u32(page, 28), '页序号或校验错误')
        pages[seq] = page
    for seq in sorted(pages):
        page = pages[seq]
        mask = int.from_bytes(page[32:64], 'little')
        i = 0
        while i < SLOTS:
            state = (mask >> (i * 2)) & 3
            if state in (0, 3):
                i += 1
                continue
            p = 64 + i * 32
            ns, kind, span, chunk = page[p:p + 4]
            _check(state == 2 and 1 <= span <= SLOTS - i, '条目占用范围无效')
            _check(all(((mask >> (j * 2)) & 3) == 2 for j in range(i, i + span)),
                   '条目内部有空洞')
            raw = page[p:p + span * 32]
            _check(_crc(raw[:4] + raw[8:32]) == _u32(raw, 4), '条目头校验失败')
            name, sep, _ = raw[8:24].partition(b'\0')
            _check(name and sep and ns != 255, '无效的 NVS 键或命名空间')
            if kind in (STR, BLOB, DATA):
                n = struct.unpack_from('<H', raw, 24)[0]
                _check(span == 1 + (n + 31) // 32, '条目长度错误')
                # 只做二进制完整性校验。保护记录不按字段解析。
                _check(_crc(memoryview(raw)[32:32 + n]) == _u32(raw, 28), '数据校验失败')
            else:
                _check((kind in SCALAR or kind == INDEX) and span == 1, '不支持的条目类型')
            yield ns, name, raw
            i += span


def _group(rows):
    """用索引确定分块顺序，拒绝重复、残留或缺块的快照。"""
    if len(rows) == 1 and rows[0][1] not in (DATA, INDEX):
        return tuple(rows)
    indexes = [r for r in rows if r[1] == INDEX]
    _check(len(indexes) == 1, '缺失索引或重复的 NVS 键')
    index = indexes[0]
    size, count, start = struct.unpack_from('<IBB', index, 24)
    chunks = {r[3]: r for r in rows if r[1] == DATA}
    _check(start in (0, 128) and count and len(chunks) == count == len(rows) - 1
           and set(chunks) == set(range(start, start + count)), '分块索引无效')
    _check(size == sum(struct.unpack_from('<H', r, 24)[0] for r in chunks.values()),
           '分块总长不匹配')
    return tuple(chunks[i] for i in sorted(chunks)) + (index,)


def _parse(data):
    spaces = {}
    numbers = {}
    pending = {}
    for ns, name, raw in _records(data):
        if ns == 0:
            number = raw[24]
            _check(raw[1] == U8 and 1 <= number < 255 and number not in numbers and name not in spaces,
                   '命名空间冲突')
            spaces[name] = raw
            numbers[number] = name
        else:
            pending.setdefault((ns, name), []).append(raw)
    items = {}
    for (ns, name), rows in pending.items():
        _check(ns in numbers, '缺少命名空间')
        key = (numbers[ns], name)
        group = _group(rows)
        if key[0] == APP and name in TYPES:
            typ = group[-1][1]
            _check(typ == TYPES[name] or (typ == BLOB and TYPES[name] == INDEX), '应用键类型不匹配')
            if name == b'wifi-dot':
                _check(group[-1][24] <= 5, 'Wi-Fi 活动设置不在有效范围')
        if key[0] == APP and _plugin(name):
            _check(group[-1][1] in (INDEX, BLOB) and 0 < _blob_size(group) <= 2500, '插件设置类型或大小不匹配')
        items[key] = group
    return spaces, items


def _ensure(spaces, name):
    if name not in spaces:
        used = {row[24] for row in spaces.values()}
        number = next((i for i in range(1, 255) if i not in used), None)
        _check(number, '没有可用的命名空间编号')
        spaces[name] = _namespace(name, number)
    return spaces[name][24]


def _move(rows, ns):
    return tuple(row if row[0] == ns else _header(bytes((ns,)) + row[1:]) for row in rows)


def _pack(spaces, items):
    # 整条复制，每个 NVS 条目不跨页。分块索引留到数据之后。
    # 命名空间在前，有效记录按原始分块顺序排列，保留一个空页供垃圾回收。
    blocks = list(spaces.values())
    _check(len(blocks) < SLOTS, '命名空间过多')
    pages = [blocks]
    used = [len(blocks)]
    # 对大块优先分配。后续小条目可填前页空隙，同一键的所有块始终顺序写入。
    for key in sorted(items, key=lambda k: (-sum(map(len, items[k])), k)):
        pos = 0
        for raw in items[key]:
            count = len(raw) // 32
            while pos < len(used) and used[pos] + count > SLOTS:
                pos += 1
            if pos == len(used):
                pages.append([])
                used.append(0)
            pages[pos].append(raw)
            used[pos] += count
    if used[-1] == SLOTS:
        pages.append([])
        used.append(0)
    _check(len(pages) < SIZE // PAGE, '空间不足，必须保留一个 NVS 空白页')
    output = bytearray()
    for seq, (group, count) in enumerate(zip(pages, used)):
        status = ACTIVE if seq == len(pages) - 1 and count < SLOTS else FULL
        head = struct.pack('<IIB', status, seq, 254).ljust(28, b'\xff')
        bitmap = ((1 << 256) - 1) ^ (((1 << (2 * count)) - 1) // 3)
        page = head + struct.pack('<I', _crc(head[4:])) + bitmap.to_bytes(32, 'little') + b''.join(group)
        _check(len(page) <= PAGE, '页面超过可用空间')
        output.extend(page.ljust(PAGE, b'\xff'))
    return bytes(output).ljust(SIZE, b'\xff')


def _blob_size(group):
    record = group[-1]
    if record[1] == INDEX:
        return _u32(record, 24)
    _check(record[1] == BLOB, '需要 NVS 二进制记录')
    return struct.unpack_from('<H', record, 24)[0]


def _slice(group, begin, end):
    """只复制指定区间，即使旧配置恰好跨页也不必提取完整来源。"""
    start = 0
    parts = []
    for row in group:
        if row[1] == INDEX:
            break
        length = struct.unpack_from('<H', row, 24)[0]
        a, b = max(0, begin - start), min(length, end - start)
        if a < b:
            parts.append(row[32 + a:32 + b])
        start += length
        if start >= end:
            break
    result = b''.join(parts)
    _check(len(result) == end - begin, '配置结构不完整')
    return result


def _record(ns, name, kind, payload):
    """生成一个短字符串或单分块的 NVS v2 记录。"""
    span = 1 + (len(payload) + 31) // 32
    _check(1 <= len(name) <= 15 and span <= SLOTS, '新增条目过长')
    key = b'\xff' * 4 + name.ljust(16, b'\0')
    head = bytes((ns, kind, span, 0 if kind == DATA else 255)) + key
    head = _header(head + struct.pack('<HHI', len(payload), 0xffff, _crc(payload)))
    value = head + payload.ljust((span - 1) * 32, b'\xff')
    if kind == STR:
        return (value,)
    index = bytes((ns, INDEX, 1, 255)) + key + struct.pack('<IBBH', len(payload), 1, 0, 0xffff)
    return value, _header(index)


def _voice(src, old, space, expected):
    # 仅供两台旧版设备之间的换机。4.12 起不处理此旧记录。
    # 历史版本的 Config 从 540 字节扩为 544 字节。保留目标服务类型和
    # 整段连接配置，忽略源服务类型、URL、令牌和身份。新设备默认使用官方服务。
    key = (APP, VOICE)
    source, dest = src.get(key), old.get(key)
    if source is None:
        return
    for group in (source, dest):
        if group is not None:
            _check(_blob_size(group) in (540, 544) and
                   _slice(group, 0, 4) == struct.pack('<I', 0x31584256),
                   '不支持的语音配置版本')
    settings = _slice(source, 0, 9)
    theme = _slice(source, 10, 42)
    _check(10 <= struct.unpack_from('<H', settings, 4)[0] <= 3600 and
           max(settings[6:9]) <= 1 and theme[-1] == 0, '语音行为设置无效')
    theme = theme.partition(b'\0')[0].ljust(32, b'\0')
    say, follow, version, no_barge = (0, 6, 0x39, 0)
    if _blob_size(source) == 544:
        say, follow, version, no_barge = _slice(source, 540, 544)
        _check(say <= 1, '语音播报设置无效')
        if version not in (0x36, 0x37, 0x38, 0x39) or follow not in (0, 3, 6, 10, 15):
            follow = 6
        # 0x38 记录的高七位来自已移除的音量设置。与固件升级逻辑保持一致。
        if version == 0x38:
            no_barge &= 1
        else:
            no_barge = int(version in (0x37, 0x39) and no_barge == 1)
    provider = _slice(dest, 9, 10) if dest else b'\1'
    _check(provider in (b'\0', b'\1'), '目标语音服务类型无效')
    connection = _slice(dest, 42, 540) if dest else bytes(498)
    payload = settings + provider + theme + connection + bytes((say, follow, 0x39, no_barge))
    expected[key] = _record(space, VOICE, DATA, payload)
    device_key = (APP, UUID)
    if device_key in old:
        row = old[device_key][-1]
        _check(row[1] == STR and struct.unpack_from('<H', row, 24)[0] == 37,
               '目标语音身份记录格式无效')
    elif settings[6]:
        expected[device_key] = _record(space, UUID, STR, str(uuid.uuid4()).encode('ascii') + b'\0')


def build(source: bytes, target_data: bytes, *, copy_network: bool = False,
          copy_voice: bool = False) -> bytes:
    """把 A 的应用设置迁移到 B，返回完整的 24 KiB 设置分区。

    默认保留目标网络、设备身份、语音、校准与未知项。可选复制来源的整条
    家庭网络配置和语音行为。来源没有相应可选配置时不更改目标的原值。
    """
    _check(type(copy_network) is bool and type(copy_voice) is bool, '同步选项必须为布尔值')
    src_spaces, src = _parse(source)
    spaces, old = _parse(target_data)
    _check(APP in src_spaces, '源分区缺少应用命名空间')
    original_spaces = dict(spaces)
    target = _ensure(spaces, APP)
    keep = {k: group for k, group in old.items() if k[0] != APP or (k[1] not in TYPES and not _plugin(k[1]))}
    expected = dict(keep)
    for key, group in src.items():
        if key[0] == APP and (key[1] in TYPES or _plugin(key[1])):
            expected[key] = _move(group, target)
    home = (NETWORK, b'home')
    if copy_network and home in src:
        _check(_blob_size(src[home]) == 98, '源家庭网络记录格式不兼容')
        expected[home] = _move(src[home], _ensure(spaces, NETWORK))
        keep.pop(home, None)
    if copy_voice:
        _voice(src, old, target, expected)
        keep.pop((APP, VOICE), None)
    if old == expected and original_spaces == spaces:
        return target_data
    result = _pack(spaces, expected)
    actual_spaces, actual = _parse(result)
    _check(spaces == actual_spaces and actual == expected, '输出记录校验失败')
    _check(all(actual[k] == group for k, group in keep.items()), '保留项发生变化')
    return result
