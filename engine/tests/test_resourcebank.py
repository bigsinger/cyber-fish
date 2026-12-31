"""CBR1 离线回归。python -B engine/tests/test_resourcebank.py

使用合成数据，不读取固件、个人素材或设备。在有 cl、g++ 或 clang++ 的终端
还会编译真实的 resource_bank.h，使用同一批映射镜像验证 C++ 读端。
"""
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
import warnings
from zipfile import BadZipFile, ZIP_DEFLATED, ZIP_STORED, ZipFile
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import resourcebank as bank


# 前十项为公共图和九个玩法各自的同名图。另三项为所有玩法共用的文本和音频。
OWNERS = ("common",) + bank.IDS + ("common",) * 3
PATHS = ("图片/角色.bin",) * 10 + ("语录/问候.txt", "音频/示例.pcm", "声效/点击.pcm")
FILES = {f"ITEM{i:02}": (owner, PATHS[i], bytes((17 * i + k) % 256 for k in range(13 + i)))
         for i, owner in enumerate(OWNERS)}
EXTRA = {"farm": {"图片/地块.rgbz": b"extra", "play.zip": b"other partition"}}
FULL = (1 << len(bank.IDS)) - 1


def make(work, selected=None, capacity=4096, **options):
    return bank.build(work, "demo", options.pop("files", FILES), capacity, "resources", selected,
                      extra=options.pop("extra", EXTRA), **options)


def tree(folder):
    return {file.name: file.read_bytes() for file in folder.iterdir() if file.is_file()}


def crc(blob):
    return zlib.crc32(blob)


