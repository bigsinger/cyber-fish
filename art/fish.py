"""Generate the aquarium's shaded RGBA sprites with Pillow and NumPy.
Run with Python 3: python art/fish.py. Coordinates are in percent of body
length from left (caudal fin) to right (snout), measured at the lateral line.
"""
import math
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

S = 5  # oversampling
root = Path(__file__).resolve().parents[1]

def start(h):
    global img, X, Y, clip, H
    H = h
    img = Image.new("RGBA", (100*S, H*S))
    X, Y = np.meshgrid((np.arange(100*S, dtype=np.float32)+.5)/S,
                       (np.arange(H*S, dtype=np.float32)+.5)/S - H/2)
    clip = None

def col(c):
    if isinstance(c,str):
        return np.array(list(bytes.fromhex(c)), dtype=np.float32)
    return c

def lerp(a,b,f):
    t = np.clip(f,0,1)
    if isinstance(t,np.ndarray):
        t = t[:,:,None]
    return col(a)*(1-t) + col(b)*t

def grad(y, stops):
    return np.stack([np.interp(y, [s[0] for s in stops],
        [col(s[1])[i] for s in stops]) for i in range(3)], axis=2)

def curve(p):
    pts=[p[0:2]]
    i=2
    while i<len(p):
        if p[i]=='L':
            pts.append(p[i+1:i+3])
            i+=3
        else:
            x,y=pts[-1]
            x1,y1,x2,y2,x3,y3=p[i:i+6]
            i+=6
            for j in range(1,25):
                s=j/24
                z=1-s
                pts.append((x*z**3+3*x1*z*z*s+3*x2*z*s*s+x3*s**3,
                            y*z**3+3*y1*z*z*s+3*y2*z*s*s+y3*s**3))
    return pts

def mask(p, w=0):
    m=Image.new("L",img.size)
    d=ImageDraw.Draw(m)
    pts=[(round(x*S),round((y+H*.5)*S)) for x,y in curve(p)]
    if w: d.line(pts,255,width=max(1,int(w*S+.5)),joint="curve")
    else: d.polygon(pts,255)
    return m

def paint(m,c,a=1):
    if isinstance(c,str):
        lay=Image.new("RGBA",img.size,'#'+c)
    else:
        lay=Image.fromarray(np.clip(c,0,255).astype(np.uint8)).convert("RGBA")
    alpha=np.asarray(m)*a
    if clip is not None:
        alpha=np.minimum(alpha,np.asarray(clip))
    lay.putalpha(Image.fromarray(np.clip(alpha,0,255).astype(np.uint8)))
    img.alpha_composite(lay)

def shape(p,c,a=1): paint(mask(p),c,a)
def line(p,w,c,a=1): paint(mask(p,w),c,a)
def oval(x,y,r,h,c,a=1):
    m=Image.new("L",img.size)
    ImageDraw.Draw(m).ellipse(((x-r)*S,(y-h+H*.5)*S,(x+r)*S,(y+h+H*.5)*S),255)
    paint(m,c,a)

def glow(x,y,r,h,c,a=1):
    paint(Image.new('L',img.size,255),c,np.exp(-((X-x)/r)**2-((Y-y)/h)**2)*a)

def fan(root, edge, c1,c2,c3, opacity=.9, n=9, w=.55, bend=0):
    # Fins have coloured leading rays and semi-transparent webs.
    global clip
    x,y=root
    path=[x,y,'L']+edge
    old=clip
    clip=mask(path)
    rim=curve(edge)
    r2=max((px-x)**2+(py-y)**2 for px,py in rim)
    r=np.sqrt(((X-x)**2+(Y-y)**2)/r2)
    ink=grad(r,[(0,c1),(.48,c2),(.94,c3)])
    paint(clip,ink,opacity*(1-r*.51))
    for i in range(n+1):
        a,b=rim[round(i*(len(rim)-1)/n)]
        p=[x,y,x*.65+a*.35,y*.65+b*.35+bend,x*.3+a*.7,y*.3+b*.7+bend,a,b]
        line(p,w*1.65,c1,.38)
        line(p,w,c3,.7 if 0<i<n else .9)
    line(edge,w,c3,.72)
    clip=old

