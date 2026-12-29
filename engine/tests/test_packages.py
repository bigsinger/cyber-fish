"""使用仓库内发行包验证选装、空间核算和错误拒绝，不访问硬件。"""
import json
from pathlib import Path
import shutil
import sys
import tempfile
import unittest
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT/"engine"))
import pack

SOURCE = ROOT/"packages"


class Distribution(unittest.TestCase):
    def test_factory(self):
        bins, stat = pack.compose(SOURCE)
        with ZipFile(ROOT/"firmware/engine/esp32-s3-bank-speaker.zip") as z:
            self.assertEqual(bins, {k:z.read(k) for k in z.namelist() if k.endswith(".bin")})
        self.assertEqual(stat["total"], sum(map(len,bins.values())))
        self.assertEqual(stat["free"]+stat["occupied"], stat["capacity"])

    def test_single_and_mixed(self):
        with tempfile.TemporaryDirectory() as tmp:
            d = Path(tmp)
            for name in ("catalog.json","engine.zip","common.zip","farm.zip","space.zip"):
                shutil.copyfile(SOURCE/name,d/name)
            for ids in (["space"],["farm","space"]):
                files, s = pack.compose(d, ids, 16)
                self.assertNotIn(pack.SLOTS[1], files)
                self.assertEqual(s["occupied"], 4096*len(ids))
                self.assertEqual(s["themes"], ids)
                self.assertEqual(s["total"], sum(s[k] for k in ("engine","common","directory","occupied")))
            with self.assertRaises(FileNotFoundError):
                pack.compose(d, ["pets"])
            (d/"farm.zip").write_bytes((d/"space.zip").read_bytes())
            with self.assertRaises(ValueError):
                pack.compose(d, ["farm"])
            meta = json.loads((d/"catalog.json").read_bytes())
            meta["layout"] = "11111111"
            (d/"catalog.json").write_text(json.dumps(meta),encoding="utf8")
            with self.assertRaises(ValueError):
                pack.compose(d, ["space"])

    def test_reject(self):
        for ids in ([],["space","space"],["not-a-theme"]):
            with self.assertRaises(ValueError):
                pack.compose(SOURCE, ids)
        with self.assertRaises(ValueError):
            pack.compose(SOURCE, ["farm"], 4)
        with self.assertRaises(ValueError):
            pack.compose(SOURCE, ["farm"], hardware="unknown")


if __name__ == "__main__":
    unittest.main()
