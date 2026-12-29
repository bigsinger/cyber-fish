"""生成赛博壁炉 SCN3 玩法包，可选导出独立的可编辑主题目录。"""
import argparse
import json
from pathlib import Path
import sys

from PIL import ImageOps
import art

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / "engine" / "tools"))
import scene_pack


def track(*points):
    return [dict(atMs=t, dx=x, dy=y, alpha=a, ease="smoothstep") for t, x, y, a in points]


def flicker(period, strengths):
    return dict(keyframes=track(*[(i*period, 0, 0, a) for i, a in enumerate(strengths)]),
                playback="loop")


def compose():
    # 长帧条优先。将剩余矩形放进当前最低且够宽的一段空隙。
    images = {
        "tower": list(art.jets(42, 116, 12, 69)),
        "middle": list(art.jets(36, 83, 14, 83)),
        "edge": list(art.jets(32, 51, 16, 5)),
        "blue": list(art.jets(32, 75, 16, 23, art.ICE)),
        "bellows": [art.bellows(False), art.bellows(True)],
        "coal": [art.coals()], "grate": [art.grate()],
        "right": [art.log(111, 123, -12)], "left": [art.log(106, 54, 15)],
        "add": [art.log(94, 18, -6)],
        "glow": [art.radial(162, 115, (255, 93, 4))],
    }
    for k in range(3):
        images[f"seal{k}"] = [art.seal(k)]
    for k in ["spark", "mote", "pine", "tea", "steam", "nuts", "poker", "snow"]:
        images[k] = [art.prop(k)]
    strip = art.canvas(24, 96)
    for x in range(24):
        for y in range(96):
            if x > y//10:
                strip.putpixel((x, y), (250, 50+6*x, 15, 255))
    images["west"] = [strip]
    images["east"] = [ImageOps.mirror(strip)]
    atlas = art.canvas(512, 512)
    heights, loc, sprites = [0]*512, {}, []
    for name, frames in sorted(images.items(), key=lambda item: (len(item[1]) < 3, -item[1][0].height)):
        w, h = frames[0].size
        length = len(frames)*w
        sy, sx = min((max(heights[x:x+length]), x) for x in range(513-length))
        if sy+h > 512:
            raise ValueError(f"图集超限：{name} {sy+h}")
        for k, frame in enumerate(frames):
            atlas.paste(frame, (sx+k*w, sy))
        heights[sx:sx+length] = [sy+h]*length
        loc[name] = dict(sx=sx, sy=sy, w=w, h=h, frameCount=len(frames))

    def put(name, x, y, **options):
        sprites.append(dict(**loc[name], x=x, y=y, **options))

    # 炉壁反光，模拟换气时忽明忽暗的环境照明。
    put("glow", 39, 51, element=0, variable=1, lo=31,
        **flicker(143, [35, 65, 37, 80, 27, 45, 20, 35]))
    for side, x, ms in [("west", 15, 163), ("east", 201, 179)]:
        put(side, x, 88, element=0, variable=1, lo=32,
            **flicker(ms, [18, 48, 20, 34, 36, 12, 44, 18]))
    put("coal", 28, 159)
    put("mote", 119, 179, element=5, particles=dict(count=7, seed=78, spreadX=78,
        spreadY=13, vy=-4, lifeMs=870, fadeMs=840))

    # 中间的大火舌和两侧的次级射流。火力改变时从外向内依次收拢。
    def flame(key, x, base, speed, phase, threshold, **kw):
        put(key, x-loc[key]["w"]//2, base-loc[key]["h"], frameMs=speed, phase=phase,
            motion=1, periodMs=900+phase*4, dx=2, dy=2, variable=1, lo=threshold, **kw)

    for k, x in enumerate([73, 169, 91, 142, 116]):
        flame("tower", x, [163, 157, 163, 157, 151][k], 60+k*4, [11, 122, 76, 202, 0][k],
              [88, 86, 63, 71, 48][k])
    for k, x in enumerate([57, 78, 100, 130, 149, 179]):
        flame("middle", x, 164-k%2*7, 55+k*4, (k*97) % 256, [52, 41, 32, 31, 42, 50][k],
              **flicker(175+11*k, [213, 231, 197, 253, 180, 213]))
    for k, x in enumerate([74, 99, 133, 154]):
        flame("edge", x, 163, 52+k*4, (k*131) % 256, 19,
              **flicker(135+9*k, [185, 155, 169, 220, 148, 185]))
    put("right", 96, 134, element=1)
    put("left", 34, 131, element=1)
    put("add", 73, 141, variable=2, lo=84, element=1)
    put("add", 73, 107, op=0, keyframes=track((0, -90, -65, 0), (600, 0, 25, 255),
        (800, 0, 19, 255), (1150, 0, 28, 255), (2400, 0, 32, 255), (3000, 0, 34, 0)))
    for k, x in enumerate([57, 88, 112, 139, 169]):
        if k % 2 == 0:
            flame("edge", x, 180 if k == 2 else 173, 63+k*4, (k*77) % 256,
                  15 if k == 2 else 33, element=2, **flicker(167, [122, 202, 227, 157, 189, 122]))
        put("blue", x-16, 96, frameMs=55+k*3, phase=k*47, variable=6, lo=1)
    put("grate", 8, 149, element=3)
    for k in range(3):
        put(f"seal{k}", 100, 177, element=4, styleMask=1 << k)
    put("mote", 119, 163, element=5, particles=dict(count=27, lifeMs=2200, seed=4,
        spreadX=64, spreadY=8, vy=-61, jitterY=14, jitterX=16, gravity=8, fadeMs=1150))
    put("spark", 116, 153, element=6, variable=1, lo=52, particles=dict(count=18,
        lifeMs=1470, seed=33, spreadX=53, vy=-102, jitterX=22, jitterY=18, gravity=31, fadeMs=880))
    # 动作道具用动作自己的计时，蓝焰用规则和 Lua 共用的变量 6。
    put("bellows", 16, 108, op=1, frameMs=205, keyframes=track((0, -85, 6, 0),
        (500, 0, 0, 255), (1370, -7, 3, 255), (2140, 0, -4, 255),
        (3050, -7, 0, 255), (3630, -85, 5, 0)))
    put("spark", 119, 151, op=1, particles=dict(count=22, lifeMs=940, seed=88,
        spreadX=58, vy=-142, vx=19, jitterX=39, jitterY=25, fadeMs=500))
    put("poker", 132, 146, op=2, keyframes=track((0, 110, 13, 0), (600, -28, 17, 255),
        (1050, 15, 1, 255), (1530, -33, 14, 255), (2180, 10, 3, 255), (2850, 110, 16, 0)))
    put("spark", 115, 162, op=2, particles=dict(count=12, lifeMs=640, seed=8, vy=-162,
        jitterX=83, jitterY=35, gravity=170, fadeMs=360))
    for k in range(3):
        put("pine", 76+33*k, 134, op=3, keyframes=track((0, 21, -120, 0),
            (430+k*370, 9, -71, 255), (810+k*370, 0, 11, 255),
            (1110+k*370, -2, 2, 255), (1450+k*370, -2, 10, 255), (2890+k*240, 0, 14, 0)))
    put("mote", 120, 150, op=3, particles=dict(count=32, seed=38, spreadX=32, lifeMs=1100,
        vy=-119, jitterX=58, jitterY=46, gravity=112, fadeMs=590))
    for op, obj, x, t in [(4, "tea", 25, 9000), (5, "nuts", 131, 8300)]:
        put(obj, x, 215-loc[obj]["h"], op=op, keyframes=track((0, 0, 57, 0),
            (590, 0, 0, 255), (t-510, 0, 0, 255), (t, 0, 57, 0)))
        put("steam", x+(4 if op == 4 else 32), 181 if op == 4 else 179, op=op, element=7,
            keyframes=track((0, 0, 0, 0), (1100, 0, 0, 0), (2400, 0, 0, 190),
                            (t-1700, 0, 0, 172), (t-840, 0, 0, 0)),
            particles=dict(count=5, lifeMs=1400, spreadX=6, vy=-49, jitterX=9, fadeMs=800))
    put("snow", 110, 70, op=7, keyframes=track((0, 0, -39, 0), (920, 0, 3, 226),
        (3800, 0, 26, 226), (5500, 0, 63, 0)))
    return atlas, sprites


