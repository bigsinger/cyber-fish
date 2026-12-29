"""无 Lua 的 SCN3 小样。直接运行测试，可用 --out 临时文件路径 另存样例。"""
import argparse
import io
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
from zipfile import ZipFile, ZIP_STORED
import zlib

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import scene_pack


def sample():
    meta = dict(api=3, id="sample.signal", name="信号灯", version="1.0.0", renderer="scene",
                width=240, height=240, elements=1, durations=",".join(["1000"]*8))
    scene = dict(backgrounds=["深蓝"], styles=["常亮"], elements=["信号灯"],
                 actions=["点亮", "熄灭", "加一", "减一", "清零", "随机", "计时", "停止"],
                 labels=["灯光", "计数", "秒数"], clickOp=0,
                 sprites=[dict(sx=0, sy=0, w=32, h=32, x=104, y=104,
                               element=0, variable=0, lo=1, hi=1)],
                 rules=[dict(event=e, targetVar=var, kind=k, value=v)
                        for e, var, k, v in [(0, 0, 0, 1), (1, 0, 0, 0), (2, 1, 1, 1),
                                             (3, 1, 2, 1), (4, 1, 0, 0), (5, 1, 3, 99),
                                             (6, 3, 0, 1), (7, 3, 0, 0)]])
    scene["rules"].append(dict(event=8, conditionVar=3, lo=1, targetVar=2, kind=1, value=1))
    atlas = Image.new("RGBA", (512, 512))
    atlas.paste("#ffff00", (0, 0, 32, 32))
    return meta, scene, [Image.new("RGB", (240, 240), "#001040")], atlas


