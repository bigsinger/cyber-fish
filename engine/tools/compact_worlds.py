"""只在构建时压缩原生玩法的大底图。输入和输出均为 240×240 小端 RGB565 的 zlib 流。"""
from array import array
from functools import lru_cache
import sys
import zlib

from PIL import Image


SIZE = (240, 240)
RAW_BYTES = SIZE[0] * SIZE[1] * 2
COLORS = 248

# RGB565 的三个通道每级按 7、4、6 缩放。聚类距离略偏重绿色，其次是红色。
# 各级对应整数，反向映射用相同的步长四舍五入，避免偏暗和白色溢出。
_WEIGHTS = [(v * maximum + 127) // 255
            for maximum in (31 * 7, 63 * 4, 31 * 6) for v in range(256)]


@lru_cache(maxsize=16)
def compact(data: bytes) -> bytes:
    """按单张原图学习颜色，保留轮廓和图像尺寸。低色数或压缩后更大的图片原样返回。"""
    decoder = zlib.decompressobj()
    try:
        raw = decoder.decompress(data, RAW_BYTES + 1)
    except zlib.error as exc:
        raise ValueError("无法解压 RGB565 底图") from exc
    if len(raw) != RAW_BYTES or not decoder.eof or decoder.unused_data:
        raise ValueError("底图必须是单帧 240×240 RGB565")
    image = Image.frombytes("RGB", SIZE, raw, "raw", "BGR;16")
    if image.getcolors(COLORS) is not None:
        return data

    # 不做空间模糊或误差扩散。平滑区域合并近色，细线、毛发仍保留原来的位置。
    indexed = image.point(_WEIGHTS).quantize(
        colors=COLORS, method=Image.Quantize.MEDIANCUT, kmeans=60, dither=Image.Dither.NONE)
    palette = indexed.getpalette()
    table = [((r + 3) // 7 << 11) | ((g + 2) // 4 << 5) | ((b + 3) // 6)
             for r, g, b in zip(palette[::3], palette[1::3], palette[2::3])]
    pixels = array("H", map(table.__getitem__, indexed.tobytes()))
    if sys.byteorder != "little":
        pixels.byteswap()
    # 只在电脑上搜索更短的 DEFLATE 编码。板端仍按原来格式解压相同像素。
    import zopfli.zlib as optimizer
    raw = pixels.tobytes()
    result = min(zlib.compress(raw, 9), optimizer.compress(raw, numiterations=5), key=len)
    return result if len(result) < len(data) else data
