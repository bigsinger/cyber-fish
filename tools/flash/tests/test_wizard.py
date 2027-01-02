"""向导离线测试。模拟端口、确认框和读写后端，不打开设备。"""
import gc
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
        # 主线程销毁 Tk 后立即回收闭包，避免下一条用例的后台任务触发 Tk 变量析构。
        self.addCleanup(gc.collect)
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
        self.assertIn("总用时", form.total_time.cget("text"))
        self.assertIn("总用时", form.log.get("1.0", "end"))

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
        options = self.move.call_args.kwargs.copy()
        self.assertIsInstance(options.pop("timer"), ui.RunTimer)
        self.assertEqual(options, dict(copy_network=False, dry_run=True))
        form.back.invoke()
        self.assertFalse(form.network.get())
        self.assertTrue(form.start.instate(["disabled"]))
        self.assertEqual(form.source.current(), -1)
        self.assertEqual(form.target.current(), -1)
        self.flash.assert_not_called()

    def test_live_clock_freezes_after_last_event(self):
        form = ui.Wizard(self.root, "transfer")
        self.choose(form)
        self.run_task(form)
        end = form.clock[-1]
        form.tick()
        self.assertEqual(form.clock[-1], end)
        form.clock = (10, "A 源机备份", 30, None)
        with patch.object(ui.time, "monotonic", return_value=70.5):
            form.tick()
        self.assertIn("已用时  01:00.5", form.total_time.cget("text"))
        self.assertIn("A 源机备份   ·   00:40.5", form.stage_time.cget("text"))
        form.clock = (10, "B 全片校验", 70.5, 75.5)
        form.tick()
        self.assertIn("总用时  01:05.5", form.total_time.cget("text"))
        self.assertIn("B 全片校验   ·   00:05.0", form.stage_time.cget("text"))

    def test_supported_plugins_only_selected_for_factory(self):
        form = ui.Wizard(self.root, "flash")
        self.choose(form)
        count = form.fw.native_count
        self.assertIn(count, (2, 3, 4))
        self.assertEqual(len(form.preinstall), 4)
        self.assertIn("TTS", form.preinstall[3][1].cget("text"))
        self.assertTrue(all(c.instate(["disabled"]) for _, c in form.preinstall))
        form.mode.set("factory")
        form.update()
        for i, (v, c) in enumerate(form.preinstall):
            self.assertFalse(v.get())
            self.assertEqual(c.instate(["!disabled"]), i < count)
            if i < count:
                c.invoke()
        self.run_task(form)
        self.assertEqual(self.flash.call_args.args[1].preinstall, tuple(range(count)))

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
        self.assertIn("一键换机未完成", form.log.get("1.0", "end"))
        self.assertIn("未完成", form.status["text"])
        self.assertTrue(form.back.instate(["!disabled"]))
