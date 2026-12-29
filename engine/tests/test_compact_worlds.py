"""离线对比两套原生主题的原图和精简图。无需设备或预先生成的发行 ZIP。"""
from io import BytesIO
import json
import math
from pathlib import Path
import statistics
import sys
import unittest
from zipfile import ZipFile
import zlib

from PIL import Image, ImageChops, ImageStat

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "engine/tools"))
import bundlepack
import native_pack
from compact_worlds import COLORS, RAW_BYTES, SIZE, compact


def rgb(blob):
    data = zlib.decompress(blob)
    if len(data) != RAW_BYTES:
        raise ValueError("RGB565 图块尺寸不符")
    return Image.frombytes("RGB", SIZE, data, "raw", "BGR;16")


def psnr(a, b):
    mse = sum(ImageStat.Stat(ImageChops.difference(a, b)).sum2) / (a.width * a.height * 3)
    return 10 * math.log10(255**2 / mse) if mse else math.inf


def luma_ssim(a, b):
    """在亮度通道上按 8×8 非重叠窗口求总体方差和协方差，再取各窗口均值。"""
    x, y = (im.convert("L").tobytes() for im in (a, b))
    w, h = a.size
    c1, c2 = (255 * .01)**2, (255 * .03)**2
    scores = []
    for row in range(0, h, 8):
        for col in range(0, w, 8):
            indices = [(row + j) * w + col for j in range(8)]
            u, v = (b"".join(buf[i:i+8] for i in indices) for buf in (x, y))
            m, n = sum(u) / 64, sum(v) / 64
            var = (sum(t*t for t in u) + sum(t*t for t in v)) / 64 - m*m - n*n
            cov = sum(s*t for s, t in zip(u, v)) / 64 - m*n
            scores.append((2*m*n + c1) * (2*cov + c2) / ((m*m + n*n + c1) * (var + c2)))
    return statistics.mean(scores)


class Worlds(unittest.TestCase):
    def test_input(self):
        solid = zlib.compress(bytes(RAW_BYTES))
        self.assertEqual(compact(solid), solid)
        for data in (b"", solid + solid, solid[:-1], zlib.compress(bytes(RAW_BYTES - 1)),
                     zlib.compress(bytes(RAW_BYTES + 1))):
            with self.assertRaises(ValueError):
                compact(data)

    def test_sparse_validation(self):
        mode=bundlepack.IDS.index("pets")
        tile=zlib.compress(bytes(RAW_BYTES))
        payload={"scenes/0.rgbz":tile, "scenes/3.rgbz":tile}
        for broken in (None,b"",b"\x09",b"\x09\x00\x00",b"\0\0",b"\x49\0",b"\x01\0",b"\x19\0"):
            buf=BytesIO()
            with ZipFile(buf,"w") as z:
                if broken is not None:
                    z.writestr(bundlepack.SCENE_MASK,broken)
                for key,val in payload.items():
                    z.writestr(key,val)
            with ZipFile(buf) as z, self.assertRaises(ValueError):
                bundlepack.read_tiles(z,mode)
        meta,policy=bundlepack.official_policy(mode)
        with self.assertRaises(ValueError):
            bundlepack.build(meta,[None]*6,{"policy.bin":policy})
        with self.assertRaises(ValueError):
            bundlepack.build(bundlepack.manifest(mode),[tile]+[None]*5)
        with self.assertRaises(ValueError):
            bundlepack.build(meta,[tile]*6,{"policy.bin":policy,bundlepack.SCENE_MASK:b"\1\0"})

    def test_worlds(self):
        total = 0
        for theme in ("pets", "faith"):
            mode = bundlepack.IDS.index(theme)
            row = json.loads((ROOT / "themes/native" / (theme + ".json")).read_bytes())
            originals = [bundlepack.image(ROOT / f"engine/art/worlds/{k:02d}.webp", 240)
                         for k in bundlepack.IMAGES[mode]]
            meta, policy = bundlepack.official_policy(mode)
            before = bundlepack.build(meta, originals, {"policy.bin": policy}, modules=True)
            after = native_pack.build(row, modules=True)
            total += len(after)
            self.assertLess(len(after), len(before) * .55)
            self.assertEqual(native_pack.build(row,BytesIO(after),modules=True),after)
            self.assertEqual(native_pack.build(row,BytesIO(before),modules=True),before)
            keep=bundlepack.SCENE_SLOTS[theme]
            quality, structure = [], []
            with ZipFile(BytesIO(before)) as old, ZipFile(BytesIO(after)) as new:
                mask=sum(1<<i for i in keep).to_bytes(2,"little")
                self.assertEqual(new.read(bundlepack.SCENE_MASK),mask)
                removed={f"scenes/{i}.rgbz" for i in range(len(originals)) if i not in keep}
                self.assertEqual(set(old.namelist())-removed, set(new.namelist())-{bundlepack.SCENE_MASK})
                self.assertEqual(bundlepack.read_tiles(new,mode),
                                 [compact(t) if i in keep else None for i,t in enumerate(originals)])
                for path in old.namelist():
                    if path in removed:
                        continue
                    source, result = old.read(path), new.read(path)
                    if not path.endswith(".rgbz"):
                        self.assertEqual(source, result)
                        continue
                    self.assertEqual(result, compact(result))
                    a, b = rgb(source), rgb(result)
                    self.assertIsNotNone(b.getcolors(COLORS))
                    quality.append(psnr(a, b))
                    structure.append(luma_ssim(a, b))
            self.assertEqual(len(quality), len(keep))
            self.assertGreater(min(quality), 31)
            self.assertGreater(min(structure), .975)
            print(f"{theme} {len(before)} → {len(after)} B，"
                  f"PSNR {statistics.mean(quality):.3f} dB，亮度 SSIM {statistics.mean(structure):.5f}")
        self.assertLess(total, 600000)


if __name__ == "__main__":
    unittest.main()
