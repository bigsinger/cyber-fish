"""直接运行可校验 REF1 打包。scene_host.py 再用板端 C++ 解析所有样例。"""
from io import BytesIO
import json
from pathlib import Path
import tempfile
import unittest
import wave
from zipfile import ZipFile

from PIL import Image
from test_scene_pack import sample, scene_pack
import native_pack
import resource_refs

ROOT = Path(__file__).resolve().parents[2]
ASSETS = ["public/notes/15", "public/audio/0", "public/audio/10",
          "theme/effect.wav", "theme/element.rgbz",
          {"ref": "public/decor/43", "x": 120, "y": 239}]


def fixtures(folder):
    (folder / "resources.json").write_text(json.dumps(ASSETS), encoding="utf8")
    Image.new("RGB", (64, 64), "#ffff00").save(folder / "element.png")
    with wave.open(str(folder / "effect.wav"), "wb") as audio:
        audio.setparams((1, 2, 16000, 0, "NONE", ""))
        audio.writeframes(bytes(3200))
    return native_pack.bp.attachments(folder)


class ResourceRefs(unittest.TestCase):
    def test_attachments(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            files = fixtures(folder)
            self.assertEqual(files["refs.bin"], b"REF1"+bytes([0, 128, 1, 4, 3, 43, 120, 239]))
            payload = scene_pack.build(*sample(), assets=folder)
            with ZipFile(BytesIO(payload)) as z:
                self.assertEqual(z.read("refs.bin"), files["refs.bin"])
            (folder / "resources.json").unlink()
            (folder / "refs.bin").write_bytes(files["refs.bin"])
            self.assertEqual(native_pack.bp.attachments(folder), files)
            (folder / "effect.wav").unlink()
            with self.assertRaises(ValueError):
                native_pack.bp.attachments(folder)

    def test_boundaries(self):
        for data in [None, [], {}, ["public/notes/0"], ["public/notes/16"], ["public/audio/11"],
                     ["public/audio/01"], ["theme/../effect.wav"], ["theme/effect.wav"],
                     ["theme/element.rgbz"], ["public/decor/32"], ["public/notes/1"] * 2,
                     [dict(ref="public/decor/30", x=0, y=0)], [dict(ref="public/decor/31", x=0, y=0)],
                     [dict(ref="public/decor/42", x=True, y=0)], [dict(ref="public/decor/42", x=1, y=240)],
                     [dict(ref=f"public/decor/{i}", x=1, y=2) for i in range(10)]]:
            with self.subTest(data=data), self.assertRaises(ValueError):
                resource_refs.encode(data, {})
        full = [f"public/notes/{i}" for i in range(1, 16)] + [f"public/audio/{i}" for i in range(11)]
        full += [dict(ref=f"public/decor/{i}", x=0, y=239) for i in range(9)]
        self.assertEqual(len(resource_refs.encode(full, {})), 36)


def check_packages(archive, accept):
    with tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp)
        assets = fixtures(folder)
        for name in native_pack.bp.IDS:
            base = ROOT / "packages/themes" / (name + ".zip")
            row = json.loads((ROOT / "themes/native" / (name + ".json")).read_text("utf8"))
            with ZipFile(base) as z:
                old = {k: z.read(k) for k in z.namelist()}
            new = native_pack.build(row, base, assets=folder)
            if not accept(archive({**old, **assets})) or not accept(new):
                raise AssertionError(f"原生包 {name} 无法引用资源")
            with ZipFile(BytesIO(new)) as z:
                if z.read("refs.bin") != assets["refs.bin"]:
                    raise AssertionError(f"策略包 {name} 丢失引用表")
        with ZipFile(ROOT / "packages/themes/garden.zip") as z:
            garden = {k: z.read(k) for k in z.namelist()}
        valid = {**assets, **garden}
        if not accept(archive(valid)) or not accept(scene_pack.build(*sample(), assets=folder)):
            raise AssertionError("SCN3 无法引用资源")
        ref = assets["refs.bin"]
        broken = [ref[:-1], b"REF2"+ref[4:], b"REF1"+bytes(5),
                  ref[:4]+bytes([1])+ref[5:], ref[:7]+bytes([8])+ref[8:],
                  ref[:8]+bytes([4])+ref[9:], ref[:9]+bytes([30, 1, 1]),
                  ref[:9]+bytes([44, 1, 1]), ref[:9]+bytes([255, 1, 1]),
                  ref[:10]+bytes([240, 0]), ref+ref[-3:], ref+bytes(range(27))]
        invalid = [{**valid, "refs.bin": data} for data in broken]
        invalid.extend({k: v for k, v in valid.items() if k != name}
                       for name in ("element.rgbz", "effect.wav"))
        for i, files in enumerate(invalid):
            if accept(archive(files)):
                raise AssertionError(f"板端接受了无效资源引用 {i}")
            try:
                resource_refs.validate(files["refs.bin"], files)
            except ValueError:
                continue
            raise AssertionError(f"打包器接受了无效资源引用 {i}")
        print(f"原九包、九份策略、养花、信号灯引用及 {len(invalid)} 个无效 REF1 拒绝测试通过")


if __name__ == "__main__":
    unittest.main()
