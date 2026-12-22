"""为移植验证生成两个可逐行读取的资源文件。仅接受本地干净版和已构建的 S3 资源。"""
import argparse
from io import BytesIO
from itertools import groupby
from pathlib import Path
import re
from struct import pack, unpack_from

from PIL import Image
import base_assets as base


def image_rows(img, size):
    if img.size != size:
        raise ValueError(f"图片尺寸异常 {img.size}")
    pixels = [a << 16 | (r >> 3) << 11 | (g >> 2) << 5 | b >> 3
              for r, g, b, a in img.convert("RGBA").getdata()]
    w = size[0]
    return [pixels[i:i+w] for i in range(0, len(pixels), w)]


def basic(kit):
    source, _ = base.collect(*base.read_kit(kit))
    images = []
    for i in range(9):
        with Image.open(BytesIO(source[f"themes/p{i}.png"])) as img:
            images.append([image_rows(img, (120, 120))])
    with Image.open(BytesIO(source["pets/pixel.png"])) as img:
        rows = image_rows(img, (96, 6270))
    # 共 33 组，每组三帧，10 种配色的形状相同。
    for group in range(33):
        for x in (0, 32, 64):
            images.append([[rows[(group*10+c)*19+y][x:x+32] for y in range(19)]
                           for c in range(10)])
    return images


def extras(work):
    images = []
    for name in ("meadow", "garden", "abyss", "lagoon"):
        with Image.open(work / "web" / (name + ".png")) as img:
            images.append([image_rows(img, (240, 240))])
    text = (work / "src/reefdata.h").read_text("ascii")

    def table(name, size, limit):
        match = re.search(name + r"\[\]\s*=\s*\{([\d,\s]+)\};", text)
        values = list(map(int, re.findall(r"\d+", match[1]))) if match else []
        if len(values) != size or max(values) >= limit:
            raise ValueError(f"扩展资源表 {name} 不符合预期")
        return values

    marks = table("marks", 6*80*128, 192)
    tones = table("tones", 6*192, 1 << 24)
    for k in range(6):
        images.append([[[tones[k*192+marks[(k*80+y)*128+x]] for x in range(128)]
                        for y in range(80)]])
    return images


def rle(row):
    """高位 1 重复，0 原样，其余 7 位表示长度减一。"""
    out = bytearray()
    literals = bytearray()

    def flush():
        while literals:
            n = min(len(literals), 128)
            out.append(n-1)
            out.extend(literals[:n])
            del literals[:n]

    for index, group in groupby(row):
        n = sum(1 for _ in group)
        if n < 3:
            literals.extend([index]*n)
        else:
            flush()
            while n:
                amount = min(n, 128)
                out.extend((127+amount, index))
                n -= amount
    flush()
    return bytes(out)


def encode(images):
    data = bytearray(pack("<4sI", b"FSR1", len(images)) + bytes(16*len(images)))
    offsets = {}

    def intern(blob):
        if blob not in offsets:
            offsets[blob] = len(data)
            data.extend(blob)
        return offsets[blob]

    for number, variants in enumerate(images):
        h, w = len(variants[0]), len(variants[0][0])
        colors = {}
        pointers = []
        for rows in zip(*variants):
            ids = bytes(colors.setdefault(c, len(colors)) for c in zip(*rows))
            pointers.append(intern(rle(ids)))
        palette = intern(b"".join(c.to_bytes(3, "little")
                                  for variant in zip(*colors) for c in variant))
        lines = intern(pack("<%dI" % h, *pointers))
        start = 8+number*16
        data[start:start+16] = pack("<HHHHII", w, h, len(colors), len(variants), palette, lines)
    return data


def check(data, images):
    if unpack_from("<4sI", data) != (b"FSR1", len(images)):
        raise ValueError("包头不匹配")
    count = pixels = 0
    for i, variants in enumerate(images):
        w, h, n, v, pal, lines = unpack_from("<HHHHII", data, 8+16*i)
        if (w, h, v) != (len(variants[0][0]), len(variants[0]), len(variants)):
            raise ValueError("目录尺寸不匹配")
        for color, rows in enumerate(variants):
            for y, expected in enumerate(rows):
                p, = unpack_from("<I", data, lines+4*y)
                decoded = []
                while len(decoded) < w:
                    tag = data[p]
                    amount = (tag & 127)+1
                    p += 1
                    for _ in range(amount):
                        index = data[p]
                        if index >= n:
                            raise ValueError("色板索引越界")
                        start = pal + (color*n+index)*3
                        decoded.append(int.from_bytes(data[start:start+3], "little"))
                        p += tag < 128
                    p += tag >= 128
                if decoded != expected:
                    raise ValueError(f"资源 {i} 配色 {color} 行 {y} 量化像素不一致")
                pixels += w
                count += 1
    print(f"{len(data)} B，{len(images)} 项，逐行核对 {count} 行，{pixels} 个 RGB565 + Alpha 像素")


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--kit", type=Path, default=base.REPO / "esp8266/private/clean-esp8266ex")
    cli.add_argument("--work", type=Path, required=True, help="已完成构建的 S3 工作目录")
    cli.add_argument("--out", type=Path, required=True, help="仓库外的新目录或空目录")
    args = cli.parse_args()
    dest = args.out.resolve()
    if base.REPO == dest or base.REPO in dest.parents or (dest.exists() and any(dest.iterdir())):
        raise ValueError("请指定仓库外的新目录或空目录")
    packages = [("base.fsr", basic(args.kit)), ("extra.fsr", extras(args.work))]
    dest.mkdir(parents=True, exist_ok=True)
    for name, images in packages:
        output = dest / name
        with output.open("xb") as file:
            file.write(encode(images))
        print(name, end=" ")
        check(output.read_bytes(), images)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError) as error:
        raise SystemExit(str(error))
