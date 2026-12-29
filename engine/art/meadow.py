"""绘制 240×240 的「星露溪谷」。仅依赖 Pillow，不读取外部贴图或字体。"""
from argparse import ArgumentParser
from functools import lru_cache
from math import sin, cos, pi, exp
from pathlib import Path
from random import Random

from PIL import Image, ImageDraw

SIZE = 240
ROOT = Path(__file__).resolve().parent.parent
image = Image.new('RGB', (SIZE, SIZE))
draw = ImageDraw.Draw(image)
rng = Random()
rand, choice = rng.randint, rng.choice


@lru_cache(None)
def rgb(color):
    return tuple(bytes.fromhex(color))


def mix(a, b, t):
    t = max(0, min(1, t))
    return tuple(round(i + (j - i) * t) for i, j in zip(a, b))


def ramp(stops, y):
    for (i, a), (j, b) in zip(stops, stops[1:]):
        if y <= j:
            return mix(rgb(a), rgb(b), (y - i) / (j - i))
    return rgb(stops[-1][1])


def pt(x, y, color):
    draw.point((x, y), rgb(color))


def line(x, y, u, v, color):
    draw.line((x, y, u, v), rgb(color))


def box(x, y, u, v, color):
    draw.rectangle((x, y, u, v), rgb(color))


def poly(points, color):
    draw.polygon(points, rgb(color))


def oval(x, y, rx, ry, color):
    draw.ellipse((x - rx, y - ry, x + rx, y + ry), rgb(color))


