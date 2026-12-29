"""离线验证 ESP8266 的 HTTP 响应。运行 python tests/http.py --work <构建根目录>。"""
import argparse
import gzip
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
REPO = ROOT.parents[1]
HOST = "lagoon-8266.local"


def build(root, tmp, extra):
    """与 build_c3.prepare 的覆盖顺序一致。图集、压缩网页及 WASM 来自构建副本。"""
    compiler = os.environ.get("CXX") or shutil.which("cl") or shutil.which("g++") or shutil.which("clang++")
    if not compiler:
        raise SystemExit("请在 C++ 开发人员终端运行，或配置 CXX")
    shipped = {h.name for h in (root / "src").glob("*.h")}
    for src in (root / "src", REPO / "engine/src", ROOT.parent / "esp32-c3/src", ROOT / "src"):
        for header in src.glob("*.h"):
            if header.name in shipped:
                shutil.copyfile(header, tmp / header.name)
    shutil.copyfile(REPO / "engine/tools/portable/rows.h", tmp / "rows.h")
    for name in ("ESP8266WiFi.h", "ESP8266mDNS.h"):
        (tmp / name).touch()
    # 避免在主机上调用系统校时函数。
    (tmp / "sys").mkdir()
    (tmp / "sys/time.h").write_text(
        "#pragma once\n#ifdef _WIN32\nstruct timeval { time_t tv_sec; long tv_usec; };\n#endif\n"
        "#define settimeofday(tv,tz) 0\n", encoding="ascii")
    exe = tmp / ("http.exe" if os.name == "nt" else "http")
    flag = f"FISH_EXTRA={int(extra)}"
    if Path(compiler).stem.lower() in ("cl", "clang-cl"):
        flags = ["/nologo", "/EHsc", "/utf-8", "/std:c++14", "/D_CRT_SECURE_NO_WARNINGS",
                 "/UNDEBUG", "/D"+flag, "/I.", "/Fe"+str(exe)]
    else:
        flags = ["-std=c++14", "-UNDEBUG", "-D"+flag, "-I.", "-o", str(exe)]
    env = dict(os.environ, TEMP=str(tmp), TMP=str(tmp), TMPDIR=str(tmp))
    subprocess.run([compiler, *flags, str(ROOT / "tests/http.cpp")], check=True, cwd=tmp, env=env)
    return exe


class Client:
    def __init__(self, proc):
        self.proc = proc
        self.count = 0

    def raw(self, request, status, ap=False, advance=0, heap=32000):
        self.count += 1
        self.proc.stdin.write(struct.pack("<4I", len(request), ap, advance, heap) + request)
        self.proc.stdin.flush()
        size, = struct.unpack("<I", self.proc.stdout.read(4))
        out = self.proc.stdout.read(size)
        assert len(out) == size
        header, body = out.split(b"\r\n\r\n", 1)
        lines = header.decode("ascii").split("\r\n")
        assert lines[0].startswith(f"HTTP/1.1 {status} "), (request[:80], lines[0])
        h = {k.lower(): v for k, v in (line.split(": ", 1) for line in lines[1:])}
        self.headers = h
        if "content-length" in h:
            assert int(h["content-length"]) == len(body) and "transfer-encoding" not in h
        else:
            assert h["transfer-encoding"] == "chunked"
            chunks = []
            while True:
                length, body = body.split(b"\r\n", 1)
                n = int(length, 16)
                assert body[n:n+2] == b"\r\n"
                if n == 0:
                    assert body == b"\r\n"
                    break
                chunks.append(body[:n])
                body = body[n+2:]
            body = b"".join(chunks)
        if status != 200:
            assert not body and h["connection"] == "close"
        return body

    def send(self, path, data=None, status=200, pin=None, host=HOST, headers="", **kw):
        method = "GET" if data is None else "POST"
        if isinstance(data, str):
            data = data.encode()
        if data is not None:
            headers += f"X-Lagoon: 1\r\nContent-Length: {len(data)}\r\n"
        if pin:
            headers += f"X-Pin: {pin}\r\n"
        req = f"{method} {path} HTTP/1.1\r\nHost: {host}\r\n{headers}\r\n"
        body = self.raw(req.encode() + (data or b""), status, **kw)
        if self.headers.get("content-type", "").startswith("application/json"):
            assert self.headers["cache-control"] == "no-store"
            return json.loads(body)
        return body

    def control(self, command, reply=0, **kw):
        state = self.send("/control", command, **kw)
        assert state["reply"] == reply, (command, state["reply"])
        return state


