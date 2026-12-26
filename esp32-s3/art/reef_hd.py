"""生成海洋伙伴与控制台图标。曲线坐标以 128×96 为单位，原始造型与色板均在这里。"""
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


def coral():
    # 分叉鹿角、红色枝干、奶白色的生长点与底座上的管状珊瑚。
    def b(x,y,dx,dy,w,depth):
        ex,ey=x+dx,y+dy
        for ink,weight,off in [('482247',w+3,0),('c73259',w,0),('ff855d',w*.54,-.9)]:
            line(f'M{x+off} {y} C{x+off} {y+dy*.8} {ex+off} {y+dy*.4} {ex+off} {ey}',ink,weight)
            dot(ex+off,ey,weight*.5,ink)
        if depth:
            b(ex,ey,dx*.37-9,dy*.62,w*.71,depth-1)
            b(ex,ey,dx*.6+9,dy*.78,w*.72,depth-1)
        else:
            dot(ex,ey,2.1,'ffdb93')
    for a in [(64,73,-23,-21),(61,69,3,-24),(72,72,21,-18)]:
        b(*a,10,2)
    shape('M18 75 C22 64 42 61 54 69 C65 60 91 61 107 74 C88 81 36 82 18 75','40c7ba 216489 1c274d')
    for x,y,r in [(35,59,6),(43,63,5),(89,60,6),(98,56,4),(27,65,4)]:
        line(f'M{x} {y} L{x+3} 72','ff8e34',r*1.5)
        dot(x,y,r,'ffe47c',r*.65)
        dot(x,y,r*.53,'9d3447',r*.34)


def blue_tang():
    shape('M33 42 C24 33 12 33 7 24 C14 44 12 57 6 68 L35 56','fff37a ffbc1b f78020',w=2)
    shape('M26 46 C32 28 53 9 85 15 L95 29 L99 59 C91 75 53 82 27 56','31e4ff 075fdd 071e65',w=2)
    shape('M21 49 C39 37 46 17 79 21 C106 25 109 37 119 47 L115 51 C106 68 73 76 46 59 L26 54','41d9ff 124cef 06278e 1cd2ef',w=2)
    shape('M14 36 L31 43 C51 23 77 21 96 31 C82 32 72 37 71 47 C69 57 82 61 94 65 C72 66 58 55 46 52 L13 59 L22 50','060e30',None)
    shape('M39 45 C47 36 56 32 69 32 C63 44 54 44 39 45','258aff',None)
    shape('M89 43 C79 42 63 50 58 58 C73 60 84 56 89 43','ffff89 f7a00a')
    eye(99,39,6,'ffcf6a')
    line('M106 51 C110 53 113 53 117 50','082041',1.7)


def sea_town():
    # 原创贝壳小镇。海螺屋、珊瑚钟楼和拱桥组成一个可收藏的小景。
    shape('M5 71 C31 54 94 56 123 72 C96 83 31 82 5 71','fff8b6 eeb367 197f9c',w=2)
    for x,y,w,roof,wall in [(36,45,16,'df5273','fd915c'),(93,39,14,'35c6bf','689ad7'),(64,28,17,'19bcae','fdb562')]:
        shape(f'M{x-w} {y} L{x+w} {y} L{x+w} 69 L{x-w} 69', 'ffedaa '+wall, w=2)
        dot(x,y,w+4,roof,12)
        for d in range(-2,3):
            line(f'M{x} {y-11} L{x+d*w*.42} {y+3}', 'ffe2a2',1.4)
        line(f'M{x-w-3} {y+3} L{x+w+3} {y+3}', '14344d',2)
        dot(x,y+11,6,'273452')
        dot(x,y+11,4,'92f8ff')
        dot(x-1,y+10,1.8,'ffffff')
        if x==64:
            dot(x,61,8,'155679',10)
            line('M56 62 L72 62','123655',13)
            dot(68,62,1.6,'fff28e')
    line('M64 16 L64 8','ffdd71',2)
    shape('M65 8 L81 11 L65 15','ff5967',None)
    for x in (15,24,103,111):
        line(f'M{x} 70 C{x-5} 64 {x+3} 61 {x-2} 57','38bda7',4)
    line('M53 71 L76 71','ffedbd',3)


