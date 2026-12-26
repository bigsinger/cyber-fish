"""用 Pillow 绘制四个 240 × 240 的独立鱼缸背景，无需联网、外部字体或素材。"""
from argparse import ArgumentParser
from functools import lru_cache
from io import BytesIO
from math import sin, cos, pi, exp, sqrt
from pathlib import Path
from random import Random

from PIL import Image, ImageChops, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parents[1]
S = 4
N = 240 * S
rand = Random()
u, pick = rand.uniform, rand.choice


@lru_cache(None)
def rgb(code):
    return tuple(bytes.fromhex(code)) if isinstance(code, str) else code


def tone(c, d, t):
    return tuple(max(0, min(255, round(v+(w-v)*t))) for v, w in zip(rgb(c), rgb(d)))


def poly(points, c, a=255):
    brush.polygon([(round(S*x), round(S*y)) for x, y in points], rgb(c)+(a,))


def dot(x, y, w, c, h=None, a=255):
    if h is None:
        h = w
    brush.ellipse([(x-w)*S, (y-h)*S, (x+w)*S, (y+h)*S], rgb(c)+(a,))


def line(points, w, c, a=255):
    brush.line([(round(S*x), round(S*y)) for x, y in points], rgb(c)+(a,),
               width=max(1, round(w*S)), joint='curve')


def quad(x, y, cx, cy, ex, ey, n=12):
    return [(x*(1-t)**2+2*cx*t*(1-t)+ex*t*t, y*(1-t)**2+2*cy*t*(1-t)+ey*t*t)
            for t in (i/n for i in range(n+1))]


def leaf(path, w, c, edge, vein, a=255):
    # 横向渐窄的带状叶，两面色差形成转折。
    l, r = [], []
    for i, (x, y) in enumerate(path):
        p, q = path[max(i-1, 0)], path[min(i+1, len(path)-1)]
        dx, dy = q[1]-p[1], p[0]-q[0]
        s = w*(.025+sin(pi*i/(len(path)-1)))**.8/max(.01, sqrt(dx*dx+dy*dy))
        l.append((x+dx*s, y+dy*s))
        r.append((x-dx*s, y-dy*s))
    poly(l+path[::-1], c, a)
    poly(r+path[::-1], edge, a)
    if vein:
        line(path, max(.3, w*.15), vein, int(.76*a))


def gradient(kind, stops):
    global image, brush
    base = Image.new('RGB', (240, 240))
    pixels = []
    for y in range(240):
        (y0, c0), (y1, c1) = next((p, q) for p, q in zip(stops, stops[1:]) if p[0] <= y <= q[0])
        color = tone(c0, c1, (y-y0)/(y1-y0))
        for x in range(240):
            t = (x-120)/120
            if kind == 'abyss':
                k = exp(-((y-178)/93)**2-((x-108)/128)**2)
                pix = tone(color, '0a5564', .44*k)
            else:
                g = kind == 'garden'
                # 斜向散射，表盘上方弱化亮度，留出时钟。
                rx = (x-99+.22*y)/(1+y*.0028)
                beams = sum(i*exp(-((rx-dx)/w)**2) for i, dx, w in
                            ((.12,-54,12),(.13,-31,5),(.21,1,15),(.12,25,4),(.07,34,7),(.10,54,12)))
                beams += .027*(1+sin(rx*.55+sin(rx*.23)))**2
                light = (beams+.16*exp(-(rx/78)**2))*max(0, 1-y/221)
                if not g:
                    light *= min(.78, .10+y/97)
                pix = tone(color, 'e7ffb9' if g else 'd1fffd', light)
            pixels.append(tone(pix, '002326' if kind == 'garden' else '000725', .35*t*t))
    base.putdata(pixels)
    image = base.resize((N, N), Image.Resampling.BICUBIC)
    brush = ImageDraw.Draw(image, 'RGBA')


def surface(green):
    for _ in range(270):
        x, y = u(-25, 238), 14*rand.random()**2.4
        w = u(3, 31)/(1+y*.125)
        c = pick(['cffff1', 'ecfff5', 'ffffff', '00524f' if green else '003778'])
        line(quad(x,y,x+w*.5,y+u(-1.7,1.7),x+w,y+u(-.7,.7),6),
             u(.3,1.1), c, int(u(43,137) * (1 if green else .73) * (1-y/18)))