def hide(p,c):
    global clip
    clip=mask(p)
    paint(clip,c)
def show():
    global clip
    clip=None

def scales(x,y,w,h,step=3.0,power=.65):
    m=Image.new('L',img.size)
    d=ImageDraw.Draw(m)
    rng=np.random.default_rng(13)
    for j in range(-int(h/step),int(h/step)+1):
        for i in range(-int(w/step),int(w/step)+1):
            ax=x+(i+.5*(j&1))*step
            ay=y+j*step*.95+.002*(ax-x)*(ax-x)
            if ((ax-x)/w)**2+((ay-y)/h)**2>1: continue
            a=round(100+rng.random()*150)
            r=step*.62
            d.arc(((ax-r)*S,(ay-r+H*.5)*S,(ax+r)*S,(ay+r+H*.5)*S),
                  130,240,fill=a,width=2)
    paint(m,'fff6b4',power*.9)
    paint(m.transform(m.size,Image.Transform.AFFINE,(1,0,0,0,1,-2)),'34153e',power*.33)

def eye(x,y,r,ring):
    oval(x,y,r*1.12,r*1.08,'190f24',.77)
    oval(x,y,r,r,grad(Y,[(y-r,'ffffff'),(y-r*.4,ring),(y,'814924'),(y+r,ring)]))
    oval(x+.1*r,y,r*.72,r*.76,'0c1021')
    oval(x+.22*r,y-.38*r,.23*r,.23*r,'ffffff')
    oval(x-.32*r,y+.37*r,.13*r,.13*r,'88c7ff',.7)

def gold():
    start(60)
    # Split double veil, raised dorsal, paired pelvic fans.
    fan((34,1),[33,-3,26,-7,16,-14,3,-12,13,-11,18,-3,27,1,
                  16,4,15,12,5,15,13,17,25,13,32,3],
        'd5370a','ff4712','ffe998',.9,22,.64)
    fan((34,0),[33,-3,24,-6,22,-26,1,-22,15,-19,7,-8,29,0,
                 19,6,12,20,1,21,22,25,28,12,33,2],
        'da2409','ff5911','ffee88',.96,29,.72)
    line([33,-3,24,-6,22,-26,1,-22],1.12,'ffde7c')
    line([33,2,28,12,22,25,1,21],.93,'ffc350')
    line([34,0,19,1,15,-17,2,-21],.88,'fe8a0c',.86)
    line([34,0,23,7,11,20,1,21],.93,'ffdc8d')
    fan((65,-10),[36,-4,49,-12,41,-21,48,-25,56,-30,66,-21,72,-12],
        'ac2607','ff5700','ffde6b',.99,11,.60)
    line([71,-12,65,-23,58,-28,49,-25],1.06,'fff3af',.86)
    fan((49,9),[32,14,34,15,37,20,41,20,48,20,51,14,54,12],
        'c0220a','ff5d05','ffd452',.97,8)
    fan((62,13),[50,26,58,26,66,20,68,13],
        'd84613','fe7626','ffd55c',.98,8)
    b=[99,1,97,-4,97,-7,89,-11,82,-14,71,-19,60,-18,
       49,-18,45,-10,38,-6,33,-4,30,-4,27,-5,30,-2,30,2,27,5,
       35,2,39,6,44,10,56,20,73,20,83,14,90,10,96,6,97,4,'L',99,3]
    y=Y-(X-64)**2*.002
    hide(b,grad(y,[(-20,'a43411'),(-16,'e44905'),(-12,'ff7810'),(-7,'ffb623'),
              (-4,'ff9212'),(3,'ff5304'),(8,'f03d00'),(13,'ff7621'),(17,'ffd273'),(20,'be4e19')]))
    glow(61,-9,16,4,'fff675',.56)
    glow(88,-3,8,9,'ffb836',.62)
    glow(72,13,16,4,'ffdb8e',.77)
    glow(41,3,10,5,'b61703',.62)
    scales(58,-1,22,17,3.3,.63)
    line([81,-10,73,-7,73,8,84,10],1.3,'a82001',.73)
    line([80,-10,72,-7,72,9,84,11],.8,'ffde75',.88)
    line([75,-12,64,-16,56,-15,50,-11],.9,'fff9b4',.87)
    glow(84,3,4,3,'ff4310',.8)
    line([94,2,96,2,97,2,99,1],.77,'871d14')
    line([94,3,96,4,98,3,99,2],.8,'ffce77')
    show()
    eye(87,-4,3.35,'ffdf68')

