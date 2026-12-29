"""为移植验证生成两个可逐行读取的资源文件。仅接受本地干净版和已构建的 S3 资源。"""
import argparse
from io import BytesIO
from itertools import groupby
from pathlib import Path
import re
from struct import pack, unpack_from

from PIL import Image

REPO = Path(__file__).resolve().parents[2]


def image_rows(img, size):
    if img.size != size:
        raise ValueError(f"图片尺寸异常 {img.size}")
    pixels = [a << 16 | (r >> 3) << 11 | (g >> 2) << 5 | b >> 3
              for r, g, b, a in img.convert("RGBA").getdata()]
    w = size[0]
    return [pixels[i:i+w] for i in range(0, len(pixels), w)]


def basic(kit):
    import base_assets as base
    source, _ = base.collect(*base.read_kit(kit))
    return basic_images(source)


def basic_images(source):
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


STRIPE_ROWS = 8


def near(width):
    # 同一行重复、上一行与两个斜向、前两行右侧一列。
    return (1, width, width-1, width+1, 2*width-1)


def compress_stripe(data, width):
    """动态规划选总字节数最少的指令序列。窗口只在当前八行内。"""
    size = len(data)
    choices = [None]*size
    costs = [0]*(size+1)
    short = near(width)
    for i in reversed(range(size)):
        # 32 个以内的原样色号。按最长匹配优先打破同价平局。
        best, choice = size*2+1, None
        for n in range(1, min(32, size-i)+1):
            cost = n+1+costs[i+n]
            if cost <= best:
                best, choice = cost, (n, 0)

        # 已知距离可用一个字节表示。
        for distance in short:
            if distance > i or data[i] != data[i-distance]:
                continue
            limit = 33 if distance == 1 else 17
            for n in range(2, min(limit, size-i)+1):
                if data[i+n-1] != data[i+n-1-distance]:
                    break
                cost = 1+costs[i+n]
                if cost <= best:
                    best, choice = cost, (n, distance)

        # 11 位任意距离。允许重复串越过当前写指针，解码时前向逐字节复制。
        n = 3
        limit = min(273, size-i)
        while n <= limit:
            pos = data.rfind(data[i:i+n], 0, i+n-1)
            if pos < 0:
                break
            while True:
                cost = costs[i+n]+(2 if n < 18 else 3)
                if cost < best:
                    best, choice = cost, (n, i-pos)
                n += 1
                if n > limit or data[i+n-1] != data[pos+n-1]:
                    break
        costs[i], choices[i] = best, choice

    i = 0
    out = bytearray()
    while i < size:
        n, distance = choices[i]
        if distance == 0:
            out.append(n-1)
            out.extend(data[i:i+n])
        elif distance in short and n <= (33 if distance == 1 else 17):
            out.append((32, 64, 80, 96, 112)[short.index(distance)]+n-2)
        else:
            out.extend([128 | ((distance-1) >> 8) | ((min(n, 18)-3) << 3), (distance-1) & 255])
            if n >= 18:
                out.append(n-18)
        i += n
    return out


def expand_stripe(data, width, rows):
    out = bytearray()
    i = 0
    while i < len(data):
        tag = data[i]
        i += 1
        if tag < 32:
            out.extend(data[i:i+tag+1])
            i += tag+1
            continue
        if tag < 128:
            distance = 1 if tag < 64 else near(width)[(tag >> 4)-3]
            n = tag-(32 if tag < 64 else tag & 240)+2
        else:
            distance = ((tag & 7) << 8)+data[i]+1
            i += 1
            n = ((tag >> 3) & 15)+3
            if n == 18:
                n += data[i]
                i += 1
        for _ in range(n):
            out.append(out[-distance])
    if i != len(data) or len(out) != width*rows:
        raise ValueError("条带长度错误")
    return out


def encode_extra(images):
    """FSR2 沿用 FSR1 的目录，最后一列改为条带索引。"""
    data = bytearray(pack("<4sI", b"FSR2", len(images)) + bytes(16*len(images)))
    for i, (rows,) in enumerate(images):
        w, h = len(rows[0]), len(rows)
        if not (1 <= w <= 240 and 1 <= h <= 240):
            raise ValueError("超出资源尺寸上限")
        colors = {}
        indices = bytes(colors.setdefault(c, len(colors)) for row in rows for c in row)
        palette = len(data)
        for c in colors:
            data.extend(c.to_bytes(3, "little"))
        offsets = []
        step = STRIPE_ROWS*w
        for pos in range(0, len(indices), step):
            offsets.append(len(data))
            data.extend(compress_stripe(indices[pos:pos+step], w))
        table = len(data)
        offsets.append(table)
        data.extend(pack("<%dI" % len(offsets), *offsets))
        start = 8+16*i
        data[start:start+16] = pack("<HHHHII", w, h, len(colors), 1, palette, table)
    return data


def check_extra(data, images):
    if unpack_from("<4sI", data) != (b"FSR2", len(images)):
        raise ValueError("扩展包头不匹配")
    count = pixels = 0
    for i, (rows,) in enumerate(images):
        w, h, n, v, pal, table = unpack_from("<HHHHII", data, 8+16*i)
        if (w, h, v) != (len(rows[0]), len(rows), 1):
            raise ValueError("扩展包目录尺寸不匹配")
        colors = [int.from_bytes(data[p:p+3], "little") for p in range(pal, pal+3*n, 3)]
        for y in range(0, h, STRIPE_ROWS):
            start, end = unpack_from("<II", data, table+4*(y//STRIPE_ROWS))
            lines = min(STRIPE_ROWS, h-y)
            ids = expand_stripe(data[start:end], w, lines)
            if [colors[j] for j in ids] != [c for row in rows[y:y+lines] for c in row]:
                raise ValueError(f"扩展资源 {i} 第 {y} 行所在条带的量化像素不一致")
            count += lines
            pixels += w*lines
    print(f"{len(data)} B，{len(images)} 项，逐块核对 {count} 行，{pixels} 个 RGB565 + Alpha 像素")


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--kit", type=Path, default=REPO / "ports/esp8266/reference/private/clean-esp8266ex")
    cli.add_argument("--work", type=Path, required=True, help="已完成构建的 S3 工作目录")
    cli.add_argument("--out", type=Path, required=True, help="仓库外的新目录或空目录")
    cli.add_argument("--extra-format", choices=("fsr1", "fsr2"), default="fsr2", help="扩展包默认按八行压缩，可切回逐行版")
    args = cli.parse_args()
    dest = args.out.resolve()
    if REPO == dest or REPO in dest.parents or (dest.exists() and any(dest.iterdir())):
        raise ValueError("请指定仓库外的新目录或空目录")
    packages = [("base.fsr", basic(args.kit)), ("extra.fsr", extras(args.work))]
    dest.mkdir(parents=True, exist_ok=True)
    for name, images in packages:
        output = dest / name
        striped = name == "extra.fsr" and args.extra_format == "fsr2"
        with output.open("xb") as file:
            file.write(encode_extra(images) if striped else encode(images))
        print(name, end=" ")
        verify = check_extra if striped else check
        verify(output.read_bytes(), images)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError) as error:
        raise SystemExit(str(error))