class ResourceBank(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(prefix="cbr1-")
        self.addCleanup(temp.cleanup)
        self.work = Path(temp.name)
        self.plan = make(self.work)
        self.folder = self.work / "resources"
        self.full = (self.work / "art/resources.bin").read_bytes()

    def verify(self, blob, mask):
        tag, api, layout, count, active, length, check, hcheck = struct.unpack_from("<4s7I", blob)
        self.assertEqual((tag, api, layout, count, active, length),
                         (b"CBR1", 1, int(self.plan["layout"], 16), len(FILES), mask, len(blob)))
        self.assertEqual((check, hcheck), (crc(blob[32:]), crc(blob[:28])))
        pos = 32 + 8 * count
        for i, (owner, _, data) in enumerate(FILES.values()):
            offset, size = struct.unpack_from("<II", blob, 32 + 8 * i)
            if owner != "common" and not mask & (1 << bank.IDS.index(owner)):
                self.assertEqual((offset, size), (0, 0))
                continue
            aligned = (pos + 15) & ~15
            self.assertEqual((offset, size), (aligned, len(data)))
            self.assertEqual(blob[pos:offset], bytes(aligned - pos))
            self.assertEqual(blob[offset:offset + size], data)
            pos = offset + size
        self.assertEqual(pos, len(blob))
        self.assertNotIn(EXTRA["farm"]["play.zip"], blob)

    def test_full_single_and_deterministic(self):
        self.verify(self.full, FULL)
        for i, name in enumerate(bank.IDS):
            with self.subTest(theme=name):
                one = bank.link(self.folder, [name])
                self.verify(one, 1 << i)
                self.assertLess(len(one), len(self.full))
        other = self.work / "other"
        reversed_files = dict(reversed(list(FILES.items())))
        reversed_extra = {"farm": dict(reversed(list(EXTRA["farm"].items())))}
        selected = ["faith", "farm"]
        make(other, selected, files=reversed_files, extra=reversed_extra)
        self.assertEqual(tree(self.folder), tree(other / "resources"))
        self.assertEqual(tree(self.work / "src"), tree(other / "src"))
        self.assertEqual((other / "art/resources.bin").read_bytes(), bank.link(self.folder, selected[::-1]))
        self.assertEqual(bank.link(other / "resources"), self.full)
        with ZipFile(self.folder / "farm.zip") as z:
            self.assertEqual(z.namelist()[:2], ["resource.json", "play.zip"])
            self.assertEqual(z.read("图片/地块.rgbz"), b"extra")
            self.assertTrue(all(item.compress_type == ZIP_STORED for item in z.infolist()))

    def test_capacity_and_required(self):
        exact = len(bank.link(self.folder, ["farm"]))
        other = self.work / "small"
        make(other, ["farm"], exact, required=["farm"])
        self.assertEqual((other / "art/resources.bin").stat().st_size, exact)
        with self.assertRaises(ValueError):
            bank.link(other / "resources")  # 单个玩法能装下，全量超限。
        for selected in ([], ["city"], ["other"], ["farm", "farm"]):
            with self.subTest(selected=selected), self.assertRaises(ValueError):
                bank.link(other / "resources", selected)
        with self.assertRaises(ValueError):
            make(self.work / "short", ["farm"], exact - 1)
        for options in ({"themes": ("farm", "farm")}, {"required": ("farm", "farm")},
                        {"themes": ("farm", "typo")}, {"required": ("typo",)}):
            with self.subTest(options=options), self.assertRaises(ValueError):
                make(self.work / "bad", **options)

    def test_smaller_play_keeps_original_layout(self):
        base = EXTRA["farm"]["play.zip"]
        other = self.work / "small-play"
        extra = {"farm": dict(EXTRA["farm"], **{"play.zip": b"short"})}
        plan = make(other, extra=extra, base_plays={"farm": base})
        self.assertEqual(plan["layout"], self.plan["layout"])
        self.assertEqual(bank.link(other / "resources"), self.full)
        self.assertEqual(bank.read(other / "resources")[1]["farm"]["play.zip"], b"short")
        plan["basePlays"]["farm"]["size"] = bank.LIMIT+1
        with self.assertRaises(ValueError):
            bank.layout_id(plan)

    def test_extended_play_keeps_original_layout(self):
        base = EXTRA["farm"]["play.zip"]
        upgraded = base + b"+CBM1+VWX1"
        extra = {"farm": dict(EXTRA["farm"], **{"play.zip": upgraded})}
        other = self.work / "extra"
        plan = make(other, extra=extra, base_plays={"farm": base})
        self.assertEqual(plan["layout"], self.plan["layout"])
        self.assertEqual(bank.link(other / "resources"), self.full)
        self.assertEqual(bank.read(other / "resources")[1]["farm"]["play.zip"], upgraded)
        with self.assertRaises(ValueError):
            make(other, extra=extra, base_plays={"city": base})
        # 已映射的文件永远不能用附加包的旧记录替代。
        mapped = dict(FILES, ITEM03=("farm", "play.zip", upgraded))
        with self.assertRaises(ValueError):
            make(other, files=mapped, extra={}, base_plays={"farm": base})
        plan["basePlays"]["farm"]["crc"] ^= 1
        (other / "resources/plan.json").write_bytes(bank.encode(plan))
        with self.assertRaises(ValueError):
            bank.read(other / "resources")

    def test_target_registry(self):
        work=self.work/"independent"
        assets={"A":("common","图片/a",b"1"),"B":("clock","图片/b",b"2"),
                "C":("garden","语录/c",b"3")}
        bank.build(work,"test",assets,4096,"assets",["garden"],themes=("clock","garden"))
        blob=(work/"art/resources.bin").read_bytes()
        self.assertEqual(struct.unpack_from("<I",blob,16)[0],2)
        self.assertEqual(struct.unpack_from("<II",blob,40),(0,0))
        self.assertEqual(blob[-1:],b"3")
        self.assertIn("allowedModes=3, requiredModes=0",(work/"src/resource_map.h").read_text())
        for bad in ("../clock","con","common","clock.zip","CLOCK",""):
            with self.assertRaises(ValueError):
                bank.choose(dict(themes=[bad],required=[]),None)
        with self.assertRaises(ValueError):
            bank.choose(dict(themes=["t%d"%i for i in range(17)],required=[]),None)

    def test_missing_and_wrong_pack(self):
        city = self.folder / "city.zip"
        city.unlink()
        self.verify(bank.link(self.folder, ["farm"]), 4)  # 缺少未选主题不影响链接。
        with self.assertRaises((ValueError, FileNotFoundError)):
            bank.link(self.folder)
        city.write_bytes((self.folder / "pets.zip").read_bytes())
        with self.assertRaises(ValueError):
            bank.link(self.folder, ["city"])
        (self.folder / "common.zip").unlink()
        with self.assertRaises((ValueError, FileNotFoundError)):
            bank.link(self.folder, ["farm"])

    def test_layout_and_metadata(self):
        plan_path = self.folder / "plan.json"
        wrong = dict(self.plan, target="other")
        plan_path.write_bytes(bank.encode(wrong))
        with self.assertRaises(ValueError):
            bank.read(self.folder)
        plan_path.write_bytes(bank.encode(self.plan))
        files = {"图片/角色.bin": FILES["ITEM01"][2]}
        for field in ("target", "layout"):
            wrong = dict(self.plan, **{field: "00000000"})
            (self.folder / "aquarium.zip").write_bytes(bank.package(wrong, "aquarium", files))
            with self.subTest(field=field), self.assertRaises(ValueError):
                bank.read(self.folder)
        with self.assertRaises(ValueError):
            make(self.work / "duplicate", extra={"common": {"图片/角色.bin": b"duplicate"}})

    def test_invalid_entries(self):
        # 重新计算清单布局，打包本次选用的公共包和鱼缸包。未选主题的条目也要校验。
        _, parts = bank.read(self.folder, ["aquarium"])
        for change in ({"owner": "unknown"}, {"path": "../越界"}, {"path": "resource.json"},
                       {"size": 0}, {"size": bank.LIMIT + 1}, {"key": "ITEM00"},
                       {"key": "not-an-id"}, {"key": "UNIQUE", "owner": "aquarium"}):
            bad = json.loads(bank.encode(self.plan))
            bad.pop("layout")
            bad["entries"][2].update(change)
            bad["layout"] = bank.digest(bank.encode(bad))[:8]
            (self.folder / "plan.json").write_bytes(bank.encode(bad))
            for owner, files in parts.items():
                (self.folder / (owner + ".zip")).write_bytes(bank.package(bad, owner, files))
            with self.subTest(change=change), self.assertRaises(ValueError):
                bank.link(self.folder, ["aquarium"])

    def test_zip_names_contents_and_compression(self):
        for path in ("", ".", "a/../b", "a/./b", "a//b", "/x", "x/", "c:/x", "x\\y", "x\0y",
                     "x\ny", "中" * 86, "resource.json"):
            with self.subTest(path=path), self.assertRaises(ValueError):
                bank.file_record("farm", path, b"x")
        path = self.folder / "aquarium.zip"
        with ZipFile(path) as z:
            meta, data = [z.read(k) for k in z.namelist()]
        row = ("图片/角色.bin", data)
        cases = [[], [row, row], [row, ("../越界", b"x")], [(row[0], data[:-1])],
                 [(row[0], bytes(len(data)))], [(row[0], data, ZIP_DEFLATED)]]
        for i, entries in enumerate(cases):
            with warnings.catch_warnings(), ZipFile(path, "w") as z:
                warnings.simplefilter("ignore", UserWarning)
                z.writestr("resource.json", meta)
                for item in entries:
                    z.writestr(*item)
            with self.subTest(case=i), self.assertRaises((ValueError, BadZipFile)):
                bank.link(self.folder, ["aquarium"])
        # ZIP 文件名在 NUL 截断后恰好等于有效路径，不能仅检查截断后的名字。
        hidden = bank.package(self.plan, "aquarium", {row[0] + "!tail": data})
        path.write_bytes(hidden.replace(b"!tail", b"\0tail"))
        with self.assertRaises((ValueError, BadZipFile)):
            bank.link(self.folder, ["aquarium"])

    def test_runtime_cpp(self):
        compiler = os.environ.get("CXX") or next((shutil.which(c) for c in ("cl", "g++", "clang++")
                                                  if shutil.which(c)), None)
        if not compiler:
            self.skipTest("请在可用 C++ 编译器的终端运行映射测试")
        msvc = Path(compiler).stem.lower() == "cl"
        source = self.work / "probe.cpp"
        source.write_bytes(PROBE.encode())
        binary = self.work / ("probe.exe" if os.name == "nt" else "probe")
        flags = (["/nologo", "/std:c++14", "/EHsc", "/utf-8", "/Fe" + str(binary)] if msvc
                 else ["-std=c++14", "-o", str(binary)])
        subprocess.run([compiler, *flags, str(source)], cwd=self.work, check=True)
        # 每个样本都由同一个 C++ 进程重新 attach。失败后不能继续访问先前的映射。
        samples = []

        def add(blob, mask=0):
            name = f"{mask}-{len(samples)}.bin"
            (self.work / name).write_bytes(blob)
            samples.append(name)

        add(self.full, FULL)
        add(self.full[:31])
        add(self.full[:-1])
        add(self.full[:-1] + bytes([self.full[-1] ^ 1]))
        add(self.full[:28] + bytes([self.full[28] ^ 1]) + self.full[29:])
        for i, key in enumerate(bank.IDS):
            add(bank.link(self.folder, [key]), 1 << i)
        single = bank.link(self.folder, ["farm"])

        def invalid(blob, at, value):
            # 将外层两处 CRC 更新为一致，分别测试内部长度、归属、偏移和逐项校验。
            bad = bytearray(blob)
            struct.pack_into("<I", bad, at, value)
            struct.pack_into("<I", bad, 24, crc(bad[32:]))
            struct.pack_into("<I", bad, 28, crc(bad[:28]))
            add(bad)

        first = struct.unpack_from("<I", self.full, 32)[0]
        for at, value in [(0, 0), (4, 7), (8, int(self.plan["layout"], 16) ^ 1), (12, 0),
                          (16, 0), (16, FULL + 1), (16, 1), (20, 32), (20, len(self.full) + 1),
                          (32, first + 1), (32, 0xfffffff0), (36, 0xffffffff), (40, first), (first, 0)]:
            invalid(self.full, at, value)
        invalid(single, 40, first)
        invalid(single, 44, 11)
        invalid(single, 16, FULL)
        invalid(self.full + b"\0", 20, len(self.full) + 1)
        add(single, 4)
        subprocess.run([str(binary), *samples], cwd=self.work, check=True)
        # 换为强制保留农场的机型，即使镜像数据和校验都正确也不能挂载单独的鱼缸。
        _, aquarium = bank.read(self.folder, ["aquarium"])
        forced = make(self.work, ["farm"], required=("farm",))
        # Windows 可能仍短暂锁着刚运行的映像。第二轮链接到独立文件。
        binary = self.work / ("forced.exe" if os.name == "nt" else "forced")
        flags[-1] = ("/Fe" if msvc else "") + str(binary)
        subprocess.run([compiler, *flags, str(source)], cwd=self.work, check=True)
        samples.clear()
        add(bank.link(self.folder), FULL)
        add(bank.image(forced, aquarium))
        add(bank.link(self.folder, ["farm"]), 4)
        subprocess.run([str(binary), *samples], cwd=self.work, check=True)


# 使用 ESP ROM CRC32 的同一初值与多项式，映射和读指针逻辑直接取生成的固件头文件。
PROBE = r'''
#undef NDEBUG
#define CYBER_BANK_TEST
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <fstream>

static uint32_t esp_rom_crc32_le(uint32_t seed, const uint8_t *p, unsigned n) {
    uint32_t c = ~seed;
    while (n--) {
        c ^= *p++;
        for (int j=0; j<8; ++j) c = (c >> 1) ^ ((c & 1u) ? 0xedb88320u : 0u);
    }
    return ~c;
}
#include "src/resource_map.h"

int main(int argc, char **argv) {
    namespace m = resource_map;
    static_assert(m::fileCount == 13 && m::ITEM00 == 0 && m::ITEM12 == 12, "generated ids");
    alignas(16) uint8_t storage[8192];
    assert(!m::attach(nullptr, 0));
    for (int arg = 1; arg < argc; ++arg) {
        const unsigned mask = std::atoi(argv[arg]);
        std::ifstream f(argv[arg], std::ios::ate | std::ios::binary);
        assert(f);
        const unsigned n = unsigned(f.tellg());
        assert(n && n <= sizeof(storage));
        f.seekg(0);
        assert(f.read(reinterpret_cast<char*>(storage), n));
        assert(m::attach(storage, n) == bool(mask));
        assert(m::modes() == mask);
        assert(m::usedBytes() == (mask ? n : 0));
        for (unsigned i = 0; i < m::fileCount; ++i) {
            const bool visible = mask && (!i || i > 9 || (mask & (1u << (i-1))));
            const auto *p = m::get(i);
            assert(bool(p) == visible);
            assert(m::size(i) == (visible ? 13+i : 0));
            if (visible) {
                assert(!(uintptr_t(p) & 15) && p >= storage && p+m::size(i) <= storage+n);
                for (unsigned j=0; j<m::size(i); ++j) assert(p[j] == uint8_t(i*17+j));
            }
        }
        assert(!m::get(m::fileCount) && !m::size(UINT32_MAX));
    }
    assert(!m::attach(storage+1, sizeof(storage)-1));
    assert(!m::get(0) && !m::modes());
}
'''


if __name__ == "__main__":
    unittest.main(verbosity=2)
