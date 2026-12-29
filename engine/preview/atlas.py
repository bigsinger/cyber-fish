"""把 atlas.cpp 绘制的 RGB565LE 原始帧压缩成独立透明图鉴。"""
from pathlib import Path
from PIL import Image
import sys

raw = Path(sys.argv[1]).read_bytes()
assert len(raw) == 1280 * 576 * 2
im = Image.frombytes("RGB", (1280, 576), raw, "raw", "BGR;16").convert("RGBA")
im.putalpha(im.convert("L").point(lambda v: 255 if v else 0))
for row in range(9):
    for col in range(20):
        rect = col*64, row*64, (col+1)*64, (row+1)*64
        assert bool(im.crop(rect).getbbox()) == (row>=4 or col>=14)
out = Path(sys.argv[2])
im.quantize(colors=256, dither=Image.Dither.NONE).save(out, optimize=True)
print("已压缩 124 个生物图标", out.stat().st_size, "字节")
