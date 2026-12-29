"""绘制赛博太阳系。用 Pillow 生成背景、图集和 SCN3 动画表，无外部美术与字体。"""
import argparse
import json
from math import atan2, cos, exp, hypot, pi, sin, sqrt, tau
from pathlib import Path
import random
import sys

from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / "engine/tools"))
import scene_pack

# 半长轴、倾角投影前的初相（整圈 256）、公转周期秒、绘制半径。
ORBITS = [(32, 91, 12, 4), (43, 193, 20, 6), (55, 11, 30, 8), (64, 134, 30, 5),
          (86, 177, 60, 14), (94, 51, 60, 11), (106, 241, 60, 8), (116, 112, 60, 8)]
C = cos(pi / 6)
TITLES = ["水星", "金星", "地球", "火星", "木星", "土星", "天王星", "海王星"]
COLORS = [(192, 182, 170), (237, 161, 58), (43, 145, 243), (236, 99, 63),
          (233, 168, 112), (236, 200, 133), (93, 232, 218), (67, 103, 233)]


def rgb(values):
    return tuple(max(0, min(255, round(v))) for v in values)


def position(axis, a):
    return axis*(C*cos(a)+.37*sin(a)), axis*(-.5*cos(a)+.74*C*sin(a))


def field(rng):
    """多个尺度的平滑噪声叠出星云的明暗带。"""
    layers = []
    for n in (5, 10, 18, 32, 64, 120):
        im = Image.frombytes("L", (n, n), bytes(rng.randrange(256) for _ in range(n*n)))
        layers.append(im.resize((240, 240), Image.Resampling.BICUBIC).tobytes())
    return [(a*.32+b*.23+c*.18+d*.14+e*.09+f*.04)/255 for a,b,c,d,e,f in zip(*layers)]


def sky(kind):
    rng = random.Random(756 + kind)
    dust, veil = field(rng), field(rng)
    colors = [((2, 6, 22), (14, 63, 114), (24, 173, 209), (118, 64, 199)),
              ((8, 4, 24), (60, 26, 109), (222, 65, 138), (255, 147, 74))][kind]
    im = Image.new("RGB", (240, 240))
    out = im.load()
    for y in range(240):
        for x in range(240):
            dx, dy = x-120, y-119
            i = y*240+x
            r, a = hypot(dx,dy), atan2(dy,dx)
            u, v = dust[i], veil[i]
            lane = abs((dx*.78 if not kind else -dx*.78) - dy*.63 + 72*(v-.48))
            gas = exp(-((lane-97-26*sin(x*.023)) / 39)**2)
            core = max(0, .6+2*(u-.48)-abs(v-.5))
            amp = gas*(.12+.94*core*core)
            mix = .5 + .5*sin(v*9+y*.026+kind*2)
            rays = .88+.13*sin(a*9)+.08*cos(a*22)+.1*sin(a*49)+.06*cos(a*104)
            halo = 1.5*exp(-max(0,r-15)/6)*rays+.47*exp(-r/32)
            beam = exp(-abs(dy+dx*.106)*.7)*exp(-r/24)
            out[x,y] = rgb(b+s*(.025+u*.21+gas*.43) + amp*(q*mix+t*(1-mix))*.65
                          + hot*halo + k*beam for b,s,q,t,hot,k in
                          zip(*colors,(255,97,14),(204,115,46)))
    for i in range(620):
        x, y = rng.randrange(3,237), rng.randrange(3,237)
        if hypot(x-120,y-119) < 22:
            continue
        tone = rng.choice([(135,198,255),(255,222,170),(204,229,255)])
        scale = .19+rng.random()**4*.67
        if i < 28:
            scale = 1.3
            for dy in range(-3,4):
                for dx in range(-3,4):
                    glow = .31*exp(-(dx*dx+dy*dy)*.5)
                    if i < 7 and not dx*dy:
                        glow += .48/(1+abs(dx)+abs(dy))
                    out[x+dx,y+dy] = rgb(c+glow*k for c,k in zip(out[x+dx,y+dy],tone))
        out[x,y] = rgb(c+k*scale for c,k in zip(out[x,y],tone))
    return im


