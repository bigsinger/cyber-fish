"""在 MSVC x64 开发人员命令行或 GCC 环境下运行，另需 Node 和 Pillow。
对照实屏 Player::sprites 与 web/worldlive.js 的每一个 RGB565 像素。
"""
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


def compare(exe, archive):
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
    fixtures = dict(program=encode(program), atlas=encode(atlas), base=list(map(encode, backgrounds)),
                    cases=rows)
    js = ["node", HERE / "scene_pixels.cjs", ENGINE / "web/worldlive.js"]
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
    with tempfile.TemporaryDirectory(prefix="scene-pixels-") as tmp:
        exe = compile_host(Path(tmp))
        compare(exe, ENGINE.parent / "packages/v3/garden.zip")
        compare(exe, io.BytesIO(scene_pack.build(*sample())))
