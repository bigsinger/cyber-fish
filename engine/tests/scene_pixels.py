"""在 MSVC x64 开发人员命令行或 GCC 环境下运行，另需 Node 和 Pillow。
对照实屏 Player::sprites 与 web/worldlive.js 的每一个 RGB565 像素。
"""
import argparse
import base64
import io
import json
import os
from pathlib import Path
import struct
import subprocess
import tempfile
from zipfile import ZipFile
import zlib

from test_scene_pack import sample, scene_pack

HERE = Path(__file__).resolve().parent
ENGINE = HERE.parent


def compile_host(folder):
    source = HERE / "scene_pixels.cpp"
    if os.name == "nt":
        exe = folder / "scene_pixels.exe"
        cmd = ["cl", "/nologo", "/EHsc", "/O2", "/utf-8", "/I"+str(ENGINE / "src"),
               "/Fo"+str(folder)+"\\", "/Fe"+str(exe), source]
    else:
        exe = folder / "scene_pixels"
        cmd = ["c++", "-std=c++17", "-O2", "-I"+str(ENGINE / "src"), source, "-o", exe]
    subprocess.run(cmd, check=True)
    return exe


def cases(meta, program):
    if meta["id"] == "sample.ease":
        for ms in (250, 750, 1000, 1750):
            yield dict(bg=0, style=0, mask=1, ms=ms, op=-1, elapsed=0, duration=0,
                       dt=0, brightness=100, mirror=0, vars=[1]+[0]*11)
        return
    if meta["id"] == "studio.lantern":
        for op, duration in enumerate(map(int, meta["durations"].split(","))):
            for i, age in enumerate((0, 197, duration//2, duration-1, duration)):
                yield dict(bg=i%2, style=0, mask=15 if i!=1 else 7, ms=2751+op*4109,
                           op=op, elapsed=age, duration=duration, dt=90 if i==1 else 0,
                           brightness=100, mirror=0, vars=[0]*12)
        return
    if meta["id"] == "sample.signal":
        for lamp, mask in [(0, 1), (1, 1), (1, 0)]:
            yield dict(bg=0, style=0, mask=mask, ms=300, op=-1, elapsed=0, duration=0,
                       dt=80, brightness=100, mirror=0, vars=[lamp]+[0]*11)
        return

    durations = list(map(int, meta["durations"].split(",")))
    for i in range(11):
        state = list(program[12:24])
        state[8] = i
        state[3] = max(0, (i-2)//3)
        state[11] = int(i % 2 == 0)
        op = i % 8
        duration = durations[op]
        # 对齐采样时刻，同时覆盖插帧、时长边界、长时间运行和 32 位回绕。
        for j, (ms, elapsed, dt) in enumerate([
            (0, 0, 0), (12345, 316, 89), (20111793, duration-1, 0),
            (0x80000037, duration-1, 1), (0xfffffffb, duration-2, 124)
        ]):
            yield dict(bg=i % 4, style=i % 3, mask=255 if j != 1 else i*19,
                       ms=ms, op=op, elapsed=elapsed, duration=duration, dt=dt,
                       brightness=100 if j < 4 else 63, mirror=j % 2, vars=state)
        yield dict(bg=i % 4, style=i % 3, mask=255, ms=0x80000037,
                   op=-1, elapsed=0, duration=0, dt=194, brightness=100, mirror=0, vars=state)


def ease_sample():
    meta, scene, images, atlas = sample()
    meta["id"] = "sample.ease"
    sprite = dict(scene["sprites"][0], x=10, w=1, h=1)
    scene["sprites"] = [
        dict(sprite, y=y, playback="pingpong",
             keyframes=[dict(atMs=0, ease=name), dict(atMs=1000, dx=64)])
        for y, name in enumerate(scene_pack.EASE)]
    scene["sprites"].append(dict(sprite, y=50, particles=dict(
        mode="burst", count=1, lifeMs=1000, vx=40, vy=-10, gravity=80, fadeMs=500)))
    return io.BytesIO(scene_pack.build(meta, scene, images, atlas))


def check_easing(data):
    # 六种缓动的四分之一进度和往返进度，独立核对坐标、重力、淡出和过期。
    def pixel(frame, x, y):
        return struct.unpack_from("<H", data, frame*115200+(y*240+x)*2)[0]
    for i in (0, 3):
        for y, x in enumerate([26, 10, 14, 38, 18, 20]):
            if pixel(i, x, y) != 0xffe0:
                raise AssertionError(f"缓动 {y} 在第 {i} 帧未抵达 {x}")
    if (pixel(0, 20, 50) != 0xffe0 or pixel(2, 50, 80) != 0x0088 or
            pixel(1, 40, 65) in (0xffe0, 0x0088)):
        raise AssertionError("抛物线、淡出或一次性发射不符合预期")


def compare(exe, archive, wasm_path):
    def encode(data):
        return base64.b64encode(data).decode("ascii")

    with ZipFile(archive) as z:
        meta = json.loads(z.read("manifest.json"))
        program = z.read("scene.bin")
        atlas = zlib.decompress(z.read("atlas.rgbz"))
        backgrounds = [zlib.decompress(z.read(f"scenes/{i}.rgbz")) for i in range(program[4])]
    rows = list(cases(meta, program))
    payload = bytearray(struct.pack("<II", len(program), len(rows)))
    payload.extend(program+atlas+b"".join(backgrounds))
    for row in rows:
        payload.extend(struct.pack("<4Ii4I12B", row["bg"], row["style"], row["mask"],
                                   (row["ms"]+row["dt"]) & 0xffffffff, row["op"],
                                   row["elapsed"]+row["dt"], row["duration"], row["brightness"],
                                   row["mirror"], *row["vars"]))
    native = subprocess.run([exe], input=payload, stdout=subprocess.PIPE, check=True).stdout
    invalid = []
    if meta["id"] == "sample.ease":
        check_easing(native)
        # 扩展块魔数、数量、顺序、时间戳、缓动、寿命及数量限制必须由两端共同拒绝。
        start = program.index(b"FX01")
        for at, value in [(start, 0), (start+4, 65), (start+5, 255), (start+6, 3),
                          (start+7, 1), (start+8, 2), (start+9, 1), (start+16, 6),
                          (start+25, 0), (-20, 65), (-19, 2), (-17, 255)]:
            bad = bytearray(program)
            bad[at] = value
            result = subprocess.run([exe], input=struct.pack("<II", len(bad), 0)+bad)
            if result.returncode != 4:
                raise AssertionError(f"C++ 未拒绝无效的 FX01 字段 {at}")
            invalid.append(encode(bad))
    fixtures = dict(id=meta["id"], program=encode(program), atlas=encode(atlas),
                    base=list(map(encode, backgrounds)), cases=rows, invalid=invalid)
    js = ["node", HERE / "scene_pixels.cjs", wasm_path]
    wasm = subprocess.run(js, input=json.dumps(fixtures).encode(), stdout=subprocess.PIPE,
                          check=True).stdout
    if len(native) != len(rows)*115200 or len(native) != len(wasm):
        raise AssertionError("帧数或像素数量不一致")
    if native != wasm:
        offset = next(i for i, (a, b) in enumerate(zip(native, wasm)) if a != b)
        index, pixel = divmod(offset//2, 57600)
        raise AssertionError(f"{meta['id']} 第 {index} 帧 ({pixel%240},{pixel//240}) 不同：{rows[index]}")
    print(meta["id"], len(rows), "帧", len(native)//2, "像素全部一致")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--wasm", type=Path, default=ENGINE / "web/worldlive.js")
    args = cli.parse_args()
    with tempfile.TemporaryDirectory(prefix="scene-pixels-") as tmp:
        exe = compile_host(Path(tmp))
        compare(exe, ENGINE.parent / "packages/themes/garden.zip", args.wasm)
        compare(exe, io.BytesIO(scene_pack.build(*sample())), args.wasm)
        compare(exe, ease_sample(), args.wasm)
        compare(exe, ENGINE.parent / "themes/lantern/lantern.zip", args.wasm)