def motes(n, light):
    for _ in range(n):
        x, y = u(0,240), u(10,221)
        dot(x, y, u(.25,.82), light, a=int(u(32,144)))


def pebbles(x, y, w, h, palette):
    c = rgb(pick(palette))
    hi, lo = tone(c, 'fee6a2', .36), tone(c, '001428', .67)
    dot(x, y+h*.76, w*1.29, '061222', h*.51, 72)
    dot(x, y, w, lo, h)
    dot(x-w*.05, y-h*.2, w*.93, c, h*.78)
    dot(x-w*.26, y-h*.61, w*.42, hi, h*.24)


def spark(x, y, r, c):
    for i in (1,0):
        line([(x-r*i,y-r*(1-i)),(x+r*i,y+r*(1-i))], .54, c, 130)
    dot(x,y,.63,c)


def bubbles(x, y, n, c):
    for j in range(n):
        xx = x+u(-4,4)
        r = u(.9,2.5)
        brush.ellipse([(xx-r)*S,(y-r)*S,(xx+r)*S,(y+r)*S],outline=rgb(c)+(113,),width=2)
        dot(xx-r*.41,y-r*.59,.52,'ffffff',a=220)
        y -= u(4,10)


def starfish(x, y, r, c, tip):
    dots = []
    for i in range(5):
        a = pi*2*i/5-.93
        d = r*u(.85,1.15)
        pts = [(x+d*t*cos(a+t*.3), y+.76*d*t*sin(a+t*.3)) for t in [0,.23,.5,.78,1]]
        for j in range(4):
            line(pts[j:j+2], r*(.53-.125*j),c)
            dots.append(pts[j])
    for xx, yy in dots:
        dot(xx, yy-.55, r*.054, tip)


def tuft(x, y, size, colors, n):
    for _ in range(n):
        h = u(.35,1.15)*size
        dx = h*u(-.55,.55)
        path = quad(x+u(-3,3),y,x-dx*.23,y-h*.84,x+dx,y-h)
        c = pick(colors)
        leaf(path,u(.047,.12)*h,c,tone(c,'001839',.30),tone(c,'d5ffc1',.24))


def grass(x, y, height, colors, count):
    for _ in range(count):
        h, xs = height*u(.4,1), x+u(-11,11)
        dx, phase, drift = u(-.3,.3), u(-pi,pi), u(4,14)
        wave = [(xs+t*dx*h+drift*sin(t*5+phase),y-h*t) for t in (i/32 for i in range(33))]
        c = pick(colors)
        leaf(wave, u(1.5,4.3), c, tone(c,'001e29',.42),tone(c,'e2ff96',.36))


def ludwigia(x, y, h, dx, colors):
    bend = u(2,6)
    path = [(x+dx*t+bend*sin(t*6),y-t*h) for t in (i/14 for i in range(15))]
    line(path, 1.25, colors[0])
    for j, (px, py) in enumerate(path[1:]):
        for d in [-1,1]:
            w = u(.68,1.25)*(12-.43*j)
            ex, ey = px+d*w, py-w*u(.35,1.05)
            c = pick(colors)
            leaf(quad(px,py,ex,py-w*.27,ex,ey,8),w*.31,c,tone(c,'00382b',.3),tone(c,'ffee82',.62))


