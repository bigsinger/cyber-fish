"""将公开版的 RGB565LE 预览压缩为 README 使用的 WebP。"""
from argparse import ArgumentParser
from pathlib import Path
from PIL import Image, features

parser = ArgumentParser(description=__doc__)
parser.add_argument("movie", type=Path)
parser.add_argument("out", type=Path)
args = parser.parse_args()
n = 240 * 240 * 2
if args.movie.stat().st_size != 53 * 24 * n or not features.check("webp"):
    raise SystemExit("请使用启用 WebP 的 Pillow 和 preview.cpp 输出的 53 秒文件。")
args.out.mkdir(parents=True, exist_ok=True)
with args.movie.open("rb") as stream:
    def frame(i):
        stream.seek(i*n)
        return Image.frombytes("RGB", (240, 240), stream.read(n), "raw", "BGR;16")

    for name, index in [("creek", 58), ("neon", 35*24+69), ("pets", 13*24+40)]:
        frame(index).save(args.out/(name+".webp"), method=6, quality=90)
    frames = [frame(i) for i in range(44*24, 53*24)]
    frames[0].save(args.out/"ascii.webp", save_all=True, append_images=frames[1:],
                   loop=0, duration=[42, 42, 41]*72, method=5, lossless=True)