def angel():
    start(112)
    fan((28,1),[26,-4,17,-6,13,-11,1,-16,6,-8,2,-2,5,1,
             3,7,7,11,1,17,15,13,18,6,25,4],
        '31416e','9accd7','eeeecc',.84,25,.62)
    # Flowing dorsal and anal fins, pairs of long pelvic filaments.
    fan((61,-15),[29,-4,42,-16,43,-40,32,-55,52,-51,63,-34,73,-19],
        '202038','657588','ffffdd',.86,17,.65,-1.4)
    line([72,-16,61,-34,53,-51,32,-55],1.7,'141925')
    line([71,-18,61,-35,53,-51,32,-55],.7,'ffca46')
    fan((62,15),[31,5,43,19,40,38,29,53,46,47,62,32,72,18],
        '0c132f','435889','ddf7ff',.87,17,.63,1.5)
    line([72,17,62,33,46,47,29,53],1.5,'151c3c')
    line([70,18,59,34,43,49,29,53],.7,'fffef6',.83)
    line([72,17,73,35,43,46,51,55],1.1,'adf2ff',.8)
    b=[99,1,94,-5,89,-8,88,-10,85,-13,82,-13,79,-15,
       73,-20,66,-28,59,-27,50,-26,47,-18,41,-13,
       32,-4,29,-4,22,-4,24,-2,24,1,22,4,
       28,3,33,6,43,13,54,22,55,28,66,25,79,22,94,6,99,4]
    y=Y+.005*(X-61)**2
    hide(b,grad(y,[(-26,'293756'),(-16,'83adc0'),(-7,'fcfbff'),(-2,'b9deeb'),
                   (7,'83aaba'),(13,'d4eeef'),(21,'698caa'),(29,'171d47')]))
    glow(83,-7,15,26,'ffc504',.98)
    glow(73,-18,22,9,'ff9605',.94)
    glow(66,5,14,17,'fff7bd',.62)
    glow(50,4,16,7,'20c8e2',.47)
    shade=grad(Y,[(-26,'09091e'),(-8,'213044'),(1,'0c1020'),(16,'0c1030'),(24,'151936')])
    shape([25,-9,29,0,27,6,26,8,'L',31,8,33,3,35,-2,32,-9],shade)
    shape([40,-26,43,-5,45,6,39,17,'L',47,19,55,4,53,-15,53,-26],shade)
    shape([53,-30,64,-18,64,6,53,30,'L',64,31,74,12,73,-17,63,-30],shade)
    shape([75,-23,85,-11,84,6,77,17,'L',82,15,91,8,92,-9,81,-19],shade)
    scales(58,0,24,21,2.45,.37)
    glow(79,-12,8,6,'ffcb28',.77)
    glow(55,-5,6,11,'faffff',.51)
    line([80,-9,73,-4,73,9,82,11],1,'6d4e1e',.64)
    line([80,-9,74,-4,74,9,82,11],.8,'fffdba',.74)
    line([94,2,96,3,98,2,99,2],.78,'482726')
    line([89,-9,83,-11,80,-16,75,-19],1,'fffddd')
    show()
    line([75,13,75,32,52,43,57,55],1.2,'fffde6',.97)
    line([75,14,75,28,69,31,65,36],1.65,'ffe288',.83)
    eye(87,-3,3.95,'ff961d')