def garden():
    rand.seed(617)
    gradient('garden', [(0,'559e83'),(18,'68bc93'),(72,'37957f'),(128,'166d68'),
                        (180,'174b48'),(239,'061d22')])
    surface(True)
    for _ in range(35):
        x, y = u(0,240), u(10,175)
        dot(x,y,u(2.3,11),'e3ffb6',a=int(u(4,22)))
    for x in range(-3,252,9):
        r = abs(x-120)/120
        grass(x,188,20+r**2*u(92,145),['226e59','196651','2c7d61','298467'],5)
    for x in range(-4,251,17):
        grass(x,202,26+abs(x-120)**2*.006,['165941','14503a','0c4939'],4)
    for x in [23,215,228]:
        grass(x,202,u(125,176),['32883a','457d26','216f43','7cab2d'],7)
    for x in [191,222,242]:
        ludwigia(x,185,u(66,115),u(-24,10),['d08e34','abc03a','76ae39','ae5735','d97636'])
    # 中景河床，层叠沉木与附生植物。
    for _ in range(58):
        x = u(0,240)
        y = 198-((x-120)/21)**2+u(-8,9)
        pebbles(x,y,u(5,21),u(8,15),['304e35','3d6745','54704a','273a30','506c58'])
    branches = [
        ([(127,217),(85,186),(64,161),(46,148),(30,127),(12,116),(-10,97)],17),
        ([(55,157),(55,135),(68,119),(69,101),(83,88)],9),
        ([(84,188),(94,166),(105,158),(114,141),(130,137)],6),
        ([(68,121),(89,110),(97,96)],4),
        ([(25,119),(24,98),(7,82)],4),
        ([(154,206),(192,175),(206,152),(236,145),(256,128)],12),
        ([(197,169),(187,149),(185,136),(171,124)],6),
    ]
    for pts,w in branches:
        l,r=[],[]
        for i,(x,y) in enumerate(pts):
            width=w*((len(pts)-1-i)/(len(pts)-1))**.85
            l.append((x-width*.74,y+width*.76))
            r.append((x+width*.74,y-width*.76))
        poly(l+r[::-1],'291f1b')
        poly(r+pts[::-1],'583523')
        for k in range(7):
            t=u(.04,.91)
            stripe=[(x*t+z*(1-t),y*t+v*(1-t)+u(-.5,.5)) for (x,y),(z,v) in zip(l,r)]
            line(stripe,u(.35,.9),pick(['be8151','996342','141916']),int(u(90,240)))
    for x,y,s in [(16,116,8),(52,146,11),(67,120,7),(82,180,9),(187,157,8),(207,148,6)]:
        for _ in range(55):
            t=rand.random()
            xx,yy=x+u(-s,s),y-s*t
            c=tone('2a6527','bfdf53',t)
            dot(xx,yy,u(.6,2.2),c)
    for x in range(240):
        y0=204-((x-115)/22)**2+1.5*sin(.18*x)
        line([(x,y0),(x,240)],1.6,'31281e')
    palette=['4c3a29','66513b','8d7348','817256','392520','474329','25221e']
    for _ in range(1220):
        x=u(0,240)
        y=u(204-((x-115)/22)**2,242)
        r=u(.6,2)*(y-105)/111
        pebbles(x,y,r,r*.72,palette)
    for i in range(46):
        x=u(0,240)
        y=u(201,239)-((x-120)/26)**2
        r=u(3,9)
        pebbles(x,y,r,r*u(.35,.79),['314f46','536a5d','7f8259','524332'])
    for x in (5,23,32,44,206,215,233):
        y=u(193,223)
        if x>210 or x<28:
            grass(x,y,u(74,144),['135332','638c27','a2c52a','3c972c'],5)
        ludwigia(x,y,u(31,68),u(-13,12),['305b16','779921','63961c','9abb2c'])
    for x in range(0,240,8):
        y=231-13*(abs(x-120)/120)+u(-13,12)
        if x<102 or x>154:
            tuft(x,y,u(7,24),['7baa24','3f8324','a8ca35','195a30'],10)
    for x,y,w in [(122,214,17),(103,212,12),(108,219,8),(130,217,6),
                  (54,208,11),(208,223,10),(25,233,13)]:
        pebbles(x,y,w,w*.66,['2a4838','4b6d4a','69825a'])
        for _ in range(11):
            a=u(.45,pi-.38)
            dot(x+w*.84*cos(a),y-w*.58*sin(a),u(.53,1.25),'90a934',a=151)
    for x,y in [(96,210),(134,217),(111,221)]:
        tuft(x,y,14,['345720','6c9d24','9abd43'],8)
    motes(125,'dbffa9')
    bubbles(39,93,6,'b6fef2')
    bubbles(197,149,5,'b6fef2')
    bubbles(160,174,3,'b6fef2')


def fan(x, y, h, direction, start, end, width=1):
    def branch(x, y, d, angle, depth):
        xx, yy=x+d*sin(angle),y-d*cos(angle)
        path=quad(x,y,xx+u(-.25,.25)*d,yy+d*.4,xx,yy,6)
        c=tone(start,end,(5-depth)/5)
        line(path,(depth+1)*width,c)
        line([(a-.4,b-.25) for a,b in path],width*.55,tone(c,'ffede0',.55))
        if depth:
            branch(xx,yy,d*u(.61,.81),angle+u(-.48,.35),depth-1)
            branch(xx,yy,d*u(.48,.78),angle+pick([1,-1])*u(.43,.83),depth-1)
        else:
            dot(xx,yy,width*1.28,end)
    branch(x,y,h*.33,direction,5)


