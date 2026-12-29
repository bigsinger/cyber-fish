"""240×240 花园原画。所有轮廓都落在整数格，图集不做缩放。"""
from math import cos, sin, pi
from random import Random

from PIL import Image, ImageDraw

INK = "#392638"
LEAF = "#163c3a #165547 #277449 #509945 #8dbd41 #cee761".split()
POTS = [
    "#572839 #843442 #b84f3d #de7144 #f99e5b #ffce80 #fff2b5",
    "#242947 #255372 #2b858f #42b1a2 #74d7b5 #b7f2c7 #fefccf",
    "#39254e #5d4f84 #8584b7 #c1b7d0 #f9decc #fff0dc #ffffef",
    "#45263a #563555 #824569 #b55c72 #e38d77 #ffb389 #ffe2a9",
]


def canvas(w, h, color=None):
    return Image.new("RGBA", (w, h), color)


def line(d, color, *points, width=1):
    d.line(points, fill=color, width=width, joint="curve")


def oval(d, x, y, rx, ry, color, outline=None):
    d.ellipse((x-rx, y-ry, x+rx, y+ry), color, outline)


def transform(d, x, y, scale=1, angle=0, aspect=1):
    """将花朵、枝叶的局部坐标旋转到整数像素。"""
    a, b = cos(angle)*scale, sin(angle)*scale

    def draw(fill, coords, edge=None):
        points = [(round(x+a*u-b*v*aspect), round(y+b*u+a*v*aspect)) for u, v in coords]
        if len(points) < 3:
            line(d, fill, *points)
        else:
            d.polygon(points, fill, edge)
    return draw


def leaf(d, base, tip, width, dark=False):
    from math import atan2, hypot
    dx, dy = tip[0]-base[0], tip[1]-base[1]
    length = hypot(dx, dy)
    p = transform(d, *base, length/30, atan2(dy, dx), width*30/(length*14))
    c = LEAF
    p(c[2], [(0, 0), (6, -6), (12, -8), (20, -7), (30, 0), (23, 3), (17, 7),
             (9, 7), (5, 6)], c[0])
    p(c[1], [(2, 0), (17, 0), (26, 1), (16, 6), (9, 6)])
    p(c[2 if dark else 3], [(3, -1), (8, -6), (14, -7), (20, -6), (26, -2), (16, -3)])
    p(c[3 if dark else 4], [(7, -5), (13, -7), (18, -6), (14, -5)])
    p(c[3 if dark else 4], [(1, 0), (13, -2), (23, -1)])
    p(c[2], [(10, 0), (16, 5), (14, 1)])
    if width > 13:
        p(c[5 if not dark else 4], [(9, -5), (13, -6)])
        p(c[4], [(15, -2), (19, -5), (17, -2)])


def sunflower(d, x, y, r):
    # 两圈错开的舌状花，褐色花盘上的管状花从中心向外螺旋排列
    s = r/32
    for ring in (0, 1):
        for i in range(16):
            angle = (i + 0.5*ring)*pi/8
            p = transform(d, x, y, s*(1 if ring else .93), angle, .92)
            p("#ffbb16" if ring else "#ed7812",
              [(7, 0), (16, -5), (23, -5), (28, -3), (32, 0), (27, 4),
               (20, 5), (13, 4)], "#873421")
            if ring:
                p("#ffdf31", [(17, 0), (21, -4), (27, -2), (30, 0), (25, 2)])
                p("#fff58f", [(22, -3), (26, -2), (29, 0), (25, -1)])
                p("#e66010", [(9, -2), (23, 0), (15, 1), (19, 3), (11, 3)])
    for radius, color in [(14, "#76251c"), (13, "#b84916"), (12, "#643023"),
                          (11, "#82361d"), (8, "#582429"), (6, "#3f2028")]:
        oval(d, x, y, round(radius*s), round(radius*s), color)
    for i in range(int(91*s)):
        radius, angle = (i*s)**.5*1.24, i*2.4
        u, v = round(radius*cos(angle)), round(radius*sin(angle))
        color = ("#ffbe33" if u+v < -3 else "#db751b") if radius > 8*s else "#a24420"
        d.point((x+u, y+v), color)
        if s > .75 and radius > 8:
            d.point((x+u, y+v+1), "#d9661b")


