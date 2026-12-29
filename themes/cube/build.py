"""生成全息投影台及可复用的三维几何描述。文件均在本地生成。"""
import argparse
import json
import math
from pathlib import Path
import random
import sys

from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / 'engine/tools'))
import scene_pack


def background(dusk):
    rng = random.Random(2831)
    im = Image.new('RGB', (240, 240))
    colors = [(8, 5, 26), (48, 24, 88), (222, 81, 109)] if dusk else [
        (1, 6, 18), (8, 21, 56), (8, 77, 99)]
    px = im.load()
    for y in range(240):
        v = min(1, y / 153)
        for x in range(240):
            glow = max(0, 1 - ((x - 120) / 144) ** 2) ** 2
            sky = [int(a + (b-a)*v + (c-b)*glow*v**6) for a, b, c in zip(*colors)]
            px[x,y] = tuple(sky)
    d = ImageDraw.Draw(im)
    for _ in range(200):
        x, y, a = rng.randrange(240), rng.randrange(145), rng.randrange(28, 154)
        d.point((x, y), (a, a, min(255, a+37)))
    # 远山和近岸剪影，底部采用单点透视格栅。
    for i, c in enumerate([(45, 25, 80), (22, 17, 54), (12, 9, 30)] if dusk else
                          [(10, 37, 63), (6, 24, 45), (3, 15, 28)]):
        for x in range(240):
            y = int(152 + i*7 - abs(x-120)*.21 + 7*math.sin(x/15+i*4)
                    + 2*math.cos(x/6-i*2) + rng.uniform(-2, 2))
            d.line((x,y,x,172),c)
    d.rectangle((0,164,239,239),(7,6,21) if dusk else (1,8,19))
    for i in range(-17,18):
        d.line((120+9*i,164,120+47*i,240),'#291432' if dusk else '#073148')
    for y in (165,168,172,178,186,198,215,239):
        d.line((0,y,239,y),'#562248' if dusk else '#09405A')
    # 环形磁悬浮底座。几个前后错开的高光带刻出厚度。
    ink = '#FF966C' if dusk else '#71F8FF'
    for dy, width, h, tone in [(9,78,13,'#03020E'),(6,73,12,'#334273'),
                               (4,73,12,'#100F2D'),(1,69,12,'#5365A2'),
                               (0,68,12,'#0E1333'),(-2,55,10,'#232F60'),
                               (-3,54,10,'#07091A')]:
        d.ellipse((120-width,197+dy-h,120+width,197+dy+h), fill=tone)
    for r in (27,45,60):
        h = round(r*.17)
        d.ellipse((120-r,194-h,120+r,194+h),outline='#904067' if dusk else '#125D85')
    for x in (61,163):
        d.line((x,213,x+16,213), ink)
    d.arc((60,184,180,204),34,133,ink)
    d.arc((60,184,180,204),220,296,ink)
    for x in (23,216):
        for y in range(48,134,6):
            d.line((x,y,x+(3 if y%24==0 else 1),y),'#765D8D' if dusk else '#237592')
    return im