def anemone(x,y,size,c,d):
    for i in range(17):
        a=(i-8)/8
        tip=(x+size*a,y-size*(1-a*a*.38)*u(.6,1.25))
        phase=u(-pi,pi)
        path=[(x*(1-t)+tip[0]*t+sin(t*6+phase)*size*.12,y*(1-t)+tip[1]*t)
              for t in (i/12 for i in range(13))]
        line(path,size*.16,tone(c,d,u(.06,.51)))
        line(path,size*.06,tone(c,d,.78))
        dot(*tip,size*.095,d)
    dot(x,y,size*.65,c,size*.25)


def abyss():
    rand.seed(2727)
    gradient('abyss',[(0,'000511'),(63,'001229'),(136,'001e37'),(230,'061931'),(239,'02051e')])
    for k in range(3):
        for x in range(-10,258,8):
            y=187+k*21-(abs(x-120)/120)**2*42
            dot(x,y+14,u(7,19),['083347','052235','060e29'][k],u(9,29))
            if rand.random()<.58:
                tuft(x,y+9,u(10,47),['063044','022336','062b3a'],6)
    for x in range(241):
        y=216-((x-120)/22)**2+3*sin(x*.083)
        line([(x,y),(x,241)],1.5,'04091c')
    # 深海发光生物，粒子只占画面边角。
    mist=Image.new('RGB',image.size)
    b=ImageDraw.Draw(mist)
    for x,y,r,c in [(19,170,31,'12338b'),(47,205,21,'902c65'),(218,162,29,'780151'),
                    (181,214,22,'00939e'),(111,236,8,'913f48')]:
        b.ellipse(((x-r)*S,(y-r)*S,(x+r)*S,(y+r)*S),rgb(c))
    image.paste(ImageChops.add(image,mist.filter(ImageFilter.GaussianBlur(S*18))))
    for x,y,w in [(9,194,26),(41,197,17),(13,219,39),(224,189,27),(230,225,29),(196,211,22)]:
        dot(x,y,w,'182450',w*.77)
        dot(x,y+1.6,w,'0c1233',w*.75)
        for _ in range(24):
            a=u(0,pi)
            dot(x+cos(a)*w*.86,y-sin(a)*w*.64-u(0,3),u(.4,1.1),'636594',a=99)
    for x,y,h,c,f in [(8,191,87,'155899','00ded8'),(235,180,85,'782d78','ff656e'),
                       (193,218,41,'215791','56ffde'),(28,209,48,'8f2579','fc938e')]:
        fan(x,y,h,.22 if x<100 else -.22,c,f)
    for x,y,h in [(18,224,72),(68,219,42),(231,219,76),(166,224,27)]:
        for _ in range(6):
            x1=x+u(-16,16)
            y1=y-u(.55,1.1)*h
            path=quad(x,y,x+u(-19,19),y-h*.4,x1,y1)
            line(path,1.25,'00a3bc')
            for r,a in [(7,20),(4,40),(2,120),(1.3,210)]:
                dot(x1,y1,r,'25ffe9',a=a)
            dot(x1,y1,.72,'cdffea')
    for _ in range(356):
        x=u(0,240)
        y=u(219-((x-120)/24)**2,240)
        r=u(.52,2.2)
        dot(x,y,r,pick(['154152','17334d','322745','521e5d','064463']),r*.6)
        if rand.random()<.2:
            dot(x,y-.35,.45,'75f9f5')
    anemone(38,219,22,'8c2171','ffc969')
    anemone(215,223,18,'6c257c','f27dff')
    anemone(184,234,12,'09496d','25edd3')
    for x in [10,72,233,161,36,188]:
        tuft(x,239,u(12,29),['045061','137875','093258','236573'],8)
    starfish(118,229,11,'bf455f','ffcfa4')
    for x,y,h in [(15,213,42),(43,205,24),(231,193,42)]:
        fan(x,y,h,.45 if x<50 else -.52,'3d2f88','c75beb',.69)
    motes(175,'64dee8')
    for _ in range(26):
        x,y=u(4,236),u(46,224)
        dot(x,y,3,'83ffe9',a=21)
        dot(x,y,.71,'84fce1',a=185)


