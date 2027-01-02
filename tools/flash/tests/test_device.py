"""只使用临时目录和内存中的仿真设备，不连接任何真实串口。"""

import hashlib
import json
import struct
import sys
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import Mock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import device as backend
from device import list_devices


def image(payload):
    head = bytearray(24)
    head[0], head[1], head[12], head[23] = 0xE9, 1, 9, 1
    body = bytes(head) + struct.pack("<II", 0, len(payload)) + payload
    body += bytes(16 - len(body) % 16)
    return body + hashlib.sha256(body).digest()


def fixture():
    app = b"XiaoZhi 1.54 ST7789 fishApi luaApi CBR1-1234abcd speaker-v1"
    bank = struct.pack("<4sIIIII", b"CBR1", 1, 0x1234ABCD, 0, 0, 24)
    parts = {
        0: image(b"boot"), 0x8000: backend._partitions(), 0x10000: image(app + b" new"),
        0x400000: bank, 0x800000: b"CFZ2", 0x860000: b"CBP2",
        0xB00000: b"CBX1", 0xBA0000: b"extra",
    }
    plan = SimpleNamespace(hardware="s3-speaker", layout="1234abcd",
                           mode="upgrade", segments=parts)
    memory = bytearray(b"\xff") * backend._SIZE
    for addr, data in parts.items():
        memory[addr:addr + len(data)] = data
    old = image(app + b" old")
    memory[0x10000:0x10000 + len(old)] = old
    for pos in (0x9000, 0x870000, 0xA00000, 0xD00000, 0xFFFFFF):
        memory[pos] = 7
    return plan, memory


class Port:
    is_open = False

    def __init__(self, **kwargs):
        self.port = kwargs["port"]

    def open(self):
        self.is_open = True

    def close(self):
        self.is_open = False