def make():
    meta = dict(api=3, id="studio.cube", name="赛博旋转立方体", version="1.0.0", renderer="scene",
                width=240, height=240, elements=15, durations="1900,2000,2100,1800,2000,3200,2900,2200")
    atlas = Image.new("RGBA", (512,512))
    d = ImageDraw.Draw(atlas)
    d.ellipse((0,0,6,6), fill="#196A99")
    d.ellipse((1,1,5,5), fill="#6CDDFF")
    d.line((0,3,6,3),"white")
    d.line((3,0,3,6),"white")
    d.rectangle((10,0,11,1),"#9FDAFF")
    d.rectangle((14,0,15,3),"#FFCC7C")
    d.line((20,0,36,0),"#6BE3FF")
    d.line((26,1,30,1),"white")
    d.ellipse((0,12,119,32),outline="#91EBFF")
    layers = []
    def place(sx, sy, w, h, x, y, element, **kw):
        layers.append(dict(sx=sx,sy=sy,w=w,h=h,x=x,y=y,element=element,**kw))
    for i in range(3):
        place(0,0,7,7,117,191,1, motion=1, dx=59, dy=10, periodMs=4900, phase=i*85)
    place(10,0,2,2,120,197,2,particles=dict(count=28,lifeMs=3800,fadeMs=2400,
          spreadX=65,spreadY=6,vy=-34,jitterY=16,jitterX=6))
    for i,(x,y) in enumerate(((50,39),(201,64),(184,24),(28,114),(228,34))):
        place(0,0,7,7,x,y,3,playback="loop",keyframes=[
            dict(atMs=0,alpha=0),dict(atMs=540+i*210,alpha=255),
            dict(atMs=1620+i*460,alpha=0),dict(atMs=4500+i*620,alpha=0)])
    for i in (0,1,2,3,4,7):
        place(0,12,120,21,60,183,1,op=i,keyframes=[
            dict(atMs=0,alpha=140),dict(atMs=1250,dy=-132,alpha=0,ease="easeOut")])
    place(14,0,2,4,120,101,2,op=5,particles=dict(count=42,mode="burst",lifeMs=2700,
          jitterX=61,jitterY=56,spreadX=20,spreadY=16,gravity=10,fadeMs=1750))
    place(20,0,17,2,120,100,2,op=6,particles=dict(count=25,lifeMs=1000,
          jitterX=135,spreadY=65,fadeMs=820))
    # 镜头在正 Z 方向。正面沿屏幕顺时针绕行，点序同时决定遮挡。
    mesh = dict(x=120, y=102, element=0,
        vertices=[[x*44,y*44,z*44] for z in (1,-1) for x,y in ((-1,-1),(1,-1),(1,1),(-1,1))],
        faces=[[0,1,2,3],[7,6,5,4],[1,5,6,2],[4,0,3,7],[4,5,1,0],[3,2,6,7]],
        colors=[
            ["#00DDF5","#9F52FF","#176CF9","#4257ED","#50FBDE","#E148FD","#AEFFFF"],
            ["#FF7A19","#C14648","#E33D23","#D74729","#FFDB76","#F49127","#FFF4B0"],
            ["#CE7BFF","#5451CF","#FA4CB9","#823AF2","#5CC6FF","#6940EB","#FFE8FF"]])
    scene = dict(backgrounds=["极夜山谷","暮色霓虹","纯黑"],styles=["冰蓝","琥珀","紫晶"],
        elements=["晶体","光环","微粒","星芒"],actions=["变速","反转","换轴","变焦","材质","解构","翻滚","归位"],
        labels=["转速","轴向","缩放"],sprites=layers,mesh=mesh,clickOp=255,autoMask=32,
        initial=[17,1,100,235,30,4,134,145,130,100,156,3])
    return meta, scene, [background(False),background(True),Image.new('RGB',(240,240))], atlas


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--out', type=Path, default=ROOT/'packages/themes/cube.zip')
    ap.add_argument('--export', type=Path)
    args = ap.parse_args()
    meta, scene, backgrounds, atlas = make()
    lua = (HERE/'main.lua').read_bytes()
    content = scene_pack.build(meta, scene, backgrounds, atlas, lua)
    args.out.parent.mkdir(exist_ok=True, parents=True)
    args.out.write_bytes(content)
    if args.export:
        folder=args.export
        (folder/'scenes').mkdir(parents=True,exist_ok=True)
        for name,value in [('manifest',meta),('scene',scene)]:
            (folder/(name+'.json')).write_bytes((json.dumps(value, ensure_ascii=False, indent=2)+'\n').encode())
        (folder/'main.lua').write_bytes(lua)
        for i,b in enumerate(backgrounds):
            b.save(folder/'scenes'/f'{i}.png')
        atlas.save(folder/'atlas.png')
    print(args.out,len(content),"B")