def planet(index, radius):
    """球面采样，地球大陆、气态行星纬带和土星环均独立着色。"""
    size = int(radius*(2.12 if index==5 else 1.0))+1
    scale = 3
    edge = 2*size+1
    side = edge*scale
    im = Image.new("RGBA", (side, side))
    out = im.load()
    for j in range(side):
        for i in range(side):
            x, y = (i+.5-side*.5)/scale/radius, (j+.5-side*.5)/scale/radius
            r = hypot(x,y)
            u,v = .954*x-.3*y,.3*x+.954*y
            ring = hypot(u,v*3.65)
            if index==5 and 1.18<ring<2.09 and (v>0 or r>1):
                value = .82+.14*cos(31*ring)+.08*sin(48*ring)
                if 1.70<ring<1.82:
                    value *= .26
                out[i,j] = rgb(value*k for k in (255,224,173))
            elif r <= 1:
                z = sqrt(1-r*r)
                lat = y*.96+x*.24-.18*z
                grain = sin(17*x+8*y)*sin(14*y-7*z)+.5*cos(27*x+23*z)
                if index==-1:
                    fire = 13*grain+8*cos(26*y+9*x)+17*cos(x*8)*sin(y*9)
                    out[i,j] = rgb((255, 122+110*z+fire, 20+134*z**3+fire))
                    continue
                light = .31+.88*max(0, .58*z-.49*x-.60*y)**.6
                tone = COLORS[index]
                if index==0:
                    light += .13*grain
                elif index==1:
                    light += .11*sin(19*lat+2*sin(5*x))+.04*grain
                elif index==2:
                    # 三块大陆留出深色洋面，以免小尺寸下云带和木星混淆。
                    coast = min(hypot((x+.46)*2.4,(y+.32)*3.1),
                                hypot((x+.14+.24*y)*4.3,(y-.32)*2.35),
                                hypot((x-.68)*2.3,(y+.3)*2.8))
                    tone = (22,120,240)
                    if coast < 1+.22*grain:
                        tone = (75,196,86) if x < 0 else (176,191,88)
                    if abs(y)>.84 or sin(10*y+4*x+grain)>.89 and x>.13:
                        tone = (220,245,255)
                elif index==3:
                    light += .1*grain+.10*sin(6*lat+x*5)
                    if lat<-.8:
                        tone = (255,226,190)
                elif index==4:
                    band = lat+.025*sin(8*x+12*y)
                    tone = (255,225,183) if sin(17*band)>.04 else (211,125,78)
                    light += .082*cos(42*band)+.04*grain
                    if hypot((x+.13)*3.5,(lat-.14)*6)<1:
                        tone = (197,60,32)
                else:
                    light += .06*sin(20*lat)+.04*sin(34*lat)
                    if index==7 and hypot((x+.29)*5,(lat+.24)*9)<1:
                        tone = (25,56,146)
                rim = (1-z)**3*.7
                out[i,j] = rgb(k*light+v*rim for k,v in zip(tone,(98,159,234)))
    return im.resize((edge, edge), Image.Resampling.LANCZOS)


def tracks():
    im = Image.new("RGBA", (240, 224))
    d = ImageDraw.Draw(im)
    for n,(a,*_) in enumerate(ORBITS):
        for i in range(800):
            x,y = position(a, i*tau/800)
            bright = .66+.28*cos(i*tau/800+1.2)+.05*(n%2)
            d.point((round(120+x),round(112+y)),rgb(v*bright for v in (102,167,221)))
    return im


def belt():
    im = Image.new("RGBA",(154,140))
    d = ImageDraw.Draw(im)
    rng = random.Random(84)
    for i in range(143):
        a = rng.uniform(0,tau)
        x,y = position(rng.uniform(70,78),a)
        tone = rng.choice(["#9c858c","#ffdcaf","#66a4c2"])
        d.point((77+x,70+y),tone)
        if i%17==0:
            d.point((78+x,70+y),tone)
    return im


def asset(w, h, draw):
    im = Image.new("RGBA",(w,h))
    draw(ImageDraw.Draw(im))
    return im


def bracket(n):
    def draw(d):
        for x in (0,n-1):
            for y in (0,n-1):
                d.line((x, y+(4 if not y else -4), x,y, x+(4 if not x else -4),y), "#9ffff3")
    return asset(n,n,draw)


