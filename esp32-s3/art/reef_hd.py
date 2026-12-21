"""生成仿真组的六个新伙伴。曲线坐标以 128×96 为单位，原始造型与色板均在这里。"""
from math import sin, cos, pi
from pathlib import Path
import re
import sys
from PIL import Image, ImageDraw, ImageColor

S = 4
size = (128*S,96*S)


def color(c):
    return ImageColor.getrgb('#'+c)


def points(path):
    # M 起笔，L 直线，C 三次贝塞尔。闭合由形状函数完成。
    tokens = iter(re.findall(r'[MLC]|-?\d+(?:\.\d+)?',path))
    out = []
    def pt():
        return (float(next(tokens)),float(next(tokens)))
    for cmd in tokens:
        if cmd in ('M','L'):
            out.append(pt())
        else:
            assert cmd == 'C'
            a,b,c,d = out[-1],pt(),pt(),pt()
            for j in range(1,19):
                t=j/18
                u=1-t
                out.append(tuple(u**3*a[i]+3*u*u*t*b[i]+3*u*t*t*c[i]+t**3*d[i] for i in (0,1)))
    return [(round(x*S),round(y*S)) for x,y in out]


def line(path,c,w=1):
    draw.line(points(path),fill=color(c),width=max(1,round(w*S)),joint='curve')


def shape(path,inks,edge='142d42',w=1):
    pts=points(path)
    shades=[color(i) for i in inks.split()]
    if len(shades)==1:
        draw.polygon(pts,fill=shades[0])
    else:
        mask=Image.new('L',size)
        ImageDraw.Draw(mask).polygon(pts,fill=255)
        _,top,_,end=mask.getbbox()
        gradient=Image.new('RGB',(1,end-top))
        for y in range(end-top):
            t=(y/(end-top))*(len(shades)-1)
            i=int(t)
            gradient.putpixel((0,y),tuple(round(x+(z-x)*(t-i)) for x,z in zip(shades[i],shades[i+1])))
        picture.paste(gradient.resize((size[0],end-top)),(0,top),mask.crop((0,top,size[0],end)))
    if edge:
        draw.line(pts+[pts[0]],fill=color(edge),width=round(w*S),joint='curve')


def dot(x,y,r,c,ry=None):
    ry=r if ry is None else ry
    draw.ellipse(tuple(round(v*S) for v in (x-r,y-ry,x+r,y+ry)),fill=color(c))


def eye(x,y,r,iris='e9be6f'):
    dot(x,y,r*1.23,'102536')
    dot(x,y,r,iris)
    dot(x+.18*r,y,r*.78,'091523')
    dot(x+.28*r,y-.4*r,r*.33,'ffffff')


def shrimp():
    for j in range(6):
        x=42+j*8
        line(f'M{x} 49 C{x} 63 {x-8} 64 {x-9} 71','ffaf65',2)
        line(f'M{x} 50 L{x-2} 62 L{x-8} 67','fff5cc',1.25)
    shape('M31 52 C20 50 19 62 7 66 C11 72 22 70 29 66 C25 71 26 75 28 79 L39 63','f49148 ffe089 b94734')
    shape('M25 63 C24 25 51 19 75 29 L98 36 L113 30 L100 43 L93 58 C75 69 52 37 38 63Z','faf3c7 fb773c d9593a f5ba61','92322c',1.5)
    for j in range(6):
        a=3.1+j*.32
        x=55+30*cos(a)
        y=56+29*sin(a)
        line(f'M{x} {y} L{55+12*cos(a+.38)} {56+9*sin(a+.38)}','93342b',2)
        line(f'M{x+2} {y+1} L{56+12*cos(a+.38)} {56+9*sin(a+.38)}','ffedc4',1.3)
    shape('M67 30 C79 32 88 36 101 33 L95 53 L84 59 L64 51 C72 44 75 38 67 30','fffec6 ff9b50 db4e32','99382e')
    line('M85 43 C110 20 91 4 37 14','ffe8ad',2.1)
    line('M89 43 C111 29 117 29 121 21','ffce83',1.85)
    line('M90 54 L110 61 L119 56','fff3c0',2)
    eye(91,39,4.8,'fffbd2')
    for j in range(7):dot(58+j*4,35+j%3*4,1.1,'fff5de')


