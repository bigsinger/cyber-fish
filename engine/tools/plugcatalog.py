"""与 plugstore.h 同一布局。仅在本地检查 16 MiB 备份或构建离线迁移计划。"""
import re
import struct
import zlib

DIRECTORIES = (0x860000, 0x861000)
LEGACY = b"CBP2\x02\0\0\0"
SHARED = b"CBP3\x03\0\0\0"
MARKER = b"CBP3-S3"
RADIO_MARKER = b"CB-RADIO-1"
RADIO_OWNER = 36
CLASS_OWNER, CLASS_MARKER = 37, b"CB-CLASS-1"
FEED_OWNER, FEED_MARKER = 38, b"CB-RADIO-FEED-1"
FEED_LIMIT, FEED_MAGIC = 262144, 0x31465352
FEED_HEADER = struct.Struct("<5I")
RADIO_HEADER = struct.Struct("<4I")
RADIO_MAGIC, RADIO_LOG_MIN = 0x314C4252, 256
PAGE, COUNT = 4096, 766
PLUGIN = struct.Struct("<48s4I4B")
SLOTS, PLUGIN_LIMIT = 8, 96 * 1024
LENGTH = 1028 + SLOTS * PLUGIN.size + 4


def _u32(data, pos):
    return struct.unpack_from("<I", data, pos)[0]


def sequence(index):
    return _u32(index, 1024 if index[:8] == SHARED else 8)


def has_radio(index):
    """仅以活动目录的页归属为准，忽略旧页和旧版 NVS 中的电台。"""
    return index[:8] == SHARED and RADIO_OWNER in index[148:914]


def has_categories(index):
    return index[:8] == SHARED and CLASS_OWNER in index[148:914]


def has_subscription(index):
    return index[:8] == SHARED and FEED_OWNER in index[148:914]


def _page_data(pages, owners, owner):
    return b"".join(pages[i*PAGE:(i+1)*PAGE] for i, n in enumerate(owners) if n == owner)


def _check_radio(data):
    # 目录后面的播放次数日志可就地追加，校验只覆盖固定头之后的目录正文。
    magic, used, count, crc = RADIO_HEADER.unpack_from(data)
    if magic != RADIO_MAGIC or used < RADIO_HEADER.size or used % 8:
        raise ValueError("电台目录头或长度无效")
    # 单条记录至少占 16 字节。清空列表也保留目录，避免重新导入旧版 NVS。
    if count > (used - RADIO_HEADER.size) // 16:
        raise ValueError("电台目录记录数超出正文容量")
    if (used + RADIO_LOG_MIN + PAGE - 1) // PAGE != len(data) // PAGE:
        raise ValueError("电台目录页数或日志预留空间不符")
    if zlib.crc32(memoryview(data)[RADIO_HEADER.size:used]) != crc:
        raise ValueError("电台目录内容校验失败")


def active(raw):
    """按物理代次选择目录。插件操作不会变更玩法序号。"""
    candidates = []
    for pos in DIRECTORIES:
        header = raw[pos:pos+8]
        if header not in (LEGACY, SHARED):
            continue
        length = 1024 if header == LEGACY else LENGTH
        index = raw[pos:pos+length]
        if len(index) != length or zlib.crc32(index[:1020]) != _u32(index, 1020):
            continue
        if header == SHARED and zlib.crc32(index[:-4]) != _u32(index, length-4):
            continue
        candidates.append((pos, index))
    if not candidates:
        raise ValueError("未找到完整的玩法与插件活动目录")
    if len(candidates) == 2:
        delta = (sequence(candidates[1][1]) - sequence(candidates[0][1])) & 0xffffffff
        if delta in (0, 0x80000000):
            raise ValueError("无法确定玩法与插件活动目录")
        if delta < 0x80000000:
            return candidates[1]
    return candidates[0]


def checked(raw):
    """验证活动目录各个对象的大小、页面数量和校验值，拒绝用旧目录掩盖损坏的新数据。"""
    pos, index = active(raw)
    pages = raw[0x862000:0xA00000] + raw[0xBA0000:0xD00000]
    if len(pages) != PAGE * COUNT or _u32(index, 1014) >> 30:
        raise ValueError("玩法区域或点缀图掩码无效")
    entries = [(_u32(index, 12+i*4), _u32(index, 80+i*4)) for i in range(17)]
    for off in (914, 964):
        entries.append((8192 if index[off] else 0, _u32(index, off+46)))
    if index[:8] == SHARED:
        seen = set()
        for i in range(SLOTS):
            name, size, previous, crc, prev_crc, auto, a, b, c = PLUGIN.unpack_from(index, 1028+i*PLUGIN.size)
            value, sep, _ = name.partition(b"\0")
            if (max(size, previous) > PLUGIN_LIMIT or auto > 1 or a or b or c
                    or not size and (auto or previous or value or crc)
                    or not previous and prev_crc):
                raise ValueError("插件目录长度或自启标记无效")
            if size:
                if not sep or not re.fullmatch(b"[a-z][a-z0-9.-]{0,46}", value) or value in seen:
                    raise ValueError("重复或无效的插件编号")
                seen.add(value)
            entries.extend(((size, crc), (previous, prev_crc)))
    owners = index[148:914]
    if max(owners) > (FEED_OWNER if index[:8] == SHARED else len(entries)):
        raise ValueError("玩法或插件页归属超出范围")
    if has_subscription(index):
        data = _page_data(pages, owners, FEED_OWNER)
        tag, size, _, source, crc = FEED_HEADER.unpack_from(data)
        end = FEED_HEADER.size + size
        if (tag != FEED_MAGIC or not 0 < size <= FEED_LIMIT or source > 1
                or (end + PAGE - 1) // PAGE != len(data) // PAGE
                or b'\0' in data[FEED_HEADER.size:end]
                or zlib.crc32(memoryview(data)[FEED_HEADER.size:end], zlib.crc32(data[:16])) != crc):
            raise ValueError('电台订阅长度或校验错误')
    if has_categories(index):
        data = _page_data(pages, owners, CLASS_OWNER)
        tag, size, version, crc = struct.unpack_from("<4I", data)
        if (tag != 0x31474354 or not 0 < size <= 49152 or not version
                or (16 + size + PAGE - 1) // PAGE != len(data) // PAGE
                or zlib.crc32(data[16:16 + size], version) != crc):
            raise ValueError("分类目录长度或校验错误")
    if has_radio(index):
        _check_radio(_page_data(pages, owners, RADIO_OWNER))
    for owner, (size, checksum) in enumerate(entries, 1):
        if size > 1024*1024 or owners.count(owner) != (size+PAGE-1)//PAGE:
            raise ValueError("玩法、点缀图或插件页数不符")
        if size:
            payload = _page_data(pages, owners, owner)
            if zlib.crc32(payload[:size]) != checksum:
                raise ValueError("玩法、点缀图或插件内容校验失败")
    return pos, index
