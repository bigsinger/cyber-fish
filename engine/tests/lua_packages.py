"""离线运行 3.4 文档中的 Lua 片段及五个已发布的 SCN3 包，复用桌面宿主。"""
import ctypes as ct
from pathlib import Path
import re
import subprocess
import sys
import tempfile

from scene_host import ENGINE, INFLATE, compile_host, inflate
from test_scene_pack import sample, scene_pack


def run(library):
    host = ct.CDLL(str(library))
    host.sceneOpen.argtypes = [ct.c_char_p, ct.c_uint, INFLATE]
    host.sceneStep.argtypes = [ct.c_int]*5 + [ct.POINTER(ct.c_int)]
    host.sceneShot.argtypes = [ct.c_uint, ct.c_uint, ct.c_int, ct.c_uint, ct.c_uint,
                              ct.POINTER(ct.c_uint16)]
    host.sceneTint.argtypes = [ct.c_uint,ct.c_uint]
    host.sceneTint.restype = host.sceneShot.restype = host.sceneEnd.restype = None
    state = (ct.c_int*13)()
    screen = (ct.c_uint16*(240*240))()

    def step(event=-1, x=120, y=120, dt=0, wall=-1):
        cue = host.sceneStep(event, wall, dt, x, y, state)
        assert cue != -2, (event, x, y, dt, wall)
        return cue

    def frame(mask):
        host.sceneShot(0, 0, action, mask, elapsed, screen)
        return bytes(screen)

    for name, count in (("garden",8), ("solar",13), ("clock",6), ("cube",4), ("hearth",8)):
        raw = (ENGINE.parent / "packages/themes" / (name+".zip")).read_bytes()
        assert host.sceneOpen(raw, len(raw), inflate), name
        # 固定时刻逐项比较。已有颜色、公共图层和其他元素均不受新元素配色影响。
        # 宿主还会按像素比较压缩段缓存和普通精灵绘制，覆盖换色及恢复原色。
        step(dt=1675, wall=66118)
        action, elapsed = -1, 0
        if name == "hearth":
            action, elapsed = 4, 3470  # 煮茶才会出现热汽
        if name == "solar":
            step(4)  # 派出探针，叠加划过的彗星
            step(5)
            action, elapsed = 5, 930
        full = (1 << count) - 1
        initial = frame(full)
        for k in range(count):
            omitted = full ^ (1 << k)
            others = frame(omitted)
            assert others != initial, (name, k, "元素未显示")
            host.sceneTint(k, 1 + k % 7)
            assert frame(omitted) == others, (name, k, "其他元素改变")
            assert frame(full) != initial, (name, k, "新元素没有变色")
            host.sceneTint(k, 0)
            assert frame(full) == initial, (name, k, "原色未恢复")
        # 为已着色的元素逐个添加邻居，尤其覆盖复用图集区域的粒子与星芒。
        for k in range(count):
            before = frame((1 << k) - 1)
            host.sceneTint(k, 1 + k % 7)
            assert frame((1 << k) - 1) == before, (name, k, "已着色的元素改变")
        assert frame(full) != initial
        for k in range(count):
            host.sceneTint(k, 0)
        assert frame(full) == initial
        for i in range(128):
            step(i % 8, dt=1000, wall=3600+i)
            step(10, i*7 % 240, i*19 % 240)
        host.sceneEnd()

    guide = (ENGINE.parent / "docs/development/3.4Lua接口.md").read_text("utf8")
    game, clock = re.findall(r"```lua\n(.*?)\n```", guide, re.S)
    meta, scene, images, atlas = sample()
    scene.update(clickOp=255, rules=[], sprites=[
        dict(sx=0, sy=0, w=32, h=32, x=104, y=104, motion=1, dx=64, dy=32, periodMs=4000)
    ])
    raw = scene_pack.build(meta, scene, images, atlas, lua=game.encode())
    assert host.sceneOpen(raw, len(raw), inflate)
    for i, (x, y) in enumerate(((120,152), (184,120), (120,88), (56,120))):
        if i:
            step(dt=1000)
        host.sceneShot(0, 0, 255, 1, 0, screen)
        assert screen[y*240+x] == 0xffe0
        assert step(10, 120, 120) == -1
        assert step(10, x, y) == (-1 if i % 2 else 0)
        assert step(10, x, y) == -1
        assert state[0] == 1+i//2
    step(0)
    assert state[0] == 3
    host.sceneEnd()

    for enabled in (False, True):
        scene["wallClock"] = enabled
        raw = scene_pack.build(meta, scene, images, atlas, lua=clock.encode())
        assert host.sceneOpen(raw, len(raw), inflate)
        for wall in (-1, 0, 13*3600, -1):
            step(dt=1000, wall=wall)
            assert state[2] == (wall//3600 if enabled and wall >= 0 else 255)
        host.sceneEnd()
    print("五个原版 SCN3 包、39 项元素独立配色与缓存一致性、轨道点击与冷却、时钟授权与失效回退通过")


if __name__ == "__main__":
    if len(sys.argv) == 2:
        run(sys.argv[1])
    else:
        # Windows 在子进程退出后释放 DLL，父进程再清理临时目录。
        with tempfile.TemporaryDirectory(prefix="lua-api-") as temp:
            subprocess.run([sys.executable, "-B", __file__, compile_host(Path(temp))], check=True)
