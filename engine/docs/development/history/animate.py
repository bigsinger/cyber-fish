"""从 24 帧/秒的无头 RGB565LE 帧流导出 12 帧/秒的循环 GIF。"""
from argparse import ArgumentParser
from pathlib import Path

from PIL import Image

FRAME_SIZE = 240 * 240 * 2


def export(source, target, limit):
    count, extra = divmod(source.stat().st_size, FRAME_SIZE)
    if not count or extra:
        raise ValueError("输入必须包含完整的 240×240 RGB565LE 帧")
    count = min(count, limit)
    with source.open("rb") as stream:
        def frame(index):
            stream.seek(index * FRAME_SIZE)
            return Image.frombytes("RGB", (240, 240), stream.read(FRAME_SIZE), "raw", "BGR;16")

        # 均匀选取 16 帧，共用一套调色板，减轻逐帧量化导致的颜色跳动。
        sample = Image.new("RGB", (960, 960))
        for i in range(16):
            sample.paste(frame(i * (count - 1) // 15), (i % 4 * 240, i // 4 * 240))
        palette = sample.quantize(colors=256, method=Image.Quantize.MEDIANCUT)
        images = [frame(i).quantize(palette=palette, dither=Image.Dither.NONE)
                  for i in range(0, count, 2)]

    # GIF 以 10 毫秒为单位，3 帧一组共 250 毫秒。
    times = [(80, 80, 90)[i % 3] for i in range(len(images))]
    if count % 2:
        times[-1] = 40
    with target.open("xb") as output:
        images[0].save(output, "GIF", save_all=True, append_images=images[1:],
                       duration=times, loop=0, optimize=False, disposal=1)


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("raw", type=Path)
    parser.add_argument("gif", type=Path)
    parser.add_argument("--limit", type=int, default=300, help="读取的原始帧数上限，默认 300")
    args = parser.parse_args()
    if args.limit < 1:
        parser.error("至少读取一帧")
    try:
        export(args.raw, args.gif, args.limit)
    except ValueError as error:
        parser.error(str(error))
