"""将黑底辉光管时钟导出为独立的 SCN3 玩法。只用 Pillow 和自绘路径。"""
import argparse
import json
from pathlib import Path
import random
import sys

from PIL import Image, ImageDraw, ImageFilter

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / "engine/tools"))
import scene_pack


TUBES = (14, 64, 131, 181)


# 玻璃管数字采用自绘的单线无衬线笔画。控制点是相对灯管左上角的坐标。
PATHS = (
    ((19, 8), (19, 8, 7, 8, 7, 22), (7, 41), (7, 55, 19, 55),
     (19, 55, 31, 55, 31, 41), (31, 22), (31, 8, 19, 8)),
    ((9, 17), (20, 8), (20, 54), (9, 54), (30, 54)),
    ((7, 19), (8, 4, 31, 4, 31, 20), (31, 29, 22, 35), (11, 45),
     (7, 49, 7, 54), (32, 54)),
    ((7, 9), (30, 9), (17, 29), (36, 27, 36, 54, 19, 54), (10, 54, 7, 46)),
    ((26, 54), (26, 9), (23, 9), (6, 39), (33, 39)),
    ((30, 9), (10, 9), (8, 29), (36, 17, 39, 56, 18, 54), (9, 54, 7, 47)),
    ((27, 9), (2, 19, 1, 55, 19, 54), (36, 54, 35, 28, 20, 28), (12, 28, 8, 35)),
    ((6, 9), (32, 9), (15, 54)),
    ((19, 30), (2, 25, 5, 8, 19, 8), (33, 8, 36, 25, 19, 30),
     (1, 35, 2, 54, 19, 54), (36, 54, 37, 35, 19, 30)),
    ((11, 54), (36, 44, 37, 8, 19, 9), (2, 9, 3, 35, 18, 35), (26, 35, 30, 28)),
    ((9, 31), (29, 31)),
)


def wire(points):
    start = points[0]
    out = [start]
    for segment in points[1:]:
        if len(segment) == 2:
            out.append(segment)
        else:
            p = [start] + list(zip(segment[::2], segment[1::2]))
            for j in range(1, 25):
                r, t = p, j/24
                while len(r) > 1:
                    r = [(a[0]*(1-t)+b[0]*t, a[1]*(1-t)+b[1]*t) for a, b in zip(r, r[1:])]
                out.append(r[0])
        start = segment[-2:]
    return [(round(x*4), round(y*4)) for x, y in out]