def neon():
    start(38)
    fan((20,0),[20,-2,15,-6,8,-9,1,-11,'L',8,0,'L',1,11,8,9,16,6,20,2],
         '175678','399fce','94bfd8',.82,12,1.1)
    fan((58,-7),[36,-8,42,-11,43,-16,44,-18,'L',57,-12], '245769','40bccc','9ee8ff',.84,6,1.2)
    fan((46,8),[25,8,34,17,37,17,51,10],'9c2145','db2949','ff9c80',.88,7,.86)
    fan((68,8),[56,16,62,17,67,13,70,9],'125993','5887ab','e0fcff',.68,6,1)
    b=[99,0,94,-10,81,-13,70,-13,50,-14,36,-5,14,-4,'L',14,4,
       36,3,42,12,64,13,78,14,92,10,99,2]
    hide(b,grad(Y,[(-14,'0a253c'),(-8,'143262'),(-3,'154871'),(4,'689abc'),
                   (8,'e5ffea'),(11,'9ec9df'),(15,'074870')]))
    shape([10,-1,'L',67,-1,61,1,58,8,62,14,'L',11,9],
        grad(Y,[(-3,'94002a'),(0,'ff003b'),(3,'ff2923'),(8,'dd0732'),(12,'8f012d')]))
    shape([19,-3,42,-4,65,-11,88,-7,'L',86,0,62,0,33,-1,19,0],
        grad(Y,[(-8,'378cff'),(-5,'33ffff'),(-2,'07e5ff'),(1,'1dabff')]))
    line([27,-2,44,-5,64,-8,86,-5],1.4,'bcffff')
    glow(68,-6,10,4,'dbffff',.68)
    glow(66,6,11,6,'f4ffff',.73)
    show()
    eye(86,-2,5.08,'44ddff')

def koi():
    start(46)
    fan((25,0),[24,-4,14,-9,12,-15,1,-19,6,-11,8,-8,10,0,
                 6,11,5,13,2,18,13,15,18,6,24,4],
        '767783','d0e0e7','fffff3',.98,18,.64)
    fan((56,-8),[27,-5,41,-11,45,-17,52,-18,59,-18,63,-14,66,-10],
        'ab3b0f','ff861d','fff7d8',.94,15,.61)
    fan((44,9),[30,16,39,16,47,14,48,8], '747876','bcd8dc','fcfdee',.93,7,.8)
    fan((58,11),[47,21,56,21,60,17,61,12],'878a88','ffffe8','f9f3ca',.93,8,.65)
    b=[98,1,94,-8,79,-14,68,-14,49,-16,33,-4,19,-4,21,-2,21,2,19,4,
       33,4,44,13,64,14,75,15,86,10,93,8,'L',98,5]
    y=Y+((X-64)*.049)**2
    hide(b,grad(y,[(-15,'88929f'),(-10,'efefdc'),(-7,'ffffff'),(-2,'fcffe5'),
                   (4,'ece9d6'),(10,'98adb6'),(14,'e4e6cd')]))
    vermilion=grad(y,[(-16,'8a250e'),(-11,'f34103'),(-6,'ff5e0f'),(0,'f82705'),(9,'b41005')])
    shape([77,-14,79,-8,75,-3,80,-2,83,1,90,1,95,-4,'L',90,-16],vermilion)
    shape([51,-17,49,-8,58,-8,54,-3,55,4,60,1,63,4,
           72,4,71,-5,68,-8,'L',73,-18],vermilion)
    shape([27,-11,29,-2,30,3,35,4,41,6,39,0,44,0,48,-1,43,-6,42,-13],vermilion)
    shape([46,2,38,1,41,9,47,8,52,7,52,2,46,2],'fa4602')
    scales(54,-.5,20,12,2.95,.56)
    line([79,-7,73,-1,74,5,80,9],.87,'675658',.67)
    line([78,-8,72,-1,73,6,79,9],1,'fffff9',.97)
    line([93,4,94,5,96,5,98,4],.8,'683111')
    glow(58,-8,11,3,'ffffee',.43)
    show()
    line([96,4,98,6,97,9,99,9],.66,'ffefca')
    eye(85,-2,2.92,'fbe8a3')