def comet():
    def draw(d):
        for i in range(43):
            v = 1-i/43
            col = rgb(q+k*v for q,k in zip((56,105,181),(135,145,74)))
            d.point((i,16-round(i*.33)),col)
            if i < 31:
                d.point((i,16-round(i*.19)),col)
            if i < 12:
                d.line((i,15-round(i*.33),i,17-round(i*.19)),col)
        d.ellipse((0,14,5,18),"#e3ffff")
        d.line((2,12,2,20),"#a3f2ff")
    return asset(44,21,draw)


def orbit(i, satellite=0):
    a,start,seconds,_ = ORBITS[i]
    keys = []
    for j in range(16):
        f = j/15
        angle = tau*(start/256+f)
        # 基础正余弦保证速度连续，FX01 叠加轨道倾角。卫星单独使用基础运动绕行。
        x,y = position(a,angle) if satellite else (.37*a*sin(angle),-.5*a*cos(angle))
        keys.append({"atMs":round(f*seconds*1000),"dx":round(x),"dy":round(y)})
    if satellite:
        return dict(keyframes=keys, playback="loop", motion=1, phase=0 if satellite>0 else 128,
                    dx=abs(satellite),dy=abs(satellite)//2,periodMs=4250 if i==2 else 6800)
    return dict(keyframes=keys, playback="loop", motion=1, phase=(start+64)%256,
                dx=round(a*C),dy=-round(a*.74*C),periodMs=seconds*1000)


class Atlas:
    def __init__(self):
        self.image = Image.new("RGBA",(512,512))
        self.sprites = []
        self.x = self.y = self.row = 0

    def tile(self,im):
        w,h = im.size
        if self.x+w>512:
            self.x=0
            self.y+=self.row
            self.row=0
        if self.y+h>512:
            raise ValueError("图集空间不足")
        self.image.paste(im,(self.x,self.y))
        tile=dict(sx=self.x,sy=self.y,w=w,h=h)
        self.row=max(self.row,h)
        self.x+=w
        return tile

    def put(self,tile,x=120,y=119,**params):
        self.sprites.append(dict(**tile,x=x-tile["w"]//2,y=y-tile["h"]//2,**params))


def pulse(time,lo,hi):
    return dict(playback="pingpong",keyframes=[dict(atMs=0,alpha=lo),dict(atMs=time,alpha=hi)])

def badge(index):
    # 独立点阵字形，避免系统字体差异。序号按距日顺序显示。
    glyph = {"A":"25755","C":"34443","E":"74647","H":"55755","I":"72227","J":"11152",
             "M":"57755","N":"57775","P":"65644","R":"65655","S":"34216","T":"72222",
             "U":"55557","V":"55552","Y":"55222","1":"26227","2":"71647","3":"71617",
             "4":"55711","5":"74617","6":"34757","7":"71244","8":"75757"," ":"00000"}
    text = str(index+1)+" "+["MERCURY","VENUS","EARTH","MARS","JUPITER","SATURN","URANUS","NEPTUNE"][index]
    pic = Image.new("RGBA",(65,45))
    d = ImageDraw.Draw(pic)
    d.rounded_rectangle((0,0,64,44),radius=5,fill="#060f27",outline="#33718d")
    for i,ch in enumerate(text):
        for y,row in enumerate(glyph[ch]):
            for x in range(3):
                if int(row)&(4>>x):
                    d.point((6+i*5+x,5+y), "#c5faff")
    d.line((7,13,56,13),"#274568")
    planet_pic=planet(index,13)
    pic.alpha_composite(planet_pic,(32-planet_pic.width//2,28-planet_pic.height//2))
    return pic


def compose():
    atlas = Atlas()
    tile,put = atlas.tile,atlas.put
    put(tile(tracks()),element=8,**pulse(7300,100,136))
    put(tile(belt()),element=12,**pulse(5720,84,143))
    # 在太阳背后绘制射线、动态日珥及充能爆发。
    flares = tile(asset(45,45,lambda d:d.ellipse((3,3,41,41),"#ffb735")))
    put(flares,**pulse(1600,26,108))
    dot = tile(asset(2,2,lambda d:d.rectangle((0,0,1,1),"#fff1a8")))
    cyan = tile(asset(3,3,lambda d:d.line((0,1,2,1),"#8affff")))
    put(dot,particles=dict(count=19,lifeMs=1280,seed=28,jitterX=24,jitterY=24,fadeMs=900))
    put(dot,op=3,particles=dict(count=19,lifeMs=1800,seed=502,mode="burst",jitterX=69,jitterY=69,fadeMs=1400))
    put(tile(planet(-1,17)))
    for i,(a,start,seconds,r) in enumerate(ORBITS):
        put(tile(planet(i,r)),element=i,**orbit(i))
    moon=tile(planet(0,2))
    for i,offset in ((2,13),(4,18),(4,-22)):
        put(moon,element=i,**orbit(i,offset))
    twinkle=tile(asset(7,7,lambda d: (d.line((3,0,3,6),"#89e6ff"),d.line((0,3,6,3),"#89e6ff"),
                                     d.point((3,3),"white"))))
    for i,(x,y) in enumerate([(26,42),(198,197),(222,14),(151,159),(73,19),(40,203),(197,72)]):
        put(twinkle,x,y,element=9,**pulse(930+i*391,4,173))

    # 彗星和流星雨的尾迹。行星上方专留一条平缓扫过的长弧。
    tail = tile(comet())
    put(tail,element=10,variable=7,lo=1,hi=7,keyframes=[
        dict(atMs=0,dx=111,dy=-85,alpha=145),dict(atMs=3200,dx=1,dy=-60,alpha=200),
        dict(atMs=6000,dx=-100,dy=-23,alpha=175),dict(atMs=6950,dx=-146,dy=-4,alpha=90)],playback="loop")
    streak=tile(asset(15,8,lambda d:[d.point((i,7-i//2),rgb(c*(1-i/15) for c in (181,221,255)))
                                    for i in range(15)]))
    put(streak,179,-10,variable=8,lo=1,element=10,
        particles=dict(count=30,lifeMs=2450,spreadX=210,spreadY=38,seed=71,
                       vx=-190,vy=103,jitterX=24,jitterY=8,fadeMs=840))

    # 飞行器展开太阳翼，探针激活时持续发出青色微粒。
    def probe(d):
        for x in (0,11):
            d.rectangle((x,4,x+5,8),"#1350b3","#85bfff")
            d.line((x+3,4,x+3,8),"#659fff")
        d.rectangle((6,3,10,9),"#ffc260","#ffe1b8")
        d.line((8,0,8,2),"#ffffff")
        d.line((5,0,8,2,11,0),"#fff7d8")
        d.rectangle((7,10,9,10),"#8bfeff")
    craft=tile(asset(17,12,probe))
    flight = dict(motion=1,dx=72,dy=52,periodMs=7800,variable=5,lo=1,element=11)
    put(cyan,**flight,particles=dict(count=15,lifeMs=840,fadeMs=820,jitterX=4,jitterY=3))
    put(craft,**flight)

    # 八种动作反馈与剩余能量、观测数量分别显示。
    wave=tile(asset(56,56,lambda d:d.ellipse((1,1,54,54),outline="#fff6a4")))
    put(wave,op=3,**pulse(560,4,175))
    for i in range(8):
        n=49 if i==5 else 2*ORBITS[i][3]+11
        put(tile(bracket(n)),element=i,variable=11,lo=i+1,hi=i+1,**orbit(i))
        put(tile(badge(i)),38,29,variable=11,lo=i+1,hi=i+1)

    line = tile(asset(122,3,lambda d:d.line((0,1,121,1),"#74fffb")))
    put(line,120,35,op=2,motion=5,dy=169,keyframes=[dict(atMs=0,alpha=0),
         dict(atMs=400,alpha=190),dict(atMs=1800,alpha=200),dict(atMs=2300,alpha=0)])
    put(cyan,120,229,op=7,particles=dict(count=20,lifeMs=2300,spreadX=95,
                                        jitterX=10,vy=-90,jitterY=29,fadeMs=870))
    for action in (0,1):
        put(twinkle,12 if action==0 else 211,62,op=action,motion=5,dx=16 if action else -10,
            **pulse(600,15,230))
    put(twinkle,120,119,op=4,motion=5,dx=89,dy=-63,**pulse(310,20,255))
    put(tail,275,4,op=5,element=10,motion=5,dx=-340,dy=125,**pulse(2250,128,228))
    put(twinkle,255,10,op=5,element=10,motion=5,dx=-340,dy=125)
    put(cyan,255,10,op=5,element=10,motion=5,dx=-340,dy=125,
        particles=dict(count=8,lifeMs=844,seed=311,jitterX=7,jitterY=8,fadeMs=820))
    put(dot,190,-10,op=6,element=10,particles=dict(count=12,lifeMs=2020,spreadX=135,
                                                   seed=437,vx=-122,vy=112,fadeMs=400))
    # 底栏仅在巡星仪画风显示。五段太阳电池与八个样本位。
    def bar(d):
        d.rounded_rectangle((0,0,30,7),1,outline="#6087a3")
        d.line((31,2,31,5),"#acc6ce")
        for i in range(8):
            d.ellipse((139+i*11,1,144+i*11,6),outline="#6890ac")
    put(tile(asset(222,8,bar)),120,230,styleMask=1)
    cell=tile(asset(4,4,lambda d:d.rectangle((0,0,3,3),"#ffcf65")))
    for i in range(5):
        put(cell,14+5*i,230,variable=0,lo=1+i*20,styleMask=1)
    done=tile(asset(6,6,lambda d:d.ellipse((0,0,5,5),"#79fff1")))
    for i in range(8):
        put(done,151+i*11,230,variable=1,lo=i+1,styleMask=1)
    mark=tile(asset(5,5,lambda d:d.polygon([(2,0),(4,2),(2,4),(0,2)],"#ffdc85")))
    put(mark,120,230,variable=1,lo=8,**pulse(410,60,255))
    put(twinkle,47,230,variable=7,lo=1,**pulse(640,60,255))
    put(dot,54,230,variable=8,lo=1,**pulse(440,50,255))
    put(twinkle,23,230,variable=0,hi=11,**pulse(190,75,235))
    return atlas


def build(out, export=None):
    atlas=compose()
    scene=dict(backgrounds=["蓝鲸星海","蔷薇星云"],styles=["巡星仪","观景"],
               elements=TITLES+["轨道","闪星","彗星与流星","探针","小行星带"],
               actions=["上一颗","下一颗","光谱扫描","太阳充能","发射探针","呼唤彗星","流星雨","回传星图"],
               labels=["能量","已测行星","完整星图"],clickOp=255,autoMask=0,
               initial=[80,0,0,3,0,0,0,0,0,22,0,0],sprites=atlas.sprites)
    meta=dict(api=3,id="studio.solar",name="赛博太阳系",version="1.0.0",renderer="scene",
              width=240,height=240,elements=(1<<len(scene["elements"]))-1,
              durations="1700,1700,2300,2150,2800,4800,4100,3100")
    images=[sky(0),sky(1)]
    script=(HERE/"main.lua").read_bytes()
    payload=scene_pack.build(meta,scene,images,atlas.image,script)
    if len(payload)>165*1024:
        raise ValueError("太阳系超过 165 KiB")
    if export:
        (export/"scenes").mkdir(exist_ok=True,parents=True)
        for filename,data in (("scene.json",scene),("manifest.json",meta)):
            (export/filename).write_bytes((json.dumps(data,ensure_ascii=False,indent=2)+"\n").encode())
        for i,im in enumerate(images):
            im.save(export/"scenes"/f"{i}.png")
        atlas.image.save(export/"atlas.png")
        (export/"main.lua").write_bytes(script)
        if scene_pack.pack(export)!=payload:
            raise ValueError("导出目录与本次构建不一致，请检查是否有旧附件")
    out.parent.mkdir(exist_ok=True,parents=True)
    out.write_bytes(payload)
    print(out,len(payload),"B",len(scene["sprites"]),"sprites",len(scene_pack.scene_bin(scene)),"B SCN3")


if __name__=="__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--out",type=Path,default=ROOT/"packages/themes/solar.zip")
    cli.add_argument("--export",type=Path,help="导出可重新打包的场景源码")
    args=cli.parse_args()
    build(args.out,args.export)
