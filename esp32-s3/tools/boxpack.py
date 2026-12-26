"""将赛博盒子原型导出的图集切分成独立的压缩块。仅供 S3 构建。"""
from pathlib import Path
import struct
import zlib

BASE = 0xB00000
COUNT = 180
LIMIT = 0x200000  # 0xD00000 之后预留给用户声音，不能随图包覆盖
HEADER = 16 + COUNT * 12


def package(source):
    raw = zlib.decompress(Path(source).read_bytes())
    magic, size, crc, count = struct.unpack_from('<4sIII', raw)
    if (magic, size, crc, count) != (b'BOX1', len(raw), zlib.crc32(raw[12:]), COUNT):
        raise ValueError('多玩法原图集校验失败')
    entries, blocks = bytearray(), bytearray()
    for i in range(COUNT):
        off, w, h = struct.unpack_from('<IHH', raw, 16 + 8*i)
        if not off and i in (49, 99, *range(147, COUNT)):
            entries.extend(bytes(12))
            continue
        if not (0 < w <= 240 and 0 < h <= 240 and off >= 16 + COUNT*8 and off+2*w*h <= size):
            raise ValueError('多玩法图集条目无效 %d' % i)
        buf = raw[off:off+2*w*h]
        block = zlib.compress(buf, 9)
        if zlib.decompress(block) != buf:
            raise ValueError('图集回读校验失败')
        entries.extend(struct.pack('<IIHH', HEADER+len(blocks), len(block), w, h))
        blocks.extend(block)
    body = entries+blocks
    if len(body)+16 > LIMIT:
        raise ValueError('多玩法包过大')
    return struct.pack('<4sIII', b'CBX1', 16+len(body), zlib.crc32(body), COUNT)+body
