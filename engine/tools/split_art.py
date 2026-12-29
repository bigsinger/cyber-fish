"""在构建机上按玩法拆分与重组 S3 的 CBX1 和 CFZ2 图集。

每个包只带自己的目录和 zlib 数据。索引中的图号保持不变，空位由重组器补零。
恢复时先检查尺寸、连续性、压缩流及校验值。板端仍可 mmap，各玩法只解码当前图。
"""
from array import array
import struct
import sys
import zlib

from boxpack import COUNT, HEADER, LIMIT

# 编号由 tools/boxart.cjs 分配，实际使用位置见 src/boxdraw.h。
# 136 虽由原汪队绘制函数导出，现由农场放飞蝴蝶。140 为收获和全局点缀共用的爱心。
OWNERS = {
    "common": (*range(38, 49), 140, 144, 145, 146),
    "aquarium": (),
    "fireworks": (0, 1, 2, *range(12, 18)),
    "farm": (3, 4, 5, *range(18, 24), *range(128, 137)),
    "pets": (*range(6, 12), *range(24, 38), *range(100, 128), 137, 138, 139, 141, 142, 143),
    "grassland": (),
    "space": tuple(range(50, 99)),
    "market": (),
    "city": (),
    "faith": (),
}
# 旧烟花图标、猫狗精灵和 24 对静态星图等已由程序绘制。保留 6..11 的萌宠兜底图。
LEGACY = frozenset((*range(12, 18), *range(24, 38), *range(50, 99), *range(100, 128),
                    137, 138, 139, 141, 142, 143))
_BOX = struct.Struct("<IIHH")
_ROW = struct.Struct("<BHHII")  # 文件编号、宽、高、zlib 字节数与 CRC32。空图全零。
_INDEX = "图片/CBX1/目录.bin"
_THEMES = "图片/CFZ2/目录.bin"
_FRAMES = 18
_SIZE = 240 * 240 * 2
_PREFIX = 16 + _FRAMES * 8


def _inflate(data, size):
    decoder = zlib.decompressobj()
    try:
        pixels = decoder.decompress(data, size + 1)
    except zlib.error as exc:
        raise ValueError("图块压缩流损坏") from exc
    if len(pixels) != size or not decoder.eof or decoder.unused_data:
        raise ValueError("图块尺寸不一致或压缩流有尾随数据")
    return pixels


def _blocks(box):
    if not HEADER <= len(box) <= LIMIT:
        raise ValueError("CBX1 长度无效")
    head = struct.unpack_from("<4sIII", box)
    if head != (b"CBX1", len(box), zlib.crc32(memoryview(box)[16:]), COUNT):
        raise ValueError("CBX1 索引校验失败")
    blocks = {}
    pos = HEADER
    for idx in range(COUNT):
        at, size, width, height = _BOX.unpack_from(box, 16 + idx * _BOX.size)
        if not (at or size or width or height):
            continue
        if (idx in (49, 99) or idx >= 147 or at != pos or not size or at + size > len(box)
                or not 0 < width <= 240 or not 0 < height <= 240):
            raise ValueError(f"CBX1 图块 {idx} 索引越界")
        data = box[at:at + size]
        _inflate(data, width * height * 2)
        blocks[idx] = width, height, data
        pos += size
    if pos != len(box):
        raise ValueError("CBX1 图块总长无效")
    return blocks


def _assemble(blocks):
    result = bytearray(HEADER)
    for idx, (width, height, data) in sorted(blocks.items()):
        if len(result) + len(data) > LIMIT:
            raise ValueError("CBX1 图块超出上限")
        _BOX.pack_into(result, 16 + idx * _BOX.size, len(result), len(data), width, height)
        result.extend(data)
    struct.pack_into("<4sIII", result, 0, b"CBX1", len(result), zlib.crc32(memoryview(result)[16:]), COUNT)
    return bytes(result)


def compact(box):
    """可选的 S3 精简图集。保留既有图号，但必须随新镜像重生成 BOX_CRC。"""
    return _assemble({idx: row for idx, row in _blocks(box).items() if idx not in LEGACY})


def _read(files, path, length):
    data = files.get(path)
    if not isinstance(data, bytes) or len(data) != length:
        raise ValueError(f"缺少图集文件或长度错误 {path}")
    return data


def _frame_paths(header):
    if len(header) != _PREFIX or header[:4] != b"CFZ2":
        raise ValueError("CFZ2 图集头无效")
    for i in range(_FRAMES):
        flags, check = struct.unpack_from("<II", header, 16 + i * 8)
        size = flags & 0x7fffffff
        if not 0 < size <= _SIZE + 1024:
            raise ValueError(f"CFZ2 第 {i} 帧长度异常")
        yield f"图片/CFZ2/{i:02d}.rgbz", size, flags >> 31, check