def sky():
    # 天光与背光的卷云。保留一块清晰的太阳轮廓。
    for y in range(52):
        c = ramp([(0, '956bb5'), (7, 'ef8598'), (15, 'ffae7b'),
                  (23, 'ffe798'), (44, 'ffd172')], y)
        for x in range(SIZE):
            glow = exp(-((x - 124) / 51) ** 2 - ((y - 15) / 18) ** 2)
            image.putpixel((x, y), mix(c, rgb('ffe390'), glow * .72))
    for x, y, w in [(11, 7, 38), (46, 12, 22), (83, 4, 17),
                    (163, 9, 20), (194, 4, 19), (232, 13, 40)]:
        for i in range(12):
            xx = x + rand(-w, w)
            h = rand(1, 2 + int(4 * (1 - abs(xx - x) / w)))
            oval(xx, y - h // 2, h * 2 + rand(2, 6), h, 'e57a9e')
        for i in range(14):
            xx = x + rand(-w, w)
            h = rand(0, 2)
            oval(xx, y + 1 - h, rand(3, 11), h, 'ffc088' if i < 7 else 'ffa48e')
        line(x - w - 4, y + 2, x + w, y + 2, 'ffce8a')
    oval(124, 15, 11, 11, 'ffdb82')
    oval(124, 15, 9, 9, 'ffed96')
    oval(124, 15, 8, 8, 'fffbd1')
    for x, y, w in [(105, 12, 13), (130, 10, 11), (126, 18, 11), (111, 16, 9)]:
        line(x, y, x + w, y, 'ffe89b')
    # 远山侧面、山脊反光和第二层紫色丘陵。
    for i, (x, y, w) in enumerate([(7, 12, 44), (53, 15, 34), (96, 11, 29),
                                   (145, 14, 29), (169, 18, 42), (212, 7, 45)]):
        d = 1 if x < 124 else -1
        poly([(x - w, 36), (x - w // 4, y + 5), (x, y), (x + w, 36)], 'b57096')
        poly([(x, y), (x + d * w, 36), (x + d * w // 3, 32),
              (x + d * 3, y + 5), (x, y + 7)], 'ec998d')
        line(x, y, x + d * 8, y + 5, 'ffc288')
    for x in range(SIZE):
        y = round(25 + 3 * sin(x / 9) - 4 * cos(x / 40) + 2 * sin(x / 23))
        line(x, y, x, 44, '91658c')
        y = round(31 + 2 * cos(x / 11))
        line(x, y - rand(0, 4), x, 44, '605876')
        line(x, y + rand(1, 3), x, 44, '466075')


def pine(x, bottom, height, dark=False):
    body, edge, light = (('223e4c', '276056', '629349') if dark else
                         ('2f4c58', '33705b', '97ad4d'))
    line(x, bottom - height, x, bottom, '432c45')
    for k in range(4):
        y = bottom - height + k * height // 6
        h, w = height // 3, max(1, (k + 3) * height // 36)
        d = 1 if x < 124 else -1
        poly([(x, y), (x - w, y + h), (x, y + h - 1),
              (x + w, y + h + 1)], body)
        poly([(x, y), (x + d * w, y + h), (x, y + h - 2)], edge)
        line(x, y, x + d * max(1, w - 1), y + h - 2, light)
        for j in range(w // 2):
            pt(x + d * rand(1, w), y + h - rand(0, 2), edge)


def cottage(x, y, w, h, roof):
    # x 是山墙中央。窗框、小瓦片和烟囱都在原生网格上绘制。
    ink, tile, glint = roof
    eave = y - h
    peak = eave - w + 1
    right = x + w * 2
    box(x - w, eave - 1, right, y, '432c43')
    box(x - w + 1, eave, x + w - 1, y - 1, 'f0ab61')
    box(x + w + 1, eave + 1, right - 1, y - 1, '9f5441')
    for yy in range(eave + 2, y - 1, 3):
        line(x - w + 1, yy, x + w - 1, yy, 'df8454')
        line(x + w + 1, yy, right - 1, yy, '71384a')
    for u in (x - w + 1, x + w - 1, x + w + 1):
        line(u, eave, u, y - 1, '743947')
    # 屋檐和瓦片。
    poly([(x - w - 2, eave), (x, peak - 2), (x + w + 1, peak - 2),
          (right + 2, eave), (right + 2, eave + 1), (x - w - 2, eave + 1)], ink)
    for yy in range(peak - 1, eave + 1):
        dx = yy - peak + 1
        line(x + dx, yy, x + w + dx, yy, tile)
        for u in range(x + dx + yy % 3, x + w + dx, 4):
            line(u, yy, u + rand(0, 1), yy, choice((ink, glint, glint)))
    line(x, peak - 2, x + w, peak - 2, glint)
    poly([(x - w, eave), (x, peak), (x + w, eave)], 'bd5d43')
    line(x - w - 1, eave - 1, x, peak - 2, glint)
    line(x, peak - 2, x + w + 1, eave - 1, glint)
    line(x - w, eave + 1, x + w, eave + 1, '823641')
    if w >= 7:
        box(x - 2, eave - 4, x + 2, eave, '693245')
        box(x - 1, eave - 3, x + 1, eave - 1, 'ffee92')
        pt(x, eave - 2, 'ffac47')
    box(x - 2, y - h + 3, x + 2, y - 1, '703042')
    line(x, y - h + 4, x, y - 1, 'a55639')
    pt(x + 1, y - 2, 'ffd469')
    for u in (x - w + 3, x + w - 3, x + w + w // 2):
        if abs(u - x) < 4:
            continue
        box(u - 2, eave + 2, u + 2, eave + 6, '643044')
        box(u - 1, eave + 3, u + 1, eave + 5, 'ffeb83')
        line(u, eave + 3, u, eave + 5, 'be633e')
        line(u - 2, eave + 7, u + 2, eave + 7, 'fff09a')
    u = x + w
    box(u - 1, peak - 6, u + 1, peak + 1, '653548')
    line(u, peak - 5, u, peak, 'b16751')
    line(u - 2, peak - 6, u + 2, peak - 6, 'ffc879')


def mill(blades):
    x, y = 186, 20
    poly([(176, 41), (181, 17), (191, 17), (196, 41)], '472b48')
    poly([(177, 40), (182, 19), (190, 19), (195, 40)], 'f8c580')
    poly([(189, 20), (190, 19), (195, 40), (190, 40)], 'bb6752')
    for xx, yy in [(182, 30), (183, 34), (191, 37), (179, 38), (188, 31), (186, 24)]:
        line(xx, yy, xx + 2, yy, 'd6905b')
    box(x - 2, 34, x + 2, 40, '652e45')
    box(x - 2, 26, x + 2, 30, '713543')
    box(x - 1, 27, x + 1, 29, 'ffef99')
    box(175, 32, 197, 33, '562d40')
    for xx in range(175, 198, 3):
        line(xx, 30, xx, 32, '814241')
    line(175, 30, 197, 30, 'e89e59')
    poly([(177, 19), (186, 9), (195, 19)], '4d2747')
    poly([(179, 18), (186, 10), (193, 18)], 'b7363d')
    poly([(179, 18), (186, 10), (184, 18)], 'ff8350')
    if blades:
        for d in range(4):
            a = pi * (.5 * d + .18)
            def at(r, w):
                return (x + round(r*cos(a) - w*sin(a)), y + round(r*sin(a) + w*cos(a)))
            poly([at(4, -1), at(15, -2), at(15, 2), at(4, 1)], '733840')
            poly([at(5, 0), at(14, -1), at(14, 1), at(5, 1)], 'fff4bb')
            line(*at(0, -1), *at(15, -2), '552c41')
            for r in (7, 10, 13):
                line(*at(r, -1), *at(r, 1), 'd28b50')
        oval(x, y, 2, 2, '512a42')
        oval(x, y, 1, 1, 'ffc763')



def banks(blades):
    sky()
    for x in range(-2, SIZE + 5, 3):
        if abs(126 - x) > 21:
            pine(x, 39, rand(9, 20))
    for x in range(SIZE):
        if 103 <= x <= 149:
            for y in range(33, 53):
                pt(x, y, choice(('e3917e', 'ffc077', 'ffda89', 'ffedaa') if abs(x-124) < 11
                                else ('68b391', '419393', '46979a')))
            continue
        y = rand(34, 35) + int(2 * sin(x / 23))
        line(x, y, x, 50, '76923b')
        line(x, y, x, y + 3, 'e2bc47')
        line(x, 46 + x // 7 % 2, x, 52, '58354a')
        line(x, 46, x, rand(47, 50), 'a7604b')
        for i in range(5):
            pt(x, rand(39, 46), choice(('b9be43', 'ffce56', '6c872f', '3e653c')))
        line(x, 44, x, rand(44, 46), 'a9ba33')
    for i in range(3):
        for x in (87, 155):
            for xx in range(x, x + 14, 2):
                y = 38 + i * 2
                line(xx - i, y, xx + 1 - i, y, '9d4b3c')
                pt(xx - i, y - 1, 'ffc947')
    cottage(25, 39, 6, 8, ('452c48', '476380', '7ca6a6'))
    cottage(78, 39, 6, 8, ('442947', 'b33742', 'ff8c44'))
    cottage(209, 41, 8, 9, ('442947', '406583', '72a7a7'))
    cottage(52, 43, 10, 11, ('702638', 'c23738', 'ff8143'))
    for x, h in [(5, 40), (15, 29), (37, 34), (70, 22), (92, 29),
                 (101, 18), (158, 22), (167, 35), (201, 24), (225, 36), (235, 43)]:
        pine(x, rand(41, 44), h, True)
    mill(blades)
    # 溪上的拱桥、桥面立柱及草坡上的木栅栏。
    for x in range(97, 156):
        y = 40 + (x - 126) ** 2 // 112
        line(x, y, x, y + 3, '4e3443')
        line(x, y + 1, x, y + 2, '915144' if x % 4 else 'b66544')
        pt(x, y, 'ffbb62')
        pt(x, y - 4, '77403e')
        pt(x, y - 5, 'ffbd62')
        if x % 7 == 0:
            line(x, y - 6, x, y + 1, '673038')
            pt(x, y - 6, 'ffda79')
    for x in (108, 144):
        box(x - 2, 44, x + 1, 51, '5f3543')
        line(x - 1, 45, x - 1, 50, 'b76746')
        line(x - 3, 45, x + 2, 45, '6b373d')
    for x in [24, 72, 199]:
        for y in [42, 44]:
            line(x, y, x + 18, y, '833d36')
            line(x, y - 1, x + 18, y - 1, 'f5ad48')
        for dx in range(0, 19, 6):
            line(x + dx, 40, x + dx, 45, '813e3a')
            line(x + dx + 1, 40, x + dx + 1, 45, 'e99843')
            line(x + dx, 40, x + dx + 1, 40, 'ffe575')
    for x in range(0, SIZE, 2):
        if x < 104 or x > 150:
            y = rand(44, 46)
            line(x - 1, y, x + 1, y + 1, 'a8b63d')
            pt(x, y, choice(('fff281', 'f9864c', 'e9dc46', '6a8e39')))
            if rand(0, 5) == 0:
                line(x, 47, x - 1, rand(48, 51), '57943f')
    for y in range(52, 59):
        for x in range(0, SIZE, 3):
            pt_color = choice(('299694', '47c9af', '177584', '5dd5be'))
            if abs(x - 124) < rand(6, 32):
                pt_color = choice(('ffbe73', 'ffe792', 'fff6bf', 'ace6a6'))
            line(x, y, x + rand(3, 9), y, pt_color)
    for x in range(0, SIZE, 6):
        line(x, 57, x + rand(2, 5), 57, 'c4ffdf')


def water():
    stops = [(59, '5ad9b0'), (80, '28b3a4'), (115, '178ea2'),
             (162, '146899'), (210, '20437c'), (240, '272d5c')]
    # 光束从水面中央斜向散开，水下远景保留足够的明暗反差让鱼群可读。
    for y in range(59, SIZE):
        h = y - 59
        base = ramp(stops, y)
        for x in range(SIZE):
            k = (x - 123) / (1 + h / 140)
            c = mix(base, rgb('132f61'), .53 * (abs(x-121) / 121) ** 2.7)
            c = mix(c, rgb('afffbb'), .25 * exp(-abs(k/33)**2) * exp(-h / 64))
            light = 0
            for center, width, weight in [(-79, 9, .10), (-58, 3, .10), (-46, 6, .11),
                                         (-23, 2, .11), (-14, 4, .16), (7, 8, .13),
                                         (19, 2, .12), (35, 5, .16), (58, 10, .09)]:
                light += weight * max(0, min(1, 2 - abs(k - center) / width * 2))
            c = mix(c, rgb('d4ffbb'), light * max(0, 1 - h / 118) ** 1.5)
            image.putpixel((x, y), c)
    for i in range(86):
        x, y = rand(0, SIZE), 59 + int(18 * rng.random() ** 2)
        c = mix(image.getpixel((x, y)) if x < SIZE else rgb('79bc8b'),
                rgb(choice(('dbffc0', '025985'))), rng.uniform(.1, .52))
        draw.line((x, y, x + rand(1, 14), y), c)
    for i in range(135):
        x, y = rand(0, 239), rand(69, 210)
        c = mix(image.getpixel((x, y)), rgb('a3ffd0'), rng.uniform(.09, .37))
        draw.point((x, y), c)
    for i in range(2):
        for x in range(SIZE):
            top = 194 - int((abs(x - 127) / 118) ** 3 * 59)
            y = top + int(7 * sin(x/21 + i) + 4 * cos(x/6)) + i * 11
            color = ('184f7a', '183967')[i]
            line(x, y, x, 239, color)
            if rand(0, 3) == 0:
                h = int(rand(4, 18) * (.45 + abs(x - 120)/91))
                for m in range(h):
                    u = x + round(sin(m / 5) * 2)
                    line(u - 1, y - m, u + int(m < h * .7), y - m, color)


def rock(x, y, w, h, colors):
    ink, shadow, base, top, edge = colors
    a, b = w // 2, h // 2
    shape = [(x-w, y-1), (x-w+1, y-b), (x-a, y-h), (x+a//2, y-h),
             (x+w-1, y-b-1), (x+w, y-2), (x+a, y), (x-a-1, y)]
    poly(shape, shadow)
    poly([(x-w, y-b), (x-a, y-h), (x+w-2, y-b-2),
          (x+a, y-1), (x-a-1, y-2)], base)
    poly([(x-w+1, y-b), (x-a, y-h), (x+a//2, y-h),
          (x+w-1, y-b-1), (x, y-b)], top)
    if w >= 7:
        poly([(x-a, y-b), (x-a//2, y-1), (x-a-1, y-1)], shadow)
        poly([(x+a, y-b), (x+w, y-b), (x+w-1, y-2), (x+a, y-1)], shadow)
        for i in range(w // 2):
            xx = x + rand(-a, a)
            yy = y - rand(2, h - 2)
            pt(xx, yy, choice((base, top)))
    draw.line(shape + shape[:1], rgb(ink))
    line(x-a+1, y-h+1, x+a//2, y-h+1, edge)


def stems(x, y, height, n, colors):
    ink, body, lit, tip = colors
    for i in range(n):
        h = rand(height // 2, height)
        dx = rand(-height // 3, height // 3)
        offset = rand(-4, 4)
        freq = rng.uniform(3.2, 5.3)
        width = min(4, 1 + h // 18)
        for j in range(h):
            u = round(x + offset + dx * j / h + sin(j / freq) * h / 22)
            v = y - j
            radius = round(width * sin(j / h * pi) ** .6)
            line(u-radius, v, u+radius, v, ink)
            if radius:
                line(u-radius+1, v, u+radius-1, v, body if j < h * .68 else lit)
            pt(u+radius if u < 120 else u-radius, v, lit if j < h * .81 else tip)


def sprig(x, y, h, d, flower=False):
    for j in range(h):
        u = x + round(d * (j / h) ** 2 + 1.5 * sin(j / 5))
        v = y - j
        if j % 4 == 0:
            s = 1 if j % 8 else -1
            w = 4 if j < h * .8 else 3
            poly([(u, v), (u + s*w, v-1), (u+s*w, v-4), (u+s, v-3)], '163f56')
            line(u+s, v-1, u+s*w, v-4, '45ab69')
            line(u+s, v-2, u+s*(w-1), v-4, '9cd75a')
        pt(u, v, '93b445')
    if flower:
        for a, b in ((1, 0), (-1, 0), (0, -1), (0, 1)):
            oval(u + a * 2, v + b * 2, 1, 1, 'af3868')
            pt(u + a * 2, v + b * 2 - 1, 'ffd1ae')
            pt(u + a, v + b, 'ff796c')
        pt(u, v, 'ffe570')


def gem(x, y, color):
    dark, base, light = color
    poly([(x-4,y), (x-3,y-6), (x+1,y-11), (x+4,y-7), (x+3,y)], '27244a')
    poly([(x-3,y-1), (x-2,y-6), (x+1,y-10), (x+3,y-7), (x+2,y-1)], dark)
    poly([(x-3,y-1), (x-2,y-6), (x+1,y-10), (x,y-1)], base)
    line(x-2, y-6, x+1, y-10, light)
    line(x-1, y-6, x+2, y-7, light)
    line(x, y-6, x-1, y-2, light)
    pt(x+1, y-9, 'fffce0')



def riverbed():
    stone = ('192b4f', '303764', '3e5478', '5c808b', '8dc293')
    moss = ('182d4c', '27476a', '427176', '5d9662', 'b9ce60')
    slate = ('1e244a', '4c3760', '83526a', 'c08265', 'ffce7d')
    gold = ('42294c', '8d454f', 'c16c4b', 'f4a555', 'ffdf83')
    aqua = ('153452', '146463', '259782', '65c285')
    green = ('132c46', '1a615d', '48ac5c', 'b3e061')
    for x in range(0, 248, 13):
        y = int(214 - 24 * abs(x-119)/121 + sin(x / 9) * 4)
        rock(x, y, rand(10, 20), rand(7, 16), stone)
    for x, y, h in [(9,181,69), (35,198,48), (52,206,39), (85,211,23),
                    (158,214,29), (192,200,50), (223,190,77)]:
        stems(x, y, h, 7, aqua)
    # 河床浅滩，砂砾在中央形成一条弧形小径。
    for x in range(SIZE):
        y = round(212 - 24 * ((x-120)/120)**2 + sin(x / 10) * 4)
        line(x, y, x, 239, '674367')
        line(x, y + 5, x, 239, 'a65c61')
        line(x, y + 9, x, 239, 'c57858')
        for j in range(11):
            v = rand(y, 239)
            pt(x, v, choice(('804962', 'ef9a57', 'f4b162', '90526a', 'ac6464')))
    for i in range(68):
        x = rand(0, 239)
        y = rand(216, 240)
        oval(x, y, rand(1, 4), 1, choice(('673b59', '86414f', 'e4995d')))
        line(x-1, y-1, x, y-1, 'ffc166')
    for x, y, w, h in [(1,168,24,30), (20,183,13,18), (8,202,24,28),
                        (236,154,14,20), (223,179,21,25), (235,202,24,30),
                        (52,207,14,16), (180,213,16,14), (99,216,12,9)]:
        rock(x, y, w, h, moss)
    for x, y, h in [(0,198,40), (23,210,74), (48,222,34), (77,221,23),
                    (148,221,17), (192,210,34), (213,202,58), (235,198,58)]:
        stems(x, y, h, 6, green)
    for x, y, h, d in [(4,168,40,11), (24,208,31,11), (45,216,41,-11),
                       (76,222,25,-8), (167,217,24,-8), (209,205,41,-12), (226,178,40,-8)]:
        sprig(x, y, h, d, True)
        sprig(x+6, y, h*2//3, 5)
    for x, y, w, h in [(8,218,25,23), (29,221,16,17), (51,225,9,10),
                        (68,224,11,9), (91,230,7,6), (116,220,6,6),
                        (136,224,6,6), (151,231,10,9), (178,220,15,13),
                        (205,223,20,19), (232,216,16,21)]:
        rock(x, y, w, h, choice((gold, slate, stone)))
    gem(59, 221, ('1d6993', '1ad9bd', 'a4fff2'))
    gem(187, 221, ('7139a3', 'e163cc', 'ffabd7'))
    gem(124, 235, ('1385aa', '24dcd8', 'a5ffff'))
    for x in range(-3, 247, 13):
        if 99 <= x <= 136:
            continue
        w = rand(7, 13)
        rock(x, rand(236, 245), w, rand(8, 14), choice((slate, gold, stone)))
    for x, y, h in [(2,238,53), (29,242,28), (204,247,27), (233,240,48)]:
        stems(x, y, h, 8, green)


def reeds():
    for x, d in ((3, 1), (232, -1)):
        for i in range(12):
            u = x + d * rand(-2, 18)
            h = rand(10, 28)
            a = rand(-7, 7)
            poly([(u - 2, 62), (u + a, 62 - h), (u + 1, 62)], '235544')
            line(u, 61, u + a, 62 - h, '8cb136')
            if i % 4 == 0:
                line(u + a, 62 - h, u + a, 54 - h, '462d44')
                line(u + a + 1, 62 - h, u + a + 1, 56 - h, 'c96c37')
        for i in range(6):
            u = x + d * rand(0, 27)
            line(u, 62, u + rand(-2, 2), rand(68, 89), '2e6856')
        for i in range(7):
            u, y = x + d * rand(-6, 24), rand(56, 65)
            oval(u, y, 8, 2, '20534a')
            oval(u, y - 1, 7, 2, '5ea947')
            line(u-5, y-2, u+1, y-2, 'bbde51')
        sprig(x + d * 23, 63, 8, 0, True)


def meadow(blades=True):
    rng.seed(374)
    banks(blades)
    water()
    riverbed()
    reeds()
    return image.quantize(colors=256, method=Image.Quantize.MEDIANCUT,
                          dither=Image.Dither.NONE)


def refresh_mill(header):
    """静图叶片下的原色，用于设备端旋转风车。重绘场景后可单独刷新此表。"""
    painted = image.copy()
    meadow(blades=False)
    data = []
    for y in range(SIZE):
        for x in range(SIZE):
            r, g, b = image.getpixel((x, y))
            if painted.getpixel((x, y)) == (r, g, b):
                continue
            color = ((r & 248) << 8) | ((g & 252) << 3) | (b >> 3)
            data.append(f'0x{color:04x}{y * SIZE + x:04x}u,')
    text = header.read_text(encoding='utf-8')
    start = text.index('        // meadow.py begin\n') + len('        // meadow.py begin\n')
    end = text.index('        // meadow.py end\n', start)
    lines = ['        ' + ' '.join(data[i:i+7]) + '\n' for i in range(0, len(data), 7)]
    header.write_bytes((text[:start] + ''.join(lines) + text[end:]).encode('utf-8'))


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--out', type=Path, default=ROOT / 'web' / 'meadow.png')
    parser.add_argument('--refresh-mill', action='store_true', help='同步更新 src/meadow.h 的叶片遮挡表')
    args = parser.parse_args()
    meadow().save(args.out, optimize=True)
    if args.refresh_mill:
        refresh_mill(ROOT / 'src' / 'meadow.h')
