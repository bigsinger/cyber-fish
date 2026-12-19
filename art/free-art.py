"""生成开源版鱼缸素材。仅使用数学绘图和本项目自绘的小生物。

安装 Pillow 后运行 python art/free-art.py --out <外部构建目录>。
只写入指定目录。输出 18 张背景的 RGB565LE 图集、网页预览与 4 张宠物图鉴。
"""
import argparse
import math
import random
import re
from pathlib import Path
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
NEAREST = Image.Resampling.NEAREST
LANCZOS = Image.Resampling.LANCZOS


def colour(hex_value):
    return tuple(bytes.fromhex(hex_value))


def mix(a, b, k):
    return tuple(round(x + k * (y - x)) for x, y in zip(a, b))


# 表面、深处、照亮的岩石、海床阴影、植物和珊瑚的主色。
SCENES = [
    '318f81 052a3a 86b782 142e37 1b8062 87e486',
    '2db7cc 042956 478590 151d40 fb6e86 ffc46e',
    '245289 060e26 3b4376 0c0924 654fab 47ddea',
    '357578 071935 537e79 151b33 b16d41 60cb9c',
    '67d6ee 123d76 549cb9 0e254d 60d9fa c9f7ff',
    '4e3658 190c24 835062 1b0d1d ff503d ffd476',
    '000000 000000 000000 000000 000000 000000',
    '30c3c8 086487 fde5ba 467a84 28b188 f38e67',
    '469997 082c40 95a88a 193045 a5df6a 5ae0c6',
]


