"""在 PC 验证统一构建中的资源与选包。测试不会生成硬件程序或使用串口。"""
from pathlib import Path
import json
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "engine"))
import pack
from art_archive import pixel_art
import portable_art

build = pack.adapter


class PortableBank(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        raw, _ = pixel_art()
        cls.rows = bytes(portable_art.encode(portable_art.basic_images(raw)))
        cls.fish = (ROOT / "packages/themes/aquarium.zip").read_bytes()

    def test_shared_bank(self):
        fixed = []
        for target, address in build.PORTS.items():
            with tempfile.TemporaryDirectory() as tmp:
                work = Path(tmp)
                plan = build.portable_assets(work, target, self.rows)
                parsed, parts = build.bank.read(work / "resources")
                self.assertEqual(plan, parsed)
                self.assertEqual(parts["aquarium"]["play.zip"], self.fish)
                bank = build.bank.image(parsed, parts)
                self.assertEqual(bank[48:], self.rows)
                fixed.append(bank)
                self.assertIn("artStart=" + str(address), (work / "src/portablelayout.h").read_text())
                self.assertLessEqual(address + build.ART_BYTES, build.PLAY_START)
                self.assertLessEqual(build.PLAY_START + build.PLAY_BYTES, 0x300000)
                # 验证发行目录和组包边界。测试替身仅代替平台镜像，不能用于烧录。
                files = {name: b"test only" for name in pack.platform_files(target)}
                files[pack.platform_files(target)[-1]] = ("CBR1-" + plan["layout"]).encode()
                files[pack.art_file(target)] = bank
                out = work / "packages"
                pack._publish(plan, parts, files, out, hardware=target)
                with patch.object(build, "driver"), patch.object(build.build, "validate_app"):
                    result, stats = pack.compose(out, hardware=target, flash=4)
                self.assertEqual(stats["themes"], ["aquarium"])
                self.assertEqual(stats["audio"], 0)
                self.assertEqual(stats["total"], sum(map(len, result.values())))
                data = result["bundles-a-0x280000.bin"]
                self.assertEqual(data[:4], b"CBP2")
                self.assertEqual(data[8192:8192+len(self.fish)], self.fish)
                self.assertLessEqual(len(self.fish), build.PLAY_LIMIT)
                self.assertGreaterEqual(stats["free"], 2*build.PLAY_LIMIT)
                for options in (dict(audio=True),dict(flash=2),dict(hardware="s3-speaker"),
                                dict(selected=["space"]),dict(selected=[])):
                    with self.assertRaises(ValueError):
                        pack.compose(out, **options)
                (out / "themes/aquarium.zip").write_bytes(self.fish[:-1])
                with patch.object(build, "driver"), patch.object(build.build, "validate_app"):
                    with self.assertRaisesRegex(ValueError, "发行清单"):
                        pack.compose(out)
        self.assertEqual(len(fixed), 2)
        self.assertEqual(fixed[0], fixed[1])

    def test_source_only(self):
        meta = json.loads((ROOT / "packages/catalog.json").read_bytes())
        self.assertNotIn(meta["hardware"], build.PORTS)
        for target in build.PORTS:
            self.assertFalse(list((ROOT / "packages/firmware").glob(target + "-*.zip")))
            self.assertTrue(callable(build.driver(target).verify_bank))


if __name__ == "__main__":
    unittest.main()
