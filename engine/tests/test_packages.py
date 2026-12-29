"""使用仓库内发行包验证选装、空间核算和错误拒绝，不访问硬件。"""
import json
import os
from pathlib import Path
import shutil
import sys
import tempfile
import unittest
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT/"engine"))
import pack
import quiet_fish

SOURCE = Path(os.getenv("CYBERBOX_TEST_PACKAGES", ROOT/"packages"))
FACTORY = Path(os.getenv("CYBERBOX_SPEAKER_ZIP", ROOT/"firmware/engine/esp32-s3-bank-speaker.zip"))
SILENT = os.getenv("CYBERBOX_SILENT_ZIP")
MANIFEST = json.loads((SOURCE/"catalog.json").read_bytes())
PAIRED = "audio" in MANIFEST
NOTICE = (ROOT/"engine/third_party/lua/LICENSE").read_bytes()


class Distribution(unittest.TestCase):
    def test_engine_license(self):
        # 旧三段目录仍可读，只有引擎包可以额外携带许可文件。
        core = {name: name.encode() for name in pack.CORE}
        self.assertEqual(pack.unpack(pack.compress(core), engine=True), core)
        licensed = dict(core)
        pack.release.include_lua_license(licensed)
        self.assertEqual(licensed["LICENSE-Lua.txt"], NOTICE)
        self.assertEqual(pack.unpack(pack.compress(licensed), engine=True), core)
        for extra in ({"LICENSE-Lua.txt": b"bad"}, {"other.txt": b"extra"}):
            with self.assertRaises(ValueError):
                pack.unpack(pack.compress({**licensed, **extra}), engine=True)
        with self.assertRaises(ValueError):
            pack.unpack(pack.compress(licensed), pack.CORE)
        del licensed[pack.CORE[0]]
        with self.assertRaises(ValueError):
            pack.unpack(pack.compress(licensed), engine=True)

    @unittest.skipUnless(PAIRED, "单目标旧目录")
    def test_quiet_license(self):
        archive = quiet_fish.single(SOURCE, ROOT/"engine/docs/赛博鱼缸使用说明.html")
        files = pack.unpack(archive)
        self.assertEqual(files.pop("SHA256SUMS"), pack.release.sums(files))
        self.assertEqual(files["LICENSE-Lua.txt"], NOTICE)
        self.assertIn(b"LICENSE-Lua.txt", files["先读我.html"])
        total = sum(len(b) for name, b in files.items() if name.endswith(".bin"))
        self.assertEqual(json.loads(files["清单.json"])["total"], total)

    def test_play_modules(self):
        legacy = pack.play.official()
        upgraded = pack.play.official(modules=True)
        self.assertNotEqual(legacy["aquarium"], upgraded["aquarium"])
        for mode, name in enumerate(pack.play.IDS):
            with self.subTest(name=name):
                plain = pack.adapter.check_play(mode, upgraded[name], modules=True)
                self.assertEqual(plain, legacy[name])
                self.assertEqual((SOURCE/(name+".zip")).read_bytes(),
                                 (upgraded if "playABI" in MANIFEST else legacy)[name])
                with self.assertRaises(ValueError):
                    pack.adapter.check_play(mode, legacy[name], modules=True)
                with self.assertRaises(ValueError):
                    pack.adapter.check_play(mode, upgraded[name], modules=False)
                with self.assertRaises(ValueError):
                    pack.adapter.check_play(mode, upgraded[name], modules=True, app=b"legacy")
        farm = dict(pack.play.manifest(2), id="test.farm")
        self.assertEqual(pack.play.build(farm, [], modules=True), pack.play.build(farm, []))

    def test_factory(self):
        for audio in ([False, True] if PAIRED else [False]):
            bins, stat = pack.compose(SOURCE, selected=pack.play.IDS, audio=audio)
            self.assertEqual(set(bins), set(pack.CORE+pack.BASE+pack.SLOTS))
            self.assertEqual(stat["total"], sum(map(len,bins.values())))
            self.assertEqual(stat["free"]+stat["occupied"], stat["capacity"])
            archive = FACTORY if stat["hardware"] == "s3-speaker" else SILENT
            has_lua = b"scene-lua\0" in bins[pack.CORE[2]]
            if has_lua:
                with ZipFile(SOURCE/("engine-speaker.zip" if audio else "engine.zip")) as z:
                    self.assertEqual(z.read("LICENSE-Lua.txt"), NOTICE)
            if archive:
                with ZipFile(archive) as z:
                    if has_lua:
                        self.assertEqual(z.read("LICENSE-Lua.txt"), NOTICE)
                    payload = {k:z.read(k) for k in z.namelist() if k != "SHA256SUMS"}
                    self.assertEqual(z.read("SHA256SUMS"), pack.release.sums(payload))
                    for name, data in bins.items():
                        self.assertEqual(data, z.read(name), name)

    @unittest.skipUnless(PAIRED, "单目标旧目录")
    def test_default_fish(self):
        with tempfile.TemporaryDirectory() as tmp:
            d = Path(tmp)
            for name in ("engine.zip","common.zip","catalog.json","aquarium.zip"):
                shutil.copyfile(SOURCE/name, d/name)
            plain, stats = pack.compose(d)
            self.assertEqual(stats["themes"],["aquarium"])
            self.assertEqual(stats["occupied"],((d/"aquarium.zip").stat().st_size+4095)//4096*4096)
            self.assertEqual(stats["audio"],0)
            self.assertEqual((plain,stats),pack.compose(SOURCE,["aquarium"]))
        self.assertEqual(pack.compose(SOURCE,audio=True)[1]["themes"],list(pack.play.IDS))

    def test_standalone_catalog(self):
        if not PAIRED:
            if MANIFEST["hardware"] == "s3-speaker":
                self.assertEqual(pack.compose(SOURCE), pack.compose(SOURCE, audio=True))
            else:
                with self.assertRaises(ValueError):
                    pack.compose(SOURCE, audio=True)
            return
        with tempfile.TemporaryDirectory() as tmp:
            d = Path(tmp)
            # 纯无声发行无需任何声音索引或声音文件。
            single = json.loads((SOURCE/"catalog.json").read_bytes())
            del single["audio"]
            for name in ("engine-speaker.zip", "audio.zip"):
                del single["packages"][name]
            (d/"catalog.json").write_text(json.dumps(single), encoding="utf8")
            for name in ("engine.zip", "common.zip", "farm.zip"):
                shutil.copyfile(SOURCE/name, d/name)
            self.assertEqual(pack.compose(d, ["farm"]), pack.compose(SOURCE, ["farm"]))
            with self.assertRaises(ValueError):
                pack.compose(d, ["farm"], audio=True)

    @unittest.skipUnless(PAIRED, "单目标旧目录")
    def test_audio(self):
        bare, quiet = pack.compose(SOURCE, ["farm"], hardware="s3-xiaozhi")
        full, loud = pack.compose(SOURCE, ["farm"], hardware="s3-speaker", audio=True)
        self.assertNotIn(b"speaker-v1", bare[pack.CORE[2]])
        self.assertIn(b"speaker-v1", full[pack.CORE[2]])
        self.assertEqual(quiet["audio"], 0)
        self.assertEqual(quiet["common"], loud["common"])
        self.assertEqual(loud["audio"], len(full[pack.BASE[0]])-len(bare[pack.BASE[0]]))
        self.assertEqual(loud["total"], sum(loud[k] for k in
                         ("engine", "common", "audio", "directory", "occupied")))
        with ZipFile(SOURCE/"audio.zip") as z:
            originals = {p.name:p.read_bytes() for p in (ROOT/"engine/art/speaker").glob("*.wav")}
            self.assertEqual(len(z.namelist()), 13)
            self.assertEqual({Path(k).name for k in z.namelist()}, set(originals))
            for name in z.namelist():
                data = z.read(name)
                self.assertEqual(data, originals[Path(name).name])
                self.assertFalse(data in bare[pack.BASE[0]])
                self.assertTrue(data in full[pack.BASE[0]])

    @unittest.skipUnless(PAIRED, "单目标旧目录")
    def test_optional_files(self):
        with tempfile.TemporaryDirectory() as tmp:
            d = Path(tmp)
            for name in ("catalog.json", "engine.zip", "common.zip", "farm.zip"):
                shutil.copyfile(SOURCE/name, d/name)
            pack.compose(d, ["farm"])
            with self.assertRaises(FileNotFoundError):
                pack.compose(d, ["farm"], audio=True)
            shutil.copyfile(SOURCE/"engine-speaker.zip", d/"engine-speaker.zip")
            with self.assertRaises(FileNotFoundError):
                pack.compose(d, ["farm"], audio=True)
            (d/"audio.zip").write_bytes(b"broken")
            pack.compose(d, ["farm"])
            with self.assertRaises(ValueError):
                pack.compose(d, ["farm"], audio=True)
            shutil.copyfile(SOURCE/"audio.zip", d/"audio.zip")
            (d/"engine.zip").unlink()
            pack.compose(d, ["farm"], audio=True)
            meta = json.loads((d/"catalog.json").read_bytes())
            meta["audio"]["bank"]["sha256"] = "0"*64
            (d/"catalog.json").write_text(json.dumps(meta), encoding="utf8")
            with self.assertRaises(ValueError):
                pack.compose(d, ["farm"], audio=True)
        with self.assertRaises(ValueError):
            pack.compose(SOURCE, ["farm"], 4, audio=True)
        with self.assertRaises(ValueError):
            pack.compose(SOURCE, ["farm"], hardware="s3-speaker")
        with self.assertRaises(ValueError):
            pack.compose(SOURCE, ["farm"], hardware="s3-xiaozhi", audio=True)

    def test_single_and_mixed(self):
        with tempfile.TemporaryDirectory() as tmp:
            d = Path(tmp)
            for name in ("catalog.json","engine.zip","common.zip","farm.zip","space.zip"):
                shutil.copyfile(SOURCE/name,d/name)
            for ids in (["space"],["farm","space"]):
                files, s = pack.compose(d, ids, 16)
                self.assertNotIn(pack.SLOTS[1], files)
                page = pack.play.SECTOR
                expected = sum(((d/(name+".zip")).stat().st_size+page-1)//page*page for name in ids)
                self.assertEqual(s["occupied"], expected)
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