def hearth():
    atlas, sprites = compose()
    scene = {
        "backgrounds": ["赤陶砖拱", "夜蓝石拱"],
        "styles": ["金星", "弯月", "暖心"],
        "elements": ["炉壁反光", "劈柴", "前焰", "铸铁炉架", "徽章", "浮烬", "飞星", "热汽"],
        "actions": ["添柴", "鼓风", "拨火", "松果", "煮茶", "烤栗", "蓝焰", "留炭"],
        "labels": ["炉温", "火力", "木柴"],
        "initial": [73, 80, 76, 0, 0, 0, 0, 0, 0, 0, 0, 0],
        "clickOp": 255, "autoMask": 0b00111111, "sprites": sprites,
        "rules": [dict(event=6, targetVar=6, kind=0, value=11),
                  dict(event=8, targetVar=6, kind=2, value=1)],
    }
    meta = json.loads((HERE / "manifest.json").read_text(encoding="utf8"))
    return meta, scene, [art.arch(k) for k in range(2)], atlas, (HERE / "main.lua").read_bytes()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, default=ROOT / "packages/themes/hearth.zip")
    parser.add_argument("--export", type=Path, help="另存 JSON、PNG 和 Lua 文件")
    args = parser.parse_args()
    meta, scene, backgrounds, atlas, lua = hearth()
    payload = scene_pack.build(meta, scene, backgrounds, atlas, lua)
    if args.export:
        dest = args.export
        (dest / "scenes").mkdir(parents=True, exist_ok=True)
        for i, bg in enumerate(backgrounds):
            bg.save(dest / "scenes" / f"{i}.png")
        atlas.save(dest / "atlas.png")
        (dest / "manifest.json").write_bytes((HERE / "manifest.json").read_bytes())
        (dest / "scene.json").write_bytes((json.dumps(scene, indent=2, ensure_ascii=False)+"\n").encode())
        (dest / "main.lua").write_bytes(lua)
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_bytes(payload)
    print(args.out, len(payload), "B")
