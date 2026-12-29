"""用仿真闪存验证 3.2 首次迁移。只读仓库中的发行包，不需要设备或私人备份。"""
from io import BytesIO
from pathlib import Path
import zlib
import struct
import sys
import tempfile
import unittest
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "engine/tools"))
import bundlepack as bp
import module_upgrade as up


class Migration(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.folder = ROOT / "packages"
        cls.packs = {k: (cls.folder / (k + ".zip")).read_bytes() for k in bp.IDS}
        cls.old = {}
        for i, name in enumerate(bp.IDS):
            with ZipFile(BytesIO(cls.packs[name])) as z:
                tiles = [z.read(f"scenes/{j}.rgbz") for j in range(len(bp.IMAGES[i]))]
                cls.old[name] = bp.build(bp.manifest(i), tiles)
        cls.old["garden"] = (cls.folder / "v3/garden.zip").read_bytes()
        # 沿用出厂目录的 9 个槽位，再模拟一个用户安装的独立场景。
        first, second = bp.seed_data(cls.old)
        raw = bytearray(b"\xff") * 0x1000000
        raw[up.DIR:up.DIR+len(first)] = first
        raw[0xba0000:0xba0000+len(second)] = second
        _, _, h = up.directory(raw)
        head = bytearray(h)
        n = head[up.START:up.START+up.PAGES].count(0)
        data = cls.old["garden"]
        i = up.PAGES - n
        pages = (len(data) + up.PAGE - 1)//up.PAGE
        struct.pack_into("<I", head, 12 + 4*9, len(data))
        struct.pack_into("<I", head, 80 + 4*9, zlib.crc32(data))
        head[up.START+i:up.START+i+pages] = bytes([10])*pages
        struct.pack_into("<I", head, 1020, zlib.crc32(head[:1020]))
        raw[up.DIR:up.DIR+len(head)] = head
        raw[up.offset(i):up.offset(i)+len(data)] = data
        cls.raw = bytes(raw)

    def test_exact_rollback_and_untouched_slots(self):
        seq, pos, h = up.directory(self.raw)
        expected = [*self.packs.values(), self.old["garden"]]
        updated = bytearray(self.raw)
        blocks = up.plan(self.raw, self.folder)
        self.assertEqual(list(blocks)[-1], up.DIR + up.PAGE)
        free = {up.offset(i) for i,v in enumerate(h[up.START:up.START+up.PAGES]) if not v}
        for start, block in blocks.items():
            if start != up.DIR + up.PAGE:
                self.assertTrue(set(range(start, start+len(block), up.PAGE)) <= free)
            updated[start:start+len(block)] = block
        rev, _, newdir = up.directory(updated)
        self.assertEqual(rev, seq + 1)
        for i, old in enumerate(self.old.values()):
            self.assertEqual(up.payload(updated, h, i), old)
            self.assertEqual(up.payload(updated, newdir, i), expected[i])
        self.assertEqual(updated[pos:pos+up.PAGE], self.raw[pos:pos+up.PAGE])
        with self.assertRaises(ValueError):
            up.plan(updated, self.folder)

    def test_bad_input(self):
        with self.assertRaises(ValueError):
            up.plan(self.raw[:-1], self.folder)
        corrupted = bytearray(self.raw)
        corrupted[up.offset(0)] ^= 1
        with self.assertRaises(ValueError):
            up.plan(corrupted, self.folder)
        with tempfile.TemporaryDirectory() as folder:
            target = Path(folder) / "fireworks.zip"
            entries = up.entries(self.packs["fireworks"])
            data = bytearray(entries["play.bin"])
            data[-5] ^= 1
            entries["play.bin"] = data
            with ZipFile(target, "w") as z:
                for k, v in entries.items():
                    z.writestr(k, v)
            with self.assertRaisesRegex(ValueError, "出厂模块"):
                up.plan(self.raw, Path(folder))


if __name__ == "__main__":
    unittest.main()
