"""与 plugstore.h 同一布局。仅在本地检查 16 MiB 备份或构建离线迁移计划。"""
import re
import struct
import zlib

DIRECTORIES = (0x860000, 0x861000)
LEGACY = b"CBP2\x02\0\0\0"
SHARED = b"CBP3\x03\0\0\0"
MARKER = b"CBP3-S3"
PAGE, COUNT = 4096, 766
PLUGIN = struct.Struct("<48s4I4B")
SLOTS, PLUGIN_LIMIT = 8, 96 * 1024
LENGTH = 1028 + SLOTS * PLUGIN.size + 4


def _u32(data, pos):
    return struct.unpack_from("<I", data, pos)[0]


def sequence(index):
    return _u32(index, 1024 if index[:8] == SHARED else 8)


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
    if max(owners) > len(entries):
        raise ValueError("玩法或插件页归属超出范围")
    for owner, (size, checksum) in enumerate(entries, 1):
        if size > 1024*1024 or owners.count(owner) != (size+PAGE-1)//PAGE:
            raise ValueError("玩法、点缀图或插件页数不符")
        if size:
            payload = b"".join(pages[i*PAGE:(i+1)*PAGE] for i, n in enumerate(owners) if n == owner)
            if zlib.crc32(payload[:size]) != checksum:
                raise ValueError("玩法、点缀图或插件内容校验失败")
    return pos, index