class DeviceTests(unittest.TestCase):
    def test_asr_split_last_preserves_data(self):
        """只有已安装语音的设备自动附加模型，最后一次写入才提交分区表。"""
        sb = backend.servicebank
        self.stub_refresh = patch.object(backend.module_upgrade, 'plan_bundled_refresh', return_value={})
        self.stub_refresh.start()
        self.addCleanup(self.stub_refresh.stop)
        self.plan.segments[0x8000] = backend._partitions(True)
        self.raw[0x8e00] = 0x35
        self.plan.segments[0x10000] = image(
            b"XiaoZhi 1.54 ST7789 fishApi luaApi CBR1-1234abcd speaker-v1 CBXIP4T1 /asr-model")
        model = sb.read_model(Path(__file__).resolve().parents[3] / "packages/models")
        with self.assertRaises(ValueError):
            sb.validate_model(model[:-1] + bytes([model[-1] ^ 1]))
        with patch.object(sb, "upgrade_segments", return_value={}), patch.object(sb, "snapshot", return_value={}):
            self.assertEqual(set(backend._can_upgrade(self.raw, self.plan)), {0x8000})
        with patch.object(sb, "upgrade_segments", return_value={}), patch.object(sb, "snapshot", return_value={0: {}}):
            self.flash()
        self.assertEqual(self.writes, [0x10000, sb.MODEL_AT, 0x8000])
        self.assertEqual(self.raw[0x8e00:0x9001:0x200], b"\x35\x07")
        self.assertEqual(self.raw[sb.MODEL_AT:sb.MODEL_AT+len(model)], model)
        self.assertEqual(max(self.percents), 100)
        self.assertEqual(self.raw[0x8000:0x8c00], backend._partitions(True))
        previous, _ = fixture()
        with self.assertRaisesRegex(RuntimeError, "分区表"):
            backend._can_upgrade(self.raw, previous)

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.device = backend.Device("mock-port", "test", "02:00:00:00:00:01", None, None)
        self.plan, self.raw = fixture()
        self.logs, self.percents, self.writes = [], [], []
        self.esp = Mock(CHIP_NAME="ESP32-S3", secure_download_mode=False)
        self.esp.run_stub.return_value = self.esp
        self.esp.get_psram_cap.return_value = 1
        self.esp.get_secure_boot_enabled.return_value = False
        self.esp.get_flash_encryption_enabled.return_value = False
        self.esp.read_mac.return_value = b"\x02\0\0\0\0\x01"
        self.esp.read_flash.side_effect = lambda a, n: bytes(self.raw[a:a+n])
        self.esp.flash_md5sum.side_effect = lambda a, n: hashlib.md5(self.raw[a:a+n]).hexdigest()
        self.tool = Mock()
        self.tool.detect_chip.return_value = self.esp
        self.tool.cmds.detect_flash_size.return_value = "16MB"
        self.tool.cmds.write_flash.side_effect = self.write
        self.reset = Mock()
        libraries = (self.tool, SimpleNamespace(Serial=Port), self.reset)
        self.ports = self.stub("list_devices", return_value=[self.device])
        self.stub("_dependencies", return_value=libraries)

    def stub(self, name, **kwargs):
        substitute = patch.object(backend, name, **kwargs)
        self.addCleanup(substitute.stop)
        return substitute.start()

    def write(self, esp, args):
        self.assertEqual(esp.WRITE_FLASH_ATTEMPTS, 1)
        self.assertFalse(args.force or args.encrypt or args.ignore_flash_encryption_efuse_setting)
        self.assertEqual(args.erase_all, self.plan.mode == "factory")
        backup = next(self.root.glob("*/flash-0x000000.bin"))
        if not self.writes:
            self.original = bytes(self.raw)
        self.assertEqual(backup.read_bytes(), self.original)
        if args.erase_all:
            self.raw[:] = b"\xff" * len(self.raw)
        for address, stream in args.addr_filename:
            self.writes.append(address)
            data = stream.read()
            self.raw[address:address + len(data)] = data

    def flash(self, *, dry_run=False):
        return backend.flash(self.device, self.plan, self.root, self.logs.append,
                             self.percents.append, dry_run=dry_run)

    def test_enumeration_never_opens_serial(self):
        info = SimpleNamespace(device="test", description=None, serial_number=None, vid=1, pid=2)
        ports = SimpleNamespace(comports=lambda: [info])
        with patch.dict(sys.modules, {"serial.tools.list_ports": ports}):
            self.assertEqual(list_devices(), [backend.Device("test", "", "", 1, 2)])

    def test_disconnected_port_must_not_reopen(self):
        def connection_lost(port, baud):
            port.close()
            port.open()
        self.tool.detect_chip.side_effect = connection_lost
        with self.assertRaisesRegex(RuntimeError, "串口已断开"):
            self.flash()
        self.tool.cmds.write_flash.assert_not_called()

    def test_stalled_backup_closes_device_without_writing(self):
        def stalled(*args):
            port = self.tool.detect_chip.call_args.kwargs["port"]
            self.assertGreater(port.timeout, 0)
            self.assertLessEqual(port.timeout, 10)
            raise TimeoutError("USB stream idle")
        self.esp.read_flash.side_effect = stalled
        with self.assertRaisesRegex(RuntimeError, "USB stream idle"):
            self.flash()
        self.tool.cmds.write_flash.assert_not_called()
        self.esp.hard_reset.assert_called_once()
        self.assertFalse(self.tool.detect_chip.call_args.kwargs["port"].is_open)

    def test_backup_file_readback_failure_prevents_write(self):
        with patch.object(Path, "read_bytes", return_value=b"short"):
            with self.assertRaisesRegex(RuntimeError, "本地备份回读"):
                self.flash()
        self.esp.hard_reset.assert_called_once()
        self.tool.cmds.write_flash.assert_not_called()

    def test_hardware_and_layout_mismatch(self):
        self.plan.hardware = "s3-xiaozhi"
        with self.assertRaisesRegex(RuntimeError, "目标应用"):
            self.flash()
        self.plan.hardware = "s3-speaker"
        self.plan.layout = "87654321"
        with self.assertRaisesRegex(RuntimeError, "目标应用"):
            self.flash()
        self.tool.detect_chip.assert_not_called()

    def test_esptool_can_reuse_an_open_serial_object(self):
        try:
            import esptool
            from esptool.loader import ESPLoader
            from esptool.targets.esp32s3 import ESP32S3ROM
        except ImportError:
            self.skipTest("未安装 esptool")
        if not esptool.__version__.startswith("4.14."):
            self.skipTest("仅验证 esptool 4.14.x")
        serial = Port(port="mock-port")
        serial.open()
        info = {"parsed_flags": {"SECURE_DOWNLOAD_ENABLE": False}}
        with patch.object(ESPLoader, "connect"), \
                patch.object(ESPLoader, "get_chip_id", return_value=ESP32S3ROM.IMAGE_CHIP_ID), \
                patch.object(ESP32S3ROM, "get_security_info", return_value=info), \
                patch.object(ESP32S3ROM, "_post_connect"):
            loader = esptool.detect_chip(port=serial, baud=115200)
        self.assertIs(loader._port, serial)
        self.assertEqual(loader.CHIP_NAME, "ESP32-S3")

    def test_upgrade_preserves_all_non_app_data(self):
        prior = bytes(self.raw)
        folder = self.flash()
        self.assertEqual(self.writes, [0x10000])
        self.assertEqual(self.raw[:0x10000], prior[:0x10000])
        self.assertEqual(self.raw[0x400000:], prior[0x400000:])
        self.assertEqual((folder / "flash-0x000000.bin").read_bytes(), prior)
        info = json.loads((folder / "metadata.json").read_text(encoding="utf8"))
        self.assertTrue(info["verified"])
        self.assertEqual(info["sha256"], hashlib.sha256(prior).hexdigest())
        stats = json.loads((folder / "timing.json").read_text(encoding="utf8"))
        self.assertTrue(stats["ok"])
        self.assertEqual(stats["operation"], "一键刷机")
        sizes = {part["stage"]: part.get("bytes") for part in stats["stages"]}
        self.assertEqual(sizes["整机备份"], len(prior))
        self.assertEqual(sizes["写入应用"], len(self.plan.segments[0x10000]))
        self.assertIn("写后校验", sizes)
        self.assertIn("总用时", self.logs[-1])
        self.assertEqual(self.percents, sorted(self.percents))
        self.assertEqual((self.percents[0], self.percents[-1]), (0, 100))
        self.esp.hard_reset.assert_called_once()
        self.assertFalse(self.tool.detect_chip.call_args.kwargs["port"].is_open)

    def test_preinstall_signed_native_services_and_reject_on_upgrade(self):
        import firmware
        package = Path(__file__).resolve().parents[3] / "packages/firmware/esp32-s3-bank-speaker.zip"
        fw = firmware.inspect_package(package)
        chosen = tuple(range(fw.native_count))
        self.assertIn(len(chosen), (2, 3, 4))
        with self.assertRaises(ValueError):
            firmware.make_plan(fw, "upgrade", preinstall=chosen)
        with self.assertRaises(ValueError):
            firmware.make_plan(fw, "factory", preinstall=(fw.native_count,))
        self.plan = firmware.make_plan(fw, "factory", preinstall=chosen)
        self.flash()
        build = backend.servicebank.build_id(self.plan.segments[0x10000])
        installed = backend.servicebank.snapshot(self.raw, build)
        self.assertEqual(set(installed), set(chosen))
        self.assertTrue(all(p['autostart'] and not p['pending'] for p in installed.values()))
        self.assertTrue(all(start in self.writes for start in backend.servicebank.DIRECTORIES))

    def test_motion_directory_commits_last_and_only_after_verification(self):
        plan = self.plan
        directory = backend.plugcatalog.DIRECTORIES[0]
        page = directory + 8192
        plan.updates = {page: b"P"*4096, directory: b"D"*4096}
        calls = []
        def write(esp, args):
            self.assertFalse(args.erase_all)
            calls.append([a for a, _ in args.addr_filename])
            for addr, stream in args.addr_filename:
                data = stream.read()
                self.raw[addr:addr+len(data)] = data
        old = bytes(self.raw)
        def damaged(esp, args):
            write(esp, args)
            self.raw[page] ^= 1
        self.tool.cmds.write_flash.side_effect = damaged
        with self.assertRaisesRegex(RuntimeError, "闪存校验"):
            backend._write(self.tool, self.esp, plan)
        self.assertEqual(calls, [[0x10000, page]])
        self.assertEqual(self.raw[directory:page], old[directory:page])
        self.raw[:] = old
        calls.clear()
        self.tool.cmds.write_flash.side_effect = write
        backend._write(self.tool, self.esp, plan)
        self.assertEqual(calls, [[0x10000, page], [directory]])
        backend._verify_install(self.esp, plan, old, self.percents.append)
        self.assertEqual(plan.updates[directory], self.raw[directory:directory+4096])

    def test_factory_install_clears_foreign_layout(self):
        self.raw[:] = b"X" * len(self.raw)
        self.plan.mode = "factory"
        self.flash()
        self.assertEqual(self.writes, sorted(self.plan.segments))
        self.assertEqual(self.raw[0xD00000:], b"\xff" * 0x300000)

    def test_dry_run_restarts_and_verifies_without_write(self):
        folder = self.flash(dry_run=True)
        stats = json.loads((folder / "timing.json").read_text(encoding="utf8"))
        self.assertEqual(stats["operation"], "刷机只读演练")
        self.assertNotIn("写入应用", [part["stage"] for part in stats["stages"]])
        self.assertEqual((folder / "flash-0x000000.bin").read_bytes(), self.raw)
        self.tool.cmds.write_flash.assert_not_called()
        self.esp.hard_reset.assert_called_once()

    def test_bad_plan_fails_before_connecting(self):
        self.plan.segments[0x800000] = b"CFZ2" + bytes(0x60000)
        with self.assertRaisesRegex(RuntimeError, "超出分区"):
            self.flash()
        self.tool.detect_chip.assert_not_called()

    def test_git_worktree_and_missing_or_duplicate_identity(self):
        (self.root / ".git").touch()
        self.root /= "backup"
        with self.assertRaisesRegex(RuntimeError, "Git"):
            self.flash()
        self.ports.return_value = [self.device, backend.Device("other", "", self.device.serial, 0, 0)]
        with self.assertRaisesRegex(RuntimeError, "重复"):
            self.flash()
        self.device = backend.Device("mock-port", "", "", None, None)
        with self.assertRaisesRegex(RuntimeError, "缺少"):
            self.flash()
        self.tool.detect_chip.assert_not_called()

    def test_port_changed_after_backup(self):
        self.ports.side_effect = [[self.device]] * 3 + [[]]
        with self.assertRaisesRegex(RuntimeError, "串口已变化"):
            self.flash()
        self.tool.cmds.write_flash.assert_not_called()
        self.esp.hard_reset.assert_called_once()

    def test_reject_unsafe_hardware_before_reading(self):
        for target, field, value in [
            (self.esp, "CHIP_NAME", "ESP8266"), (self.esp, "secure_download_mode", True),
            (self.esp.get_secure_boot_enabled, "return_value", True),
            (self.esp.get_flash_encryption_enabled, "return_value", True),
            (self.esp.get_psram_cap, "return_value", 0),
            (self.tool.cmds.detect_flash_size, "return_value", "4MB"),
            (self.esp.read_mac, "return_value", b"\x02\0\0\0\0\x02"),
        ]:
            with self.subTest(field=field, value=value), patch.object(target, field, value):
                with self.assertRaises(RuntimeError):
                    self.flash()
                self.esp.read_flash.assert_not_called()
                self.tool.cmds.write_flash.assert_not_called()

    def test_detection_failure_resets_port_and_closes(self):
        self.tool.detect_chip.side_effect = OSError("mock failure")
        with self.assertRaises(RuntimeError):
            self.flash()
        self.reset.return_value.reset.assert_called_once()
        self.assertFalse(self.tool.detect_chip.call_args.kwargs["port"].is_open)

    def test_bad_backup_checksum(self):
        self.esp.flash_md5sum.side_effect = None
        self.esp.flash_md5sum.return_value = "0" * 32
        with self.assertRaisesRegex(RuntimeError, "闪存校验"):
            self.flash()
        self.assertEqual(list(self.root.glob("*/metadata.json")), [])
        stats = json.loads(next(self.root.glob("*/timing.json")).read_text(encoding="utf8"))
        self.assertFalse(stats["ok"])
        self.assertFalse(stats["stages"][-1]["ok"])
        self.assertEqual(stats["stages"][-1]["stage"], "整机备份")
        self.assertNotIn("bytes", stats["stages"][-1])
        self.assertIn("未完成", self.logs[-1])
        self.assertIn("总用时", self.logs[-1])
        self.tool.cmds.write_flash.assert_not_called()

    def test_no_fallback_or_stale_application_markers(self):
        for addr in [0, 0x8000, 0x10000, 0x400000, 0x800000, 0xB00000, 0x860000]:
            with self.subTest(addr=addr):
                self.raw[addr] ^= 1
                with self.assertRaises(RuntimeError):
                    backend._can_upgrade(self.raw, self.plan)
                self.raw[addr] ^= 1
        other = image(b"foreign app")
        self.raw[0x10000:0x10000+len(other)] = other
        self.raw[0x20000:0x20100] = self.plan.segments[0x10000].ljust(256, b"\xff")
        with self.assertRaisesRegex(RuntimeError, "原应用"):
            self.flash()
        self.tool.cmds.write_flash.assert_not_called()

    def test_unexpected_change_outside_application_detected(self):
        def bad_write(esp, args):
            self.write(esp, args)
            self.raw[0xFFFFFF] ^= 1
        self.tool.cmds.write_flash.side_effect = bad_write
        with self.assertRaisesRegex(RuntimeError, "闪存校验"):
            self.flash()
        self.assertLess(self.percents[-1], 100)
        self.esp.hard_reset.assert_called_once()


if __name__ == "__main__":
    unittest.main()
