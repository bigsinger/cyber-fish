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

def k(ms, dx=0, dy=0, a=255, ease="linear"):
    return dict(atMs=ms, dx=dx, dy=dy, alpha=a, ease=ease)


def make():
    meta = dict(api=3, id="studio.clock", renderer="scene", name="赛博时钟", version="1.1.0",
                width=240, height=240, elements=63, durations="7000,7000,7000,7000,1500,1250,1100,1700")
    scene = dict(backgrounds=["纯黑"], styles=["琥珀辉光", "冰蓝辉光"],
                 elements=["星期", "秒数", "玻璃管", "灯座", "光斑", "栅网"],
                 actions=["查看月日", "十二小时", "查看年份", "今日剩余",
                          "开始计时", "暂停继续", "返回时钟", "电弧"],
                 labels=["时", "分", "秒"], wallClock=True, clickOp=255, autoMask=128,
                 initial=[255]*3+[10]*6+[7, 0, 0], sprites=[])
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
    for x in TUBES:
        add(0, 150, 49, 102, x-3, 60, element=2)
        add(54, 150, 46, 16, x-1, 147, element=3)
        add(54, 168, 15, 13, x, 67, element=4)
        add(105, 150, 43, 70, x, 77, element=5)

    # 灯管由一组静态笔画表选出，时分没有变化的帧无需让 Lua 反复刷新。
    for style in range(2):
        for digit in range(11):
            sx, sy = digit*43, style*73
            atlas.paste(tube(digit, style), (sx, sy))
            for n, x in enumerate(TUBES):
                add(sx, sy, 43, 73, x, 75, styleMask=1<<style,
                    variable=3+n, lo=digit, hi=digit)
        # 校时前与暂停时长亮。正常走时每秒跳动，日期只显示下方分隔点。
        x = 480+style*16
        for y in (12, 35):
            for r, c in enumerate((("#703024", "#ff8437", "#fff3a3"),
                                    ("#1a4650", "#27b9da", "#e8ffff"))[style]):
                radius = (5, 3, 2)[r]
                pen.ellipse((x-radius, y-radius, x+radius, y+radius), c)
        for lo, hi in ((1, 5), (0, 0), (6, 6)):
            pulse = {}
            if hi == 5:
                pulse = dict(playback="loop", keyframes=[k(0), k(245, ease="smoothstep"),
                             k(530, a=60), k(850, a=60, ease="easeIn"), k(1000)])
            add(x-5, 7, 11, 34, 114, 94, variable=10, lo=lo, hi=hi, styleMask=1<<style, **pulse)
        add(x-5, 30, 11, 11, 114, 117, variable=10, lo=7, hi=7, styleMask=1<<style)

    # 三个独立小窗分别显示星期、模式和当前秒。滚动秒数在 1000 ms 边界换字。
    for n, label in enumerate(("SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT", "---")):
        atlas.paste(word(label, "#83e5d9"), (n*34, 256))
        add(n*34, 256, 34, 14, 39, 177, variable=9, lo=n, hi=n, element=0)
    for n, label in enumerate(("SYNC", "24H", "AM", "PM", "LEFT", "RUN", "HOLD", "DATE", "YEAR")):
        im = word(label, "#ffc573" if n not in (5, 6) else "#a4ef87")
        atlas.paste(im, (46*n, 270))
        add(46*n, 270, im.width, 14, 120-im.width//2, 177, variable=10, lo=n, hi=n)
    for i in range(2):
        for n in range(11):
            if i == 0 and 6 <= n <= 9:
                continue
            sx = n*10
            atlas.paste(word(str(n) if n < 10 else "-", "#ffe1ae"), (sx, 284))
            opts = {}
            if i and n < 10:
                opts = dict(playback="loop", keyframes=[k(0, dy=-2, a=198, ease="easeOut"),
                            k(140), k(900, ease="easeIn"), k(1000, dy=2, a=175)])
            add(sx, 284, 10, 14, 173+i*12, 177, element=1, variable=7+i, lo=n, hi=n, **opts)
    # 秒表使用分秒制，不在右侧再重复显示秒数。
    pen.rectangle((111, 284, 141, 304), "#000000")
    for i, letter in enumerate("MS"):
        glyph = word(letter, "#96eab1")
        atlas.paste(glyph, (113+16*i, 287), glyph)
    for y in (290, 296):
        pen.rectangle((125, y, 256, y+1), "#96eab1")
    add(111, 284, 31, 21, 169, 174, variable=10, lo=5, hi=6, element=1)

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
    cli.add_argument("--out", type=Path, default=ROOT/"packages/v3/clock.zip")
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