def arowana():
    # 过背金龙。长臀鳍、扇尾、上翘的口须和交错的金鳞分层绘制。
    rim='682d19'
    for y,b in [(34,17),(55,75)]:
        shape(f'M22 46 C31 {b} 54 {b} 68 {y} L58 47','ffe47f e57417 9c2614',rim)
        for i in range(7):
            line(f'M{30+4*i} 45 L{32+4*i} {b+(5 if b<40 else -6)+i*.8}', 'ffe278',.9)
    shape('M27 42 C17 36 11 27 5 29 C1 38 0 55 7 64 C16 61 18 52 28 50','ffde66 f06b0a a52c1c',rim,1.5)
    for i in range(6):
        line(f'M24 46 L5 {32+6*i}','ffdf6f',1)
    shape('M20 41 C40 39 58 24 89 31 C105 34 110 40 118 35 L116 41 C109 50 106 58 89 61 C59 67 38 52 20 50','9f571d fcd043 f8ad23 ffe995 fff2c3',rim,1.5)
    for row in range(5):
        y=34+6*row
        for col in range(8):
            x=88-9*col-row%2*4
            if abs(y-46)>min(11.9,(x-20)*.26)+1:continue
            line(f'M{x} {y-3} C{x-8} {y-1} {x-7} {y+3} {x} {y+4}','a24714',1.6)
            line(f'M{x+1} {y-2} C{x-4} {y-1} {x-4} {y+3} {x} {y+3}','fff594',1.2)
    shape('M88 32 C95 30 109 39 118 35 C113 51 105 58 92 58 C98 45 96 38 88 32','ffb729 ffe36e fff4c2',rim)
    shape('M90 50 C86 57 77 68 63 68 L72 57','fff083 f19322 bd3513',rim)
    line('M85 55 L69 65','ffe170',1.3)
    line('M107 43 L116 39 L124 27','71320c',2.1)
    line('M116 39 L125 25 M117 38 L126 32','ffdf62',1.4)
    eye(103,39,4.4,'ff9028')
    line('M41 38 C56 32 70 28 89 32','ffed8b',1.4)


def octopus():
    for i in range(8):
        x=13+14*i
        y=62+(i%3)*7
        path=f'M{59+i} 48 C{x} 48 {x+8} {y+7} {x} {y-1} L{x-1} {y-6}'
        for ink,w in [('4d1647',13),('e24983',10),('ff9997',4)]:
            line(path,ink,w)
        dot(x,y-5,3,'ffce9e')
    dot(64,34,31,'591c54',26)
    dot(64,34,29,'e64678',24)
    dot(64,31,27,'ff707b',21)
    dot(55,21,10,'ffbd95',5)
    for x in (53,77):
        eye(x,39,6.6,'ffe6c2')
    dot(65,48,5,'fea799',4)
    dot(65,48,2,'6f2150')


def bake(out, ocean=False):
    global picture,draw
    texels,tones=[],[]
    with Image.open(out/'web/pond-atlas.png') as sheet:
        icons=sheet.convert('RGBA')
    painters=[shrimp,manta,shark,whale,clown,mermaid]
    if ocean:
        painters += [coral,blue_tang,sea_town,arowana,octopus]
        wide=Image.new('RGBA',(24*64,9*64))
        wide.paste(icons,(0,0))
        icons=wide
    for i,paint in enumerate(painters):
        picture=Image.new('RGBA',size)
        draw=ImageDraw.Draw(picture)
        paint()
        img=picture.resize((128,96),Image.Resampling.LANCZOS)
        tile=picture.resize((62,46),Image.Resampling.LANCZOS)
        x=(11 if i==10 else 14+i)*64
        icons.paste((0,0,0,0),(x,0,x+64,64))
        icons.alpha_composite(tile,(x+1,9))
        if 6<=i<=9:
            # 与设备的索引色表一致。同一套曲线生成像素、Q 版与环境色图标。
            washes=[None,('40f6ff',100),None,('ffb5c8',39),None,('ffed40',39),
                    ('6bed90',39),('20afff',74),('38faff',39)]
            for row in range(1,9):
                art=tile
                if row in (2,5):
                    art=picture.resize((25,19),Image.Resampling.LANCZOS)
                    art=art.resize((62,46),Image.Resampling.NEAREST)
                elif row==3:
                    art=picture.resize((50,50),Image.Resampling.LANCZOS)
                if washes[row]:
                    ink,mix=washes[row]
                    wash=Image.new("RGBA",art.size,color(ink))
                    wash.putalpha(art.getchannel("A"))
                    art=Image.blend(art,wash,mix/256)
                icons.alpha_composite(art,(x+(64-art.width)//2,64*row+(64-art.height)//2))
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
    bake(folder, '--ocean' in sys.argv)
