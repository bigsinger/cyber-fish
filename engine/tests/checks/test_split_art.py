"""在内存中测试 S3 图块拆分。默认使用仓库原图集和合成底图，不访问设备。

传入 --prepared 构建目录和 --archive 路径可以额外核对真实的 CFZ2 固件镜像。
"""
import argparse
import struct
import sys
import unittest
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import boxpack
import split_art

prepared = archive = None


def background_fixture():
    # 偶数帧直接压缩，奇数帧以相邻像素差记录，覆盖 0 和 65535 回绕。
    colors = bytearray()
    index = bytearray()
    data = bytearray()
    for i in range(18):
        pair = (65535 - i, i)
        raw = struct.pack("<HH", *pair) * 28800
        colors.extend(raw)
        if i & 1:
            delta = (pair[1] - pair[0]) & 65535
            encoded = struct.pack("<HH", pair[0], delta) + struct.pack("<HH", -delta & 65535, delta) * 28799
        else:
            encoded = raw
        stream = zlib.compress(encoded)
        index.extend(struct.pack("<II", len(stream) | ((i & 1) << 31), zlib.crc32(raw)))
        data.extend(stream)
    body = bytes(index + data)
    header = struct.pack("<4sIII", b"CFZ2", len(body), zlib.crc32(colors), zlib.crc32(body))
    return bytes(colors), header + body


class ArtSplit(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.box = boxpack.package(ROOT / "art/box.z")
        cls.raw, cls.archive = background_fixture()
        cls.parts = split_art.split(cls.box, cls.raw, cls.archive)

    def test_round_trip(self):
        self.assertEqual(split_art.restore(self.parts), (self.box, self.archive))
        self.assertEqual(split_art.merge(self.parts), (self.box, self.raw))
        slots = [i for ids in split_art.OWNERS.values() for i in ids]
        self.assertEqual(sorted(slots), [i for i in range(147) if i not in (49, 99)])
        farm = self.parts["farm"]
        # 六个幼苗图相同，包内只存 128，硬件索引仍保留 128..133。
        self.assertIn("图片/CBX1/128.rgbz", farm)
        self.assertFalse(any(f"图片/CBX1/{i}.rgbz" in farm for i in range(129, 134)))
        self.assertIn("图片/CBX1/140.rgbz", self.parts["common"])
        self.assertIn("图片/CBX1/136.rgbz", farm)
        self.assertEqual(len(self.parts["aquarium"]), 19)

    def test_optional_legacy_images(self):
        compact = split_art.compact(self.box)
        self.assertLess(len(compact), len(self.box))
        self.assertEqual(split_art.compact(compact), compact)
        old = split_art._blocks(self.box)
        retained = split_art._blocks(compact)
        self.assertEqual(retained, {i: row for i, row in old.items() if i not in split_art.LEGACY})
        self.assertIn(11, retained)  # 萌宠备用图
        pieces = split_art.split(compact, self.raw, self.archive)
        self.assertEqual(split_art.restore(pieces), (compact, self.archive))

    def test_selected_packs_only(self):
        old = split_art._blocks(self.box)
        for key in self.parts:
            with self.subTest(theme=key):
                take = {name: self.parts[name] for name in ("common", key)}
                with self.assertRaises(ValueError):
                    split_art.restore(take)
                box, archive = split_art.restore(take, partial=True)
                self.assertEqual(archive, self.archive if key == "aquarium" else b"")
                slots = split_art.OWNERS["common"] + split_art.OWNERS[key]
                self.assertEqual(split_art._blocks(box), {i: old[i] for i in slots})
        with self.assertRaises(ValueError):
            split_art.restore({"farm": self.parts["farm"]}, partial=True)

    def test_corruption(self):
        for key in ("common", "farm", "space", "aquarium"):
            files = self.parts[key]
            for name in (next(n for n in files if n.endswith(".bin")),
                         next(n for n in files if n.endswith(".rgbz"))):
                with self.subTest(key=key, name=name):
                    take = {owner: dict(self.parts[owner]) for owner in ("common", key)}
                    data = take[key].pop(name)
                    with self.assertRaises(ValueError):
                        split_art.restore(take, partial=True)
                    take[key][name] = data[:-1] + bytes([data[-1] ^ 1])
                    with self.assertRaises(ValueError):
                        split_art.restore(take, partial=True)
        for bad in (b"", self.box[:-1], self.box + b"\0"):
            with self.assertRaises(ValueError):
                split_art.split(bad, self.raw, self.archive)
        for bad in (b"", self.archive[:-1], self.archive + b"\0"):
            with self.assertRaises(ValueError):
                split_art.split(self.box, self.raw, bad)
        with self.assertRaises(ValueError):
            split_art.split(self.box, b"\0" * len(self.raw), self.archive)
        for bad in (zlib.compress(b"abc") + b"extra", zlib.compress(bytes(65536))):
            with self.assertRaises(ValueError):
                split_art._inflate(bad, 3)

    def test_prepared(self):
        if not prepared:
            self.skipTest("未指定 --prepared，跳过外部构建产物")
        box = (prepared / "art/box.bin").read_bytes()
        rgb = (prepared / "art/themes.bin").read_bytes()
        packed = archive.read_bytes() if archive else None
        parts = split_art.split(box, rgb, packed)
        self.assertEqual(split_art.merge(parts), (box, rgb))
        if packed is not None:
            self.assertEqual(split_art.restore(parts), (box, packed))
        print("每包图块字节数", {key: sum(map(len, files.values())) for key, files in parts.items()})


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prepared", type=Path)
    parser.add_argument("--archive", type=Path, help="与该目录对应的 CFZ2 压缩镜像")
    args = parser.parse_args()
    prepared, archive = args.prepared, args.archive
    if archive and not prepared:
        parser.error("--archive 需同时指定 --prepared")
    unittest.main(argv=[sys.argv[0]], verbosity=2)