def rose(d, x, y, r):
    c = "#6c163c #9d1d44 #d12b4c #f74a62 #ff7880 #ffb5a1 #ffe6c9".split()
    for layer, (n, scale) in enumerate([(6, 1), (5, .76), (4, .54), (3, .35)]):
        for i in range(n):
            a = (i/n + layer*.21)*2*pi
            p = transform(d, x, y, r/30*scale, a)
            sun = int(cos(a)+sin(a) < 0)
            p(c[1+sun], [(-3, 0), (8, -17), (19, -19), (25, -15), (28, -8),
                         (27, 0), (30, 7), (28, 12), (20, 18), (12, 18), (5, 12)], c[0])
            p(c[3+sun], [(7, -14), (19, -18), (24, -14), (27, -8), (26, 0),
                         (29, 7), (26, 12), (17, 16), (21, 10), (20, 1), (15, -10)])
            p(c[4+sun], [(13, -15), (19, -18), (23, -14), (26, -9), (26, -3),
                         (22, -10), (17, -14)])
            p(c[5+sun], [(17, -17), (21, -16), (24, -12), (21, -14)])
            p(c[2+sun], [(15, -7), (21, 1), (22, 10), (19, 13), (20, 4)])
    oval(d, x, y, 3, 3, c[1], c[0])
    line(d, c[5], (x-3, y), (x-2, y-2), (x+1, y-2), (x+2, y))


def lily(d, x, y, r):
    for i in [1, 3, 5, 0, 2, 4]:
        a = pi/3*i-pi/2-.14
        p = transform(d, x, y, r/32, a)
        p("#ffe8db", [(0, 0), (8, -5), (16, -8), (23, -7), (28, -5),
                      (32, 2), (26, 2), (20, 7), (15, 8), (10, 6)], "#7f4760")
        p("#fffde9", [(3, 0), (13, -6), (21, -6), (26, -4), (30, 1), (25, 0),
                      (18, 4), (11, 3)])
        p("#ffb095", [(1, 0), (12, 1), (25, -3), (17, 2), (11, 5)])
        p("#ffcd45", [(0, 0), (15, -3), (10, 0), (13, 2), (6, 3)])
        line(d, "#ca6033", (x, y), (x+round(r*.49*cos(a+.21)), y+round(r*.49*sin(a+.21))))
        oval(d, x+round(r*.49*cos(a+.21)), y+round(r*.49*sin(a+.21)), 1, 1, "#903e36")
    oval(d, x, y, 3, 3, "#ffbe20", "#bc4b24")


FLOWERS = (sunflower, rose, lily)


def bud(d, x, y, kind, r):
    shade, mid, light = ("#c45518 #ffa205 #fff06d", "#ac1745 #ff4659 #ffa89e",
                         "#d4776e #ffd6ad #fffee9")[kind].split()
    p = transform(d, x, y, r/10)
    p(shade, [(-8, 6), (-8, -5), (-4, -12), (0, -10), (4, -14),
              (9, -5), (8, 6), (0, 11)], INK)
    p(mid, [(-7, 0), (-7, -5), (-4, -10), (2, -6), (5, -12), (8, -4), (3, 4)])
    p(light, [(-6, 0), (-6, -5), (-4, -9), (-2, -7), (-4, -5)])
    p(LEAF[2], [(-10, -4), (-3, 3), (0, -3), (3, 3), (10, -4), (7, 6),
                (0, 11), (-7, 6)], LEAF[0])
    p(LEAF[4], [(-8, 0), (-2, 7), (-5, 6)])


