"""星灯小渡。所有像素由本文件绘制，用通用 SCN3 关键帧和粒子驱动。"""
import argparse
import json
from pathlib import Path
from random import Random
import sys

from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / "engine/tools"))
import scene_pack

INK = "#0b1027"
GOLD = "#ffbd58"


def disc(d, x, y, r, c):
    d.ellipse((x-r, y-r, x+r, y+r), c)


def lake(dusk):
    rng = Random(820)
    im = Image.new("RGB", (240, 240))
    d = ImageDraw.Draw(im)
    dawn = ((42, 21, 71), (218, 84, 101), (255, 165, 90))
    night = ((8, 16, 54), (23, 94, 145), (106, 198, 203))
    a, b, c = dawn if dusk else night
    for y in range(0, 240, 2):
        p, q, t = (a, b, y/96) if y < 96 else (b, c, (y-96)/48) if y < 144 else (b, a, (y-144)/96)
        d.rectangle((0, y, 239, y+1), tuple(round(u+(v-u)*t) for u, v in zip(p, q)))
    for _ in range(85):
        x, y = rng.randrange(240), rng.randrange(90)
        d.point((x, y), "#f4f0b0")
        if rng.randrange(6) == 0:
            d.line((x-1, y, x+1, y), "#fffddf")
            d.line((x, y-2, x, y+2), "#fffddf")
    halo = ("#ba516b", "#f48b72") if dusk else ("#3c84ad", "#67b2bd")
    for r, color in zip((34, 31, 29, 26), (*halo, "#fcd894", "#fff3c9")):
        disc(d, 154, 62, r, color)
    for x, y, r in [(141, 66, 5), (147, 72, 3), (137, 61, 2), (168, 49, 4), (163, 45, 2)]:
        disc(d, x, y, r, "#ffe6af")
    for x, y, w in [(107, 79, 53), (164, 85, 61), (34, 47, 55), (177, 40, 46)]:
        for _ in range(9):
            u, v = x+rng.randrange(w//2), y+rng.randrange(4)
            d.line((u, v, u+rng.randrange(8, w//2), v), halo[1])
    colors = ("#99506e", "#6c3661", "#34244c") if dusk else ("#3e7e9a", "#275476", "#192f55")
    for j, color in enumerate(colors):
        profile = [(x, rng.randint(76, 106)+j*18) for x in range(-8, 280, 23)]
        d.polygon(profile+[(260, 144), (0, 144)], color)
    for x in range(240):
        if x < 109 or x > 190:
            y = 145-rng.randrange(5)-(3 if x < 86 else 0)
            d.line((x, y, x, 145), INK)
            if not x % 7:
                d.line((x, y-1, x+2, y-1), GOLD)
    # 三层临水塔，翘檐和窗格
    for n in range(3):
        x, y, r = 58, 116-n*22, 29-n*5
        d.rectangle((x-r+8, y, x+r-8, y+24), "#271c3b", INK)
        for dx in range(12-r, r-9, 6):
            d.rectangle((x+dx, y+4, x+dx+3, y+16), "#ed703a")
            d.rectangle((x+dx, y+5, x+dx+2, y+11), "#ffde87")
        d.line((x-r+8, y+10, x+r-8, y+10), INK)
        d.line((x-r, y+18, x+r, y+18), "#954450", width=2)
        d.polygon([(x-r, y-6), (x-r+7, y-3), (x-5, y-10), (x, y-16), (x+5, y-10),
                   (x+r-7, y-3), (x+r, y-6), (x+r-3, y), (x, y+2), (x-r+3, y)], INK)
        d.line([(x-r+2, y-1), (x, y+1), (x+r-2, y-1)], "#ce7552")
        for dx in (-r+6, r-6):
            d.line((x+dx, y, x+dx, y+8), INK)
            disc(d, x+dx, y+6, 2, GOLD)
    d.line((58, 60, 58, 44), INK)
    disc(d, 58, 46, 2, GOLD)
    # 倒影与水面反光
    for y in range(146, 236):
        if y % 3:
            for _ in range(2):
                x, r = rng.randrange(240), rng.randint(1, 12)
                d.line((x, y, x+r, y), colors[2 if y > 185 else 1])
        if y < 205:
            for x, r, color in [(58, 25, "#e37b4c"), (154, 31, "#ffe3a0")]:
                u = x+rng.randint(-r, r)
                d.line((u, y, u+rng.randrange(1, 8), y), color if y % 3 else halo[0])
    # 近岸树枝、垂柳和泊岸的芦苇
    for path, w in [([(245, 84), (232, 42), (201, 14), (154, -2)], 9),
                    ([(225, 39), (198, 30), (171, 29)], 4),
                    ([(242, 21), (195, 18), (155, -2)], 8)]:
        d.line(path, INK, width=w)
    for x in range(166, 244, 4):
        y = int(.38*(x-170))+rng.randrange(12)
        h = rng.randint(22, 85)
        d.line([(x, y), (x-1, y+h//2), (x-5, y+h)], "#111d33")
        for i in range(0, h-5, 5):
            a = x+(-1 if i > h//2 else 1)-i*4//h
            d.line((a, y+i, a-4, y+i+7), INK if i%3 else "#183451", width=2)
    for i in [0, 1]:
        for _ in range(87):
            x = rng.randrange(96)
            r = rng.randrange(2, max(3, (101-x)//2))
            a = 239-x if i else x
            d.line((a, 240, a+rng.randint(-11, 11), 240-r), INK, width=2)
    return im


def assets():
    atlas = Image.new("RGBA", (512, 512))
    d = ImageDraw.Draw(atlas)
    # 船身和乌篷，船尾挂灯，船头是蓑衣船夫
    d.polygon([(2, 42), (18, 47), (94, 47), (107, 42), (98, 53), (84, 57), (22, 57), (8, 51)], INK)
    d.line([(5, 44), (17, 48), (94, 48), (101, 46)], "#ffae60", width=2)
    d.line((21, 53, 87, 53), "#733748")
    d.polygon([(24, 47), (24, 29), (33, 21), (58, 21), (69, 30), (69, 47)], "#773449", INK)
    d.rectangle((26, 30, 65, 45), "#ec6531", INK)
    d.rectangle((27, 31, 63, 41), "#ffbb58")
    for x in [29, 34, 43, 48, 57, 62]:
        d.line((x, 29, x, 46), "#522238", width=2)
    d.line((25, 36, 65, 36), "#522238")
    d.polygon([(17, 31), (23, 22), (34, 17), (57, 17), (66, 21), (74, 31)], INK)
    d.line([(17, 30), (26, 22), (37, 20), (56, 20), (65, 23), (73, 30)], "#435176")
    d.line((18, 31, 72, 31), "#ff9554")
    d.line((17, 48, 17, 15), INK, width=2)
    d.line((8, 16, 20, 16), INK, width=2)
    d.line((10, 17, 10, 24), INK)
    for r, color in [(5, "#a12e30"), (4, "#ff8323"), (3, "#ffdf74")]:
        disc(d, 10, 25, r, color)
    d.line((10, 31, 10, 36), "#dd4c2b")
    disc(d, 83, 26, 4, INK)
    d.polygon([(73, 24), (83, 18), (94, 24)], "#a04b33", INK)
    d.polygon([(79, 29), (85, 29), (89, 41), (84, 46), (75, 46)], INK)
    d.line((83, 30, 92, 35), INK, width=3)
    d.line((95, 21, 75, 61), "#642644", width=2)
    d.line((7, 59, 98, 59), "#70c9cb")
    # 孔明灯与星火，粒子也使用图集的透明色键
    d.polygon([(121, 7), (124, 3), (137, 3), (140, 7), (136, 23), (125, 23)], "#ef4a17", "#912331")
    d.rectangle((124, 6, 137, 13), "#ff9522")
    d.rectangle((126, 10, 135, 18), "#ffd551")
    d.rectangle((128, 13, 133, 21), "#fff5bb")
    d.line((124, 21, 136, 21), "#ad3e19")
    d.line((130, 22, 130, 25), GOLD)
    d.line((124, 5, 137, 5), "#ffdb65")
    for i, color in enumerate(("#ffad44", "#7ee5eb", "#ff808d")):
        x = 154+12*i
        d.line((x-3, 4, x+3, 4), color)
        d.line((x, 1, x, 7), color)
        disc(d, x, 4, 1, "#fff9bc")
    d.line((190, 3, 203, 3), "#7be6ff")
    d.line((194, 3, 199, 3), "#fff6ac")
    return atlas


def key(at, dx=0, dy=0, alpha=255, ease="linear"):
    return dict(atMs=at, dx=dx, dy=dy, alpha=alpha, ease=ease)


def make():
    meta = dict(api=3, id="studio.lantern", name="星灯小渡", version="1.0.0",
                renderer="scene", width=240, height=240, elements=15,
                durations="5000,4100,1700,3600,6200,4700,5700,1800")
    items = []

    def place(kind, x, y, **opts):
        sx, w, h = [(0, 110, 63), (120, 22, 26), (150, 9, 9),
                    (162, 9, 9), (174, 9, 9), (190, 14, 6)][kind]
        items.append(dict(sx=sx, sy=0, w=w, h=h, x=x, y=y, **opts))

    for i in range(3):
        place(1, 10+i*67, 69-19*i, element=1, playback="pingpong",
              keyframes=[key(0, alpha=186, ease="easeInOut"),
                         key(2300+i*800, 11, -17), key(5100+i*870, -6, -27, 215)])
    place(2, 112, 155, element=2,
          particles=dict(count=15, lifeMs=5200, seed=21, spreadX=102, spreadY=15,
                         vy=-15, jitterX=6, jitterY=4, fadeMs=3200))
    place(5, 118, 165, element=3,
          particles=dict(count=13, lifeMs=2600, spreadX=102, spreadY=21, vx=11, fadeMs=2200))
    place(0, 26, 133, element=0, playback="pingpong", motion=1, dy=2, periodMs=2800,
          keyframes=[key(0, ease="smoothstep"), key(16000, 85, 10)])
    place(1, 102, 130, op=0, keyframes=[key(0, alpha=0, ease="easeOut"), key(600, 3, -15),
          key(3300, 33, -86, ease="easeIn"), key(5000, 64, -152, 0)])
    place(3, 120, 169, op=1, particles=dict(count=21, lifeMs=2500, spreadX=95,
          jitterX=16, jitterY=12, vy=-43, fadeMs=1300))
    # 流星沿曲线移动，星尾从同一条轨迹上逐次发射。
    path = [key(0), key(600, -59, 34, ease="easeIn"), key(1700, -185, 116, 0)]
    place(3, 190, 5, op=2, keyframes=path,
          particles=dict(count=15, lifeMs=480, seed=77, jitterX=10, jitterY=10, fadeMs=480))
    place(2, 190, 5, op=2, keyframes=path)
    place(2, 135, -8, op=3, particles=dict(count=11, lifeMs=1760, spreadX=124,
          vx=-28, vy=35, gravity=65, fadeMs=690))
    place(4, 112, -9, op=4, particles=dict(count=12, lifeMs=5300, spreadX=112, seed=45,
          jitterX=11, jitterY=6, vy=39, fadeMs=1000))
    place(3, 149, 55, op=5, particles=dict(count=14, lifeMs=2350, mode="stream", seed=18,
          spreadX=35, spreadY=25, vy=12, jitterX=19, jitterY=12, fadeMs=1800))
    place(1, 110, 187, op=6, particles=dict(count=6, lifeMs=5100, spreadX=79, vx=6,
          vy=-53, jitterX=7, jitterY=11, fadeMs=1550))
    place(2, 107, 53, op=7, particles=dict(count=21, lifeMs=1650, mode="burst", seed=33,
          jitterX=61, jitterY=52, vy=-34, gravity=109, fadeMs=880))
    scene = dict(backgrounds=["月下青山", "暮霞渡口"], styles=["画舫"],
                 elements=["乌篷船", "孔明灯", "流萤", "水光"],
                 actions=["放灯", "唤萤", "流星", "星雨", "飞花", "月华", "灯阵", "花火"],
                 labels=["放灯", "流星", "花火"], sprites=items, autoMask=255, clickOp=0,
                 rules=[dict(event=op, targetVar=i, kind=1, value=1) for i, op in enumerate([0, 2, 7])])
    return meta, scene, [lake(False), lake(True)], assets()


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--out", type=Path, default=HERE / "lantern.zip")
    cli.add_argument("--export", type=Path, help="另存 JSON 与 PNG 素材")
    args = cli.parse_args()
    meta, scene, backgrounds, atlas = make()
    payload = scene_pack.build(meta, scene, backgrounds, atlas)
    args.out.write_bytes(payload)
    if args.export:
        folder = args.export
        (folder/"scenes").mkdir(parents=True, exist_ok=True)
        for name, value in [("manifest", meta), ("scene", scene)]:
            (folder/(name+".json")).write_bytes((json.dumps(value, ensure_ascii=False, indent=2)+"\n").encode())
        for i, image in enumerate(backgrounds):
            image.save(folder/"scenes"/f"{i}.png")
        atlas.save(folder/"atlas.png")
    print(args.out, len(payload), "B")
