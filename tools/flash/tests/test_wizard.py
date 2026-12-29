"""向导离线测试。模拟端口、确认框和读写后端，不打开设备。"""
import sys
import tempfile
import time
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
try:
    import tkinter as tk
    import wizard as ui
except ImportError:
    tk = None


@unittest.skipUnless(tk, "Python 未安装 Tk")
class WizardTests(unittest.TestCase):
    def setUp(self):
        try:
            self.root = tk.Tk()
        except tk.TclError:
            self.skipTest("无可用桌面")
        self.root.withdraw()
        self.addCleanup(self.root.destroy)
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.devices = [ui.device.Device("port-" + str(i), "sim", f"02:00:00:00:00:0{i}", 0x303A, 0x1001)
                        for i in (1, 2)]
        for name, obj, field, args in (
            ("ports", ui.device, "list_devices", dict(return_value=list(self.devices) + [
                ui.device.Device("old", "", "unknown", 0x303A, 0x1001),
                ui.device.Device("uart", "", "020000000005", 1, 2)])),
            ("flash", ui.device, "flash", {}),
            ("move", ui.transfer, "migrate", {}),
            ("dialog", ui.messagebox, "askokcancel", dict(return_value=True)),
            ("folder", ui, "SETTINGS", dict(new=Path(temp.name) / "settings.json")),
        ):
            p = patch.object(obj, field, **args)
            self.addCleanup(p.stop)
            setattr(self, name, p.start())

    def choose(self, form):
        self.assertTrue(form.start.instate(["disabled"]))
        self.assertEqual(form.devices, self.devices)
        if form.moving:
            form.source.current(0)
            form.update_targets()
            self.assertEqual(form.targets, self.devices[1:])
        form.target.current(0)
        form.update()
        self.assertTrue(form.start.instate(["!disabled"]))

    def run_task(self, form):
        form.confirm()
        end = time.monotonic() + 5
        while form.busy and time.monotonic() < end:
            self.root.update()
            time.sleep(.01)
        self.assertFalse(form.busy)

    def test_cancelling_or_reversing_never_writes(self):
        form = ui.Wizard(self.root, "transfer")
        self.choose(form)
        self.dialog.return_value = False
        form.confirm()
        self.move.assert_not_called()
        form.source.current(1)
        form.update_targets()
        self.assertEqual(form.target.current(), -1)
        self.assertEqual(form.targets, self.devices[:1])
        self.assertTrue(form.start.instate(["disabled"]))
        self.flash.assert_not_called()

    def test_wifi_and_direction_survive_dry_run_safely(self):
        form = ui.Wizard(self.root, "transfer")
        self.choose(form)
        form.network.set(False)
        form.dry.set(True)
        self.run_task(form)
        self.assertEqual(self.move.call_args.args[:2], tuple(self.devices))
        self.assertEqual(self.move.call_args.kwargs, dict(copy_network=False, dry_run=True))
        form.back.invoke()
        self.assertFalse(form.network.get())
        self.assertTrue(form.start.instate(["disabled"]))
        self.assertEqual(form.source.current(), -1)
        self.assertEqual(form.target.current(), -1)
        self.flash.assert_not_called()

    def test_switching_file_resets_destructive_mode(self):
        form = ui.Wizard(self.root, "flash")
        self.choose(form)
        self.assertEqual(form.mode.get(), "upgrade")
        self.assertTrue(form.fw.can_expand)
        form.mode.set("factory")
        form.update()
        form.expand.set(True)
        form.package.current(1)
        form.pick(True)
        self.assertEqual(form.mode.get(), "upgrade")
        self.assertFalse(form.expand.get())
        self.assertTrue(form.extra.instate(["disabled"]))
        self.run_task(form)
        self.assertEqual(self.flash.call_args.args[0], self.devices[0])
        self.assertEqual(self.flash.call_args.args[1].mode, "upgrade")
        self.move.assert_not_called()

    def test_worker_error_allows_return_and_retry(self):
        form = ui.Wizard(self.root, "transfer")
        self.choose(form)
        self.move.side_effect = RuntimeError("模拟串口断开")
        self.run_task(form)
        self.assertIn("模拟串口断开", form.log.get("1.0", "end"))
        self.assertIn("未完成", form.status["text"])
        self.assertTrue(form.back.instate(["!disabled"]))
