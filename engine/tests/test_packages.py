"""使用仓库内发行包验证选装、空间核算和错误拒绝，不访问硬件。"""
from io import BytesIO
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
FACTORY = Path(os.getenv("CYBERBOX_SPEAKER_ZIP", ROOT/"packages/firmware/esp32-s3-bank-speaker.zip"))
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

    @unittest.skipUnless(PAIRED and (SOURCE/'plugins/radio.zip').exists(), '无有声插件发行包')
    def test_radio_license(self):
        import servicebank
        with ZipFile(FACTORY) as z:
            app = z.read('app-0x010000.bin')
        if servicebank.RADIO_MARKER not in app:
            self.skipTest('旧版 MP3 引擎')
        radio = (SOURCE/'plugins/radio.zip').read_bytes()
        info = servicebank.inspect_zip(radio, servicebank.build_id(app))
        self.assertEqual(info['id'], 1)
        image = info['image']
        self.assertLessEqual(len(image), servicebank.RADIO_LIMIT[1])
        notice = (ROOT/'engine/third_party/radioaac/LICENSE').read_bytes()
        self.assertTrue(image.endswith(notice))
        self.assertNotIn(image[128:1024], app)

    def test_voice_license(self):
        core = {name: name.encode() for name in pack.CORE}
        licenses = {"LICENSE-ESP-SR.txt", "LICENSE-Apache-2.0.txt"}
        self.assertEqual(set(pack.release.VOICE_LICENSES), licenses)
        with self.assertRaisesRegex(ValueError, "本地合成音库"):
            pack.release.include_licenses({**core, pack.CORE[2]: b"speaker-v1\0/asr\0xiaole_20220719"})
        for app in (b"silent", b"speaker-v1", b"speaker-v1\0/asr\0"):
            core[pack.CORE[2]] = app
            files = dict(core)
            pack.release.include_licenses(files)
            expected = licenses if b"/asr" in app else set()
            self.assertEqual(set(files), set(pack.ENGINE) | expected)
            self.assertEqual(pack.unpack(pack.compress(files), engine=True), core)
        for name in licenses:
            for wrong in ({k:v for k,v in files.items() if k!=name}, {**files, name:b"bad"}):
                with self.assertRaises(ValueError):
                    pack.unpack(pack.compress(wrong), engine=True)
        with self.assertRaises(ValueError):
            pack.unpack(pack.compress({**files, pack.CORE[2]:b"silent"}), engine=True)

    def test_voice_commands(self):
        commands = {}
        for line in (ROOT/"engine/config/voice-commands.txt").read_text("utf8").splitlines():
            key, _, value = line.partition("=")
            if key.strip().startswith(("主题/", "互动/")):
                self.assertNotIn(key.strip(), commands)
                commands[key.strip()] = value.partition("|")[0].strip()

        # 只约束已有默认语音配置的十四包。单目标旧目录缺少策略表，出厂组合不含独立 Lua 包。
        native = "aquarium fireworks farm pets grassland space market city faith".split()
        for name in native + "garden solar hearth clock cube".split():
            base = SOURCE if name in native and "playABI" in MANIFEST else ROOT/"packages"
            with self.subTest(name=name), ZipFile(base/"themes"/(name+".zip")) as z:
                title = json.loads(z.read("manifest.json"))["name"]
                self.assertTrue(commands.get("主题/"+title), title)
                if name in native:
                    data = z.read("policy.bin")
                    self.assertEqual(data[:4], b"PLY3")
                    start = 16
                else:
                    data = z.read("scene.bin")
                    self.assertEqual((data[:4], data[7]), (b"SCN3", 8))
                    start = 24 + 32*sum(data[4:7])  # 跳过背景、画风、元素
                for i in range(8):
                    pos = start + 32*i
                    key = f"互动/{title}/{i+1}"
                    self.assertEqual(commands.get(key), data[pos:pos+32].rstrip(b"\0").decode("utf8"), key)

    @unittest.skipUnless(PAIRED, "单目标旧目录")
    def test_quiet_license(self):
        archive = quiet_fish.single(SOURCE, ROOT/"docs/赛博鱼缸使用说明.html")
        files = pack.unpack(archive)
        self.assertEqual(set(files), set(pack.ENGINE + pack.BASE + (pack.SLOTS[0], "先读我.html", "使用说明.html", "清单.json")))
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
                self.assertEqual((SOURCE/"themes"/(name+".zip")).read_bytes(),
                                 (upgraded if "playABI" in MANIFEST else legacy)[name])
                with self.assertRaises(ValueError):
                    pack.adapter.check_play(mode, legacy[name], modules=True)
                with self.assertRaises(ValueError):
                    pack.adapter.check_play(mode, upgraded[name], modules=False)
                with self.assertRaises(ValueError):
                    pack.adapter.check_play(mode, upgraded[name], modules=True, app=b"legacy")
        for mode in (3,8):
            name=pack.play.IDS[mode]
            self.assertLess(len(upgraded[name]), len(legacy[name]))
            with ZipFile(BytesIO(upgraded[name])) as z:
                parts={k:z.read(k) for k in z.namelist() if not k.startswith("scenes/")}
                tiles=pack.play.read_tiles(z,mode)
            with ZipFile(BytesIO(legacy[name])) as z:
                full=pack.play.read_tiles(z,mode)
            old=pack.play.build(json.loads(parts["manifest.json"]),full,
                                {k:v for k,v in parts.items() if k!="manifest.json"})
            self.assertEqual(pack.adapter.check_play(mode,old,modules=True),legacy[name])
            old_factory=pack.play.build(pack.play.manifest(mode),full,modules=True)
            self.assertEqual(pack.adapter.check_play(mode,old_factory,modules=True),legacy[name])
            # 保留正确的脚本、模块和 ZIP 格式，但交换两块图片。出厂工具必须拒绝。
            a,b=pack.play.SCENE_SLOTS[name][:2]
            tiles[a],tiles[b]=tiles[b],tiles[a]
            changed=pack.play.build(json.loads(parts.pop("manifest.json")),tiles,parts)
            with self.assertRaisesRegex(ValueError, "大底图"):
                pack.adapter.check_play(mode,changed,modules=True)
        # 合法 ZIP 和相同模块也不能把旧策略偷偷混入出厂组合。
        meta, policy = pack.play.official_policy(2)
        stale = pack.play.build(meta, [], {"policy.bin": policy[:-1]+b"x"}, modules=True)
        with self.assertRaisesRegex(ValueError, "出厂策略"):
            pack.adapter.check_play(2, stale, modules=True)
        farm = dict(pack.play.manifest(2), id="test.farm")
        self.assertEqual(pack.play.build(farm, [], modules=True), pack.play.build(farm, []))

    def test_factory(self):
        for audio in ([False, True] if PAIRED else [False]):
            bins, stat = pack.compose(SOURCE, selected=pack.play.IDS, audio=audio)
            segments=2 if stat["occupied"]+stat["directory"]>pack.play.FIRST else 1
            self.assertEqual(set(bins), set(pack.CORE+pack.BASE+pack.SLOTS[:segments]))
            self.assertEqual(stat["total"], sum(map(len,bins.values())))
            self.assertEqual(stat["free"]+stat["occupied"], stat["capacity"])
            archive = FACTORY if stat["hardware"] == "s3-speaker" else SILENT
            has_lua = b"scene-lua\0" in bins[pack.CORE[2]]
            notices = set(pack.release.VOICE_LICENSES) if b"/asr" in bins[pack.CORE[2]] else set()
            self.assertNotIn(b"xiaole_20220719", bins[pack.CORE[2]])
            if has_lua:
                with ZipFile(SOURCE/("engine-speaker.zip" if audio else "engine.zip")) as z:
                    self.assertEqual(z.read("LICENSE-Lua.txt"), NOTICE)
                    self.assertEqual(set(z.namelist()), set(pack.ENGINE) | notices)
                    for name in notices:
                        self.assertEqual(z.read(name), pack.release.voice_notice_bytes(name))
            if archive:
                with ZipFile(archive) as z:
                    if has_lua:
                        self.assertEqual(z.read("LICENSE-Lua.txt"), NOTICE)
                    self.assertIsNone(z.testzip())
                    self.assertEqual(set(z.namelist()), set(bins) | notices | {"先读我.html", "使用说明.html", pack.release.LUA_LICENSE})
                    for name in notices:
                        self.assertEqual(z.read(name), pack.release.voice_notice_bytes(name))
                        self.assertIn(name.encode(), z.read("先读我.html"))
                    for name, data in bins.items():
                        self.assertEqual(data, z.read(name), name)

    @unittest.skipUnless(PAIRED, "单目标旧目录")
    def test_default_fish(self):
        with tempfile.TemporaryDirectory() as tmp:
            d = Path(tmp)
            (d/"themes").mkdir()
            for name in ("engine.zip","common.zip","catalog.json","themes/aquarium.zip"):
                shutil.copyfile(SOURCE/name, d/name)
            plain, stats = pack.compose(d)
            self.assertEqual(stats["themes"],["aquarium"])
            self.assertEqual(stats["occupied"],((d/"themes/aquarium.zip").stat().st_size+4095)//4096*4096)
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
            (d/"themes").mkdir()
            # 纯无声发行无需任何声音索引或声音文件。
            single = json.loads((SOURCE/"catalog.json").read_bytes())
            del single["audio"]
            for name in ("engine-speaker.zip", "audio.zip"):
                del single["packages"][name]
            (d/"catalog.json").write_text(json.dumps(single), encoding="utf8")
            for name in ("engine.zip", "common.zip", "themes/farm.zip"):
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
            (d/"themes").mkdir()
            for name in ("catalog.json", "engine.zip", "common.zip", "themes/farm.zip"):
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
            (d/"themes").mkdir()
            for name in ("catalog.json","engine.zip","common.zip","themes/farm.zip","themes/space.zip"):
                shutil.copyfile(SOURCE/name,d/name)
            for ids in (["space"],["farm","space"]):
                files, s = pack.compose(d, ids, 16)
                self.assertNotIn(pack.SLOTS[1], files)
                page = pack.play.SECTOR
                expected = sum(((d/"themes"/(name+".zip")).stat().st_size+page-1)//page*page for name in ids)
                self.assertEqual(s["occupied"], expected)
                self.assertEqual(s["themes"], ids)
                self.assertEqual(s["total"], sum(s[k] for k in ("engine","common","directory","occupied")))
            with self.assertRaises(FileNotFoundError):
                pack.compose(d, ["pets"])
            (d/"themes/farm.zip").write_bytes((d/"themes/space.zip").read_bytes())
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
