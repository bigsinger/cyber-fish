"""换机离线回归。用正式固件构造内存闪存，不枚举或打开系统串口。"""
import hashlib
import io
import json
import struct
import sys
import tempfile
import unittest
import zlib
from contextlib import redirect_stdout
from dataclasses import replace
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import Mock, patch

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools" / "flash"))
import device as hw
import firmware
import nvs_sync as nvs
import transfer as tx


def settings(app, private, home=None):
    """两个字母即可构造应用、设备身份、网络、语音行为和服务五组虚拟记录。"""
    spaces = {k: nvs._namespace(k, i) for i, k in enumerate((nvs.APP, nvs.NETWORK), 1)}
    voice = bytearray(544)
    struct.pack_into("<IHBBBB", voice, 0, 0x31584256, 30 if private == b"A" else 60, 1, 1, 1, 0)
    voice[42] = private[0]
    voice[540:] = bytes((0, 6, 0x39, 0))
    rows = {
        (nvs.APP, b"asr-local"): nvs._record(1, b"asr-local", nvs.DATA, struct.pack("<IH5B32sx", 0x31525341, 30 if app == b"A" else 60, 1, 1, 1, 6, 1, b"")),
        (nvs.APP, b"box5"): nvs._record(1, b"box5", nvs.DATA, app * 20),
        (nvs.APP, nvs.UUID): nvs._record(1, nvs.UUID, nvs.STR, private * 36 + b"\0"),
        (nvs.APP, nvs.VOICE): nvs._record(1, nvs.VOICE, nvs.DATA, bytes(voice)),
        (nvs.NETWORK, b"home"): nvs._record(2, b"home", nvs.DATA, (home or private) * 98),
    }
    return nvs._pack(spaces, rows)


class Port:
    """仅记录选中的端口名和连接是否关闭。"""
    def __init__(self, port, **kwargs):
        self.port, self.is_open = port, False

    def open(self):
        self.is_open = True

    def close(self):
        self.is_open = False


def mock_chip(mac, raw):
    esp = Mock(CHIP_NAME="ESP32-S3", secure_download_mode=False)
    esp.run_stub.return_value = esp
    esp.get_secure_boot_enabled.return_value = False
    esp.get_flash_encryption_enabled.return_value = False
    esp.get_psram_cap.return_value = 1
    esp.read_mac.return_value = mac
    esp.read_flash.side_effect = lambda addr, size: bytes(raw[addr:addr+size])
    esp.flash_md5sum.side_effect = lambda addr, size: hashlib.md5(raw[addr:addr+size]).hexdigest()
    return esp


class MigrationTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        package = ROOT / "packages" / "firmware" / "esp32-s3-bank-speaker.zip"
        fw = firmware.inspect_package(package)
        plan = firmware.make_plan(fw, "factory", expand=True)
        cls.source = bytearray(b"\xff") * tx.SIZE
        for start, data in plan.segments.items():
            cls.source[start:start+len(data)] = data
        cls.source[tx.NVS] = settings(b"A", b"A")
        # 留言、跨扇区音频和闪存末字节。
        cls.source[0xA00000] = 21
        cls.source[0xD02FFE:0xD03002] = b"test"
        cls.source[-1] = 31

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.a = hw.Device("source", "A", "source-id", None, None)
        self.b = hw.Device("target", "B", "target-id", None, None)
        self.raw_a, self.raw_b = self.source.copy(), self.source.copy()
        self.raw_b[tx.NVS] = settings(b"B", b"B")
        for address in (0xF000, 0xA00000, 0xA40000, 0xD02FFF, 0xD03000, -1):
            self.raw_b[address] ^= 1
        self.prior = bytes(self.raw_b)
        self.esp_a = mock_chip(b"\x02\0\0\0\0\x01", self.raw_a)
        self.esp_b = mock_chip(b"\x02\0\0\0\0\x02", self.raw_b)
        self.tool = Mock()
        self.tool.detect_chip.side_effect = lambda port, baud: {
            self.a.port: self.esp_a, self.b.port: self.esp_b}[port.port]
        self.tool.cmds.detect_flash_size.return_value = "16MB"
        self.tool.cmds.write_flash.side_effect = self.write
        self.written, self.log, self.progress = [], [], []
        self.merge = Mock(wraps=nvs.build)
        deps = self.tool, SimpleNamespace(Serial=Port), Mock()
        self.ports = Mock(return_value=[self.a, self.b])
        for p in (patch.object(hw, "_dependencies", return_value=deps),
                  patch.object(hw, "list_devices", self.ports),
                  patch.object(nvs, "build", self.merge)):
            p.start()
            self.addCleanup(p.stop)

    def migrate(self, **kwargs):
        return tx.migrate(self.a, self.b, self.root, self.log.append, self.progress.append, **kwargs)

    def write(self, esp, args):
        self.assertIs(esp, self.esp_b)
        self.assertEqual(len(list(self.root.glob("*/metadata.json"))), 2)
        self.assertFalse(args.force or args.erase_all or args.encrypt)
        for pos, stream in args.addr_filename:
            blob = stream.read()
            self.assertEqual(pos % tx.PAGE, 0)
            self.assertEqual(len(blob) % tx.PAGE, 0)
            self.written.extend(range(pos, pos + len(blob), tx.PAGE))
            self.raw_b[pos:pos+len(blob)] = blob

    def test_migrate_writes_only_different_pages_and_verifies_both_backups(self):
        dirs = self.migrate(copy_network=False)
        self.assertNotEqual(*dirs)
        records = [json.loads((p / "timing.json").read_text(encoding="utf8")) for p in dirs]
        self.assertEqual(*records)
        self.assertTrue(records[0]["ok"])
        sizes = {part["stage"]: part.get("bytes") for part in records[0]["stages"]}
        self.assertEqual(sizes["A 源机备份"], tx.SIZE)
        self.assertEqual(sizes["B 目标机备份"], tx.SIZE)
        self.assertEqual(sizes["写入 B 差异扇区"], 5 * tx.PAGE)
        self.assertIn("B 全片校验", sizes)
        self.assertIn("总用时", self.log[-1])
        for directory, raw in zip(dirs, (self.source, self.prior)):
            self.assertEqual((directory / "flash-0x000000.bin").read_bytes(), raw)
            meta = json.loads((directory / "metadata.json").read_text(encoding="utf8"))
            self.assertTrue(meta["verified"])
            self.assertEqual(meta["sha256"], hashlib.sha256(raw).hexdigest())
        self.assertEqual(self.raw_a, self.source)
        self.merge.assert_called_once_with(bytes(self.source[tx.NVS]), self.prior[tx.NVS],
                                           copy_network=False, copy_voice=False)
        expected = self.source.copy()
        expected[tx.NVS] = settings(b"A", b"B")
        for start, end in ((0xF000, 0x10000), (0xA40000, 0xB00000)):
            expected[start:end] = self.prior[start:end]
        self.assertEqual(self.raw_b, expected)
        self.assertEqual(sorted(self.written), [0x9000, 0xA00000, 0xD02000, 0xD03000, 0xFFF000])
        self.assertEqual(self.written[-1], 0x9000)
        self.assertEqual(self.progress, sorted(self.progress))
        self.assertEqual(self.progress[-1], 100)
        self.esp_a.hard_reset.assert_called_once()
        self.esp_b.hard_reset.assert_called_once()
        self.assertTrue(all(not c.kwargs["port"].is_open for c in self.tool.detect_chip.call_args_list))

    def test_skip_retired_application_and_fixed_asset_padding(self):
        for pos in (0x7ff0, 0x8fff, 0x3fffff, 0x7fffff, 0x85ffff, 0xb9ffff):
            self.assertEqual(self.source[pos], 255)
            self.raw_a[pos] = 51
        clean = tx.build_image(self.source, self.prior)
        self.assertEqual(tx.build_image(self.raw_a, self.prior), clean)

    def shared_directory(self, radio=None, feed=None):
        # 两个目录的玩法版本相同，只有物理代次能分辨自启标记和插件槽位的更新。
        fmt = hw.plugcatalog
        p, old = fmt.checked(self.raw_a)
        h = bytearray(fmt.LENGTH)
        h[:1024] = old
        h[:8] = fmt.SHARED
        data, previous = b"new" * 1800, b"old" * 600
        pages = [i for i, tag in enumerate(h[148:914]) if not tag]
        blocks = [(20, data[:4096]), (21, previous), (20, data[4096:])]
        if radio is not None:
            blocks.append((36, radio))
        if feed is not None:
            blocks.append((fmt.FEED_OWNER, feed))
        for i, (tag, block) in enumerate(blocks):
            page = pages[i]
            h[148+page] = tag
            offset = 0x862000+page*4096 if page < 414 else 0xba0000+(page-414)*4096
            self.raw_a[offset:offset+len(block)] = block
        struct.pack_into("<I", h, 1020, zlib.crc32(h[:1020]))
        for copy, pos in enumerate(fmt.DIRECTORIES):
            struct.pack_into("<I", h, 1024, 10+copy)
            fmt.PLUGIN.pack_into(h, 1028, b"life.water", len(data), len(previous),
                                 zlib.crc32(data), zlib.crc32(previous), copy, 0, 0, 0)
            struct.pack_into("<I", h, len(h)-4, zlib.crc32(h[:-4]))
            self.raw_a[pos:pos+len(h)] = h
        self.assertEqual(fmt.checked(self.raw_a), (fmt.DIRECTORIES[1], h))
        return offset, h

    def test_radio_feed_upgrade_transfer_and_downgrade(self):
        fmt = hw.plugcatalog
        body = b"#EXTM3U\n#EXTINF:-1,Test\nhttp://station.invalid/channel\n"
        before = struct.pack("<4I", 0x31465352, len(body), 123456789, 1)
        data = before + struct.pack("<I", zlib.crc32(before + body)) + body
        offset, head = self.shared_directory(feed=data)
        package = ROOT / "packages" / "firmware" / "esp32-s3-bank-speaker.zip"
        plan = firmware.make_plan(firmware.inspect_package(package), "upgrade")
        with patch.object(fmt, "FEED_MARKER", b"missing-feed-test"):
            with self.assertRaisesRegex(RuntimeError, "电台订阅.*降级"):
                hw._can_upgrade(self.raw_a, plan)
            with self.assertRaisesRegex(RuntimeError, "电台订阅不兼容"):
                tx.build_image(self.raw_a, self.prior)
        with patch.object(fmt, "FEED_MARKER", b"CBP2-S3"):
            self.assertEqual(hw._can_upgrade(self.raw_a, plan), {})
            dest = tx.build_image(self.raw_a, self.prior)
            self.assertEqual(fmt.checked(dest)[1], head)
            self.assertEqual(dest[offset:offset+len(data)], data)
        self.raw_a[offset+20] ^= 1
        with self.assertRaisesRegex(RuntimeError, "电台订阅长度或校验"):
            hw._can_upgrade(self.raw_a, plan)
        with self.assertRaisesRegex(RuntimeError, "电台订阅长度或校验"):
            tx.build_image(self.raw_a, self.prior)
        self.tool.cmds.write_flash.assert_not_called()

    def test_radio_catalog_upgrade_and_transfer(self):
        fmt = hw.plugcatalog
        self.assertEqual(fmt.RADIO_MARKER, b"CB-RADIO-1")
        body = struct.pack("<IIHH", 0x80000001, 42, 4, 24) + b"FM1\0http://station.test/abc\0"
        data = struct.pack("<4I", 0x314C4252, 16+len(body), 1, zlib.crc32(body)) + body + b"play log"
        offset, head = self.shared_directory(data)
        package = ROOT / "packages" / "firmware" / "esp32-s3-bank-speaker.zip"
        plan = firmware.make_plan(firmware.inspect_package(package), "upgrade")
        # 用已发行的应用模拟支持新目录的引擎，备份与转移应保留完整日志。
        with patch.object(fmt, "RADIO_MARKER", b"CBP2-S3"):
            self.assertEqual(hw._can_upgrade(self.raw_a, plan), {})
            dest = tx.build_image(self.raw_a, self.prior)
            self.assertEqual(fmt.checked(dest)[1], head)
            self.assertEqual(dest[offset:offset+len(data)], data)
        self.raw_a[offset+17] ^= 1
        with self.assertRaisesRegex(RuntimeError, "电台目录内容校验"):
            hw._can_upgrade(self.raw_a, plan)
        with self.assertRaisesRegex(RuntimeError, "电台目录内容校验"):
            tx.build_image(self.raw_a, self.prior)
        self.tool.cmds.write_flash.assert_not_called()

    def test_cleared_radio_list_still_requires_new_engine(self):
        fmt = hw.plugcatalog
        _, h = self.shared_directory(struct.pack("<4I", 0x314C4252, 16, 0, 0))
        package = ROOT / "packages" / "firmware" / "esp32-s3-bank-speaker.zip"
        plan = firmware.make_plan(firmware.inspect_package(package), "upgrade")
        with patch.object(fmt, "RADIO_MARKER", b"missing-radio-test"):
            # 应用尾部残留的新标记不能算作有效能力。
            self.raw_a[0x400000-len(fmt.RADIO_MARKER):0x400000] = fmt.RADIO_MARKER
            with self.assertRaisesRegex(RuntimeError, "电台目录.*不可保留降级"):
                hw._can_upgrade(self.raw_a, plan)
            with self.assertRaisesRegex(RuntimeError, "电台目录不兼容"):
                tx.build_image(self.raw_a, self.prior)
            # 活动目录没有 36 号页时，旧版仍可使用，即使另一份旧目录含电台。
            h[h.index(36, 148, 914)] = 0
            struct.pack_into("<I", h, 1020, zlib.crc32(h[:1020]))
            struct.pack_into("<I", h, 1024, 12)
            struct.pack_into("<I", h, len(h)-4, zlib.crc32(h[:-4]))
            self.raw_a[fmt.DIRECTORIES[1]:fmt.DIRECTORIES[1]+len(h)] = h
            self.assertEqual(hw._can_upgrade(self.raw_a, plan), {})
            self.assertEqual(tx.inspect_source(self.raw_a), "s3-speaker")
        self.tool.cmds.write_flash.assert_not_called()

    def test_plugin_pages_backup_and_private_config(self):
        _, h = self.shared_directory()
        spaces, rows = nvs._parse(bytes(self.raw_a[tx.NVS]))
        slot = 2166136261
        for c in b"life.water":
            slot = ((slot ^ c)*16777619) & 0xffffffff
        key = ("plg%08x" % slot).encode()
        value = nvs._record(1, key, nvs.DATA, b'life.water\0{"minutes":15}')
        rows[nvs.APP, key] = value
        self.raw_a[tx.NVS] = nvs._pack(spaces, rows)
        # 既有 CBP2 的离线发行包也能模拟部署新版的来源。保留硬件、布局与原生插件检查。
        with patch.object(hw.plugcatalog, "MARKER", b"CBP2-S3"):
            raw = tx.build_image(self.raw_a, self.prior)
        self.assertEqual(hw.plugcatalog.checked(raw)[1], h)
        self.assertEqual(nvs._parse(bytes(raw[tx.NVS]))[1][nvs.APP, key], value)
        self.assertNotIn((nvs.APP, key), nvs._parse(nvs.build(bytes(self.prior[tx.NVS]), bytes(raw[tx.NVS])))[1])

    def test_plugin_directory_downgrade_and_payload_damage(self):
        offset, h = self.shared_directory()
        package = ROOT / "packages" / "firmware" / "esp32-s3-bank-speaker.zip"
        plan = firmware.make_plan(firmware.inspect_package(package), "upgrade")
        with patch.object(hw.plugcatalog, "MARKER", b"unsupported-test-abi"):
            with self.assertRaisesRegex(RuntimeError, "不可保留降级"):
                hw._can_upgrade(self.raw_a, plan)
        # 备用目录损坏时仍能读当前目录，数据损坏不能用过期目录掩盖。
        self.raw_a[0x860000+len(h)-1] ^= 1
        self.assertEqual(hw.plugcatalog.checked(self.raw_a)[1], h)
        self.raw_a[offset] ^= 1
        with self.assertRaisesRegex(RuntimeError, "插件内容校验"):
            hw._can_upgrade(self.raw_a, plan)
        with self.assertRaisesRegex(RuntimeError, "插件内容校验"):
            self.migrate()
        self.tool.cmds.write_flash.assert_not_called()

    def test_corrupt_hidden_decoration_flags_fail_before_write(self):
        for pos in (0x860000, 0x861000):
            self.raw_a[pos+1017] |= 0xc0
            crc = zlib.crc32(self.raw_a[pos:pos+1020])
            struct.pack_into("<I", self.raw_a, pos+1020, crc)
        with self.assertRaisesRegex(RuntimeError, "玩法"):
            self.migrate()
        self.tool.cmds.write_flash.assert_not_called()

    def test_copy_home_preserves_voice_identity_and_service(self):
        raw = tx.build_image(self.raw_a, self.prior, copy_network=True)
        self.assertEqual(raw[tx.NVS], settings(b"A", b"B", home=b"A"))

    def test_foreign_target_never_reuses_ota_or_radio_state(self):
        raw = tx.build_image(self.raw_a, b"?" * tx.SIZE)
        self.merge.assert_called_once_with(bytes(self.source[tx.NVS]), b"\xff" * 0x6000,
                                           copy_network=True, copy_voice=False)
        self.assertEqual(raw[0xD000:0x10000], b"\xff" * 0x3000)
        self.assertEqual(raw[0xA40000:0xB00000], b"\xff" * 0xC0000)

    def test_dry_run_only_reads_and_restarts(self):
        folders = self.migrate(dry_run=True)
        self.assertTrue(all((p / "metadata.json").exists() for p in folders))
        self.assertEqual(self.raw_b, self.prior)
        self.tool.cmds.write_flash.assert_not_called()
        self.esp_a.hard_reset.assert_called_once()
        self.esp_b.hard_reset.assert_called_once()

    def test_same_port_or_same_serial_rejected_before_connect(self):
        for b in (replace(self.b, port=self.a.port), replace(self.b, serial=self.a.serial.upper())):
            with self.assertRaises(RuntimeError):
                tx.migrate(self.a, b, self.root, self.log.append, self.progress.append)
        self.tool.detect_chip.assert_not_called()

    def test_matching_chip_identity_through_different_adapters(self):
        self.esp_b.read_mac.return_value = self.esp_a.read_mac.return_value
        with self.assertRaisesRegex(RuntimeError, "身份相同"):
            self.migrate()
        self.esp_b.read_flash.assert_not_called()
        self.tool.cmds.write_flash.assert_not_called()
        self.esp_b.hard_reset.assert_called_once()

    def test_corrupt_source_prevents_b_connection(self):
        # 破坏第十四包的实际数据。仅改变空闲扇区不能模拟损坏。
        page = self.raw_a[0x860000+148:0x860000+914].index(14)
        offset = 0x862000 + page * 4096
        self.raw_a[offset if offset < 0xA00000 else offset + 0x1A0000] ^= 1
        with self.assertRaisesRegex(RuntimeError, "玩法"):
            self.migrate()
        self.tool.detect_chip.assert_called_once()
        self.esp_a.hard_reset.assert_called_once()
        self.tool.cmds.write_flash.assert_not_called()

    def test_missing_target_after_backup(self):
        def disconnect(a, b, **kwargs):
            self.ports.return_value = [self.a]
            return b
        self.merge.side_effect = disconnect
        with self.assertRaisesRegex(RuntimeError, "串口"):
            self.migrate()
        self.tool.cmds.write_flash.assert_not_called()
        self.esp_b.hard_reset.assert_called_once()

    def test_disconnect_mid_write_skips_settings_and_keeps_backups(self):
        def drop_link(esp, args):
            self.write(esp, args)
            raise OSError("模拟掉线")
        self.tool.cmds.write_flash.side_effect = drop_link
        with self.assertRaisesRegex(RuntimeError, "模拟掉线"):
            self.migrate()
        self.tool.cmds.write_flash.assert_called_once()
        self.assertEqual(self.raw_a, self.source)
        self.assertEqual(self.raw_b[tx.NVS], self.prior[tx.NVS])
        self.assertEqual(self.raw_b[tx.PART], self.prior[tx.PART])
        reports = list(self.root.glob("*/timing.json"))
        self.assertEqual(len(reports), 2)
        for path in reports:
            stats = json.loads(path.read_text(encoding="utf8"))
            self.assertFalse(stats["ok"])
            self.assertEqual(stats["stages"][-1]["stage"], "写入 B 差异扇区")
            self.assertFalse(stats["stages"][-1]["ok"])
        self.assertEqual(len(list(self.root.glob("*/metadata.json"))), 2)
        self.esp_b.hard_reset.assert_called_once()

    def test_identical_image_is_verified_without_any_writes(self):
        tx.write_target(self.tool, self.esp_b, self.prior, self.raw_b,
                        self.log.append, self.progress.append)
        self.tool.cmds.write_flash.assert_not_called()
        self.assertEqual(sum(call.args[1] for call in self.esp_b.flash_md5sum.call_args_list), tx.SIZE)
        self.assertTrue(any("跳过写入" in line for line in self.log))
        self.assertIn("总用时", self.log[-1])

    def test_unexpected_corruption_in_unchanged_area(self):
        def damage(esp, args):
            self.write(esp, args)
            self.raw_b[0x700000] = 0
        self.tool.cmds.write_flash.side_effect = damage
        with self.assertRaisesRegex(RuntimeError, "闪存校验"):
            self.migrate()
        self.assertLess(self.progress[-1], 100)
        self.esp_b.hard_reset.assert_called_once()

    def test_splitting_changed_ranges_ignores_identical_pages(self):
        self.assertEqual(list(tx.changed_segments(self.source, self.source)), [])
        image = self.source.copy()
        start = 0xE00000
        image[start:start+0x101000] = bytes(0x101000)
        image[-1] ^= 1
        segments = [(a, len(d)) for a, d in tx.changed_segments(self.source, image)]
        self.assertEqual(segments, [(start, 0x100000), (0xF00000, tx.PAGE), (0xFFF000, tx.PAGE)])