def flower(kind, stage):
    """花盆的土面中心在 (64,131)。各阶段使用同一锚点。"""
    im = canvas(128, 142)
    d = ImageDraw.Draw(im)
    grown = stage >= 2
    if grown:
        heads = [(66, 29 if stage == 2 else 35, 32), (25, 78, 20), (103, 68, 21)]
        paths = [[(64, 131), (68, 107), (62, 78), (66, 35)],
                 [(66, 121), (55, 104), (35, 95), (25, 78)],
                 [(65, 102), (70, 90), (93, 81), (103, 68)]]
        leaves = [(65, 90, 54, 56, 14), (63, 78, 84, 56, 12), (40, 96, 4, 95, 14),
                  (86, 84, 98, 46, 13), (66, 115, 120, 89, 19), (64, 123, 29, 91, 20),
                  (69, 105, 76, 69, 15), (69, 122, 108, 113, 17),
                  (63, 119, 16, 112, 19), (65, 125, 36, 132, 14), (65, 129, 92, 128, 13)]
    elif stage == 1:
        paths = [[(64, 131), (60, 105), (65, 78)]]
        leaves = [(62, 96, 35, 70, 15), (63, 95, 84, 65, 12), (61, 112, 24, 96, 19),
                  (61, 111, 101, 92, 18), (63, 124, 36, 119, 14), (63, 127, 89, 118, 14)]
    else:
        paths = [[(64, 131), (62, 118), (66, 110)]]
        leaves = [(63, 118, 41, 106, 12), (64, 115, 83, 101, 13)]
    for path in paths:
        for w, c in [(6, 0), (4, 2), (2, 4)]:
            line(d, LEAF[c], *path, width=w)
    for i, (x, y, u, v, w) in enumerate(leaves):
        leaf(d, (x, y), (u, v), w, i % 3 == 0)
    if grown:
        for i, (x, y, r) in enumerate(heads):
            if stage == 2 or (stage == 3 and i):
                bud(d, x, y, kind, 14 if i == 0 else 9)
            else:
                FLOWERS[kind](d, x, y, r if stage == 4 else r-6)
    return im