class ScenePack(unittest.TestCase):
    def test_plain(self):
        meta, scene, images, atlas = sample()
        payload = scene_pack.build(meta, scene, images, atlas)
        with ZipFile(io.BytesIO(payload)) as z:
            self.assertEqual(z.namelist(), ["manifest.json", "scene.bin", "scenes/0.rgbz", "atlas.rgbz"])
            self.assertTrue(all(f.compress_type == ZIP_STORED for f in z.infolist()))
            self.assertEqual(json.loads(z.read("manifest.json")), meta)
            table = z.read("scene.bin")
            self.assertEqual(table[:24], b"SCN3"+bytes([1, 1, 1, 8, 1, 9, 0, 0])+bytes(12))
            self.assertEqual(table[120:152], "点亮".encode().ljust(32, b"\0"))
            self.assertEqual(len(table), 24+14*32+30+9*8)
            self.assertEqual(struct.unpack_from("<4H2h6B", table, 24+14*32),
                             (0, 0, 32, 32, 104, 104, 1, 0, 0, 1, 1, 255))
            self.assertEqual(table[-72:-64], bytes([0, 255, 0, 255, 0, 0, 1, 100]))
            self.assertEqual(table[-8:], bytes([8, 3, 1, 255, 2, 1, 1, 100]))
            self.assertEqual(zlib.decompress(z.read("scenes/0.rgbz")), b"\x88\0" * 57600)
            pixels = zlib.decompress(z.read("atlas.rgbz"))
            self.assertEqual(pixels[:66], b"\xe0\xff"*32 + b"\x1f\xf8")

    def test_optional_assets(self):
        import wave
        with tempfile.TemporaryDirectory(prefix="scene-assets-") as tmp:
            folder = Path(tmp)
            Image.new("RGBA", (64, 64), "#00ffff").save(folder / "element.png")
            with wave.open(str(folder / "effect.wav"), "wb") as w:
                w.setparams((1, 2, 16000, 0, "NONE", ""))
                w.writeframes(bytes(3200))
            payload = scene_pack.build(*sample(), assets=folder)
            with ZipFile(io.BytesIO(payload)) as z:
                self.assertEqual(len(zlib.decompress(z.read("element.rgbz"))), 8192)
                self.assertEqual(len(z.read("effect.wav")), 3244)

    def test_fx01(self):
        _, scene, *_ = sample()
        plain = scene_pack.scene_bin(scene)
        sprite = scene["sprites"][0]
        sprite.update(w=8, h=8, playback="pingpong", particles=dict(count=64),
                      keyframes=[dict(atMs=0, ease="smoothstep"), dict(atMs=1000, dx=-12)])
        program = scene_pack.scene_bin(scene)
        self.assertEqual(program[len(plain):len(plain)+9], b"FX01"+bytes([1, 0, 2, 2, 1]))
        self.assertEqual(len(program)-len(plain), 5+4+2*8+20)
        for patch in [
            dict(keyframes=[]), dict(keyframes=[dict(atMs=0), dict(atMs=0)]),
            dict(playback="slow"), dict(keyframes=[dict(atMs=0), dict(atMs=1, ease="unknown")]),
            dict(keyframes=[dict(atMs=0), dict(atMs=1, dx=-513)]), dict(particles=dict(count=0)),
            dict(particles=dict(count=65)), dict(particles=dict(count=1, lifeMs=500, fadeMs=501)),
            dict(particles=dict(count=5, gravity=1025)), dict(particles=dict(count=4, mode="rain")),
            dict(w=33), dict(w=32, h=32)
        ]:
            with self.subTest(patch=patch), self.assertRaises(ValueError):
                scene_pack.scene_bin(dict(scene, sprites=[dict(sprite, **patch)]))
        with self.assertRaises(ValueError):
            scene_pack.scene_bin(dict(scene, sprites=[sprite]*3))

    def test_lantern(self):
        src = Path(__file__).resolve().parents[2] / "themes/lantern"
        with tempfile.TemporaryDirectory(prefix="lantern-") as tmp:
            folder = Path(tmp)
            out = folder / "lantern.zip"
            subprocess.run([sys.executable, "-B", src / "build.py", "--out", out,
                            "--export", folder], check=True)
            self.assertEqual(out.read_bytes(), scene_pack.pack(folder))
            with ZipFile(src / "lantern.zip") as release, ZipFile(out) as rebuilt:
                self.assertNotIn("main.lua", release.namelist())
                self.assertEqual(release.namelist(), rebuilt.namelist())
                for entry in release.namelist():
                    a, b = release.read(entry), rebuilt.read(entry)
                    if entry.endswith(".rgbz"):
                        a, b = zlib.decompress(a), zlib.decompress(b)
                    self.assertTrue(a == b, entry)

    def test_garden(self):
        root = Path(__file__).resolve().parents[2]
        with tempfile.TemporaryDirectory(prefix="garden-") as tmp:
            folder = Path(tmp)
            out = folder / "garden.zip"
            subprocess.run([sys.executable, "-B", root / "themes/garden/build.py", "--out", out,
                            "--export", folder], check=True)
            self.assertEqual(out.read_bytes(), scene_pack.pack(folder))
            # 跨主机比较解压后的图块，避免不同 zlib 版本影响判断。
            with ZipFile(root / "packages/themes/garden.zip") as release, ZipFile(out) as rebuilt:
                self.assertEqual(release.namelist(), rebuilt.namelist())
                for entry in release.namelist():
                    expected, actual = release.read(entry), rebuilt.read(entry)
                    if entry.endswith(".rgbz"):
                        expected, actual = zlib.decompress(expected), zlib.decompress(actual)
                    self.assertTrue(expected == actual, f"发布包与源码不一致：{entry}")

    def test_boundaries(self):
        meta, scene, *_ = sample()
        with self.assertRaises(ValueError):
            scene_pack.manifest(dict(meta, id="cyber.signal"), 1)
        for field, patch in [
            ("sprites", dict(w=241)), ("sprites", dict(x=-513)), ("sprites", dict(lo=2)),
            ("sprites", dict(sx=481)), ("sprites", dict(motion=5)), ("sprites", dict(element=1)),
            ("rules", dict(lo=2, hi=1)), ("rules", dict(targetVar=12)), ("rules", dict(probability=0))
        ]:
            broken = {**scene, field: [{**scene[field][0], **patch}]}
            with self.subTest(patch=patch), self.assertRaises(ValueError):
                scene_pack.scene_bin(broken)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__, add_help=False)
    cli.add_argument("--out", type=Path)
    args, rest = cli.parse_known_args()
    if args.out:
        args.out.write_bytes(scene_pack.build(*sample()))
    unittest.main(argv=[sys.argv[0], *rest])
