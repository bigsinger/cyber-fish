"""直连验收器离线用例。只生成计数，不联网。"""
from pathlib import Path
import runpy
import unittest

Window = runpy.run_path(str(Path(__file__).parent / "checks/radio_direct.py"))["Window"]


def sample(i, **changes):
    row = dict(station=1, phase="playing", attempt=1, retries=0,
               stalls=0, underruns=0, frames=1+38*i, rate=44100,
               audioMs=i*1000, wireBytes=8000*(i+5), bufferMs=5000)
    row.update(changes)
    return row


class TestRadioDirect(unittest.TestCase):
    def test_needs_both_clocks(self):
        w = Window(300)
        for i in range(301):
            self.assertFalse(w.sample(i, sample(i, audioMs=i*999)))
        self.assertTrue(w.sample(301, sample(301, audioMs=300500)))

    def test_summary_ignores_startup_and_discarded_prefix(self):
        w = Window(2)
        self.assertEqual(w.summary(), "")
        for i in range(31):
            self.assertFalse(w.sample(i, sample(i, phase="buffering")))
        self.assertFalse(w.sample(31, sample(31)))
        self.assertFalse(w.sample(32, sample(32, attempt=2)))
        self.assertFalse(w.sample(33, sample(33, attempt=2, bufferMs=3700)))
        self.assertTrue(w.sample(34, sample(34, attempt=2)))
        self.assertIn("64.0 kbps", w.summary())
        self.assertIn("3700 毫秒", w.summary())
        self.assertIn("76 帧", w.summary())

    def test_requires_same_continuous_source(self):
        for k, v in dict(station=2, phase="buffering", attempt=2,
                         retries=1, stalls=1, underruns=1, frames=39, rate=48000,
                         audioMs=1000, wireBytes=1).items():
            with self.subTest(field=k):
                w = Window(2)
                w.sample(0, sample(0))
                w.sample(1, sample(1))
                self.assertFalse(w.sample(2, sample(2, **{k: v})))

    def test_hls_continuity(self):
        w = Window(2)
        def chunk(index, segments, skipped=0):
            return w.sample(index, sample(index, format="HLS", codec="AAC",
                                          segments=segments, skippedSegments=skipped))
        self.assertFalse(chunk(0, 1))
        self.assertFalse(chunk(1, 1))
        self.assertFalse(chunk(2, 1))  # 只有清单在更新
        self.assertFalse(chunk(3, 2, 1))  # 直播窗口跨过了缺失分片
        self.assertFalse(chunk(4, 3, 1))
        self.assertTrue(chunk(5, 4, 1))
        self.assertIn("HLS AAC，新增 2 段", w.summary())

    def test_missing_sample_and_stopped_input(self):
        w = Window(5)
        w.sample(0, sample(0))
        self.assertFalse(w.sample(6, sample(6)))
        for i in range(7, 12):
            self.assertFalse(w.sample(i, sample(i, wireBytes=sample(6)["wireBytes"])))
        self.assertTrue(w.sample(12, sample(12)))


if __name__ == "__main__":
    unittest.main()