def tube(n, blue):
    # 用一条手绘曲线叠出管芯、焰边和晕光，再量化到 16 个亮度，保持小图集。
    size = 43, 73
    w = [(round(x*size[0]/39), round(y*size[1]/63)) for x, y in wire(PATHS[n])]
    mask = Image.new("L", size)
    for width, blur, level in ((52, 4, 76), (29, 1.8, 147), (20, .6, 210), (10, 0, 255)):
        layer = Image.new("L", (size[0]*4, size[1]*4))
        d = ImageDraw.Draw(layer)
        d.line(w, 255, width, joint="curve")
        for x, y in (w[0], w[-1]):
            r = width//2
            d.ellipse((x-r, y-r, x+r, y+r), 255)
        a = layer.resize(size, Image.Resampling.LANCZOS)
        if blur:
            a = a.filter(ImageFilter.GaussianBlur(blur))
        mask.paste(level, (0, 0, *size), a)
    palette = ("000000 001627 00304a 004e7b 0065a0 0083d3 009afa 00acff "
               "00c1ff 08d9ff 23e7ff 4ceeff 89f6ff a6f9ff ddffff ffffff" if blue else
               "000000 260500 4f0b00 7e1700 9a2200 bc2a00 e53800 f44900 "
               "ff5700 ff7100 ff8400 ffa113 ffc02d ffd856 ffee82 fff8bf")
    shades = [tuple(bytes.fromhex(h))+(255 if i else 0,) for i, h in enumerate(palette.split())]
    im = Image.new("RGBA", size)
    im.putdata([shades[(v+8)//17] for v in mask.getdata()])
    return im


# 小窗字符使用自绘的 5 × 7 列点阵，便于小屏辨认，不依赖电脑字体。
GLYPHS = {
    "0": "3e5149453e", "1": "00427f4000", "2": "4261514946", "3": "2141454b31",
    "4": "1814127f10", "5": "2745454539", "6": "3c4a494930", "7": "0171090503",
    "8": "3649494936", "9": "064949291e", "-": "0808080808",
    "A": "7e0909097e", "B": "7f49494936", "C": "3e41414122", "D": "7f4141221c",
    "E": "7f49494941", "F": "7f09090901", "G": "3e4149497a", "H": "7f0808087f",
    "I": "00417f4100", "J": "2040413f01", "K": "7f08142241", "L": "7f40404040",
    "M": "7f020c027f", "N": "7f0204087f", "O": "3e4141413e", "P": "7f09090906",
    "Q": "3e4151215e", "R": "7f09192946", "S": "2649494932", "T": "01017f0101",
    "U": "3f4040403f", "V": "1f2040201f", "W": "7f2018207f", "X": "6314081463",
    "Y": "0304780403", "Z": "6151494543"
}


def word(text, tint):
    im = Image.new("RGBA", (len(text)*12-2, 14))
    d = ImageDraw.Draw(im)
    for j, c in enumerate(text):
        for i, col in enumerate(bytes.fromhex(GLYPHS[c])):
            for k in range(7):
                if col & (1 << k):
                    x, y = j*12+i*2, k*2
                    d.rectangle((x, y, x+1, y+1), tint)
    return im

def weekday(n):
    """自行绘制 16 像素中文字，不依赖固件字库或电脑字体。星期日为 0。"""
    im = Image.new("RGBA", (52, 16))
    d = ImageDraw.Draw(im)

    def stroke(*xy, w=1):
        d.line(xy, "#93f2e6", w)

    # 星
    d.rectangle((3, 0, 13, 6), outline="#93f2e6")
    stroke(3, 3, 13, 3)
    stroke(4, 7, 1, 11)
    stroke(3, 9, 14, 9)
    stroke(8, 7, 8, 15, w=2)
    stroke(3, 12, 13, 12)
    stroke(0, 15, 15, 15)
    # 期
    stroke(18, 2, 26, 2)
    for x in (20, 25):
        stroke(x, 0, x, 11)
    for y in (5, 8):
        stroke(20, y, 25, y)
    stroke(18, 11, 26, 11)
    stroke(21, 12, 18, 15)
    stroke(24, 12, 25, 14)
    stroke(26, 15, 28, 11, 28, 1, 33, 1, 33, 15, 31, 15)
    for y in (5, 9):
        stroke(28, y, 33, y)
    if n == 0:
        d.rectangle((38, 1, 49, 15), outline="#93f2e6", width=2)
        stroke(39, 8, 48, 8)
    elif n < 4:
        for y in ((), (7,), (3, 12), (2, 7, 13))[n]:
            inset = 2 if y == 7 and n == 3 else int(y < 5)
            stroke(36+inset, y, 51-inset, y, w=2)
    elif n == 4:
        d.rectangle((36, 2, 51, 14), outline="#93f2e6", width=2)
        stroke(42, 3, 42, 7, 39, 10)
        stroke(46, 3, 46, 9, 48, 9)
    elif n == 5:
        stroke(37, 1, 50, 1, w=2)
        stroke(43, 1, 40, 14, w=2)
        stroke(38, 6, 48, 6, 48, 14, w=2)
        stroke(36, 14, 51, 14, w=2)
    else:
        stroke(43, 0, 45, 3, w=2)
        stroke(36, 5, 51, 5, w=2)
        stroke(42, 8, 37, 14, w=2)
        stroke(46, 8, 50, 14, w=2)
    return im


def k(ms, dx=0, dy=0, a=255, ease="linear"):
    return dict(atMs=ms, dx=dx, dy=dy, alpha=a, ease=ease)


def make():
    meta = dict(api=3, id="studio.clock", renderer="scene", name="赛博时钟", version="1.2.0",
                width=240, height=240, elements=63, durations="7000,7000,7000,7000,1500,1250,1100,1700")
    scene = dict(backgrounds=["纯黑"], styles=["琥珀辉光", "冰蓝辉光"],
                 elements=["星期", "秒数", "玻璃管", "灯座", "光斑", "栅网"],
                 actions=["查看月日", "十二小时", "查看年份", "今日剩余",
                          "开始计时", "暂停继续", "返回时钟", "电弧"],
                 labels=["时", "分", "秒"], wallClock=True, clickOp=255, autoMask=128,
                 initial=[255]*12, sprites=[])
    items = scene["sprites"]
    atlas = Image.new("RGBA", (512, 512))
    pen = ImageDraw.Draw(atlas)

    def add(sx, sy, w, h, x, y, **opts):
        items.append(dict(sx=sx, sy=sy, w=w, h=h, x=x, y=y, **opts))

    # 四支玻璃管悬于纯黑背景，管壁反射和镀铬脚可独立隐藏。
    glass = Image.new("RGBA", (49, 102))
    d = ImageDraw.Draw(glass)
    d.rounded_rectangle((20, 0, 28, 12), 4, "#15151e", "#655c5a")
    d.rounded_rectangle((0, 5, 48, 96), 17, "#070609", "#584b45")
    d.rounded_rectangle((1, 6, 47, 95), 16, "#070609", "#251c1b")
    d.line((17, 6, 30, 6), "#a37d64")
    d.line((1, 19, 1, 64), "#b29277")
    d.line((47, 22, 47, 61), "#594847")
    atlas.paste(glass, (0, 150))
    for i in range(46):
        if i%5 == 0:
            pen.line((54+i, 150, 54+i, 156), "#925037")
        pen.line((54+i, 157, 54+i, 165), "#29191b")
    for y, c in enumerate(("#d59865", "#704332", "#29191b", "#120e0f", "#764733")):
        pen.line((54, 157+y, 99, 157+y), c)
    pen.line((55, 172, 61, 168), "#caab88", 2)
    pen.line((63, 168, 67, 168), "#937563")
    pen.line((55, 175, 55, 180), "#aa8268")
    for j in range(0, 70, 4):
        for i in range((j//4)%2, 42, 3):
            pen.point((105+i, 150+j), "#31201c")
    # 每种装饰拼成一个透明横条，保留原位置和四个独立开关，节省 12 项。
    for slot, (sx, sy, w, h, x, y, tx, ty) in enumerate((
            (0, 150, 49, 102, -3, 60, 150, 150),
            (54, 150, 46, 16, -1, 147, 0, 335),
            (54, 168, 15, 13, 0, 67, 215, 335),
            (105, 150, 43, 70, 0, 77, 0, 352))):
        piece = atlas.crop((sx, sy, sx+w, sy+h))
        for column in TUBES:
            atlas.paste(piece, (tx+column-TUBES[0], ty))
        add(tx, ty, TUBES[-1]-TUBES[0]+w, h, TUBES[0]+x, y, element=2+slot)
        pen.rectangle((sx, sy, sx+w-1, sy+h-1), (0, 0, 0, 0))

    # 灯管由一组静态笔画表选出，时分没有变化的帧无需让 Lua 反复刷新。
    for style in range(2):
        for digit in range(10):
            sx, sy = digit*43, style*73
            atlas.paste(tube(digit, style), (sx, sy))
            for n, x in enumerate(TUBES):
                add(sx, sy, 43, 73, x, 75, styleMask=1<<style,
                    variable=3+n, lo=digit, hi=digit)
        # 尚未校时时，四根管子的短横线使用同一张横条。
        for column in TUBES:
            atlas.paste(tube(10, style), (212+column-TUBES[0], 352+style*73))
        add(212, 352+style*73, 210, 73, TUBES[0], 75, styleMask=1<<style, variable=0, lo=255)
        x = 480+style*16
        for y in (12, 35):
            for r, c in enumerate((("#703024", "#ff8437", "#fff3a3"),
                                    ("#1a4650", "#27b9da", "#e8ffff"))[style]):
                radius = (5, 3, 2)[r]
                pen.ellipse((x-radius, y-radius, x+radius, y+radius), c)
        add(x-5, 7, 11, 34, 114, 94, styleMask=1<<style, variable=7, hi=10,
            playback="loop", keyframes=[k(0), k(245, ease="smoothstep"),
                                         k(530, a=60), k(850, a=60, ease="easeIn"), k(1000)])
        add(x-5, 7, 11, 34, 114, 94, styleMask=1<<style, variable=7, lo=11)

    # 日期常驻。月份与连字符共用图块，日按十位、个位组合，无需列出 366 天。
    for n in range(1, 13):
        sx = (n-1)*36
        atlas.paste(word(f"{n:02}-", "#ffc573"), (sx, 256))
        add(sx, 256, 34, 14, 20, 177, variable=8, lo=n, hi=n)
    for n in range(10):
        atlas.paste(word(str(n), "#ffc573"), (n*10, 270))
        if n <= 3:
            add(n*10, 270, 10, 14, 56, 177, variable=10, lo=n, hi=n)
        add(n*10, 270, 10, 14, 68, 177, variable=11, lo=n, hi=n)
    for n in range(7):
        atlas.paste(weekday(n), (108+n*52, 270))
        add(108+n*52, 270, 52, 16, 94, 176, variable=9, lo=n, hi=n, element=0)

    # 真实秒数十位直接读取控制台的秒变量，个位继续保持轻微滚动。
    for n in range(10):
        sx = n*10
        atlas.paste(word(str(n), "#ffe1ae"), (sx, 290))
        if n < 6:
            add(sx, 290, 10, 14, 179, 177, element=1, variable=2, lo=n*10, hi=n*10+9)
        add(sx, 290, 10, 14, 191, 177, element=1, variable=7, lo=n, hi=n,
            playback="loop", keyframes=[k(0, dy=-2, a=198, ease="easeOut"),
                        k(140), k(900, ease="easeIn"), k(1000, dy=2, a=175)])
    # 独立的模式提示不会挤掉日历。查看月日时只留一个分隔点，查看年份时去掉冒号。
    for n, label in enumerate(("SYNC", "DATE", "AM", "PM", "YEAR", "LEFT", "RUN", "HOLD")):
        glyph = word(label, "#a4ef87" if n >= 6 else "#ffc573")
        sx = n*46
        atlas.paste(glyph, (sx, 425))
        opts = (dict(variable=0, lo=255), dict(op=0), dict(op=1, variable=0, hi=11),
                dict(op=1, variable=0, lo=12, hi=23), dict(op=2), dict(op=3),
                dict(variable=7, lo=10, hi=10), dict(variable=7, lo=11, hi=11))[n]
        add(sx, 425, glyph.width, 14, 120-glyph.width//2, 204 if n else 177, **opts)
    pen.rectangle((450, 350, 460, 383), "#000000")
    add(450, 350, 11, 11, 114, 94, op=0)
    add(450, 350, 11, 34, 114, 94, op=2)

    # 秒表用 M:S 提示。今日剩余的十位按实际秒数反向选择，保留控制台原始时分秒。
    pen.rectangle((111, 288, 141, 308), "#000000")
    for i, letter in enumerate("MS"):
        glyph = word(letter, "#96eab1")
        atlas.paste(glyph, (113+16*i, 291), glyph)
    for y in (294, 300):
        pen.rectangle((125, y, 126, y+1), "#96eab1")
    add(111, 288, 31, 21, 175, 174, variable=7, lo=10, hi=11, element=1)
    for n in range(6):
        sx = 150+n*10
        pen.rectangle((sx, 290, sx+9, 303), "#000000")
        glyph = word(str(n), "#ffe1ae")
        atlas.paste(glyph, (sx, 290), glyph)
        add(sx, 290, 10, 14, 179, 177, element=1, op=3, variable=2,
            lo=51-n*10, hi=min(59, 60-n*10))

    # 短促电弧绕在玻璃管外侧，每帧的分叉形状都不同，不遮住时刻。
    rng = random.Random(8102)
    for frame in range(6):
        x = frame*81
        path = [(x+2, 20)]
        for i in range(8, 74, 6):
            y = rng.randrange(3, 13)
            path.append((x+i, y))
            if i in (20, 44):
                pen.line([(x+i, y+310), (x+i+5, y+312), (x+i+8, y+318)], "#207fff")
        path.append((x+77, 19))
        path = [(xx, y+310) for xx, y in path]
        pen.line(path, "#1645aa", 4)
        pen.line(path, "#2b9aff", 2)
        pen.line(path, "#c6faff")
    for j, x in enumerate((22, 135, 79)):
        t = j*410
        keys = [k(0, a=0), k(t+55), k(t+175, a=44), k(t+255), k(t+412, a=0)]
        if t:
            keys.insert(1, k(t, a=0))
        add(0, 310, 81, 24, x, 49, op=7, frameCount=6, frameMs=55, keyframes=keys)
    return meta, scene, [Image.new("RGB", (240, 240))], atlas


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--out", type=Path, default=ROOT/"packages/themes/clock.zip")
    cli.add_argument("--export", type=Path, help="另存可编辑的 JSON、PNG 与 Lua 文件")
    args = cli.parse_args()
    meta, scene, backgrounds, atlas = make()
    lua = (HERE/"main.lua").read_bytes()
    blob = scene_pack.build(meta, scene, backgrounds, atlas, lua)
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_bytes(blob)
    if args.export:
        directory = args.export
        (directory/"scenes").mkdir(parents=True, exist_ok=True)
        for name, obj in (("manifest", meta), ("scene", scene)):
            data = json.dumps(obj, ensure_ascii=False, indent=2)
            (directory/(name+".json")).write_bytes((data+"\n").encode("utf8"))
        for i, image in enumerate(backgrounds):
            image.save(directory/"scenes"/f"{i}.png")
        atlas.save(directory/"atlas.png")
        (directory/"main.lua").write_bytes(lua)
        if scene_pack.pack(directory) != blob:
            raise SystemExit("导出的源目录与运行包不一致，请检查目录中已有文件")
    print(args.out, len(blob), "B", len(scene["sprites"]), "sprites")


if __name__ == "__main__":
    main()
