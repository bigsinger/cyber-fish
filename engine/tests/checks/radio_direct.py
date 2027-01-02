"""只读验收已由用户开启的设备直连收听。全程不发起播放、不保存地址或节目。"""
import argparse
import getpass
import http.client
import ipaddress
import json
import time


class Window:
    """以同一条直连播放会话持续解码为准，HLS 正常换段不算重连。轮询中断也要重新计时。"""
    def __init__(self, seconds):
        self.length = seconds
        self.first = self.last = None
        self.longest = 0.0

    def summary(self):
        if not self.first or self.elapsed <= 0:
            return ""
        a, b = self.first[1], self.last[1]
        kbps = 0.008 * (b["wireBytes"] - a["wireBytes"]) / self.elapsed
        details = ""
        if b.get("format") == "HLS":
            details = f" HLS {b.get('codec', '')}，新增 {b['segments'] - a['segments']} 段，期间无跳段。"
        return (f"直连 {self.elapsed:.1f} 秒，解码 {self.decoded:.1f} 秒，"
                f"接收均速 {kbps:.1f} kbps，最低缓存 {self.low} 毫秒，"
                f"新增解码 {b['frames'] - a['frames']} 帧。" + details)

    def sample(self, now, data):
        if data["phase"] != "playing" or not data["frames"]:
            self.first = self.last = None
            return False
        if self.last:
            t, old = self.last
            if (not 0 < now - t <= 4 or data["frames"] <= old["frames"]
                    or data["audioMs"] <= old["audioMs"] or data["wireBytes"] < old["wireBytes"]
                    or any(old.get(k) != data.get(k) for k in ("format", "codec", "skippedSegments"))
                    or data.get("segments", 0) < old.get("segments", 0)
                    or any(old[k] != data[k] for k in
                           ("station", "attempt", "retries", "underruns", "stalls", "rate"))):
                self.first = None
        self.last = now, data
        if not self.first:
            self.first = self.last
            self.low = data["bufferMs"]
        self.low = min(self.low, data["bufferMs"])
        self.elapsed = now - self.first[0]
        self.longest = max(self.longest, self.elapsed)
        self.decoded = (data["audioMs"] - self.first[1]["audioMs"]) / 1000
        return (self.elapsed >= self.length and self.decoded >= self.length
                and self.decoded >= self.elapsed * 0.99
                and data["wireBytes"] > self.first[1]["wireBytes"]
                and (data.get("format") != "HLS" or data["segments"] > self.first[1]["segments"]))


def read(host, headers):
    # 固定连接局域网设备，不跟随跳转、不使用系统代理。
    conn = http.client.HTTPConnection(host, timeout=3)
    try:
        conn.request("GET", "/radio?status=1", headers=headers)
        r = conn.getresponse()
        if r.status != 200:
            raise SystemExit(f"无法读取电台状态，HTTP {r.status}，请检查插件及访问码。")
        data = json.loads(r.read(20480))
        data.pop("stations", None)
        return data
    finally:
        conn.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", type=ipaddress.IPv4Address, help="盒子的局域网 IPv4 地址")
    parser.add_argument("--seconds", type=int, default=60, help="连续播放秒数，默认 60")
    parser.add_argument("--pin", action="store_true", help="提示输入设备访问码")
    args = parser.parse_args()
    if not args.host.is_private or args.host.is_unspecified or args.seconds < 1:
        parser.error("请指定局域网地址和正数时长")
    headers = {"X-Lagoon": "1"}
    if args.pin:
        headers["X-Pin"] = getpass.getpass("设备访问码：")
    w = Window(args.seconds)
    start = time.monotonic()
    slot = None
    prev = None
    print("等待直连。请将定时停止设为 0，点击一次播放。")
    while time.monotonic() - start < args.seconds + 300:
        at = time.monotonic()
        try:
            data = read(str(args.host), headers)
        except (OSError, http.client.HTTPException) as e:
            print("读取中断", type(e).__name__)
            time.sleep(1)
            continue
        now = time.monotonic()
        if data["phase"] not in ("idle", "error") and slot is None:
            slot = data["station"]
        if data["phase"] == "error" and slot is not None:
            print("电台错误", data.get("error", ""), "HTTP", data.get("httpStatus", 0))
        if slot is not None and (slot != data["station"] or data["phase"] in ("idle", "error")):
            break
        passed = w.sample(now, data)
        status = data["phase"], data["attempt"], data["underruns"], int((now-start)/15)
        if status != prev:
            # 分段直播会为各片建立短连接，单次收包时间不能代表整条直播。
            timing = (("已解码秒数", round(data["audioMs"]/1000, 1))
                      if data.get("format") in ("HLS", "M3U") else
                      ("本次连接收到的音频秒数", round(data["inputMs"]/1000, 1),
                       "本次收包用时秒数", round(data["inputSpanMs"]/1000, 1)))
            print(time.strftime("%H:%M:%S"), data["phase"], "连接", data["attempt"],
                  "累计接收字节", data["wireBytes"], "缓存毫秒", data["bufferMs"],
                  *timing,
                  "格式", data.get("format", "direct"), data.get("codec", ""),
                  "分段", data.get("segments", 0), "跳段", data.get("skippedSegments", 0),
                  "重连", data["retries"], "欠载", data["underruns"], flush=True)
            prev = status
        if passed:
            print("通过。" + w.summary())
            return
        time.sleep(max(0.05, 1 - (now - at)))
    raise SystemExit(f"未通过。最长连续观测 {w.longest:.1f} 秒。")


if __name__ == "__main__":
    main()