def tang():
    start(68)
    fan((23,0),[21,-5,13,-10,7,-18,1,-18,5,-8,7,-4,6,0,
                 7,6,5,8,1,18,7,18,13,10,21,5],
        'ee8500','ffe400','fff987',.99,16,.69)
    line([21,-5,13,-10,7,-18,1,-18],1.7,'0c1542')
    line([21,5,13,10,7,18,1,18],1.7,'0c1542')
    fan((57,-16),[24,-5,24,-20,44,-34,62,-29,78,-25,80,-18,84,-12],
        '051854','1750ba','83c6ed',.96,21,.78)
    fan((52,15),[24,5,27,19,36,28,49,28,59,28,68,23,71,17],
        '12114d','1739ab','488eff',.97,17,.71)
    b=[99,4,91,-10,81,-24,59,-25,40,-26,33,-7,17,-5,'L',17,5,
       29,6,36,22,54,23,78,24,91,11,99,7]
    hide(b,grad(Y,[(-26,'051d8a'),(-18,'138aff'),(-10,'07bbff'),(-5,'2072fb'),
             (5,'214eea'),(12,'1436b7'),(18,'5285fc'),(25,'12399b')]))
    shape([15,6,32,4,40,-15,56,-14,71,-13,69,-3,82,-4,
           75,-11,65,-19,54,-19,35,-18,28,-7,16,-4], '020d2c')
    shape([16,4,34,1,36,3,47,2,65,1,67,-5,61,-12,
           69,-10,71,-4,81,-3,69,-2,68,9,53,10,36,10,29,4,16,6], '020d2c')
    shape([15,5,'L',28,0,'L',15,-5],'ffda05')
    glow(63,-19,11,5,'8bffff',.50)
    glow(86,2,7,8,'0fcfff',.52)
    glow(70,18,20,5,'8dbfff',.44)
    line([76,-3,70,4,73,10,80,12],1,'112b69',.63)
    line([91,6,94,7,97,6,99,5],1.3,'15102b')
    show()
    eye(84,-4,3.53,'76d4f3')

def fin0():
    start(60)
    fan((76,4),[54,11,56,18,66,18,73,11],
        'c73307','ff7914','ffee92',.95,10,.62,1.7)
    line([76,4,68,3,64,10,54,11],.92,'fff292',.9)

def fin1():
    start(60)
    fan((75,3),[73,1,64,0,57,8,51,5,51,12,61,16,72,8],
        '72652a','d0bb5d','fffede',.68,9,.51,1.4)

def fin3():
    start(60)
    fan((75,5),[75,7,69,8,64,14,56,14,60,21,68,20,73,12],
        '925b27','f3be74','fffdec',.98,11,.76,1)
    line([75,5,68,8,62,15,56,14],1.1,'ffffec',.91)

def fin4():
    start(60)
    fan((73,5),[71,4,60,9,53,13,46,10,49,15,65,19,71,11],
        '10235e','21478e','00dbfc',.9,9,.73)
    line([67,8,61,11,56,15,49,12],1.4,'ffe712')