class EsptoolTests(unittest.TestCase):
    def test_multiple_writes_share_stub_without_reboot(self):
        """执行真实的 4.14 压缩、分段和摘要协议，底层命令只操作内存。"""
        try:
            import esptool
            from esptool.targets.esp32s3 import ESP32S3StubLoader
        except ImportError:
            self.skipTest("未安装 esptool")
        if not esptool.__version__.startswith("4.14."):
            self.skipTest("仅验证 esptool 4.14.x")
        before = b"\xff" * tx.SIZE
        image = bytearray(before)
        # 相邻差异跨越全部保护边界，目录、设置、分区、引导必须独立提交。
        for start, end in ((0x7000, 0x11000), (0x85F000, 0x863000),
                           (0xCFF000, 0xD03000), (0xFFF000, tx.SIZE)):
            for n in range(start, end, tx.PAGE):
                image[n:n+4] = b"test"
        flash = bytearray(before)
        writes, finishes = [], []

        class MemoryStub(ESP32S3StubLoader):
            def __init__(self):
                self.secure_download_mode = False
                self.WRITE_FLASH_ATTEMPTS = 1
                self.get_secure_boot_enabled = lambda: False
                self.get_flash_encryption_enabled = lambda: False
                self.get_encrypted_download_disabled = lambda: False
                self.flash_id = lambda: 0x180000

            def check_command(self, description, op, data, *args, **kwargs):
                if op == self.ESP_FLASH_DEFL_BEGIN:
                    self.size, _, _, self.pos = struct.unpack_from("<IIII", data)
                    self.stream = bytearray()
                    writes.append(self.pos)
                elif op == self.ESP_FLASH_DEFL_DATA:
                    self.stream.extend(data[16:])
                elif op == self.ESP_FLASH_DEFL_END:
                    finishes.append(struct.unpack("<I", data)[0])
                    flash[self.pos:self.pos+self.size] = zlib.decompress(self.stream)
                elif op == self.ESP_SPI_FLASH_MD5:
                    start, size = struct.unpack_from("<II", data)
                    return hashlib.md5(flash[start:start+size]).digest()
                else:
                    raise AssertionError(description)

        stub = MemoryStub()
        with redirect_stdout(io.StringIO()):
            tx.write_target(esptool, stub, before, image, lambda s: None, lambda p: None)
        self.assertEqual(flash, image)
        self.assertEqual(writes, [
            0xF000, 0x10000, 0x85F000, 0x862000, 0xCFF000, 0xD02000, 0xFFF000,
            0x860000, 0xD00000, 0x9000, 0x8000, 0x7000,
        ])
        self.assertEqual(finishes, [1] * len(writes))  # ESP_FLASH_DEFL_END 的 1 表示保留连接


if __name__ == "__main__":
    unittest.main()
