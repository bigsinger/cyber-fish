"""离线验证正式 ZIP、保留升级和十四玩法初装。只在临时目录写测试副本。"""
import hashlib
import json
import os
import shutil
import struct
import sys
import tempfile
import unittest
import warnings
import zipfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools" / "flash"))
from firmware import _resources, inspect_package, make_plan, packages_in

PACKAGES = ROOT / "packages"
SPEAKER = PACKAGES / "firmware" / "esp32-s3-bank-speaker.zip"
SILENT = PACKAGES / "firmware" / "esp32-s3-bank-aquarium.zip"
APP = "app-0x010000.bin"
IDS = ("aquarium", "fireworks", "farm", "pets", "grassland", "space", "market", "city",
       "faith", "garden", "solar", "hearth", "clock", "cube")


def unpack(path):
    with zipfile.ZipFile(path) as z:
        return {name: z.read(name) for name in z.namelist()}


class FirmwareTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.files = unpack(SPEAKER)
        cls.speaker = inspect_package(SPEAKER)
        cls.silent = inspect_package(SILENT)

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.folder = self.root / "packages" / "firmware"
        self.folder.mkdir(parents=True)
        self.copy = self.folder / SPEAKER.name

    def repack(self, changes, duplicate=False):
        files = dict(self.files, **changes)
        with zipfile.ZipFile(self.copy, "w") as z:
            for name, blob in files.items():
                if blob is not None:
                    z.writestr(name, blob)
            if duplicate:
                with warnings.catch_warnings():
                    warnings.simplefilter("ignore", UserWarning)
                    z.writestr(APP, files[APP])

    def test_discovery(self):
        self.assertEqual(packages_in(self.root), [])
        shutil.copyfile(SPEAKER, self.copy)
        older = self.folder / "older.zip"
        shutil.copyfile(SPEAKER, older)
        os.utime(older, (1000000000, 1000000000))
        silent = self.folder / SILENT.name
        shutil.copyfile(SILENT, silent)
        (self.folder / "broken.zip").write_bytes(b"PK")
        shutil.copyfile(PACKAGES / "engine-speaker.zip", self.folder / "engine.zip")
        self.assertEqual(packages_in(self.root), [self.copy, older, silent])

    def test_official_and_no_resource_changes(self):
        for fw, board, count, layout in ((self.speaker, "s3-speaker", 9, "88b6bf4e"),
                                         (self.silent, "s3-xiaozhi", 1, "543b9e52")):
            self.assertEqual((fw.hardware, fw.theme_count, fw.layout), (board, count, layout))
            self.assertRegex(fw.build, r"^[a-f0-9]{16}$")
            expected = {int(name[-10:-4], 16): data for name, data in unpack(fw.path).items()
                        if name.endswith(".bin")}
            self.assertEqual(fw.app_size, len(expected[0x10000]))
            self.assertEqual(len(expected), 7)
            assets = {addr: expected[addr] for addr in (0x400000, 0x800000, 0xB00000)}
            self.assertEqual(_resources(assets, board == "s3-speaker"), layout)
            for mode in ("factory", "upgrade"):
                plan = make_plan(fw, mode)
                self.assertEqual((plan.mode, plan.hardware, plan.theme_count, plan.layout, plan.app_size),
                                 (mode, board, count, layout, fw.app_size))
                self.assertEqual(plan.segments, expected)

    def test_expansion_independent_page_reader(self):
        self.assertTrue(self.speaker.can_expand)
        before = SPEAKER.read_bytes()
        plan = make_plan(self.speaker, "factory", expand=True)
        self.assertEqual(SPEAKER.read_bytes(), before)
        self.assertEqual(plan.theme_count, 14)
        original = make_plan(self.speaker, "upgrade")
        for addr, data in original.segments.items():
            if addr != 0x860000:
                self.assertEqual(plan.segments[addr], data)
        # 按 14 份实际 ZIP 独立核算占页，精简后可能全部放入第一段。
        total = 8192 + sum(((PACKAGES / "themes" / (name + ".zip")).stat().st_size + 4095)
                           // 4096 * 4096 for name in IDS)
        self.assertEqual(len(plan.segments[0x860000]), min(0x1A0000, total))
        self.assertEqual(0xBA0000 in plan.segments, total > 0x1A0000)
        second = plan.segments.get(0xBA0000, b"")
        self.assertEqual(len(second), max(0, total - 0x1A0000))
        self.assertLessEqual(len(second), 0x160000)
        bank = plan.segments[0x860000] + second
        self.assertEqual(struct.unpack_from("<4sII", bank), (b"CBP2", 2, 1))
        self.assertEqual(zlib.crc32(bank[:1020]), struct.unpack_from("<I", bank, 1020)[0])
        self.assertEqual(bank[1024:8192], b"\xff" * 7168)
        for i, name in enumerate(IDS):
            blob = (PACKAGES / "themes" / (name + ".zip")).read_bytes()
            self.assertEqual(struct.unpack_from("<I", bank, 12+4*i)[0], len(blob))
            self.assertEqual(struct.unpack_from("<I", bank, 80+4*i)[0], zlib.crc32(blob))
            pages = b"".join(bank[(j+2)*4096:(j+3)*4096] for j, owner in enumerate(bank[148:914])
                             if owner == i+1)
            self.assertEqual(pages, blob.ljust((len(blob)+4095)//4096*4096, b"\xff"))

    def test_expansion_constraints(self):
        self.assertFalse(self.silent.can_expand)
        with self.assertRaises(ValueError):
            make_plan(self.silent, "factory", True)
        with self.assertRaises(ValueError):
            make_plan(self.speaker, "upgrade", True)
        with self.assertRaises(ValueError):
            make_plan(self.speaker, "erase")
        shutil.copyfile(SPEAKER, self.copy)
        self.assertFalse(inspect_package(self.copy).can_expand)
        for name in ("catalog.json", "common.zip", "engine-speaker.zip"):
            shutil.copyfile(PACKAGES / name, self.folder.parent / name)
        themes = self.folder.parent / "themes"
        shutil.copytree(PACKAGES / "themes", themes)
        paired = inspect_package(self.copy)
        self.assertTrue(paired.can_expand)
        shutil.copyfile(themes / "cube.zip", themes / "clock.zip")
        self.assertFalse(inspect_package(self.copy).can_expand)
        with self.assertRaises(ValueError):
            make_plan(paired, "factory", True)
        self.assertEqual(make_plan(paired, "upgrade").theme_count, 9)

    def test_changed_file_after_selection(self):
        shutil.copyfile(SPEAKER, self.copy)
        fw = inspect_package(self.copy)
        shutil.copyfile(SILENT, self.copy)
        with self.assertRaises(ValueError):
            make_plan(fw, "factory")

    def test_reject_bad_container(self):
        raw = SPEAKER.read_bytes()
        for data in (b"", b"not a zip", raw[:400], raw[:-1], raw + b"more", raw[:50] + b"bad" + raw[53:]):
            self.copy.write_bytes(data)
            with self.assertRaises(ValueError):
                inspect_package(self.copy)
        self.repack({}, duplicate=True)
        with self.assertRaises(ValueError):
            inspect_package(self.copy)
        for changes in ({APP: None}, {"../extra.bin": b"x"}, {"app-0x009000.bin": b"x"},
                        {"bootloader-0x000000.bin": bytes(32769)}, {"清单.json": b"{}"},
                        {"清单.json": json.dumps({"hardware": "s3-xiaozhi"}).encode()}):
            with self.subTest(keys=list(changes)):
                self.repack(changes)
                with self.assertRaises(ValueError):
                    inspect_package(self.copy)

    def test_reject_repacked_damaged_segments(self):
        for name, data in self.files.items():
            if not name.endswith(".bin"):
                continue
            with self.subTest(name=name):
                changed = bytearray(data)
                changed[-1] ^= 1
                self.repack({name: changed})
                with self.assertRaises(ValueError):
                    inspect_package(self.copy)
        for pos in (0, 1, 3, 12, 23, 28):
            with self.subTest(position=pos):
                changed = bytearray(self.files[APP])
                changed[pos] = 255
                changed[-32:] = hashlib.sha256(changed[:-32]).digest()
                self.repack({APP: changed})
                with self.assertRaises(ValueError):
                    inspect_package(self.copy)

    def test_reject_mixed_hardware_and_wrong_app_markers(self):
        self.repack({APP: unpack(SILENT)[APP]})
        with self.assertRaises(ValueError):
            inspect_package(self.copy)
        for marker in (b"CBR1-88b6bf4e", b"speaker-v1", b"XiaoZhi 1.54 ST7789", b"CBP2-S3"):
            with self.subTest(marker=marker):
                # 两字节做相同修改，保留段异或校验，再生成正确的镜像摘要。
                app = bytearray(self.files[APP])
                self.assertIn(marker, app)
                while marker in app:
                    pos = app.index(marker)
                    app[pos] ^= 8
                    app[pos+1] ^= 8
                app[-32:] = hashlib.sha256(app[:-32]).digest()
                self.repack({APP: app})
                with self.assertRaises(ValueError):
                    inspect_package(self.copy)

    def test_reject_bad_page_map_even_with_recalculated_crc(self):
        key = "bundles-a-0x860000.bin"
        bank = bytearray(self.files[key])
        bank[148] = 2
        struct.pack_into("<I", bank, 1020, zlib.crc32(bank[:1020]))
        self.repack({key: bank})
        with self.assertRaises(ValueError):
            inspect_package(self.copy)


if __name__ == "__main__":
    unittest.main()