def _frames(files, raw=False):
    header = _read(files, _THEMES, _PREFIX)
    _, length, expected, body = struct.unpack_from("<4sIII", header)
    result = bytearray() if raw else bytearray(header)
    packed_crc, raw_crc, pos = zlib.crc32(header[16:]), 0, _PREFIX
    for path, size, diff, check in _frame_paths(header):
        data = _read(files, path, size)
        pixels = _inflate(data, _SIZE)
        if diff:
            words = array("H", pixels)
            if sys.byteorder != "little":
                words.byteswap()
            for i in range(1, len(words)):
                words[i] = (words[i] + words[i - 1]) & 65535
            if sys.byteorder != "little":
                words.byteswap()
            pixels = words.tobytes()
        if zlib.crc32(pixels) != check:
            raise ValueError(f"CFZ2 像素校验失败 {path}")
        packed_crc = zlib.crc32(data, packed_crc)
        raw_crc = zlib.crc32(pixels, raw_crc)
        pos += size
        result.extend(pixels if raw else data)
    if (pos - 16, raw_crc, packed_crc) != (length, expected, body):
        raise ValueError("CFZ2 整包校验失败")
    return bytes(result)


def split(box, themes, archive=None):
    """输入 art/box.bin、原始 art/themes.bin。可传入已生成的 CFZ2 复用逐图压缩流。"""
    if len(themes) != _FRAMES * _SIZE:
        raise ValueError("鱼缸应有 18 张 RGB565 底图")
    if archive is None:
        from build import theme_archive
        archive = theme_archive(themes)
    parts = {key: {} for key in OWNERS}
    blocks = _blocks(box)
    for owner, slots in OWNERS.items():
        if not slots:
            continue
        files = parts[owner]
        rows, seen = bytearray(), {}
        for idx in slots:
            if idx not in blocks:
                rows.extend(bytes(_ROW.size))
                continue
            width, height, data = blocks[idx]
            ref = seen.setdefault(data, idx)  # 同包中六种幼苗共用同一份图块。
            rows.extend(_ROW.pack(ref, width, height, len(data), zlib.crc32(data)))
            if ref == idx:
                files[f"图片/CBX1/{ref:03d}.rgbz"] = data
        files[_INDEX] = struct.pack("<4sI", b"CBI1", zlib.crc32(rows)) + rows
    fish = parts["aquarium"]
    fish[_THEMES] = archive[:_PREFIX]
    pos = _PREFIX
    for path, size, _, _ in _frame_paths(fish[_THEMES]):
        fish[path] = archive[pos:pos + size]
        pos += size
    if pos != len(archive) or _frames(fish, raw=True) != themes:
        raise ValueError("CFZ2 与输入的鱼缸像素不一致")
    return parts


def _restore(parts, partial, raw):
    blocks = {}
    for owner, slots in OWNERS.items():
        if owner not in parts:
            if partial and owner != "common":
                continue
            raise ValueError(f"缺少资源包 {owner}")
        if not slots:
            continue
        files = parts[owner]
        header = _read(files, _INDEX, 8 + len(slots) * _ROW.size)
        if header[:8] != struct.pack("<4sI", b"CBI1", zlib.crc32(header[8:])):
            raise ValueError(f"CBX1 子目录损坏 {owner}")
        for idx, row in zip(slots, _ROW.iter_unpack(header[8:])):
            ref, width, height, size, check = row
            if not any(row):
                continue
            if (ref not in slots or ref > idx or not 0 < width <= 240 or
                    not 0 < height <= 240 or not 0 < size <= LIMIT):
                raise ValueError(f"CBX1 子目录索引错误 {idx}")
            data = _read(files, f"图片/CBX1/{ref:03d}.rgbz", size)
            if zlib.crc32(data) != check:
                raise ValueError(f"CBX1 图块校验失败 {idx}")
            _inflate(data, width * height * 2)
            blocks[idx] = width, height, data
    themes = _frames(parts["aquarium"], raw) if "aquarium" in parts else b""
    return _assemble(blocks), themes


def restore(parts, partial=False):
    """返回 CBX1、CFZ2。partial=True 跳过未选玩法，保留公共包，未选鱼缸时 CFZ2 为空。"""
    return _restore(parts, partial, raw=False)


def merge(parts, partial=False):
    """返回 CBX1、原始 RGB565 themes.bin，用于和构建目录逐字节对照。"""
    return _restore(parts, partial, raw=True)