def pot(d, x, y, r, style):
    """陶盆、青瓷与彩釉。分层绘出托盘、釉面反光、盆沿及土壤。"""
    c = POTS[style].split()
    p = transform(d, x, y, r/40)
    p(c[0], [(-35, 35), (-31, 32), (31, 32), (35, 35), (35, 39),
             (30, 44), (20, 46), (-20, 46), (-30, 44), (-35, 39)])
    p(c[2], [(-34, 37), (34, 37), (31, 42), (20, 44), (-20, 44), (-31, 42)])
    p(c[4], [(-33, 37), (-10, 40), (15, 40), (33, 37), (29, 40), (9, 42), (-15, 42), (-31, 40)])
    p(c[5], [(-31, 38), (-13, 40), (-20, 40)])
    belly = [24, 32, 22, 25][style]
    p(c[1], [(-34, 4), (34, 4), (belly+2, 30), (belly-4, 37), (14, 39),
             (-14, 39), (-belly+4, 37), (-belly-2, 30)], c[0])
    for col, u, v, a, b in [(2, -32, 27, -belly, belly-5),
                             (3, -31, 21, 1-belly, belly-10), (4, -29, -17, 4-belly, -10)]:
        p(c[col], [(u, 12), (u+12, 14), (v, 14), (b, 32), (b-5, 35), (a+4, 34), (a, 30)])
    p(c[5], [(-28, 14), (-25, 15), (-23, 21), (-27, 20)])
    p(c[5], [(-24, 23), (-22, 23), (-21, 25), (-23, 25)])
    p(c[2], [(29, 11), (31, 11), (belly, 29), (belly-3, 32)])
    if style == 0:
        for i in [-1, 0, 1]:
            u = i*13
            p(c[5], [(u-5, 23), (u, 17), (u+5, 23), (u, 29)])
            p(c[2], [(u-2, 23), (u, 20), (u+2, 23), (u, 26)])
        for a in (-1, 1):
            p(c[5], [(a*11, 31), (0, 31), (0, 32), (a*9, 32)])
    elif style == 1:
        for i in (-1, 1):
            p(c[1], [(i*22, 22), (i*13, 21), (i*5, 29), (i*11, 28)])
            p(c[5], [(i*8, 21), (i*13, 17), (i*23, 17), (i*17, 21)])
        p(c[6], [(-10, 19), (-5, 17), (0, 21), (5, 17), (10, 19), (10, 23), (0, 32), (-10, 23)])
    else:
        for i in range(6):
            transform(d, x, y+round(r*.57), r/40, i*pi/3)(
                c[1], [(2, 0), (6, -2), (9, 0), (6, 2)])
        oval(d, x, y+round(r*.57), 2, 2, "#fcc12e", c[0])
    p(c[2], [(-39, -2), (39, -2), (39, 6), (34, 10), (24, 12),
             (-24, 12), (-34, 10), (-39, 6)], c[0])
    p(c[4], [(-38, 0), (30, 0), (27, 9), (10, 10), (-20, 10), (-34, 8), (-38, 6)])
    p(c[6], [(-32, 5), (-23, 5), (-23, 8), (-31, 7)])
    oval(d, x, y, r, r//6, c[5], c[0])
    oval(d, x, y, r-4, r//6-2, "#592b28", c[0])
    rng = Random(r)
    for _ in range(r):
        u = rng.randint(-r+6, r-6)
        v = rng.randint(-1, 1)
        line(d, rng.choice(["#a55c37", "#cc8651", INK]), (x+u, y+v), (x+u+1, y+v))


def main_pot(style):
    im = canvas(94, 60)
    d = ImageDraw.Draw(im)
    oval(d, 47, 52, 46, 7, "#773844")
    oval(d, 47, 51, 37, 6, "#492738")
    pot(d, 47, 8, 40, style)
    return im


def small_pot(side):
    im = canvas(68, 110)
    d = ImageDraw.Draw(im)
    oval(d, 34, 104, 33, 5, "#773844")
    pot(d, 34, 74, 26, 3 if side else 2)
    if side:
        for u, v in [(23, 34), (45, 37), (34, 16)]:
            line(d, LEAF[0], (34, 75), (u, v), width=4)
            line(d, LEAF[3], (34, 75), (u, v), width=2)
            p = transform(d, u, v)
            p("#e54544", [(-11, -12), (-5, -8), (0, -13), (5, -8), (11, -13),
                          (10, 1), (6, 7), (0, 8), (-7, 6), (-10, 1)], "#702039")
            p("#ffbd61", [(-9, -9), (-2, -5), (4, 5), (-4, 4), (-8, 0)])
            p("#ff7470", [(0, -11), (5, -6), (-5, -6)])
            p("#ffc682", [(0, 2), (4, -4), (10, -10), (7, -2)])
    else:
        rng = Random(727)
        for u, v in [(15, 13), (29, 3), (51, 9), (41, 23), (8, 27), (59, 34), (25, 29)]:
            line(d, LEAF[0], (34, 74), (u, v), width=2)
            for j in range(8, -1, -1):
                a = round(u+(34-u)*j*.034)+(-1)**j*min(j, 3)
                b = v+j*3
                oval(d, a, b, 3, 3, "#533361")
                oval(d, a, b-1, 2, 2, rng.choice(("#9071ea", "#b875d7", "#6862d8")))
                line(d, "#ffe0f2", (a-1, b-3), (a, b-3))
    for i, (u, v) in enumerate([(2, 44), (60, 36), (6, 60), (66, 55), (44, 47),
                                (17, 43), (10, 71), (55, 72), (29, 55)]):
        leaf(d, (34, 73), (u, v), 11, i % 3 == 0)
    return im


def cloud(d, x, y, w, colors, rng):
    for i, color in enumerate(colors):
        for j in range(14):
            u = x + (j-7)*w//14
            r = round(w * (.06 + .12*sin(pi*j/14))*rng.uniform(.7, 1))
            oval(d, u, y-r//2-i*3, r, max(2, r//2), color)
        line(d, color, (x-w//2-3, y-1-i*3), (x+w//2+4, y-1-i*3), width=2)


def foliage(d, x, y, r, colors, rng):
    """树冠从背光面到向阳面逐层叠色。"""
    for j, color in enumerate(colors):
        for _ in range(18):
            u = rng.randint(-r, r)
            v = rng.randint(-r, r) // 2 + abs(u)//4 - j*r//5
            size = rng.randint(2, r//3+1)
            oval(d, x+u, y+v, size, size*2//3, color)
            line(d, color, (x+u+1, y+v-4), (x+u+3, y+v-4))


def town(d, rng, night):
    for layer in range(2):
        for x in range(-8, 240, 20):
            y = rng.randint(59, 101)+layer*24 if night else rng.randint(91, 115)+layer*14
            wall, roof, light, shade = (
                ("#35426a", "#53628d", "#f9bd7b", "#2c345c") if layer == 0 else
                ("#232848", "#383457", "#ffe8a1", "#121e3c")) if night else (
                ("#f4d399", "#ce8374", "#fff1bd", "#ceae92") if layer == 0 else
                ("#fff1cd", "#bb5548", "#72a4ab", "#c6926c"))
            d.rectangle((x, y, x+20, 155), wall)
            d.rectangle((x+13, y, x+20, 155), shade)
            if night:
                d.rectangle((x, y-3, x+19, y), roof)
                line(d, shade, (x+14, y-14), (x+14, y))
            else:
                d.polygon([(x-2, y), (x+7, y-10), (x+14, y-10), (x+22, y)], roof)
                line(d, "#ffa47a", (x+7, y-10), (x+14, y-10))
            for v in range(y+3, 150, 7):
                for u in (x+2, x+8, x+15):
                    if rng.random() < .54:
                        d.rectangle((u, v, u+2, v+3), light if rng.random() < .7 else shade)


def greenhouse(d, rng):
    # 海边玻璃花房里的暖木窗框、侧窗反光和两道垂藤
    town(d, rng, False)
    for x in range(0, 250, 18):
        foliage(d, x, 144, 15, ("#2b6764", "#519664", "#8ebb58"), rng)
    for x in (19, 63, 186, 227):
        line(d, "#fffbdc", (x-20, 108), (x+15, 53), width=2)
        line(d, "#fffbdc", (x-21, 117), (x+14, 62))
    for path in [[(-2, 1), (240, 1)], [(0, 47), (240, 47)],
                 [(0, 43), (68, 0)], [(240, 43), (172, 0)],
                 [(41, 45), (41, 157)], [(199, 45), (199, 157)]]:
        for w, c in [(8, "#8d5544"), (6, "#d18c59"), (3, "#ffe0a4")]:
            line(d, c, *path, width=w)
    for i in (1, -1):
        for u in (3, 21, 51, 73):
            x = (0 if i == 1 else 239)+i*u
            length = rng.randrange(95-u, 120-u)
            path = [(x + round(sin(y*.12)*4), y) for y in range(0, length, 6)]
            line(d, LEAF[0], *path, width=2)
            for j, (a, b) in enumerate(path):
                leaf(d, (a, b), (a+(-1)**j*rng.randint(6, 13), b+11), 9, j % 2)
        for j in range(6):
            foliage(d, (0 if i == 1 else 239)+i*j*15, 4-j*2, 16,
                    ("#265448", "#42814b", "#82b94c", "#d0d54f"), rng)


def meadow(d, rng):
    for y, color in [(129, "#7db875"), (140, "#c5d461"), (150, "#588c4d")]:
        for x in range(0, 280, 80):
            oval(d, x, y+rng.randrange(9), 65, 24, color)
    for x in (4, 18, 30, 64, 148, 161, 227, 238):
        oval(d, x, 105, 6, rng.randint(15, 27), "#3b7d6a")
        oval(d, x-2, 104, 4, 16, "#76a964")
    d.polygon([(178, 75), (197, 75), (204, 125), (171, 125)], "#fff4c1", "#704351")
    d.polygon([(193, 75), (197, 75), (203, 124), (195, 124)], "#ce946e")
    d.polygon([(174, 76), (185, 59), (190, 59), (201, 76)], "#c04135", "#693144")
    for v in (86, 99, 114):
        d.rectangle((185, v, 189, v+7), "#75535a")
    for j in range(4):
        p = transform(d, 187, 71, 1, j*pi/2+.48)
        p("#fffade", [(5, 0), (34, -4), (36, 4), (5, 2)], "#945852")
        p("#ad5750", [(0, 0), (35, 3)])
        p("#cc7054", [(28, -3), (31, -3), (33, 3), (30, 3)])
    oval(d, 187, 71, 4, 4, "#f8ae5e", "#823e45")
    for i in range(210):
        x, y = rng.randrange(240), rng.randrange(124, 160)
        line(d, "#478653", (x, y), (x-1, y-5))
        oval(d, x-1, y-5, 1, 1, rng.choice(["#fff9df", "#ff8b37", "#e54532", "#e6e44c"]))


def sakura(d, rng):
    town(d, rng, False)
    d.rectangle((0, 122, 239, 160), "#ac7184")
    for k in range(100):
        x, y = rng.randrange(240), rng.randint(123, 157)
        line(d, rng.choice(["#ed937f", "#dd876e", "#fed798", "#835882"]), (x, y), (x+rng.randint(2, 15), y))
    for x in (0, 239):
        i = 1 if not x else -1
        line(d, "#603557", (x, 147), (x+14*i, 79), (x, 40), width=14)
        line(d, "#603557", (x+9*i, 69), (x+44*i, 29), (x+90*i, 23), width=6)
        for j in range(18):
            u = rng.randint(0, 105)
            foliage(d, x+i*u, rng.randint(0, 56)-u//3, 15,
                    ("#ac4169", "#df5b78", "#ff95a0", "#ffd4bd"), rng)
    for a in range(45):
        x, y = rng.randrange(240), rng.randrange(37, 134)
        line(d, "#ffeecc", (x, y), (x+2, y-1))


def background(scene):
    rng = Random(774+scene)
    im = canvas(240, 240)
    d = ImageDraw.Draw(im)
    zenith, horizon = [((66, 166, 204), (255, 246, 192)), ((57, 135, 209), (255, 245, 185)),
                       ((148, 84, 171), (255, 172, 113)), ((20, 20, 62), (108, 87, 166))][scene]
    for y in range(161):
        t = min(1, (y//4)*4/103)
        color = tuple(round(a*(1-t)+b*t) for a, b in zip(zenith, horizon))
        line(d, color, (0, y), (239, y))
    if scene != 3:
        x, y = [(161, 59), (49, 41), (146, 46)][scene]
        oval(d, x, y, 21, 21, "#ffe795")
        oval(d, x, y, 18, 18, "#fffada")
        colors = ("#ee848a", "#ffb78f", "#ffdd9e") if scene == 2 else ("#abd7dc", "#fff3d9", "#ffffef")
        for u, v, w in [(177, 31, 81), (29, 51, 110), (95, 69, 75), (225, 74, 109)]:
            cloud(d, u, v, w, colors, rng)
        for j, c in enumerate(("#aac8c0", "#6dabac") if scene != 2 else ("#ce7784", "#9c607f")):
            path = [(x, 94+j*14-rng.randrange(23)) for x in range(0, 260, 20)]
            d.polygon(path+[(255, 157), (0, 157)], c)
        (greenhouse, meadow, sakura)[scene](d, rng)
    else:
        for _ in range(97):
            x, y = rng.randrange(240), rng.randrange(93)
            d.point((x, y), "#fdfec2")
            if rng.random() < .12:
                line(d, "#fffde0", (x, y-2), (x, y+2))
                line(d, "#fffde0", (x-2, y), (x+2, y))
        oval(d, 57, 45, 26, 26, "#555493")
        oval(d, 57, 45, 22, 22, "#ffdb97")
        oval(d, 57, 45, 20, 20, "#fff4bb")
        for x, y, r in [(48, 48, 5), (43, 41, 2), (59, 32, 3), (67, 58, 2)]:
            oval(d, x, y, r, r, "#ffe29e")
        cloud(d, 39, 65, 77, ("#523766", "#806197", "#bc7498"), rng)
        town(d, rng, True)
        path = [(x, 12+round(27*sin(x*pi/240))) for x in range(241)]
        line(d, "#160e2d", *path, width=2)
        for x, y in path[7::19]:
            line(d, "#231032", (x, y), (x, y+4))
            oval(d, x, y+6, 3, 4, "#ff8c30")
            oval(d, x, y+6, 2, 3, "#fff9a6")
    # 前景的木窗台、拼缝、小木节和切口
    wood = ("#6a3240 #9d4b40 #be6544 #d77d4d #ed995e #ffcd85" if scene != 3 else
            "#321d3d #543056 #793e59 #975463 #b3666e #dd8978").split()
    d.rectangle((0, 153, 239, 239), wood[1])
    for j, y in enumerate([155, 176, 201]):
        h = 20+j*3
        d.rectangle((0, y, 239, y+h), wood[3+j % 2])
        line(d, wood[5], (0, y), (239, y), width=2)
        for k in range(40):
            u, v = rng.randint(-20, 240), rng.randint(y+2, y+h-2)
            line(d, rng.choice(wood[2:]), (u, v), (u+rng.randrange(4, 33), v))
        x = [141, 67, 180][j]
        line(d, wood[1], (x, y), (x+(x-120)//7, y+h))
        line(d, wood[1], (0, y+h), (239, y+h))
    for y, j in [(228, 5), (231, 2), (234, 0), (237, 3)]:
        line(d, wood[j], (0, y), (239, y), width=3)
    return im


def insect(kind, frame):
    im = canvas(27, 21)
    d = ImageDraw.Draw(im)
    if kind == 2:
        for u in (-1, 1):
            oval(d, 13+u*4, [6, 8, 9, 7][frame], 4, (5, 4, 3, 4)[frame], "#cbeeff", "#3c5071")
            d.point((13+u*5, 4+frame), "white")
        oval(d, 13, 13, 8, 5, INK)
        oval(d, 12, 13, 6, 4, "#ffac0a")
        line(d, INK, (11, 9), (10, 17), width=2)
        line(d, INK, (15, 9), (14, 17), width=2)
        oval(d, 18, 13, 4, 4, "#ffbd16", INK)
        oval(d, 20, 12, 1, 1, INK)
        line(d, "#ffe686", (8, 11), (14, 11))
        d.point((20, 11), "white")
    else:
        c = ("#de371b #ff9d10 #ffe369" if kind else "#2750af #2fbfec #93fff5").split()
        for side in (-1, 1):
            w = (1, .66, .28, .62)[frame]
            def wing(color, points):
                d.polygon([(13+round(u*w)*side, 11+v) for u, v in points], color)
            wing("#28233e", [(0, -2), (8, -9), (12, -10), (13, -4), (11, 0), (7, 2),
                             (10, 5), (8, 9), (4, 9), (0, 4)])
            wing(c[1], [(1, 0), (8, -7), (10, -6), (10, -3), (7, 0)])
            wing(c[0], [(2, 0), (9, -4), (7, 0)])
            wing(c[1], [(1, 2), (6, 2), (8, 6), (5, 7)])
            wing(c[2], [(2, 2), (6, 4), (5, 6)])
            d.point((13+side*round(9*w), 4), "white")
            line(d, INK, (13, 10), (13+side*2, 6))
        line(d, INK, (13, 9), (13, 16), width=2)
    return im


def effect(name, frame):
    im = canvas(17, 17)
    d = ImageDraw.Draw(im)
    if name == "glint":
        size = (1, 3, 5, 2, 0, 0)[frame]
        if size:
            line(d, "#fff199", (8-size, 8), (8+size, 8))
            line(d, "#ffffd8", (8, 7-size), (8, 9+size))
            if size > 2:
                oval(d, 8, 8, 1, 1, "white")
    elif name == "petal":
        p = transform(d, 8, 8, 1, frame*pi/4)
        p("#ffafac", [(-4, 0), (-2, -2), (3, -2), (2, 0), (4, 2), (0, 2)], "#e75379")
        p("#ffefe8", [(-2, -1), (1, -1)])
    elif name == "heart":
        p = transform(d, 8, 8, (.7, 1, 1, .8)[frame])
        p("#ff466a", [(-7, -4), (-4, -6), (0, -3), (4, -6), (7, -4),
                      (7, 0), (0, 7), (-7, 0)], "#922749")
        p("#ffebd7", [(-5, -3), (-3, -4), (-5, 0)])
    elif name == "rain":
        line(d, "#5587d2", (10, 2), (7, 13), width=2)
        line(d, "#b2f8ff", (9, 2), (6, 13))
    elif name == "drop":
        d.polygon([(8, 1), (13, 10), (3, 10)], "#337bcf")
        oval(d, 8, 10, 5, 5, "#337bcf")
        oval(d, 8, 10, 4, 4, "#59d9ff")
        line(d, "white", (6, 8), (5, 11))
    elif name == "grain":
        oval(d, 8, 8, 3, 3, "#ffae22", "#92422e")
        d.point((7, 7), "white")
    elif name == "sand":
        d.polygon([(3, 2), (13, 2), (13, 5), (9, 8), (13, 12), (13, 14),
                   (3, 14), (3, 12), (7, 8), (3, 5)], "#d9ffff", "#263d64")
        d.polygon([(4, 4), (12, 4), (8, 8)], "#ff9d11")
        d.polygon([(4, 13), (12, 13), (8, 10)], "#ffa31b")
        for y in (0, 14):
            d.rectangle((1, y, 15, y+2), "#ffb329", "#682638")
    elif name == "bug":
        oval(d, 11, 9, 3, 3, INK)
        oval(d, 6, 8, 5, 5, "#e23b32", INK)
        for p in ((3, 7), (7, 10), (8, 6)):
            oval(d, *p, 1, 1, INK)
        line(d, INK, (1, 8), (10, 7))
        d.point((12, 8), "#ffffff")
        line(d, "#ffb995", (4, 5), (6, 4))
    return im


def prop(name):
    im = canvas(70, 63)
    d = ImageDraw.Draw(im)
    if name == "can":
        p = transform(d, 32, 29, 1, -.42)
        for c, w in (("#212948", 7), ("#ffb739", 3)):
            line(d, c, (52, 19), (60, 12), (65, 16), (65, 24), (57, 32), width=w)
        p("#4785a1", [(-10, 13), (-27, -9), (-23, -13), (-6, 2)], "#233450")
        p("#ffaf2d", [(-33, -6), (-21, -20), (-18, -15), (-29, -5)], "#492c4c")
        p("#228388", [(-11, -9), (19, -9), (19, 16), (-11, 16)], "#233450")
        p("#60d7c6", [(-9, -7), (12, -7), (12, 14), (-9, 14)])
        p("#a6ffe0", [(-6, -6), (-2, -6), (-2, 12), (-6, 12)])
        p("#ffc448", [(-13, -11), (20, -11), (20, -7), (-13, -7)], "#633c31")
        sunflower(d, 37, 31, 8)
    elif name == "sun":
        for j in range(12):
            p = transform(d, 34, 31, 1, j*pi/6)
            p("#ffcf2a", [(17, -3), (27 if j % 2 == 0 else 22, 0), (17, 3)], "#df7919")
        oval(d, 34, 31, 15, 15, "#ffb315", "#e37a1b")
        oval(d, 33, 29, 13, 12, "#fff050")
        oval(d, 28, 24, 4, 3, "#fffed6")
    elif name == "bag":
        p = transform(d, 34, 31, 1, -.28)
        p("#eca03f", [(-14, -23), (15, -23), (17, 21), (-15, 21)], "#8c402d")
        p("#fff7be", [(-13, -17), (14, -17), (15, 15), (-13, 15)])
        leaf(d, (35, 39), (27, 28), 8)
        leaf(d, (35, 39), (42, 22), 9)
    elif name == "basket":
        for c, w in (("#442336", 6), ("#ef9d43", 3)):
            d.arc((17, 6, 53, 52), 180, 365, c, width=w)
        for i, (x, y) in enumerate([(13, 29), (56, 28), (34, 25)]):
            FLOWERS[i](d, x, y, 12)
        p = transform(d, 34, 31)
        p("#ae4f32", [(-31, 0), (31, 0), (25, 26), (-25, 26)], "#592638")
        for i in range(4):
            for j in range(6):
                u, v = -24+j*8, 6+i*5
                d.rectangle((34+u, 31+v, 40+u, 34+v), "#e58533" if (i+j)%2 else "#feae52")
        d.rectangle((2, 31, 66, 35), "#ffba5e", "#6b3027")
    return im