def assets(c, root, extra, key):
    page = c.send("/")
    assert c.headers["content-encoding"] == "gzip"
    policy = c.headers["content-security-policy"]
    assert "connect-src 'self';" in policy and "open-meteo.com" not in policy
    assert gzip.decompress(page) == (root / "web/index.html").read_bytes()
    for image in ("pond-atlas.webp", "pets2.webp"):
        assert c.send("/"+image+"?v=1") == (root / "web" / image).read_bytes()
    assert gzip.decompress(c.send("/viewer?v="+key)) == (root / "viewer/viewer.wasm").read_bytes()
    assert "immutable" in c.headers["cache-control"]
    sprites = (root / "base.fsr").read_bytes()
    if extra:
        sprites += (root / "extra.fsr").read_bytes()
    assert c.send("/sprites?v="+key) == sprites
    assert c.send("/sprites?v=old") == sprites and c.headers["cache-control"] == "no-store"
    for scene in [4, 12] + ([24, 27] if extra else []):
        path = f"/plate?id={scene}"
        frame = c.send(path)
        assert len(frame) == 115200 and len(set(frame)) > 12
        thumb = c.send(path+"&thumb=1")
        assert thumb == b"".join(frame[i:i+2] for y in range(2, 240, 4) for x in range(2, 240, 4)
                                  for i in [2*(240*y+x)])
    if not extra:
        c.send("/plate?id=24", status=404)
    c.send("/plate?id=99", status=400)
    c.send("/plate?id=19", status=404)
    screen = c.send("/screen")
    assert len(screen) == 115200 and len(set(screen)) > 12


def protocol(c):
    c.send("/state", host="192.168.4.1:80", ap=True, headers="Origin: http://192.168.4.1:80\r\n")
    c.send("/state", host="unrelated.invalid", status=403)
    c.send("/control", "feed", status=403, headers="Origin: http://other.invalid\r\n")
    c.send("/network", "scan", status=403)
    c.send("/network", "scan", ap=True)
    assert c.send("/state", ap=True)["nearby"] == ['Test "A"\\B']
    assert c.send("/state")["nearby"] == []
    c.send("/network", "home\n123", ap=True, status=400)
    c.send("/network", "home\nexample123", ap=True)
    c.send("/state", advance=700)
    assert c.send("/state", advance=500)["ip"] == "192.168.2.15"
    c.send("/network", "offline", ap=True)
    c.send("/control", status=404)
    c.send("/state", "feed", status=404)
    c.send("/absent", status=404)
    req = b"POST /control HTTP/1.1\r\nHost: lagoon-8266.local\r\n"
    c.raw(req + b"Content-Length: 4\r\n\r\nfeed", 403)
    req += b"X-Lagoon: 1\r\n"
    for h in (b"", b"Content-Length: 0\r\n", b"Content-Length: 5\r\n", b"Content-Length: a\r\n",
              b"Content-Length: 4\r\nContent-Length: 4\r\n", b"Transfer-Encoding: chunked\r\n"):
        c.raw(req+h+b"\r\nfeed", 400)
    c.raw(b"GET /state HTTP/1.1\r\nHost: lagoon-8266.local\r\nContent-Length: 1\r\n\r\nx", 400)
    assert c.send("/state")["activity"] == 0


def weather(c):
    # 旧版页面尝试开启、换位、设置城市、清除位置和上传气象采样，均应被拒绝。
    before = c.send("/state")
    assert before["esp8266"] == 1 and before["weatherAvailable"] == 0
    assert before["widgetMask"] == 5 and before["positions"] == [2, 0, 1]
    assert before["weather"] == dict(status=0, code=-1, temp=0, age=-1, lat=0, lon=0, place="")
    for cmd in ("widget\n1\n7", "widget\n1\n2", "widget\n1\n6", "place\n12027\n30016\n杭州",
                "forgetPlace", "forecast\n95\n61", "forecast\n120\n2"):
        c.send("/control", cmd, status=400)
    state = c.send("/state", advance=3000)
    for key in ("widgetMask", "positions", "weather", "weatherAvailable"):
        assert state[key] == before[key]
    assert c.control("widget\n0\n5")["positions"] == [5, 0, 1]
    assert c.control("widget\n2\n4")["positions"] == [5, 0, 4]
    assert c.control("clock\n0")["widgetMask"] == 4
    assert c.control("clock\n1")["widgetMask"] == 5
    assert c.control("settime\n1760000000\n1200")["synced"]
    assert c.send("/state", advance=3000)["saved"]
    # 预览位置包也不能再次点亮天气。
    assert struct.unpack_from("<2i4B", c.send("/motion"), 104) == (0, -1, 5, 5, 0, 4)


