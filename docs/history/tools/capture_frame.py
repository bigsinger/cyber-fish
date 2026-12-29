"""从早期固件的二进制串口日志提取一帧 PNG。仅读文件，无串口操作。"""
from argparse import ArgumentParser
from pathlib import Path
import re

from PIL import Image

HEADER = re.compile(rb"RGB565LE 240 240\r?\n")
FRAME_SIZE = 240 * 240 * 2


def extract(data, index):
    cursor = 0
    for number in range(index + 1):
        header = HEADER.search(data, cursor)
        if not header:
            raise ValueError(f"找不到第 {number} 帧的帧头")
        start = header.end()
        cursor = start + FRAME_SIZE
        if cursor > len(data):
            raise ValueError(f"第 {number} 帧不完整，还缺 {cursor - len(data)} 字节")
    # Pillow 中 BGR;16 对应红色占高 5 位、蓝色占低 5 位的小端像素。
    return Image.frombytes("RGB", (240, 240), data[start:cursor], "raw", "BGR;16")


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("png", type=Path)
    parser.add_argument("--index", type=int, default=0, help="从 0 开始的帧序号")
    args = parser.parse_args()
    if args.index < 0:
        parser.error("帧序号不能小于 0")
    try:
        image = extract(args.log.read_bytes(), args.index)
    except ValueError as error:
        parser.error(str(error))
    with args.png.open("xb") as target:
        image.save(target, "PNG")