def portrait(i):
    # The snout comes into view as the body turns through a narrow angle.
    h,r,d,c,g,b=[
        (60,12.7,17,'ff9a0a','f03e03','ffd386'),
        (112,8.3,25,'ffe151','adbfc3','eae9c8'),
        (38,8.2,12,'1cc6fe','163a71','bee0de'),
        (46,11.0,14,'fff2de','bdc7c8','e6e1d6'),
        (68,9.5,21,'0c7ffe','1721ad','739cf3')][i]
    start(h)
    for sign in (-1,1):
        x=50+r*sign*.72
        fan((x,2),[x,0,x+8*sign,2,x+12*sign,4,x+13*sign,1,
                    x+13*sign,7,x+5*sign,11,x,4],g,c,'fff6ce',.73,8,.5)
    if i==1:
        shape([49,-13,52,-35,42,-43,49,-55,'L',52,-20],'cccfd1',.72)
        shape([47,15,47,32,57,44,50,54,'L',52,20],'929aae',.87)
        line([47,17,49,32,42,44,45,55],1,'fffef0')
        line([53,17,54,35,48,46,52,51],.86,'fffde1')
    elif i!=2:
        shape([47,-8,47,-17,49,-23,49,-h*.44,'L',53,-9],c,.88)
    ink=grad(Y/d,[(-1,g),(-.6,c),(.13,c),(.58,g),(.9,b)])
    ink=lerp(ink,'243447',((X-50)/r)**2*.54)
    oval(50,0,r,d,ink)
    if i==3: oval(50,-6,6.2,6,'fb4208')
    if i==1: oval(50,-10,3.4,10,'3d3431',.7)
    glow(50,-4,r*.56,6,'ffffff',.36)
    for sign in (-1,1):
        eye(50+sign*r*.89,-3,2.8 if i!=2 else 3.4,c)
    oval(50,3.7,3.3,1.5,'54262b')
    oval(50,5,2.7,.7,b)

def emit(f,label,p,w,h):
    p=p.convert("RGBa").resize((w,h),Image.Resampling.LANCZOS)
    # Low-pass the premultiplied sprite for stable subpixel motion.
    p=Image.frombytes("RGBA", p.size, p.tobytes())
    p=p.filter(ImageFilter.GaussianBlur(.82))
    p=Image.frombytes("RGBa", p.size, p.tobytes()).convert("RGBA")
    r,g,b,a=np.asarray(p,dtype=np.uint32).transpose(2,0,1)
    n=np.where(a>=7, (a<<16)|((r&248)<<8)|((g&252)<<3)|(b>>3),0)
    f.write(f"static constexpr uint32_t {label}[] = {{\n")
    for row in n:
        f.write(",".join(("0x%06x"%x) if x else "0" for x in row)+",\n")
    f.write("};\n")
    return f"{{{label},{w},{h}}}"

def generate():
    with (root/'src'/'fishdata.h').open('w',encoding='utf-8') as f:
        f.write("// Generated by art/fish.py. Each pixel is alpha8 | RGB565.\n#pragma once\n")
        f.write("namespace aquatic {\nstruct Sprite { const uint32_t *pixels; int w,h; };\n")
        bodies,faces,fins=[],[],[]
        for i,func in enumerate([gold,angel,neon,koi,tang]):
            func()
            w=64 if i==2 else 128
            bodies.append(emit(f,f"side{i}",img,w,round(H*.01*w)))
            portrait(i)
            faces.append(emit(f,f"face{i}",img.crop((25*S,0,75*S,H*S)),64,round(H*1.28)))
        for i,func in enumerate([fin0,fin1,None,fin3,fin4]):
            if func is None:
                fins.append("{nullptr,0,0}")
                continue
            func()
            fins.append(emit(f,f"fin{i}",img.crop((46*S,29*S,78*S,52*S)),41,30))
        for name,data in [("body",bodies),("head",faces),("wing",fins)]:
            f.write("static constexpr Sprite "+name+"[]={"+",".join(data)+"};\n")
        f.write("} // namespace aquatic\n")

if __name__=='__main__':
    generate()
