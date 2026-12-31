"""离线检查接收端的源码缓存、版本校验与成套构建。不访问真实网络。"""
import hashlib
import importlib.util
import io
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

source = Path(__file__).resolve().parents[1] / "tools/radio_net.py"
spec = importlib.util.spec_from_file_location("radio_net", source)
net = importlib.util.module_from_spec(spec)
spec.loader.exec_module(net)


class RadioNetBuild(unittest.TestCase):
    def test_headers_and_cache(self):
        parts = set(net.FILES)
        self.assertEqual(parts, {"core/"+n+".c" for n in ("tcp", "tcp_in", "tcp_out", "pbuf", "memp")}
                         | {"api/api_msg.c", "api/sockets.c"})
        fixtures = {n: ("/* "+n+" */").encode() for n in parts}
        digests = {n: hashlib.sha256(data).hexdigest() for n, data in fixtures.items()}

        def fetch(url, timeout):
            self.assertIn(net.REV+"/src/", url)
            return io.BytesIO(fixtures[url.split("/src/")[1]])

        with tempfile.TemporaryDirectory() as d, patch.dict(net.FILES, digests, clear=True), \
                patch.dict(os.environ, CYBERBOX_LWIP_SRC=""), patch.object(net, "urlopen", side_effect=fetch) as remote:
            work = Path(d).resolve()
            (work / "src").mkdir()
            net.prepare(work)
            net.prepare(work)
            self.assertEqual(remote.call_count, len(parts))
            for name in parts:
                src = work / "src" / ("boxnet_"+Path(name).name)
                self.assertTrue(src.read_bytes().startswith(net.CONFIG))
                self.assertIn(b"#define CONFIG_LWIP_TCP_SACK_OUT 1", src.read_bytes())
            (work/"radio-net/tcp.c").write_bytes(b"")
            with self.assertRaisesRegex(ValueError, "tcp.c"):
                net.prepare(work)
            for name, body in fixtures.items():
                local = work / "local" / name
                local.parent.mkdir(parents=True, exist_ok=True)
                local.write_bytes(body)
            with patch.dict(os.environ, CYBERBOX_LWIP_SRC=str(work / "local")):
                net.prepare(work)
            self.assertEqual((work / "radio-net/tcp.c").read_bytes(), fixtures["core/tcp.c"])
            self.assertEqual(remote.call_count, len(parts))
