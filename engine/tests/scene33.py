"""复测四个独立包的真实 Lua、时钟、动画和网页预览，--preview 可输出横排实渲染样张。"""
import argparse
import base64
import ctypes as ct
import json
import os
from pathlib import Path
import subprocess
import tempfile
from zipfile import ZipFile
import zlib

from PIL import Image
from scene_host import compile_host, ENGINE, INFLATE, inflate, archive

NAMES = ("solar", "hearth", "clock", "cube")


def b64(raw):
    return base64.b64encode(raw).decode()


def image565(buf):
    im = Image.frombytes("RGB", (240, 240), buf, "raw", "BGR;16")
    return im


def run(lib, path, canvas, index):
    name = path.stem
    raw = path.read_bytes()
    with ZipFile(path) as z:
        assert z.testzip() is None
        obj = {k: z.read(k) for k in z.namelist()}
    meta = json.loads(obj['manifest.json'])
    assert meta['id'] == "studio."+name and "main.lua" in obj
    program = obj['scene.bin']
    assert len(program) <= 8192
    ext = name in ("clock", "cube")
    assert ext == (b'SCX1' in program)
    count = program[4]
    rows, pixels, invalid = [], [], []
    base = [b64(zlib.decompress(obj[f'scenes/{k}.rgbz'])) for k in range(count)]
    if ext:
        at = program.index(b'SCX1')
        fields = [(0,0),(4,7),(5,240),(6,240),(7,250),(8,255),(9,255)]
        if name == "cube":
            fields += [(10,129),(10+3*program[at+5],99),(11+3*program[at+5],0)]
        for pos, bad in fields:
            data = bytearray(program)
            data[at+pos] = bad
            broken = archive({**obj, "scene.bin": bytes(data)})
            assert not lib.sceneOpen(broken, len(broken), inflate)
            invalid.append(b64(data))
    assert lib.sceneOpen(raw, len(raw), inflate)
    state = (ct.c_int*13)()
    tod = -1

    def step(event=-1, dt=0, x=120, y=120):
        result = lib.sceneStep(event, tod, dt, x, y, state)
        assert result >= -1 and all(0 <= i <= 255 for i in state[:12]), (name, event)
        return result

    def capture(bg=0, style=0, action=-1, elapsed=0, mask=meta["elements"]):
        duration = list(map(int, meta['durations'].split(',')))[action] if action >= 0 else 0
        frame = (ct.c_uint16*57600)()
        lib.sceneShot(bg, style, action, mask, elapsed, frame)
        rows.append(dict(bg=bg,style=style,op=action,mask=mask,ms=state[12],dt=0,elapsed=elapsed,
                         duration=duration,brightness=100,mirror=0,vars=state[:12]))
        pixels.append(bytes(frame))
        return frame

    step(9)
    if name == "clock":
        assert state[:3] == [255]*3, state[:3]
        capture()
        for t in (86398,86399,0,1,12*3600+34*60+56):
            tod=t
            step(-1,1000)
            assert state[:3] == [t//3600,t//60%60,t%60], (t,state[:])
            capture()
    tod = 18*3600+26*60+38
    step(-1,85 if name=="cube" else 1675)
    capture()
    if canvas:
        canvas.paste(image565(pixels[-1]), (index*240,0))
    for bg in range(count):
        for style in range(program[5]):
            capture(bg,style)
    capture(mask=0)
    for op in range(8):
        step(op)
        for elapsed in (0,217,448):
            step(-1,24)
            capture(action=op,elapsed=elapsed)
        if name == "cube":
            if op == 0: assert state[0] == 32
            if op == 1: assert state[7] < 128
            if op == 4: assert state[10] == 0
            if op == 5: assert state[11] >= 8
            if op == 7: assert state[:3] == [17,1,100]
    for k in range(1500):
        tod = (tod+1)%86400
        step(-1,1000)
        if k%17==0: step(10,0,k*13%240,k*7%240)
        if k%29==0: step(k%8)
    lib.sceneEnd()
    cases = dict(id=meta["id"], program=b64(program), base=base, atlas=b64(zlib.decompress(obj["atlas.rgbz"])),
                 cases=rows,invalid=invalid)
    args = ['node', ENGINE/'tests/scene_pixels.cjs', ENGINE/'web/worldbase.js']
    if ext:
        args.append(ENGINE/'web/scenepatch.js')
    result = subprocess.run(args, input=json.dumps(cases).encode(), stdout=subprocess.PIPE, check=True)
    assert len(set(pixels))>5 and b''.join(pixels)==result.stdout, name
    print(name, 'Lua 与实屏 / 网页像素一致', len(rows), '帧，拒绝损坏扩展', len(invalid))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--source", type=Path, default=ENGINE.parent/'packages/themes')
    p.add_argument("--preview", type=Path)
    p.add_argument("--names", choices=NAMES, nargs="+", default=NAMES)
    args = p.parse_args()
    canvas = Image.new("RGB",(240*len(args.names),240)) if args.preview else None
    with tempfile.TemporaryDirectory(prefix="scene33-") as folder:
        lib = ct.CDLL(str(compile_host(Path(folder))))
        lib.sceneOpen.argtypes = [ct.c_char_p,ct.c_uint,INFLATE]
        lib.sceneStep.argtypes = [ct.c_int]*5+[ct.POINTER(ct.c_int)]
        lib.sceneShot.argtypes = [ct.c_uint,ct.c_uint,ct.c_int,ct.c_uint,ct.c_uint,ct.POINTER(ct.c_uint16)]
        lib.sceneShot.restype = lib.sceneEnd.restype = None
        try:
            for i,name in enumerate(args.names):
                run(lib, args.source/(name+".zip"),canvas,i)
        finally:
            if os.name == "nt":
                import _ctypes
                _ctypes.FreeLibrary(lib._handle)
    if canvas:
        canvas.save(args.preview,quality=91,method=6)


if __name__ == "__main__":
    main()