def lagoon():
    rand.seed(958)
    gradient('lagoon', [(0,'0271ad'),(32,'085495'),(65,'076bb4'),(115,'1c99ce'),
                        (166,'45c9dc'),(239,'096d9a')])
    surface(False)
    # 光斑旁边的远处鱼群，只保留偏蓝的轮廓。
    for off in [0,1]:
        for _ in range(13):
            x=u(10,76) if off else u(163,237)
            y=(110 if off else 95)+u(-8,8)-.15*(x%120)
            w=u(1,3.5)
            c='06558a'
            dot(x,y,w,c,w*.35,104)
            d=-1 if off else 1
            poly([(x+d*w*.6,y),(x+d*w*1.64,y-w*.5),(x+d*w*1.64,y+w*.4)],c,105)
    for k in range(3):
        color=['2092b2','146c9c','085181'][k]
        for x in range(-12,250,7):
            y=178+19*k-(abs(x-120)/120)**1.8*54+sin(x*.08)*5
            dot(x,y+15,17,color,u(14,31))
            if rand.random()<.64:
                tuft(x,y+9,u(8,23),[color,tone(color,'0c4275',.2)],6)
    for y in range(198,241):
        c=tone('65ccd8','ffe5bb',(y-198)/40)
        line([(0,y),(240,y)],1.5,c)
    for _ in range(90):
        x,y=u(0,240),u(200,240)
        line(quad(x,y,x+8,y-1,x+u(16,36),y+u(-1,1),6),u(.5,1.1),'fff6e8',int(u(44,135)))
    for _ in range(180):
        dot(u(0,240),u(201,240),u(.25,.95),pick(['977769','2b89a3','fffccc']),.41,104)
    for x,y,r in [(3,171,27),(33,190,24),(65,207,13),(9,221,41),(220,164,21),(240,181,26),
                  (196,197,24),(174,205,16),(211,226,37),(236,230,29)]:
        pebbles(x,y,r,r*.88,['444993','315490','34679c'])
        for _ in range(9):
            a=u(.16,pi-.16)
            dot(x+cos(a)*r*.67,y-sin(a)*r*.55,u(.7,2.7),'8c9ce2',a=130)
    for x,y,h,d,c,f in [(9,170,55,.28,'ee5d40','ffdb91'),(227,171,54,-.08,'d34870','ffb076'),
                        (192,196,39,-.29,'bf4a5c','ff925b'),(42,213,48,.23,'ec3965','ffd493')]:
        fan(x,y,h,d,c,f,.91)
    for x,y,h in [(15,191,37),(70,216,20),(231,203,32),(169,219,21),(218,241,24)]:
        tuft(x,y,h,['028f89','109f6f','1ec795','87d868'],10)
    for x,y,r in [(23,206,23),(204,218,31),(223,214,18)]:
        for _ in range(6):
            dx=u(-.55,.55)*r
            h=u(.5,1.12)*r
            end=(x+dx,y-h)
            line([(x,y),end],8,'bf5045')
            line([(x-1,y),(x+dx-1,y-h)],5,'f48d3a')
            line([(x-2,y),(x+dx-2,y-h)],1,'ffd980')
            dot(*end,4.6,'ffd770',2.6)
            dot(*end,3.1,'a63330',1.45)
    anemone(47,232,16,'aa3c61','ff946a')
    anemone(190,234,13,'982c74','ff7e91')
    for x in (7,27,75,234,154):
        tuft(x,241,u(13,32),['19558a','0f9b87','16b9a8'],10)
    dot(113,231,16,'835855',2.6,85)
    starfish(114,225,15,'ed6633','fff4b2')
    for x,y,h,d,c,f in [(20,183,41,.32,'eb364c','ffb566'),(221,181,42,-.27,'ed6c49','ffb280')]:
        fan(x,y,h,d,c,f,.91)
    for _ in range(22):
        x=pick([u(49,98),u(133,178)])
        y=u(212,242)
        r=u(1.1,3)
        pebbles(x,y,r,r*.65,['bcad8d','bf9184','72bbc4'])
    bubbles(37,144,7,'caf7fe')
    bubbles(201,137,4,'caf7fe')
    motes(100,'e4f9ff')