def manta():
    line('M9 34 C26 36 31 51 64 46','112331',4)
    line('M9 34 C26 36 31 51 64 46','74c7dc',1.5)
    shape('M50 48 C69 34 62 13 93 7 C83 31 97 31 99 48','5299b4 214065 132c48')
    shape('M46 48 C64 30 85 30 106 40 L119 36 C119 42 113 47 111 48 C96 63 62 62 46 48','6eb9c8 264b71 183253 ecffff')
    shape('M50 46 C45 53 21 44 14 78 C33 63 58 88 95 47 C80 52 70 45 64 41','27425e 336786 4896ab a5d0d3','152e49',1.4)
    line('M16 76 C43 61 57 87 96 47','f1ffff',2.5)
    line('M95 54 C104 55 110 51 119 55','eafffe',3)
    for j in range(21):
        x=38+(j*17)%43
        y=55+5*sin(j*1.9)-(x-55)*.20
        dot(x,y,.7+j%4*.28,'8fd1dd')
    eye(101,42,3.6,'b2e8f7')


def shark():
    shape('M15 48 L5 17 C15 20 20 34 26 42 L45 42 L46 38 L51 41 L57 40 C61 37 69 17 79 14 C74 24 77 31 83 34 C97 34 118 40 124 48 L113 51 L117 55 C97 65 61 57 48 54 L39 59 L42 53 L25 50 C16 55 14 63 7 65Z','354661 73a4b6 58768c 364e68 284562','122b44',1.5)
    shape('M24 48 C55 48 77 54 91 50 C104 45 114 48 121 48 L110 51 L115 55 C87 65 61 55 24 48','b3d5d4 eff4de b5ced0',None)
    line('M33 44 C72 42 83 33 108 40','a6d7de',1.4)
    shape('M93 50 C84 57 74 68 63 70 L78 50','446783 86aaba 3d5873','1b3548')
    for x in (88,91,94,97):
        line(f'M{x} 43 C{x-3} 46 {x-2} 49 {x} 51','152438',1)
    eye(108,44,2.8,'b9dfd5')
    line('M104 51 C108 55 114 52 118 50','132236',1.6)


def whale():
    shape('M27 44 C22 37 14 23 3 30 C13 37 6 45 20 47 C11 48 9 60 4 63 C15 66 24 53 30 52 C59 55 76 78 111 62 C129 55 122 29 109 27 C93 20 73 32 57 33 L46 29 L46 37 C41 40 31 44 27 44','9ad1d8 457d9f 254a73 193957 193857','102b41',1.4)
    shape('M33 50 C58 51 73 59 82 56 C103 53 115 58 122 49 C118 72 88 73 69 63Z','acd8d7 eff9df 94c9cc','315874')
    for j in range(5):
        line(f'M{87+j*6} 56 L{84+j*6} {67-j*j*.45}','6996a3',1)
    line('M58 34 C74 34 99 21 112 31','a4d7df',2.5)
    shape('M83 52 C72 66 61 78 49 77 C56 66 61 61 64 51','264b68 6094a8 a9cccd','193447')
    for j in range(16):
        dot(39+j*3,42+sin(j*.6)*2,.65+(j%3)*.3,'7db2c0')
    eye(98,47,3.4,'92d5e1')
    line('M99 54 C108 56 121 54 122 48','0e2641',2)


def clown():
    dark='1f2030'
    shape('M32 38 C20 37 16 19 7 27 C1 36 1 60 9 66 C17 73 24 55 32 56','ffc344 eb5316 f98923',dark,4)
    for j in range(6):line(f'M27 {45+j} L9 {31+6*j}','ffbf51',1.3)
    shape('M37 43 C29 29 42 17 59 24 C70 9 91 13 96 33 M94 55 C77 83 41 77 38 59','ffad2e ec541b da3516',dark,4)
    shape('M24 41 C51 38 64 12 98 26 C113 31 119 42 122 50 L117 54 L119 57 C96 78 63 68 45 59 L24 53Z','ffba30 ff7a16 f64e13 b33c1d',dark,3)
    for path in ['M29 41 L38 39 C36 46 37 52 40 57 L30 54Z',
                 'M57 31 L72 24 C73 38 61 40 68 51 L74 67 L59 64 C54 49 49 42 57 31Z',
                 'M87 24 L98 28 C91 38 90 52 101 65 L88 68 C76 55 77 38 87 24Z']:
        shape(path,'fff6cd ffffff aabace',dark,3.3)
    line('M99 33 C106 35 111 40 112 41','ffc059',2)
    shape('M81 44 C77 40 57 42 59 52 C61 63 78 57 84 49Z','ffa82a df4619',dark,3)
    for j in range(4):line(f'M82 48 L64 {46+j*3}','ffb731',1)
    eye(104,44,5,'fffacb')
    line('M109 54 L118 53',dark,1.8)


