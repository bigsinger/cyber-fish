"""仅使用模拟单调时钟和临时目录验证刷机、备份共用的用时统计。"""
import json
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import timing


class TimingTests(unittest.TestCase):
    def test_format(self):
        self.assertEqual(timing.elapsed(0), "00:00.0")
        self.assertEqual(timing.elapsed(61.58), "01:01.5")
        self.assertEqual(timing.elapsed(3600 + 108), "1:01:48.0")

    def test_shared_report_measures_wall_duration_and_throughput(self):
        events, log = [], []
        with tempfile.TemporaryDirectory() as tmp, patch.object(
                timing.time, "monotonic", side_effect=[1, 1.5, 4.5, 6.0]):
            with timing.RunTimer("模拟换机", log.append, events.append) as clock:
                clock.folders.append(Path(tmp))
                with timing.operation("模拟备份", log.append, clock) as backup:
                    backup.stage("整机备份", 6144)
                clock.stage("设备重启")
            stats = json.loads((Path(tmp) / "timing.json").read_text(encoding="utf8"))
        self.assertEqual(stats["elapsed_ms"], 5000)
        self.assertEqual([r["elapsed_ms"] for r in stats["stages"]], [3000, 1500])
        self.assertIn("2.0 KiB/s", log[0])
        self.assertEqual(events[0], (1, "整机备份", 1.5, None))
        self.assertEqual(events[-1], (1, "设备重启", 4.5, 6.0))
        self.assertIn("总用时 00:05.0", log[-1])

    def test_report_collision_does_not_mask_original_failure(self):
        log = []
        with tempfile.TemporaryDirectory() as tmp:
            report = Path(tmp) / "timing.json"
            report.write_bytes(b"previous")
            with self.assertRaisesRegex(RuntimeError, "模拟连接异常"):
                with timing.operation("模拟备份", log.append, None) as clock:
                    clock.folders.append(Path(tmp))
                    clock.stage("整机备份", 1024)
                    raise RuntimeError("模拟连接异常")
            self.assertEqual(report.read_bytes(), b"previous")
        self.assertIn("整机备份未完成", log[0])
        self.assertIn("总用时", log[1])
        self.assertIn("无法保存", log[2])
