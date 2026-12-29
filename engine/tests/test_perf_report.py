"""在仓库根目录运行 python -B engine/tests/test_perf_report.py，全程离线。"""
import json
import os
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import perf_report as perf


class PerformanceTests(unittest.TestCase):
    def test_reference(self):
        d = perf.completion_stats([0, 30000, 60000, 90000, 170000])
        self.assertEqual(d["intervals"], 4)
        self.assertAlmostEqual(d["fps"], 23.5294, places=4)
        self.assertEqual((d["p50Ms"], d["p95Ms"], d["p99Ms"]), (30, 80, 80))
        self.assertEqual((d["over50Pct"], d["over100Pct"]), (25, 0))

    def test_bad_sequence(self):
        for pts, ids in (([], None), ([1], None), ([1, 1], None), ([100, 80], None), ([1, 2], [3, 5])):
            with self.assertRaises(ValueError):
                perf.completion_stats(pts, ids, wrap32=True)

    def test_timer_wrap_and_long_pause(self):
        self.assertEqual(perf.completion_stats([2**32-100, 900], wrap32=True)["maxMs"], 1)
        self.assertEqual(perf.completion_stats([0, 50_000, 100_000, 10_100_000])["maxMs"], 10_000)

    def test_worst_window_no_sums(self):
        def row(n, p):
            stats = dict(samples=101, p95Ms=p, p99Ms=p+10, over40=4)
            return perf.snapshot(dict(fps10=400, paused=n == 3, frameStats=stats), n*1000)
        rows = [row(i, p) for i, p in enumerate((26, 26, 46, 150))]
        report = perf.summarize(rows)
        self.assertEqual(report["worstWindow_p95Ms"], 46)
        self.assertEqual(report["worstWindow_p99Ms"], 56)
        self.assertEqual(report["worstWindow_over40"], 4)
        self.assertEqual(report["paused"], 1)
        self.assertIsNone(perf.snapshot(dict(fps10=10, frameStats=dict(samples=0, p95Ms=0)), 0)["p95Ms"])

    @patch.object(perf.http.client, "HTTPConnection")
    @patch.dict(os.environ, {"CYBERBOX_PIN": "test-pin"})
    def test_private_get_and_mixed_comparison(self, client):
        state = dict(fps10=399, ssid="test-network", sound=dict(playing=11, mp3=2048, name="test-name"),
                     frameStats=dict(samples=81, p99Ms=60), resources=dict(sram=dict(free=10000)))
        res = client.return_value.getresponse.return_value
        res.status, res.read.return_value = 200, json.dumps(state).encode()
        with TemporaryDirectory() as td:
            a, b = Path(td)/"a.csv", Path(td)/"b.json"
            perf.write(a, [perf.snapshot(dict(fps10=340), 0)])
            perf.sample(SimpleNamespace(url="http://test.invalid", seconds=1, interval=1, out=b))
            client.return_value.request.assert_called_once_with("GET", "/state", headers={"X-Pin": "test-pin"})
            self.assertNotIn("test-", b.read_text(encoding="utf8"))
            result = perf.compare(perf.read(a), perf.read(b))
            self.assertEqual(result["afterMinusBefore"]["pollMedian_fps"], 5.9)
            self.assertEqual(result["after"]["playback"], ["mp3"])
            self.assertEqual(result["after"]["lowest_sram_free"], 10000)
            self.assertNotIn("worstWindow_p99Ms", result["afterMinusBefore"])

    @patch.object(perf.http.client, "HTTPConnection")
    def test_no_follow_redirect(self, client):
        client.return_value.getresponse.return_value.status = 302
        with TemporaryDirectory() as td:
            path = Path(td)/"error.csv"
            with self.assertRaises(SystemExit):
                perf.sample(SimpleNamespace(url="http://test.invalid", seconds=1, interval=1, out=path))
            self.assertEqual(perf.read(path)[0]["error"], 302)
            self.assertEqual(client.return_value.request.call_count, 1)


if __name__ == "__main__":
    unittest.main()
