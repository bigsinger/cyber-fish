"""原创壁炉像素画。所有纹理、表面反光和焰流均在打包时生成。"""
from math import sin, cos, pi, exp
from random import Random
from PIL import Image, ImageDraw, ImageOps


def canvas(w, h):
    return Image.new("RGBA", (w, h))


def shade(color, factor):
    return tuple(min(255, max(0, round(v*factor))) for v in color)


def gem(d, x, y, w, h, c):
    d.polygon([(x-w, y), (x, y-h), (x+w, y), (x, y+h)], c)


def radial(w, h, rgb):
    im = canvas(w, h)
    d = ImageDraw.Draw(im)
    for j in range(36, 0, -1):
        a = w*j//72
        b = h*j//72
        x, y = w//2, h//2
        d.ellipse([x-a, y-b, x+a, y+b], shade(rgb, (1-j/37)**1.3))
    return im


def arch(i):
    """炉膛的砖缝在火光中逐渐消失，石拱内沿留下暖色反光。"""
    im = Image.new("RGB", (240, 240))
    d = ImageDraw.Draw(im)
    r = Random(831+i)
    mortar = ["#270d15", "#080c1a"][i]
    stone = [(154, 65, 42), (69, 90, 118)][i]
    gold = ["#f2a556", "#ffe7af"][i]
    d.rectangle((0, 0, 239, 239), mortar)
    for y in range(-6, 239, 23):
        for x in range(-13-(y//23 % 2)*22, 239, 45):
            color = shade(stone, r.uniform(.64, 1.11))
            d.rounded_rectangle((x, y, x+43, y+21), 3, shade(color, .45))
            d.rounded_rectangle((x+1, y, x+42, y+18), 2, color)
            d.line((x+4, y, x+40, y), shade(color, 1.4))
            for _ in range(16):
                xx, yy = x+r.randrange(3, 36), y+r.randrange(1, 18)
                d.line((xx, yy, xx+r.randrange(6), yy), shade(color, r.uniform(.76, 1.23)))

    def ring(a, b, c):
        d.ellipse((120-a, 84-b, 120+a, 84+b), c)
        d.rectangle((120-a, 84, 120+a, 205), c)

    ring(118, 83, mortar)
    ring(116, 81, shade(stone, 1.15))
    ring(115, 79, mortar)
    for k in range(17):
        start, end = pi*(k+.04)/17, pi*(k+.96)/17
        def point(a, t):
            return (round(120-(92+a)*cos(t)), round(84-(56+a)*sin(t)))
        col = shade(stone, r.uniform(.84, 1.2))
        d.polygon([point(a, t) for a, t in ((1, start), (22, start), (22, end), (1, end))], col)
        d.line((point(21, start), point(21, end)), shade(col, 1.4), 2)
        d.line((point(3, start), point(19, start)), shade(col, .65), 2)
        d.line((point(1, start), point(1, end)), "#e17a36", 2)
        if k == 8:
            gem(d, 120, 17, 7, 9, "#331627")
            gem(d, 120, 17, 5, 7, gold)
            gem(d, 120, 17, 2, 4, "#ac3921")
        else:
            x, y = point(11, (start+end)/2)
            gem(d, x, y, 2, 2, shade(col, .45))
            d.point((x, y-1), gold)
    for x in (5, 213):
        for y in (84, 121, 158):
            d.rectangle((x, y+1, x+22, y+35), shade(stone, .71))
            d.rectangle((x+2, y+3, x+20, y+33), stone, shade(stone, 1.3))
            gem(d, x+11, y+18, 6, 13, shade(stone, .6))
            gem(d, x+11, y+18, 3, 9, stone)
        for y in (81, 190):
            d.rectangle((x-4, y, x+26, y+6), mortar)
            d.rectangle((x-4, y+1, x+26, y+3), shade(stone, 1.3))
    for a, c in [(92, "#1f1019"), (90, "#884029"), (88, "#441821"),
                 (85, "#1d0b15"), (83, "#ff8e32"), (82, "#98311d"), (80, "#210e17")]:
        ring(a, a-36, c)
    # 独立绘制炉膛并用拱形遮罩裁切。
    wall = Image.new("RGB", im.size, "#100919")
    wd = ImageDraw.Draw(wall)
    for y in range(31, 206, 17):
        for x in range(5-(y//17 % 2)*18, 216, 36):
            wd.rounded_rectangle((x, y, x+34, y+15), 2, shade((49, 20, 29), r.uniform(.6, 1.1)))
            wd.line((x+3, y+15, x+31, y+15), "#471820")
    mask = Image.new("L", im.size)
    md = ImageDraw.Draw(mask)
    md.ellipse((40, 40, 200, 128), 255)
    md.rectangle((40, 84, 200, 205), 255)
    im.paste(wall, mask=mask)
    for y, h, c in [(197, 2, "#ff9f4b"), (199, 10, "#58242a"),
                    (209, 2, "#1a0c1c"), (211, 2, "#ce6941"), (213, 7, "#662d2a"),
                    (220, 20, "#200f1a")]:
        d.rectangle((0, y, 239, y+h-1), c)
    for _ in range(108):
        x, y = r.randrange(240), r.randrange(199, 240)
        d.line((x, y, x+r.randrange(2, 20), y), "#783c32" if y < 220 else "#402027")
    # 量化环境反光，保留大块像素笔触。
    px = im.load()
    for y in range(240):
        for x in range(240):
            a = ((x-120)/87)**2 + ((y-150)/86)**2
            lum = round(20*exp(-a*1.55))/20
            vignette = .54+.54*min(1, (116-abs(x-120))/65 + .78)
            if 40 <= x <= 200 and 40 <= y < 197:
                vignette = .9
            if y > 196:
                lum *= .63
            px[x, y] = tuple(min(255, int(v*vignette + c*lum)) for c, v in zip((240, 58, 0), px[x, y]))
    return im


GOLD = ["#e93108", "#fc4a08", "#ff6105", "#ff790b", "#ff8a11", "#ffb822",
        "#ffd338", "#ffe55a", "#ffef87", "#fff9ae", "#fffed3", "#fffef0"]
ICE = ["#5042ee", "#466cff", "#288cff", "#23bfff", "#4aeaff", "#66ffff",
       "#89ffff", "#9cffff", "#adffff", "#cdffff", "#eeffff", "#ffffff"]


def jets(w, h, count, seed, palette=GOLD):
    """焰流叠加。纵向携带的波动既偏移焰心也缩放横截面，偶尔在上升途中断开。"""
    r = Random(seed)
    phases = [r.random()*2*pi for _ in range(4)]
    for n in range(count):
        im = canvas(w, h)
        d = ImageDraw.Draw(im)
        t = 2*pi*n/count
        for y in range(h):
            z = 1-y/h
            temp = [0.0]*w
            for j, phi in enumerate(phases):
                u = t-6.8*z+phi
                peak = (.85, .68, .51, .65)[j]+.105*sin(t+phi)+.051*cos(2*t-1.3*phi)
                q = z/peak
                mid = w*(.5+(0, -.19, .22, .09)[j] + (.069+.12*z)*sin(u)
                         +.049*cos(2*u+3*z)+.036*sin(3*u-6*z))
                radius = w*((.38, .20, .21, .17)[j]*max(0, 1-q))
                radius += w*(.05*sin(2*u+4*z)+.03*sin(3*u-5*z)-max(q-1, 0))
                # 收根并旋动焰脚，避免接触木柴的位置出现水平切口。
                radius *= min(1, .17+8*z)
                if radius <= 0:
                    continue
                for x in range(max(0,int(mid-radius)), min(w,int(mid+radius)+1)):
                    v = (1-abs(x-mid)/radius)*min(1, radius*.26)
                    heat = v**.65 if v > 0 else 0
                    heat *= (1.07-.72*q) * (1+.14*sin(2*u+x*.21))
                    temp[x] = max(temp[x], heat)
            for x, value in enumerate(temp):
                if value > 0:
                    d.point((x, y), palette[min(11, int(value*11))])
        yield im
def log(width, seed, tilt):
    im = canvas(width, 26)
    d = ImageDraw.Draw(im)
    r = Random(seed)
    v = width-10
    d.rounded_rectangle((1, 1, width-3, 24), 9, "#220c14")
    for y, c in enumerate(["#ffb431", "#ed5f0c", "#bd3c15", "#83311b", "#5c2019",
                           "#47151c", "#33121c", "#401720", "#210e18", "#1b0c15"]):
        d.line((8, 2+y*2, v, 2+y*2), c, 2)
    for j in range(76):
        x, y = r.randrange(6, v-7), r.randrange(3, 22)
        a = x+r.randrange(3, 10)
        d.line((x, y, a, y+r.choice([-1, 0, 0, 1])), r.choice(
            ["#ff9621", "#f64104", "#872211"] if y < 10 else ["#160b13", "#64211c"]))
    for x in range(14, v-9, 15):
        y = r.randrange(5, 16)
        d.line([(x, 1), (x+2, y-3), (x-2, y), (x, y+3)], "#fc460b", 2)
        d.line([(x, 1), (x+2, y-3), (x-2, y)], "#ffac22")
        d.line((x-1, y, x-6, y+1), "#f86019")
    for k, c in enumerate(["#170917", "#98331a", "#42181b", "#e77120", "#9e3a19",
                           "#6d241a", "#d35617", "#75221a", "#fb9c26"]):
        d.ellipse((k+1, k, 18-k, 24-k), c)
    d.line((12, 2, 12, 9, 9, 12, 10, 15), "#351220")
    if tilt < 0:
        im = ImageOps.mirror(im)
    return im.rotate(tilt, expand=True)


def coals():
    im = canvas(184, 38)
    d = ImageDraw.Draw(im)
    r = Random(901)
    for k in range(7):
        for x in range(8, 178, 8):
            y = k*4+r.randrange(7)
            x += r.randrange(-3, 4)
            top = r.choice(["#fff172", "#ff9d0b", "#ff4312"])
            d.polygon([(x-6, y+3), (x-4, y), (x, y-1), (x+6, y+1),
                       (x+4, y+6), (x-3, y+6)], "#49131d", top)
            d.line((x-3, y+1, x, y, x+5, y+1), "#ee2d0b")
            d.line((x-3, y+3, x+3, y+3), "#1d0d18", 2)
    return im


def grate():
    im = canvas(224, 61)
    d = ImageDraw.Draw(im)
    for x in range(28, 197, 21):
        d.rounded_rectangle((x-2, 27, x+2, 51), 2, "#23101a", "#5e2b29")
        d.line((x-1, 27, x+1, 27), "#ffa543")
    for y in (35, 47):
        for j, c in enumerate(["#e87026", "#863421", "#421c20", "#27101b", "#120817", "#100915"]):
            d.line((15, y+j, 209, y+j), c)
    for x in (15, 209):
        d.rounded_rectangle((x-4, 14, x+4, 60), 3, "#1a0b19")
        d.line((x-2, 12, x-2, 55), "#93432c", 2)
        d.line((x+3, 14, x+3, 55), "#f8903c")
        for y in (16, 20, 40, 53, 57):
            d.rounded_rectangle((x-7, y, x+7, y+3), 1, "#230f1a")
            d.line((x-5, y, x+5, y), "#c56534")
            d.line((x-3, y+1, x-1, y+1), "#f6bc62")
        d.ellipse((x-8, 0, x+8, 16), "#1e0c19", "#a74a2d")
        d.ellipse((x-6, 1, x+6, 12), "#813423")
        d.ellipse((x-4, 2, x+5, 9), "#d57031")
        d.ellipse((x-3, 2, x+2, 5), "#ffdc76")
        d.arc((x-8, 0, x+8, 16), -30, 70, "#ffb040", 2)
    return im


def seal(kind):
    im = canvas(41, 33)
    d = ImageDraw.Draw(im)
    for k, c in enumerate(["#1c0b17", "#a8502b", "#f59340", "#743220", "#241021"]):
        gem(d, 20, 16, 20-k, 16-k, c)
    c = "#ffc867"
    if kind == 0:
        d.polygon([(20, 8), (23, 13), (27, 14), (24, 18), (25, 22),
                   (20, 20), (15, 22), (16, 18), (13, 14), (18, 13)], c)
    elif kind == 1:
        d.ellipse((13, 9, 27, 23), c)
        d.ellipse((18, 8, 28, 19), "#241021")
        gem(d, 24, 13, 1, 2, c)
    else:
        for x in (17, 23):
            d.ellipse((x-4, 11, x+4, 18), "#ff8248")
        d.polygon([(13, 16), (27, 16), (20, 23)], "#ff8248")
        d.line((15, 14, 17, 12), "#ffe796")
    return im


def prop(key):
    im = canvas(78, 65)
    d = ImageDraw.Draw(im)
    dark, bronze, copper, gold = "#21111d", "#813123", "#ef702d", "#ffc562"
    if key == "pine":
        for y in range(5, 34, 5):
            k = min(9, y, 36-y)
            for x in range(18-k, 19+k, 6):
                gem(d, x, y, 4, 5, dark)
                gem(d, x, y, 3, 4, bronze)
                gem(d, x, y+1, 2, 2, gold)
    elif key == "tea":
        d.arc((17, 5, 60, 57), 175, 366, dark, 6)
        d.arc((17, 5, 60, 57), 175, 366, gold, 2)
        d.polygon([(4, 33), (13, 32), (33, 42), (29, 56), (17, 51)], bronze, dark)
        d.line((4, 33, 13, 32, 30, 41), gold, 2)
        d.rounded_rectangle((17, 30, 65, 62), 14, dark)
        d.rounded_rectangle((19, 31, 63, 59), 13, bronze)
        d.ellipse((20, 32, 61, 52), copper)
        d.ellipse((24, 34, 36, 49), gold)
        d.ellipse((27, 36, 31, 45), "#fff3ac")
        d.arc((18, 34, 64, 60), 12, 170, gold, 2)
        d.ellipse((22, 26, 59, 36), bronze, dark, 2)
        d.ellipse((25, 27, 55, 31), gold)
        d.ellipse((36, 20, 44, 28), dark, copper)
    elif key == "nuts":
        d.rounded_rectangle((1, 34, 73, 57), 12, dark, copper, 2)
        d.ellipse((1, 26, 73, 51), dark, gold, 2)
        for x, y in [(23, 30), (46, 28), (14, 36), (57, 35), (33, 37)]:
            d.ellipse((x-10, y-9, x+10, y+8), bronze, dark, 2)
            d.arc((x-9, y-8, x+9, y+7), 16, 158, copper, 3)
            d.line((x-6, y-3, x+6, y+2), gold, 2)
            d.line((x+4, y-5, x-4, y+3), gold)
    elif key == "poker":
        d.line((1, 6, 73, 49), dark, 6)
        d.line((2, 4, 74, 47), "#d0a089", 2)
        d.polygon([(2, 5), (1, 18), (9, 9)], "#ffc355")
        d.line((48, 34, 74, 49), bronze, 9)
        d.line((49, 30, 75, 46), copper, 2)
    elif key == "steam":
        d.arc((2, 0, 12, 13), 90, 258, "#ffecc5", 2)
        d.arc((1, 13, 11, 26), -90, 80, "#ffd6ad", 2)
    elif key == "snow":
        for j in range(6):
            d.line((12, 12, 12+10*sin(pi*j/3), 12+10*cos(pi*j/3)), "#bafcff", 2)
            gem(d, round(12+7*sin(pi*j/3)), round(12+7*cos(pi*j/3)), 2, 2, "#ffffff")
    elif key == "spark":
        d.line((1, 0, 0, 4), "#ff7410", 2)
        d.line((1, 1, 0, 3), "#ffed65")
    elif key == "mote":
        d.rectangle((0, 0, 1, 1), "#ffab30")
    return im.crop(im.getbbox())
def bellows(pressed):
    """红皮风箱，出风口位置固定，开合时上下木柄向中间收拢。"""
    im = canvas(73, 40)
    d = ImageDraw.Draw(im)
    a = 10 if pressed else 17
    d.polygon([(11, 20-a), (27, 20-a), (58, 17), (58, 23),
               (27, 20+a), (11, 20+a)], "#541421", "#2d0f1a")
    for k in (-1, 1):
        y = 20+k*a
        d.polygon([(12, y), (28, y), (56, 20+k), (12, 20+k)], "#8b1c1c")
        d.line((13, 20+k*a//2, 26, 20+k*a//2, 50, 20+2*k), "#ec4e17", 2)
        d.line((0, y, 27, y, 58, 20+3*k), "#1a0d18", 6)
        d.line((0, y, 27, y, 58, 20+3*k), "#914325", 4)
        d.line((0, y-1, 27, y-1, 58, 19+3*k), "#ffd977")
        for x in (13, 19, 25):
            gem(d, x, y, 1, 1, "#ffbf47")
    d.polygon([(55, 14), (72, 18), (72, 22), (55, 26)], "#b25223", "#28111d")
    d.line((57, 17, 71, 19), "#ffdb63", 2)
    d.rectangle((53, 13, 58, 27), "#ffb243", "#3e1f1a")
    d.line((55, 14, 55, 25), "#fff5b2", 2)
    return im