def ocean():
    """海底世界。群青色水柱、远处礁拱与近处的发光海扇，中央留给游鱼。"""
    rand.seed(3418)
    gradient('ocean', [(0,'0b89bd'),(13,'00518b'),(47,'053673'),(111,'061c50'),
                       (162,'03113b'),(206,'092869'),(239,'010b26')])
    surface(False)
    for x,w in ((44,4),(93,12),(116,3),(138,28),(161,6),(205,9)):
        poly([(x,0),(x+w,0),(x+w*2-47,156),(x-93,186)],'50beff',10)
    # 三层岩壁，高处的珊瑚轮廓随距离融入蓝雾。
    for depth,(ink,base) in enumerate([('0b3466',145),('061844',169),('030d2c',195)]):
        edge=[(x,base+8*sin(.07*x+depth*3)+u(-3,3)-(.003+depth*.0008)*(x-120)**2)
              for x in range(0,245,4)]
        for x,y in edge:
            if rand.random()<.32:
                line(quad(x,y+5,x+u(-6,6),y-6,x+u(-6,6),y-u(5,19)),u(1,4),ink)
        poly(edge+[(240,240),(0,240)],ink,120+60*depth)
    # 一道背光的天然石拱，透过拱口能看见远山。
    poly([(145,190),(155,156),(165,136),(180,127),(195,109),(212,106),
          (222,92),(240,87),(240,193),(205,192),(214,145),(208,132),
          (196,130),(184,138),(174,158),(172,184)],'061439')
    line([(151,168),(166,137),(180,128),(196,110),(212,107),(222,94),(240,88)],2,'104680')
    for i in range(5):
        x=182+i*12
        tuft(x,128-i*7,u(8,16),['075977','08456d','0a2d59'],6)
    # 向画面中部收拢的细沙沟和碎贝壳。
    for y in range(169,240):
        span=(y-166)*1.7
        x=122+17*sin(.115*y)
        line([(x-span,y),(x+span,y)],1.8,tone('1b5b9c','021239',(y-169)/71))
    for i in range(190):
        y=u(171,239)
        x=122+17*sin(.115*y)+u(-1.5,1.5)*(y-166)
        line([(x,y),(x+u(1,12),y-u(0,1))],u(.25,1.1),pick(['92d9f5','2d87d2','030f47']),int(u(20,90)))
    for side in (-1,1):
        edge=0 if side==-1 else 240
        for i in range(25):
            x=edge-side*u(0,77)
            y=166+abs(x-edge)*.88+u(-5,24)
            pebbles(x,y,u(9,25),u(6,21),['0a2150','052041','1b3770','103068'])
        for i in range(8):
            x=edge-side*u(0,43)
            tuft(x,183+abs(x-edge),u(18,40),['057e94','066489','0b4383','073b60'],10)
    fan(8,179,60,.16,'742a72','ff849e',.90)
    fan(215,193,50,-.3,'592492','c38eff',.81)
    fan(229,194,41,.16,'963b83','fc969c',.66)
    for x,y,h in [(25,192,15),(51,218,12),(225,210,12),(197,229,17),(9,213,20)]:
        anemone(x,y,h,'34246d','49edff' if x%2 else 'ed82c1')
    for x,y in [(2,224),(31,235),(207,245),(238,221)]:
        tuft(x,y,28,['08204a','0a4b72','09567c'],16)
    for i in range(43):
        x=u(0,240)
        pebbles(x,min(242,u(218,265)-abs(x-120)*.22),u(1,7),u(1,3.4),['0e2453','274987','0b3466'])
    starfish(80,222,9,'e3426c','ffc4a2')
    bubbles(43,161,8,'9bdeff')
    bubbles(211,100,6,'96edff')
    motes(98,'73c7ff')
    for x,y in [(31,159),(188,125),(44,198),(206,201),(227,152),(68,215)]:
        spark(x,y,2.5,'72f8ff')


def build(out, kind, fn):
    fn()
    frame = image.resize((240,240),Image.Resampling.LANCZOS)
    for size in (256,224,192,160,128,112,96,80,64):
        with BytesIO() as f:
            frame.quantize(size,dither=Image.Dither.NONE).save(f,format='PNG',optimize=True)
            data=f.getvalue()
        if len(data)<=25000:
            path=out/(kind+'.png')
            path.write_bytes(data)
            print(path.name,size,len(data))
            return
    raise RuntimeError('PNG 超出预定体积')


if __name__=='__main__':
    parser=ArgumentParser(description=__doc__)
    parser.add_argument('--out',type=Path,default=ROOT/'web',help='输出目录，默认 web')
    folder=parser.parse_args().out
    folder.mkdir(parents=True,exist_ok=True)
    for name,scene in (('garden',garden),('abyss',abyss),('lagoon',lagoon),('ocean',ocean)):
        build(folder,name,scene)
