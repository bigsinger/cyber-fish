"""绘制赛博养花的场景与图集。可同时导出能直接修改的通用 SCN3 输入目录。"""
import argparse
import json
from pathlib import Path
import sys

from PIL import ImageDraw

import art

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / "engine" / "tools"))
import scene_pack


class Atlas:
    """裁去整条动画共有的透明边，横向存放帧。保持显示锚点与叠放顺序。"""
    def __init__(self):
        self.assets = {}
        self.items = []

    def add(self, key, *images):
        boxes = [box for im in images if (box := im.getbbox())]
        x, y, u, v = zip(*boxes)
        rect = min(x), min(y), max(u), max(v)
        w, h = max(u)-min(x), max(v)-min(y)
        strip = art.canvas(w*len(images), h)
        for i, im in enumerate(images):
            strip.paste(im.crop(rect), (i*w, 0))
        self.assets[key] = (strip, len(images), min(x), min(y))

    def put(self, key, x, y, **opts):
        self.items.append((key, x, y, opts))

    def finish(self):
        out = art.canvas(512, 512)
        coords, tops = {}, [0]*512
        for key, (strip, n, _, _) in sorted(self.assets.items(), key=lambda a: -a[1][0].height):
            w, h = strip.size
            y, x = min((max(tops[x:x+w]), x) for x in range(513-w))
            if y+h > 512:
                raise ValueError("图集已满")
            out.paste(strip, (x, y))
            tops[x:x+w] = [y+h]*w
            coords[key] = dict(sx=x, sy=y, w=w//n, h=h, frameCount=n)
        sprites = []
        for key, x, y, opts in self.items:
            _, _, left, top = self.assets[key]
            sprites.append(dict(**coords[key], x=x+left, y=y+top, **opts))
        return out, sprites


def compose():
    atlas = Atlas()
    add, put = atlas.add, atlas.put
    for i in range(3):
        add(f"fly{i}", *(art.insect(i, j) for j in range(4)))
    for name, count in (("glint", 6), ("petal", 8), ("heart", 4), ("rain", 1), ("drop", 1),
                        ("grain", 1), ("bug", 1), ("sand", 1)):
        add(name, *(art.effect(name, j) for j in range(count)))
    for name in ("bag", "can", "basket", "sun"):
        add(name, art.prop(name))
    for i, (x, y) in enumerate([(6, 40), (60, 6), (81, 77), (165, 15), (194, 74), (224, 28)]):
        put("glint", x, y, element=5, phase=i*39, frameMs=310+i*37)
    for i in range(2):
        add(f"side{i}", art.small_pot(i))
        put(f"side{i}", 172*i, 92, element=i)
    for i in range(3):
        add(f"pot{i}", art.main_pot(i))
        put(f"pot{i}", 73, 164, styleMask=1 << i)
        tag = art.canvas(21, 40)
        d = ImageDraw.Draw(tag)
        art.line(d, "#623436", (3, 36), (10, 10), width=4)
        art.line(d, "#ffc770", (2, 36), (9, 10))
        art.oval(d, 10, 10, 10, 10, "#ffdf96", "#854034")
        art.FLOWERS[i](d, 10, 10, 8)
        add(f"tag{i}", tag)
    for stage in range(11):
        kind, phase = (0, stage) if stage < 2 else divmod(stage-2, 3)
        add(stage, art.flower(kind, phase if stage < 2 else phase+2))
        put(stage, 56, 41, variable=8, lo=stage, hi=stage, motion=1, dx=1, periodMs=4800)
    for i in range(3):
        put(f"tag{i}", 148, 134, element=7, variable=3, lo=i, hi=i)
    put("bug", 51, 202, element=6, motion=1, dx=22, dy=3, periodMs=17200)
    put("fly0", 47, 42, element=2, motion=1, dx=29, dy=21, periodMs=6470, frameMs=102)
    put("fly2", 170, 57, element=3, motion=1, dx=25, dy=13, periodMs=4490, frameMs=65)
    for i in range(5):
        put("petal", 14+i*49, -20, element=4, motion=4, phase=i*97 % 256, dx=19, dy=272,
            frameMs=221, periodMs=11270+i*453)
    # 水滴提示干旱。授粉后出现爱心，点花也有短暂闪烁。
    put("drop", 112, 180, variable=1, hi=12, motion=1, dy=3, periodMs=1250)
    put("heart", 146, 39, variable=5, lo=1, motion=1, dy=4, periodMs=1730)
    for i in range(3):
        put("heart", 89+i*24, 109, variable=9, lo=1, phase=i*80, motion=4, dy=-62, dx=4, periodMs=1400)
    put("basket", 156, 159, variable=10, lo=1, motion=1, dy=2)
    put("can", 140, 38, op=0, motion=1, dx=3, dy=3)
    put("bag", 137, 39, op=1, motion=1, dx=4, dy=3, periodMs=610)
    for i in range(6):
        put("drop", 137, 63, op=0, motion=2, dx=-34+i*6, dy=98, phase=i*42, periodMs=720)
        put("grain", 159, 78, op=1, motion=2, dx=-61+i*8, dy=87, phase=i*42, periodMs=850)
    for i in range(3):
        put("fly2", 110, 73, op=2, motion=1, dx=39+i*9, dy=26+i*7, phase=i*85,
            periodMs=3120, frameMs=66)
        put("glint", 96+i*17, 93, op=2, phase=i*73, motion=1, dx=8, dy=20)
    # 未成熟时，收获按钮提示还要等一等。成功采花时，花瓣落向篮子。
    put("sand", 111, 23, op=3, variable=11, hi=0, motion=1, dy=4)
    for i in range(9):
        put("petal", 69+i*12, 58+i*5, op=3, variable=11, lo=1, motion=5, dy=118-i*5, dx=115-i*12)
    for i in range(5):
        put("glint", 81+i*15, 163, op=4, motion=5, dy=-48-i*3, phase=i*43)
    for i in range(33):
        put("rain", i*8, -17, op=5, motion=2, phase=i*135 % 256, periodMs=830+i%4*53, dx=-34, dy=261)
    for i in range(7):
        put(f"fly{i%2}", -32, 62+i*13, op=6, motion=3, dy=29, dx=296,
            periodMs=3590+i*330, phase=i*83 % 256, frameMs=96+i*5)
    put("sun", 138, -3, op=7, motion=1, dy=4, periodMs=3700)
    for i in range(7):
        put("glint", 71+i*14, 140, op=7, phase=i*35, motion=4, dy=-88, dx=7)
    return atlas.finish()


def garden():
    atlas, sprites = compose()
    scene = {
        "backgrounds": ["日光花房", "风车花田", "落樱河畔", "月夜小镇"],
        "styles": ["赤陶菱纹", "青瓷爱心", "白釉花纹"],
        "elements": ["薰衣草", "郁金香", "蓝蝶", "蜜蜂", "飘落花瓣", "闪光", "瓢虫", "品种牌"],
        "actions": ["浇水", "施肥", "授粉", "收获", "换种", "唤雨", "引蝶", "日照"],
        "labels": ["生长", "水分", "采花"],
        "initial": [100, 68, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0],
        "clickOp": 255,
        "autoMask": 0b11100111,
        "sprites": sprites,
        "rules": [
            dict(event=0, targetVar=1, kind=1, value=32),
            dict(event=1, targetVar=4, kind=0, value=15),
            dict(event=5, targetVar=1, kind=0, value=100),
            dict(event=7, targetVar=6, kind=0, value=8),
            dict(event=8, targetVar=9, kind=2, value=1),
            dict(event=8, targetVar=10, kind=2, value=1),
        ],
    }
    backgrounds = [art.background(i) for i in range(len(scene["backgrounds"]))]
    meta = json.loads((HERE / "manifest.json").read_text(encoding="utf8"))
    return meta, scene, backgrounds, atlas, (HERE / "main.lua").read_bytes()


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--out", type=Path, default=ROOT / "packages/themes/garden.zip")
    cli.add_argument("--export", type=Path, help="另存 JSON、PNG、Lua 以供二次创作")
    args = cli.parse_args()
    meta, scene, backgrounds, atlas, lua = garden()
    payload = scene_pack.build(meta, scene, backgrounds, atlas, lua)
    if args.export:
        dest = args.export
        (dest / "scenes").mkdir(parents=True, exist_ok=True)
        for i, image in enumerate(backgrounds):
            image.save(dest / "scenes" / f"{i}.png")
        atlas.save(dest / "atlas.png")
        (dest / "manifest.json").write_bytes((HERE / "manifest.json").read_bytes())
        (dest / "scene.json").write_bytes((json.dumps(scene, indent=2, ensure_ascii=False)+"\n").encode())
        (dest / "main.lua").write_bytes(lua)
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_bytes(payload)
    print(args.out, len(payload), "B")