def mermaid():
    shape('M90 29 C76 1 64 34 40 17 C45 36 55 34 67 37 C56 46 45 33 36 42 C54 42 71 61 94 42Z','9b3725 e76836 a63826 642643','592438',1.4)
    for j in range(4):
        line(f'M{48+j*5} {25+j*4} C{69+j} 35 78 {15+j*6} 94 33','ffab55',1)
    shape('M34 50 C20 51 9 35 6 43 C2 50 10 58 22 59 C10 64 14 74 8 79 C30 78 32 62 34 57Z','fcce64 1dcab4 3569a8','105061',1.7)
    shape('M76 47 C57 43 49 63 30 51 C24 67 60 78 81 58Z','bbffe1 21bdae 117e94 465693','164259',1.7)
    for j in range(10):
        x=38+3.4*j
        dot(x,61-j*j*.08,1.45,'8ae9cb')
        dot(x,66-j*j*.08,.9,'ecc669')
    shape('M73 47 L86 37 L94 40 C94 52 83 54 80 59 L69 52Z','558acd 4648a1 1f7c9b','19344d',2)
    line('M70 52 L80 59','ffdb78',2.5)
    line('M85 44 C98 53 109 54 117 48','81413f',5.7)
    line('M85 44 C98 53 109 54 117 48','ffcf99',4)
    shape('M85 38 C77 18 107 15 106 30 L108 34 L105 38 C101 44 90 43 85 38Z','ffeac4 ffd5a2 e49376','803434',1.6)
    shape('M82 39 C69 19 98 6 109 26 C104 29 99 26 96 23 C94 32 87 31 88 42Z','ffb74e df542a 9c3437','702037',1.7)
    dot(102,32,1.7,'301c2a',2.4)
    dot(101.7,31,0.7,'ffffff')
    dot(88,28,3.2,'fce075')
    dot(88,27,1.5,'ffffff')
    line('M71 46 L64 51 L57 50','ffc791',3.7)


def bake(out):
    global picture,draw
    texels,tones=[],[]
    with Image.open(out/'web/pond-atlas.png') as sheet:
        icons=sheet.convert('RGBA')
    for i,paint in enumerate((shrimp,manta,shark,whale,clown,mermaid)):
        picture=Image.new('RGBA',size)
        draw=ImageDraw.Draw(picture)
        paint()
        img=picture.resize((128,96),Image.Resampling.LANCZOS)
        tile=picture.resize((62,46),Image.Resampling.LANCZOS)
        x=(14+i)*64
        icons.paste((0,0,0,0),(x,0,x+64,64))
        icons.alpha_composite(tile,(x+1,9))
        indexed=img.quantize(colors=191,method=Image.Quantize.FASTOCTREE)
        lookup={(0,0,0,0):0}
        # 与 reef.h 一致。首尾透明行不占 PSRAM，保留至少一行透明取样边。
        for pos,(r,g,b,a) in enumerate(indexed.convert('RGBA').getdata()):
            y=pos//128
            if (y<=4 or y>=83) and a>10:
                raise ValueError(f'仿真素材 {i} 超出有效行范围')
            if 4<=y<=83:
                texels.append(lookup.setdefault((r,g,b,a),len(lookup)) if a>10 else 0)
        if len(lookup)>192:
            raise ValueError('仿真素材色板超出容量')
        for r,g,b,a in lookup:
            tones.append((a<<16)|((r>>3)<<11)|((g>>2)<<5)|(b>>3))
        tones.extend([0]*(192-len(lookup)))
    icons.save(out/'web/pond-atlas.png',optimize=True)
    with (out/'src/reefdata.h').open('w',encoding='ascii',newline='\n') as f:
        f.write('#pragma once\n#include <stdint.h>\nnamespace shoal {\n')
        for name,kind,data in [('marks','uint8_t',texels),('tones','uint32_t',tones)]:
            f.write('static constexpr '+kind+' '+name+'[] = {\n')
            for j in range(0,len(data),48):f.write(','.join(map(str,data[j:j+48]))+',\n')
            f.write('};\n')
        f.write('}\n')


if __name__=='__main__':
    folder=Path(sys.argv[1]).resolve()
    if not (folder/'.cyber-fish-work').is_file():
        raise SystemExit('只在构建副本内生成资源。')
    bake(folder)