def sea(index, pixel):
    # 坐标系是 240×240。像素背景在半分辨率画，细腻版在双分辨率画。
    n = 120 if pixel else 480
    scale = n / 240
    image = Image.new('RGB', (n, n))
    if index == 6:
        return image
    rng = random.Random(index * 871 + 21)
    top, base, lip, pit, leaf, bloom = map(colour, SCENES[index].split())
    white, light = colour('ecfff9'), colour('96ffef')
    pen = ImageDraw.Draw(image)
    sin, cos, pi = math.sin, math.cos, math.pi

    def points(xy):
        return [(round(x * scale), round(y * scale)) for x, y in xy]

    def line(xy, fill, width=1):
        pen.line(points(xy), fill, max(1, round(width * scale)))

    def oval(x, y, rx, ry, fill):
        pen.ellipse(points([(x - rx, y - ry), (x + rx, y + ry)]), fill)

    def poly(xy, fill):
        pen.polygon(points(xy), fill)

    # 光从上方的水纹穿过。远处岩壁减弱横向亮度，中央留给游动的鱼。
    cells = image.load()
    for j in range(n):
        y = j / scale
        depth = (j // 4 * 4 if pixel else j) / n
        tone = mix(top, base, min(1, depth ** .63 * 1.06))
        for i in range(n):
            x = i / scale
            u = (x - 111) / (1 + .0028 * y) + y * .20
            beam = (sin(.137 * u) + .68 * sin(.38 * u + .8) + .3 * sin(.78 * u))
            shaft = (max(0, beam) ** 2 * 11 + 18) * max(0, 1 - y / 174)
            if pixel:
                shaft = (9 if beam > .67 else 21 if beam < -.91 else 0) * max(0, 1-y/188)
            v = (shaft - abs(x-115) ** 2 * .0013 + 4 * sin(.021*x + .06*y))
            if index == 5:
                v *= .38
            cells[i, j] = tuple(max(0, min(255, int(a + v * b)))
                                for a, b in zip(tone, (.72, 1, 1.2)))

    for _ in range(100):
        x, y = rng.randrange(240), rng.randrange(17)
        line([(x, y), (x + rng.randrange(2, 26), y)], mix(top, white, rng.uniform(.05, .45)))
    for _ in range(155):
        x, y = rng.randrange(n), rng.randrange(n)
        cells[x, y] = mix(cells[x, y], white, rng.uniform(.03, .46))

    def ridge(level, size, fill):
        chain = [(x, level + size * (sin(x * .061 + index * .47) * .45 +
                  sin(x * .123 + level) * .25 + rng.uniform(-.17, .17)) -
                  .0016 * (x - 120) ** 2) for x in range(-6, 248, 6)]
        poly(chain + [(248, 241), (-6, 241)], fill)

    def stone(x, y, r, col):
        a = (x-r, y)
        b = (x-r*.53, y-r*.68)
        c = (x+r*.39, y-r*.81)
        d = (x+r, y-r*.19)
        e = (x+r*.24, y-r*.43)
        poly([a,b,c,d,(x+r*.87,y+r*.38),(x-r*.74,y+r*.28)], mix(pit, col, .37))
        poly([a,b,e,(x-r*.32,y+r*.09)], mix(pit,col,.68))
        poly([a,b,c,e], mix(pit,col,.84))
        poly([c,d,e], mix(pit,col,.57))
        line([a,b,c], col, 1.2)

    def kelp(x, y, h, primary):
        for j in range(6):
            k = rng.uniform(.52, 1.08) * h
            bend = (j-2.5)*h*.14
            path, edge = [], []
            for i in range(17):
                f = i / 16
                cx = x + f*bend + sin(f*7+j) * 4 * f
                path.append((cx,y-k*f))
                edge.append((cx+max(1, h*.064)*sin(f*pi),y-k*f))
            shade = mix(pit, primary, .46 + .085*j)
            poly(path+edge[::-1], shade)
            line(path, mix(shade, light, .23), 1.1)

    def coral(x, y, height, c, turns, angle=0):
        end = (x+height*sin(angle), y-height*cos(angle))
        line([(x,y),end],mix(c,pit,.27),turns*1.4+.8)
        line([(x-.5,y), (end[0]-.5,end[1])],c,turns*.8+.6)
        if turns:
            for side in (-1,1):
                coral(*end, height*rng.uniform(.62,.8), c, turns-1,
                      angle+side*rng.uniform(.33,.89))
        else:
            oval(*end,1.5,1.5,mix(c,white,.5))

    def crystal(x, y, height, radius, tilt):
        tip = (x+tilt,y-height)
        l = (x+tilt-radius,y-height*.69)
        r = (x+tilt+radius,y-height*.76)
        m = (x+tilt*.9+radius*.2,y-height*.65)
        poly([(x-radius,y),l,tip,r,(x+radius,y)],mix(base,leaf,.52))
        poly([(x+radius,y),r,m,(x+radius*.12,y)],mix(lip,base,.54))
        poly([l,tip,r,m],bloom)
        line([tip,l,(x-radius,y)],white,1.5)
        line([m,(x+radius*.12,y)],leaf,1)

    ridge(157,31,mix(base,top,.15))
    ridge(183,25,mix(pit,top,.12))
    for x in (0,228):
        stone(x,188,53,mix(lip,base,.7))

    if index == 3:
        # 断桅帆船和舷窗。
        wood, shade = colour('6e4543'), colour('321f34')
        for x,y,h in [(68,167,82),(128,168,45)]:
            line([(x,y),(x-7,y-h)],wood,5)
            line([(x-29,y-h+13),(x+22,y-h+17)],lip,2)
            poly([(x-26,y-h+15),(x-6,y-h+17),(x-4,y-8),
                  (x-18,y-19),(x-28,y-16),(x-23,y-35)],mix(lip,base,.6))
            line([(x-6,y-h),(x+28,y+2)],lip)
            line([(x-6,y-h),(x-40,y)],pit)
        poly([(6,153),(79,162),(98,174),(111,162),(185,153),(157,203),(39,202)],shade)
        line([(6,153),(79,162),(98,174),(111,162),(185,153)],wood,6)
        line([(6,152),(78,161),(98,173),(111,161),(185,152)],lip,2)
        for x,y in [(38,178),(58,180),(80,184),(126,184),(146,182)]:
            oval(x,y,6,6,wood)
            oval(x,y,4,4,mix(bloom,colour('ffac54'),.79))
        line([(23,188),(97,196),(168,188)],wood,3)
    if index == 4:
        for x in (-6,19,38,57,189,204,229,245):
            crystal(x,-2,-rng.randrange(24,74),rng.randrange(8,17),rng.randrange(-8,9))
        for x,y,h in [(12,212,86),(31,196,42),(53,214,48),(192,205,64),(222,196,95)]:
            crystal(x,y,h,12,8 if x<120 else -9)
    if index == 5:
        for x,y in [(46,184),(167,169),(194,172)]:
            poly([(x-47,y+40),(x-8,y),(x+6,y),(x+29,y+43)],pit)
            oval(x,y,10,3,leaf)
            oval(x,y-1,5,1,bloom)
            for _ in range(17):
                oval(x+rng.randrange(-9,10), y-rng.randrange(2,61),1,1,
                     mix(leaf,bloom,rng.random()))
            path = [(x+rng.randrange(-5,6)+i*.72,y+5*i) for i in range(10)]
            line(path,leaf,4)
            line(path,bloom)
    if index == 8:
        # 破碎的三角门楣、石柱与台阶。
        for y in range(184,205,6):
            d = (y-184)*.55
            line([(25-d,y),(211+d,y)],pit,6)
            line([(25-d,y-3),(211+d,y-3)],lip,2)
        for x, height in [(39,87),(76,79),(161,43),(195,92)]:
            y=181-height
            block = mix(lip,pit,.38)
            poly([(x-10,y),(x+10,y),(x+10,181),(x-10,181)],block)
            for a in (-8,-2,4):
                line([(x+a,y),(x+a,180)],mix(block,pit,.62),2)
            for yy in (y,177):
                line([(x-13,yy),(x+13,yy)],block,7)
                line([(x-14,yy-3),(x+14,yy-3)],lip,2)
        poly([(14,92),(90,54),(132,73),(113,84),(131,93)],mix(pit,lip,.49))
        line([(12,92),(90,53),(133,72)],lip,4)
        line([(24,95),(93,95)],lip,3)
        poly([(154,82),(159,73),(209,91),(184,93)],mix(pit,lip,.52))
        line([(156,73),(212,90)],lip,3)
        oval(85,77,8,8,base)
        oval(85,77,4,4,bloom)
    if index == 2:
        for x, y, r in [(18,178,40),(203,193,46),(226,151,29)]:
            stone(x,y,r,lip)
            for _ in range(8):
                dx = rng.randrange(-16,16)
                oval(x+dx,y-r*.63+rng.randrange(-4,3),1.2,1.2,bloom)
        for _ in range(13):
            x,y=rng.randrange(10,232),rng.randrange(25,165)
            line([(x-2,y),(x+2,y)],mix(bloom,base,.37))
            line([(x,y-2),(x,y+2)],mix(bloom,base,.37))
            oval(x,y,.6,.6,white)
    if index==7:
        ridge(183,15,mix(lip,top,.49))
        ridge(204,13,lip)
        for _ in range(75):
            x,y=rng.randrange(12,220),rng.randrange(188,240)
            line([(x,y),(x+6,y-1),(x+10,y)],mix(lip,white,rng.uniform(.05,.9)))
    else:
        ridge(213,14,mix(pit,lip,.24))
    for _ in range(160):
        x,y=rng.randrange(240),rng.randrange(210,240)
        oval(x,y,rng.uniform(.2,2),rng.uniform(.2,1.1),
             mix(lip, pit, rng.uniform(.11,.42) if index==7 else rng.uniform(.22,.91)))
    for x in (0,240):
        for d in (0,19,49):
            stone(x + (1 if x==0 else -1)*d,219+rng.randrange(-5,6),rng.randrange(15,33),lip)
    if index in (0,1,2,3,7,8):
        for x,y,h in [(19,208,79),(224,212,98),(44,223,42),(192,223,38)]:
            if index in (1,7):
                coral(x,y,h*.33,leaf if x in (19,192) else bloom,4)
            elif index==2:
                coral(x,y,h*.19,leaf,3)
            else:
                kelp(x,y,h*(1 if index==0 else .64),leaf)
        if index in (1,7):
            for x in (6,218,48,197):
                kelp(x,228,rng.randrange(18,41),colour('44cfc0'))
        if index==0:
            for x in (1,62,186,225):
                kelp(x,233,rng.randrange(32,87),bloom)
    if index==4:
        for x in (1,28,211,234):
            crystal(x,238,rng.randrange(23,52),10,rng.randrange(-8,9))
    if index==5:
        for x in (38,90,156,209):
            line([(x,240),(x+18,230),(x+11,221),(x+36,214)],leaf,3)
            line([(x,240),(x+18,230),(x+11,221),(x+36,214)],bloom)
    return image


def pack_frame(image):
    data = bytearray()
    for r, g, b in image.getdata():
        data.append(((g & 28) << 3) | (b >> 3))
        data.append((r & 248) | (g >> 5))
    return data


def pets(style):
    # 网页图鉴沿用自绘字模。不读取第三方图像或生成头文件。
    source = (ROOT / 'src/freepets.h').read_text(encoding='utf-8')
    grid = re.findall(r'"([.0-4ABWEK]{32})"', source)
    if len(grid)!=14*24:
        raise ValueError('未找到 14 种自绘宠物字模。')
    tones = 'ffa534 ff4d7b 39bbff 4bffaa af83ff ff7153 ffe44a dcfbff 727fff 27ad72'
    native = 'ff9319 ff602a 34bdfa d52958 eed9a2 ff6982 ff4b24 73cc68 9fdcff c5a777 fd6543 ff65bf ffadba b99d46'
    colours = [colour(c) for c in (native if style==0 else tones).split()]
    white, navy = colour('ffffff'), colour('120e32')
    sheet = Image.new('RGBA', (896,64))
    for k,c in enumerate([0,1,2,4,6,5,0,3,2,4,6,1,3,8]):
        color = colours[k if style==0 else c]
        if style==3:
            color=mix(color,white,.32)
        accent = colour('ff4c92') if c in (2,3,7,9) else colour('54f7fc')
        palette = [mix(color,navy,a) for a in [.76,.49,.23,0]]
        palette += [mix(color,white,.6), accent if style==1 else colour('f34765'),
                    colour('5fd6fc'), white, white, colour('11082a')]
        ink = dict(zip('01234ABWEK',palette))
        if style==1:
            ink['1']=accent
            ink['2']=mix(color,navy,.62)
        icon = Image.new('RGBA', (32,24))
        for y,row in enumerate(grid[k*24:k*24+24]):
            for x,a in enumerate(row):
                if a!='.':
                    icon.putpixel((x,y),ink[a]+(255,))
        icon=icon.crop(icon.getbbox())
        side=56
        height=min(side, round(icon.height*side/icon.width*(1.22 if style==3 else 1)))
        icon=icon.resize((side,height),LANCZOS if style==0 else NEAREST)
        sheet.paste(icon,(k*64+4,(64-height)//2))
    return sheet


def build(out):
    if out==ROOT or ROOT in out.parents:
        raise ValueError('请给 --out 传入仓库外的构建目录。')
    art, web = out/'art', out/'web'
    themes = web/'themes'
    for folder in (art,web,themes):
        if out not in folder.resolve().parents:
            raise ValueError('输出目录不能指向外部位置。')
        folder.mkdir(parents=True,exist_ok=True)
    files = [art/'themes.bin'] + [web/('pets%d.png'%s) for s in range(4)]
    files += [themes/('%s%d.%s'%(k,i,e)) for k,e in (('p','png'),('r','webp')) for i in range(9)]
    if any(f.is_symlink() for f in files):
        raise ValueError('请使用独立目录，不要将输出文件链接到其他位置。')
    with (art/'themes.bin').open('wb') as dest:
        for pixel in (True,False):
            for i in range(9):
                img=sea(i,pixel)
                full=img.resize((240,240),NEAREST if pixel else LANCZOS)
                dest.write(pack_frame(full))
                if pixel:
                    img.quantize(64, dither=Image.Dither.NONE).save(themes/('p%d.png'%i),optimize=True)
                else:
                    full.resize((200,200),LANCZOS).save(themes/('r%d.webp'%i),quality=78,method=5)
    for style in range(4):
        sheet=pets(style)
        if style==0:
            sheet=sheet.quantize(255, dither=Image.Dither.NONE)
        sheet.save(web/('pets%d.png'%style),optimize=True)
    print('已生成 18 张主题、4 张宠物图鉴及 RGB565LE 背景包。')


if __name__=='__main__':
    cli=argparse.ArgumentParser(description='为开源鱼缸生成自绘素材。')
    cli.add_argument('--out',type=Path,required=True,help='仓库外的构建目录')
    build(cli.parse_args().out.resolve())