def notes(c):
    before = c.send("/notes")
    assert before["used"] == 0 and before["defaults"][1]
    title = "晚安".encode()
    text = '加油"\\' + "鱼"*60
    ink = (bytes((16, 128)) + bytes(49))*len(text)
    row = bytes([len(text)]) + text.encode() + b"\0" + ink
    data = struct.pack("<BIB", 128, before["rev"], len(title)) + title + struct.pack("<H", len(row)) + row
    c.send("/notes", data, status=503, heap=8192)
    c.send("/notes", bytes(6), status=413)
    c.send("/notes", bytes(6145), status=413)
    c.send("/notes", bytes(7), status=400)
    assert c.send("/notes", data[:-1])["reply"] == 4
    assert c.send("/notes", data)["reply"] == 0
    assert c.send("/notes", data)["reply"] == 9
    after = c.send("/notes")
    assert after["lists"][0] == [text] and after["custom"][0] == [1] and after["used"] == 1
    assert after["names"][0] == "晚安" and after["rev"] != before["rev"]
    c.control(f"noteplay\n0\n0\n{after['rev']}")
    sample = c.send("/motion")
    assert len(sample) == 819+len(ink) and sample[819:] == ink
    c.control("notestop")
    assert len(c.send("/motion")) == 819


def access(c):
    assert c.control("lock\n1")["locked"]
    for path in ("/state", "/notes", "/motion", "/viewer", "/sprites", "/screen", "/plate?id=4"):
        c.send(path, status=401)
    c.send("/control", "lock\n0", status=401)
    c.send("/network", "scan", status=401, ap=True)
    c.send("/notes", bytes(7), status=401)
    assert c.send("/").startswith(b"\x1f\x8b")
    for _ in range(5):
        c.send("/state", status=401, pin="999999")
    c.send("/state", status=401, pin="123456")
    assert c.send("/state", pin="123456", advance=30001)["locked"]
    assert not c.control("lock\n0", pin="123456")["locked"]


def run(exe, root, extra):
    with subprocess.Popen([str(exe)], cwd=exe.parent, stdin=subprocess.PIPE, stdout=subprocess.PIPE) as proc:
        c = Client(proc)
        try:
            s = c.send("/state")
            assert s["esp8266"] == 1 and s["c3"] == 1+extra and s["noteUpload"] == 6144
            assert s["tankLimit"] == 9 and s["boxLimit"] == 20 and s["tank"] and s["notes"]["writable"]
            assets(c, root, extra, s["build"])
            protocol(c)
            weather(c)
            notes(c)
            access(c)
            scene, style = (27, 8) if extra else (12, 5)
            assert c.control(f"scene\n{scene}")["scene"] == scene
            assert c.control(f"style\n{style}")["style"] == style
            if not extra:
                c.send("/control", "style\n8", status=400)
            state = c.control("cast")
            assert state["activity"] and c.control("feed", reply=1)["activity"] == state["activity"]
            packet = c.send("/motion")
            assert packet[:4] == bytes([scene, style, len(s["tank"]), 1])
            assert struct.unpack_from("<i", packet, 8)[0] == state["activity"]
            c.send("/screen")
        finally:
            proc.stdin.close()
        assert proc.wait(timeout=10) == 0
        print(f"{root.name} 通过 {c.count} 个 HTTP 请求，含留言、权限、禁用天气、时钟日期、预览和互动。")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--work", type=Path, required=True)
    cli.add_argument("--tmp", type=Path, default=Path(r"E:\temp") if os.name == "nt" else None)
    cli.add_argument("--art", choices=["local", "public"], default="local")
    cli.add_argument("--mode", choices=["base", "extra", "both"], default="both")
    args = cli.parse_args()
    if args.tmp:
        args.tmp.mkdir(parents=True, exist_ok=True)
    for mode in ("base", "extra"):
        if args.mode not in (mode, "both"):
            continue
        root = args.work.resolve() / f"{args.art}-{mode}"
        if (root / ".cyber-fish-work").read_text().strip() != "8266-"+root.name:
            cli.error(f"请指定 ESP8266 构建副本，当前目录为 {root}")
        with tempfile.TemporaryDirectory(prefix="8266-http-", dir=args.tmp) as work:
            run(build(root, Path(work).resolve(), mode == "extra"), root, mode == "extra")
