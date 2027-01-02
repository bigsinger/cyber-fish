"""用虚拟的 16 MiB 闪存测试保留原生玩法现有内容的成对模块更新。"""
from io import BytesIO
from pathlib import Path
import json
import os
import struct
import sys
import tempfile
import unittest
from zipfile import ZipFile, ZipInfo
import zlib

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "engine/tools"))
import module_upgrade as up

PAIR = ("play.bin", "view.bin")


def pack(files):
    buf = BytesIO()
    with ZipFile(buf, "w") as z:
        for name, data in files.items():
            z.writestr(ZipInfo(name, (2023, 1, 2, 3, 4, 6)), data)
    return buf.getvalue()


def snapshot(slots, reverse=False):
    raw = bytearray(b"\xff") * 0x1000000
    h = bytearray(1024)
    struct.pack_into("<4sII", h, 0, b"CBP2", 2, 42)
    count = sum((len(data) + up.PAGE - 1) // up.PAGE for data in slots.values())
    index = up.PAGES - count if reverse else 0
    for slot, data in slots.items():
        if slot < up.SLOTS:
            struct.pack_into("<I", h, 12 + 4*slot, len(data))
            struct.pack_into("<I", h, 80 + 4*slot, zlib.crc32(data))
        else:
            struct.pack_into("<46sI", h, 914 + 50*(slot-up.SLOTS), b"my picture", zlib.crc32(data))
        for pos in range(0, len(data), up.PAGE):
            h[up.START + index] = slot + 1
            part = data[pos:pos+up.PAGE]
            addr = up.offset(index)
            raw[addr:addr+len(part)] = part
            index += 1
    h[1014:1020] = bytes([1, 2, 3, 4, 5, 6])
    struct.pack_into("<I", h, 1020, zlib.crc32(h[:1020]))
    raw[up.DIR+up.PAGE:up.DIR+up.PAGE+len(h)] = h
    return bytes(raw)


class RadioDirectory(unittest.TestCase):
    def setUp(self):
        # 旧 CBP2 目录留在另一页。新目录校验通过但内容损坏时不能退回旧数据。
        self.raw = bytearray(snapshot({}))
        self.head = bytearray(up.plugcatalog.LENGTH)
        self.head[:8] = up.plugcatalog.SHARED
        struct.pack_into("<I", self.head, 8, 42)
        struct.pack_into("<I", self.head, 1024, 43)

    def store(self, count, pages, owner=36):
        # 每条 40 B，页号按物理顺序读取，首尾两页跨越两段分区。
        body = b"".join(struct.pack("<IIHH", i+1, i, 4, 24) + b"FM1\0http://station.test/abc\0"
                        for i in range(count))
        data = struct.pack("<4I", 0x314C4252, 16 + len(body), count, zlib.crc32(body)) + body
        for i, page in enumerate(pages):
            self.head[up.START+page] = owner
            offset = up.offset(page)
            self.raw[offset:offset+up.PAGE] = data[i*up.PAGE:(i+1)*up.PAGE].ljust(up.PAGE, b"\xff")
        struct.pack_into("<I", self.head, 1020, zlib.crc32(self.head[:1020]))
        struct.pack_into("<I", self.head, len(self.head)-4, zlib.crc32(self.head[:-4]))
        self.raw[up.DIR:up.DIR+len(self.head)] = self.head

    def test_fragmented_body_crc_excludes_append_log(self):
        self.store(103, [0, up.PAGES-1])
        tail = up.offset(up.PAGES-1)
        self.raw[tail+40:tail+48] = b"play log"
        self.assertEqual(up.directory(self.raw), (42, up.DIR, self.head))
        self.raw[tail+39] ^= 1
        with self.assertRaisesRegex(ValueError, "电台目录内容校验"):
            up.directory(self.raw)

    def test_invalid_header(self):
        self.store(1, [0])
        pos = up.offset(0)
        for field, value in ((0, 0), (4, 8), (4, 55), (4, 0xfffffff8), (8, 3), (12, 0)):
            with self.subTest(field=field, value=value):
                at = pos + field
                old = self.raw[at:at+4]
                struct.pack_into("<I", self.raw, at, value)
                with self.assertRaisesRegex(ValueError, "电台目录"):
                    up.directory(self.raw)
                self.raw[at:at+4] = old

    def test_requires_log_space_and_exact_page_count(self):
        self.store(102, [0])  # 正文和头恰好一页，没有日志空间。
        with self.assertRaisesRegex(ValueError, "电台目录页数"):
            up.directory(self.raw)
        self.store(102, [0, 2])
        self.assertEqual(up.directory(self.raw)[2], self.head)
        self.store(1, [0, 2])
        with self.assertRaisesRegex(ValueError, "电台目录页数"):
            up.directory(self.raw)

    def test_categories_page(self):
        self.store(0, [0], owner=up.plugcatalog.CLASS_OWNER)
        pos = up.offset(0)
        body = b"[null,null,null]"
        data = struct.pack("<4I", 0x31474354, len(body), 9, zlib.crc32(body, 9)) + body
        self.raw[pos:pos+len(data)] = data
        self.assertEqual(up.directory(self.raw)[2], self.head)
        self.raw[pos+16] ^= 1
        with self.assertRaisesRegex(ValueError, "分类目录"):
            up.directory(self.raw)

    def test_feed_fragmented_pages(self):
        fmt = up.plugcatalog
        self.store(0, [0, up.PAGES-1], owner=fmt.FEED_OWNER)
        body = b"#EXTM3U\n" + b"#EXTINF:-1,Test\nhttp://station.invalid/channel\n" * 100
        fields = struct.pack("<4I", fmt.FEED_MAGIC, len(body), 123456789, 1)
        data = fields + struct.pack("<I", zlib.crc32(fields + body)) + body
        a, b = up.offset(0), up.offset(up.PAGES-1)
        self.raw[a:a+up.PAGE] = data[:up.PAGE]
        self.raw[b:b+len(data)-up.PAGE] = data[up.PAGE:]
        self.assertTrue(fmt.has_subscription(up.directory(self.raw)[2]))
        for pos in (a, a+4, a+8, a+12, a+16, a+20, b+1):
            self.raw[pos] ^= 1
            with self.assertRaisesRegex(ValueError, "电台订阅"):
                up.directory(self.raw)
            self.raw[pos] ^= 1

    def test_reserved_owner_only_in_shared_directory(self):
        self.store(0, [0], owner=up.plugcatalog.FEED_OWNER + 1)
        with self.assertRaisesRegex(ValueError, "页归属"):
            up.directory(self.raw)
        self.head[:8] = up.plugcatalog.LEGACY
        struct.pack_into("<I", self.head, 8, 43)
        self.store(0, [0])
        with self.assertRaisesRegex(ValueError, "页归属"):
            up.directory(self.raw)


class Refresh(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.previous = Path(folder.name)
        self.new = Path(os.getenv("CYBERBOX_TEST_PACKAGES", ROOT/"packages")) / "themes"
        self.slots = {}
        self.expected = {}
        for slot, name in enumerate(up.IDS + ("garden", "solar", "hearth", "clock", "cube")):
            blob = (self.new / (name+".zip")).read_bytes()
            if slot >= len(up.IDS):
                self.slots[slot] = blob
                continue
            files = up.entries(blob)
            keys = PAIR if slot else PAIR + ("fish-ui.json",)
            self.expected[slot] = {k: files[k] for k in keys}
            # 仅供内存规划测试的旧内容标记，不执行、不写入设备。
            for k in keys:
                files[k] += b"offline fixture"
            (self.previous / (name+".zip")).write_bytes(pack(files))
            meta = json.loads(files["manifest.json"])
            meta["version"] = "3.1.2"
            files["manifest.json"] = json.dumps(meta, ensure_ascii=False).encode()
            files["policy.bin"] = files["policy.bin"][:-1] + b" "
            self.slots[slot] = pack(files)
        self.slots[16] = self.slots[3]
        self.slots[17] = b"p" * 8192
        self.slots[18] = b"q" * 8192

    def test_bundled_refresh_preserves_missing_modified_and_already_current(self):
        # 构造官方格式的出厂索引。仅替换测试中的旧版摘要，无需归档旧发行包。
        import hashlib
        from unittest.mock import patch
        official = [(self.new / (name+".zip")).read_bytes() for name in up.IDS]
        seed = bytearray(2 * up.PAGE)
        seed[:8] = up.plugcatalog.LEGACY
        for slot, data in enumerate(official):
            struct.pack_into("<I", seed, 12+4*slot, len(data))
            seed.extend(data + bytes(-len(data) % up.PAGE))
        app = b"CBXIP4T1" + b"".join(hashlib.sha256(p["play.bin"]).digest()
                                      for p in self.expected.values())
        prior = tuple(up._module_id(up._pair(up.entries(self.slots[i]),i)).hex()
                      for i in range(len(up.IDS)))
        # 已安装的新包、自定义模块、预览不一致、未安装及第三方清单均不可替换。
        self.slots[1] = official[1]
        for i, name in ((2,"play.bin"),(3,"view.bin")):
            files = up.entries(self.slots[i])
            files[name] += b"custom"
            self.slots[i] = pack(files)
        del self.slots[4]
        self.slots[5] = self.slots[9]
        original = snapshot(self.slots)
        self.assertEqual(up.plan_bundled_refresh(original, seed, app), {})
        self.assertEqual(up.plan_bundled_refresh(original, seed, b"other app"), {})
        with patch.object(up, "_MOTION_410", prior):
            logs = []
            blocks = up.plan_bundled_refresh(original, seed, app, logs.append)
            self.assertTrue(any("farm" in s and "pets" in s for s in logs))
            self.assertEqual(list(blocks)[-1], up.DIR)
            out = bytearray(original)
            for addr, data in blocks.items():
                out[addr:addr+len(data)] = data
            rev, _, index = up.directory(out)
            self.assertEqual(rev, 43)
            for i in range(up.SLOTS):
                blob = up.payload(out, index, i)
                if i in (0, 6, 7, 8):
                    self.assertEqual(up.entries(blob), {**up.entries(self.slots[i]), **self.expected[i]})
                else:
                    self.assertEqual(blob, self.slots.get(i,b""))
            self.assertEqual(up.plan_bundled_refresh(bytes(out), seed, app), {})
            # 即便清单和版本号都相同，不能混入其他发行版的网页模块。
            with patch.object(up, "_MOTION_411", "unrecognized"):
                self.assertEqual(up.plan_bundled_refresh(original, seed, app), {})
            with self.assertRaisesRegex(ValueError,"目标应用"):
                up.plan_bundled_refresh(original, seed, app[:-32])

    def test_replace_named_stock_scene_only(self):
        name="scenes/7.rgbz"
        path=self.previous/"faith.zip"
        image=up.entries(path.read_bytes())[name]
        for target in (path,8):
            files=up.entries(target.read_bytes() if target==path else self.slots[8])
            files[name]=b"earlier image"
            if target==path:
                path.write_bytes(pack(files))
            else:
                self.slots[8]=pack(files)
        raw=snapshot(self.slots)
        with self.assertRaises(ValueError):
            up.plan_refresh(raw,self.new,self.previous,scenes={(8,7):b"unexpected"})
        out=bytearray(raw)
        for address,data in up.plan_refresh(raw,self.new,self.previous,scenes={(8,7):image}).items():
            out[address:address+len(data)]=data
        h=up.directory(out)[2]
        self.assertEqual(up.entries(up.payload(out,h,8))[name],image)
        self.assertEqual(up.plan_refresh(out,self.new,self.previous,scenes={(8,7):image}),{})
        files[name]=b"user supplied picture"
        self.slots[8]=pack(files)
        with self.assertRaises(ValueError):
            up.plan_refresh(snapshot(self.slots),self.new,self.previous,scenes={(8,7):image})

    def test_shared_pages_and_independent_catalog_counter(self):
        raw = bytearray(snapshot({2: self.slots[2]}))
        _, pos, head = up.directory(raw)
        fmt = up.plugcatalog
        h = bytearray(fmt.LENGTH)
        h[:1024] = head
        h[:8] = fmt.SHARED
        data = b"plugin" * 500
        page = h[up.START:up.START+up.PAGES].index(0)
        raw[up.offset(page):up.offset(page)+len(data)] = data
        h[up.START+page] = 20
        # 空电台目录也占一页，刷新玩法时不能分配给其他模块。
        station = up.offset(page + 1)
        h[up.START+page+1] = 36
        struct.pack_into("<4I", raw, station, 0x314C4252, 16, 0, 0)
        original = raw[station:station+up.PAGE]
        feed = up.offset(page + 2)
        h[up.START+page+2] = fmt.FEED_OWNER
        body = b"#EXTM3U\nhttp://station.invalid/channel\n"
        hdr = struct.pack("<4I", fmt.FEED_MAGIC, len(body), 99, 0)
        cached = hdr + struct.pack("<I", zlib.crc32(hdr + body)) + body
        raw[feed:feed+len(cached)] = cached
        struct.pack_into("<I", h, 1020, zlib.crc32(h[:1020]))
        struct.pack_into("<I", h, 1024, 97)
        fmt.PLUGIN.pack_into(h, 1028, b"test.one", len(data), 0, zlib.crc32(data), 0, 1, 0, 0, 0)
        struct.pack_into("<I", h, len(h)-4, zlib.crc32(h[:-4]))
        raw[pos:pos+len(h)] = h
        for addr, block in up.plan_refresh(bytes(raw), self.new, self.previous).items():
            raw[addr:addr+len(block)] = block
        rev, newpos, updated = up.directory(raw)
        self.assertEqual((rev, fmt.sequence(updated)), (43, 98))
        self.assertNotEqual(pos, newpos)
        self.assertEqual(h[1028:-4], updated[1028:-4])
        self.assertEqual(raw[up.offset(page):up.offset(page)+len(data)], data)
        self.assertTrue(fmt.has_radio(updated))
        self.assertTrue(fmt.has_subscription(updated))
        self.assertEqual(raw[feed:feed+len(cached)], cached)
        self.assertEqual(raw[station:station+up.PAGE], original)

    def test_all_slots_and_old_directory(self):
        raw = snapshot(self.slots)
        rev, pos, h = up.directory(raw)
        blocks = up.plan_refresh(raw, self.new, self.previous)
        self.assertEqual(list(blocks)[-1], up.DIR)
        free = {up.offset(i) for i,v in enumerate(h[up.START:up.START+up.PAGES]) if not v}
        out = bytearray(raw)
        directory = blocks.pop(up.DIR)
        for addr, data in blocks.items():
            self.assertTrue(set(range(addr, addr+len(data), up.PAGE)) <= free)
            out[addr:addr+len(data)] = data
        # 只写数据就断电时，仍然可用原目录完整读取所有包。
        self.assertEqual(up.directory(out), (rev, pos, h))
        for i in range(up.SLOTS):
            self.assertEqual(up.payload(out, h, i), self.slots.get(i, b""))
        out[up.DIR:up.DIR+up.PAGE] = directory
        version, _, now = up.directory(out)
        self.assertEqual(version, rev+1)
        self.assertEqual(h[914:1020], now[914:1020])
        for i in range(up.SLOTS):
            after = up.payload(out, now, i)
            if i in self.expected:
                self.assertEqual(up.entries(after), {**up.entries(self.slots[i]), **self.expected[i]})
            else:
                self.assertEqual(after, self.slots.get(i, b""))
        self.assertEqual(up.plan_refresh(out, self.new, self.previous), {})

    def test_tail_full_and_sparse_installation(self):
        # 已安装的大图恰在闪存末端时允许重新分配完整包，不得覆盖最后几页。
        raw = snapshot({3: self.slots[3]}, reverse=True)
        blocks = up.plan_refresh(raw, self.new, self.previous)
        self.assertIn(up.offset(0), blocks)
        out = bytearray(raw)
        for addr, data in blocks.items():
            out[addr:addr+len(data)] = data
        _, _, h = up.directory(out)
        self.assertEqual(up.entries(up.payload(out, h, 3)),
                         {**up.entries(self.slots[3]), **self.expected[3]})
        self.assertFalse(up.payload(out, h, 1))

    def test_refuse_wrong_release_or_untrusted_modules(self):
        raw = snapshot({1: self.slots[1]})
        with self.assertRaisesRegex(ValueError, "出厂模块"):
            up.plan_refresh(raw, self.previous, self.new)
        with self.assertRaisesRegex(ValueError, "指定旧版"):
            up.plan_refresh(raw, self.new, self.new)
        with self.assertRaises(ValueError):
            up.plan_refresh(raw[:-1], self.new, self.previous)

    def test_ambiguous_active_directory(self):
        raw = bytearray(snapshot({1: self.slots[1]}))
        second = up.DIR + up.PAGE
        raw[up.DIR:second] = raw[second:second+up.PAGE]
        with self.assertRaisesRegex(ValueError, "活动目录"):
            up.plan_refresh(raw, self.new, self.previous)

    def test_corrupt_picture_or_no_space(self):
        raw = bytearray(snapshot({17: self.slots[17]}))
        raw[up.offset(0)] ^= 1
        with self.assertRaisesRegex(ValueError, "点缀图"):
            up.plan_refresh(raw, self.new, self.previous)
        used = (len(self.slots[1]) + up.PAGE - 1) // up.PAGE
        full = {1: self.slots[1], 9: bytes(256*up.PAGE), 10: bytes(256*up.PAGE),
                11: bytes((up.PAGES - 512 - used)*up.PAGE)}
        with self.assertRaisesRegex(ValueError, "不足"):
            up.plan_refresh(snapshot(full), self.new, self.previous)


if __name__ == "__main__":
    unittest.main()
