"""从 art/free-art.py 生成的九张像素背景和自绘宠物图鉴构建 C3 的公开 FSR1 输入。"""
from math import cos, pi, sin
from pathlib import Path

from PIL import Image


# 与 free-art.py 的像素图鉴一致。单独替换体色和明暗，保留眼、斑点和轮廓。
HUES = "ffa534 ff4d7b 39bbff 4bffaa af83ff ff7153 ffe44a dcfbff 727fff 27ad72".split()
ORIGINAL = (0, 1, 2, 4, 6, 5, 0, 3, 2, 4, 6, 1, 3, 8)
WIDTHS = (30, 30, 30, 30, 27, 30, 30, 29, 27, 27, 27, 30, 30, 30)


def quantize(pixel):
    r, g, b, a = pixel
    return (a << 16) | (r >> 3) << 11 | (g >> 2) << 5 | b >> 3


def shades(hue):
    rgb = bytes.fromhex(hue)
    for t in (.76, .49, .23, 0, .60):
        target = (255, 255, 255) if t == .60 else (18, 14, 50)
        yield tuple(round(c+(d-c)*t) for c, d in zip(rgb, target))+(255,)


def icon(sheet, kind):
    tile = sheet.crop((64*kind, 0, 64*kind+64, 64))
    bbox = tile.getbbox()
    if not bbox or bbox[2]-bbox[0] != 56:
        raise ValueError("请用 free-art.py 生成公开版像素图鉴")
    tile = tile.crop(bbox)
    width = WIDTHS[kind]
    height = min(17, round(tile.height*width/tile.width))
    tile = tile.resize((width, height), Image.Resampling.NEAREST)
    chars = Image.new("RGBA", (32, 19))
    chars.paste(tile, ((32-width)//2, (19-height)//2))
    original = list(shades(HUES[ORIGINAL[kind]]))
    colors = set(chars.getdata())
    if not colors.intersection(original):
        raise ValueError(f"自绘图鉴第 {kind} 项配色不匹配")
    palettes = []
    for hue in HUES:
        swaps = dict(zip(original, shades(hue)))
        palettes.append({c: quantize(swaps.get(c, c)) for c in colors})
    return chars, palettes


def poses():
    # 顺序匹配 petpose.h 的 14 个基础组、12 个划水组和 7 个进食组。
    for k in range(14):
        for beat in (-1, 0, 1):
            yield k, beat, 0, 0
    for k in (5, 12, 7):
        for i in range(12):
            phase = i*pi/6
            yield k, sin(phase), cos(phase), 0
    for k in (5, 7, 9, 10, 11, 12, 13):
        for beat in (-1, 0, 1):
            yield k, beat, 0, 1-abs(beat)


def frame(tile, kind, beat, paddle, meal):
    # 逆向取样保证图块内部无空洞。鱼尾在左，龟的脚和虾的腹足在下方。
    source = tile.load()
    rows = []
    for y in range(19):
        line = []
        for x in range(32):
            dx = dy = 0
            if kind <= 5 or kind in (7, 12):
                tail = max(0, (17-x)/16)
                dy = 2.2*beat*tail**2
                if kind >= 5 and y >= 12:
                    dx += (beat+paddle)*(y-11)*.32
                    dy += paddle*(1 if x < 16 else -1)
            elif kind == 6:
                dy = beat*(x-16)*abs(x-16)/96
            elif kind in (8, 11):
                dx = beat*(x-16)*.08 if y < 10 else 1.8*beat*sin(.6*y)
            elif kind == 9:
                dy = beat * max(0, 11-y)*.16
            elif kind == 10:
                dx, dy = (9-y)*beat*.11, (x-16)*beat*.11
            elif kind == 13 and x >= 18 and y < 10:
                dx = beat*(10-y)*.25
            dy -= meal*max(0, x-14)*.12
            u, v = round(x+dx), round(y+dy)
            line.append(source[u, v] if 0 <= u < 32 and 0 <= v < 19 else (0, 0, 0, 0))
        rows.append(line)
    return rows


def basic(work):
    """返回 108 项，每项按配色、行、列排列。仅读取构建目录里的公开图像。"""
    web = Path(work) / "web"
    images = []
    for i in range(9):
        with Image.open(web / "themes" / f"p{i}.png") as im:
            if im.size != (120, 120) or im.mode != "P":
                raise ValueError("请用 free-art.py 生成公开版像素背景")
            pixels = list(map(quantize, im.convert("RGBA").getdata()))
            images.append([[pixels[j:j+120] for j in range(0, len(pixels), 120)]])
    with Image.open(web / "pets2.png") as atlas:
        if atlas.size != (896, 64):
            raise ValueError("公开版图鉴尺寸不匹配")
        sheet = atlas.convert("RGBA")
    sprites = [icon(sheet, k) for k in range(14)]
    for kind, beat, paddle, meal in poses():
        tile, palettes = sprites[kind]
        rows = frame(tile, kind, beat, paddle, meal)
        images.append([[[palette[c] for c in row] for row in rows] for palette in palettes])
    return images


if __name__ == "__main__":
    import argparse
    import sys
    sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "esp32-s3/tools"))
    import portable_art

    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--work", type=Path, required=True)
    items = basic(cli.parse_args().work)
    portable_art.check(portable_art.encode(items), items)
