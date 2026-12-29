"""只读采样 GET /state。日志只含数字和固定枚举，兼容无 frameStats 的旧版。"""
import argparse
import csv
import http.client
import json
import math
import os
from pathlib import Path
import statistics
import time
from urllib.parse import urlsplit


def completion_stats(points, ids=None, *, wrap32=False):
    """逐帧完成点的独立参考算法。不能将 /state 的轮询时间代入此函数。"""
    if len(points) < 2 or (ids is not None and (len(ids) != len(points) or
                            any(b != a+1 for a, b in zip(ids, ids[1:])))):
        raise ValueError("完成点不足或帧号不连续")
    gaps = []
    for a, b in zip(points, points[1:]):
        dt = b-a
        if wrap32 and 0 <= b < a < 2**32 and a-b > 2**31:
            dt += 2**32
        if dt <= 0:
            raise ValueError("时间戳重复或倒退")
        gaps.append(dt)
    gaps.sort()
    n = len(gaps)
    return dict(intervals=n, fps=n*1e6/sum(gaps), maxMs=gaps[-1]/1000,
                **{f"p{p}Ms": gaps[(n*p-1)//100]/1000 for p in (50, 95, 99)},
                **{f"over{t}Pct": sum(v > t*1000 for v in gaps)*100/n for t in (50, 100)})


def number(obj, key):
    v = obj.get(key)
    return v if type(v) is int and 0 <= v <= 0xffffffff else None


def audio(sound):
    if not sound:
        return "none"
    if sound.get("playing") == -1:
        return "idle"
    n = number(sound, "playing")
    if n is None:
        return "unknown"
    if n == 10:
        return "synth"
    if 11 <= n <= 30:
        mask = number(sound, "mp3")
        return "custom" if mask is None else "mp3" if mask & (1 << n) else "pcm"
    return "theme" if n == 34 else "preset" if n <= 33 else "unknown"


def snapshot(s, t_ms):
    """严格按白名单读取。文件名、主题名、网络、设备标识、访问码均不进入报告。"""
    if not isinstance(s, dict) or number(s, "fps10") is None:
        raise ValueError("状态响应缺少 fps10")
    game, perf, ram = s.get("game") or {}, s.get("frameStats") or {}, s.get("resources") or {}
    mode = number(game, "mode")
    row = dict(elapsedMs=t_ms, error=0, mode=mode, slot=number(game, "bundle"),
               background=number(s, "scene") if mode == 0 else number(game, "bg"),
               style=number(s if mode == 0 else game, "style"),
               playback=audio(s.get("sound")), paused=int(bool(s.get("paused"))),
               fps=s["fps10"]/10)
    for k in ("frames", "dma", "renderUs", "spiUs", "gapUs"):
        row[k] = number(s, k)
    for k in ("samples", "p95Ms", "p99Ms", "maxUs", "over40", "spiMHz"):
        row[k] = number(perf, k) if k == "spiMHz" or (not row["paused"] and number(perf, "samples")) else None
    for pool in ("sram", "psram"):
        for key in ("total", "free", "min", "largest"):
            row[pool+"_"+key] = number(ram.get(pool) or {}, key)
    return row


FIELDS = tuple(snapshot({"fps10": 0}, 0))


def summarize(rows):
    ok = [r for r in rows if not r["error"]]
    active = [r for r in ok if not r["paused"]]
    result = dict(polls=len(rows), errors=len(rows)-len(ok), paused=len(ok)-len(active),
                  scenes=sorted({str(r["mode"])+"/"+str(r["slot"]) for r in active}),
                  playback=sorted({r["playback"] for r in ok}))
    # 各次读取可能命中同一个 2.6 秒窗口。只取最差窗口，不累计窗口样本数。
    for key in ("fps", "spiUs", "gapUs", "renderUs", "p95Ms", "p99Ms", "maxUs", "over40"):
        values = [r[key] for r in active if r[key] is not None]
        tail = key in ("p95Ms", "p99Ms", "maxUs", "over40")
        label = ("worstWindow_" if tail else "pollMedian_")+key
        result[label] = (max(values) if tail else statistics.median(values)) if values else None
    for pool in ("sram", "psram"):
        for name in ("free", "min", "largest"):
            k = pool+"_"+name
            result["lowest_"+k] = min((r[k] for r in ok if r[k] is not None), default=None)
    return result


def write(path, rows):
    with path.open("x", encoding="utf8", newline="") as f:
        if path.suffix.lower() == ".csv":
            table = csv.DictWriter(f, FIELDS, lineterminator="\n")
            table.writeheader()
            table.writerows(rows)
        else:
            json.dump(dict(schema=1, summary=summarize(rows), samples=rows), f, indent=2)
            f.write("\n")


def read(path):
    with path.open(encoding="utf8", newline="") as f:
        if path.suffix.lower() == ".csv":
            rows = [{k: v if k == "playback" else json.loads(v or "null") for k, v in row.items()}
                    for row in csv.DictReader(f)]
        else:
            rows = json.load(f)["samples"]
    if not rows or any(set(r) != set(FIELDS) for r in rows):
        raise ValueError("需要使用本工具生成的非空报告")
    return rows


def compare(before, after):
    a, b = summarize(before), summarize(after)
    delta = {k: round(b[k]-a[k], 4) for k in a
             if k.startswith(("pollMedian_", "worstWindow_", "lowest_"))
             and a[k] is not None and b[k] is not None}
    conditions = ("mode", "slot", "background", "style", "playback", "spiMHz", "dma")
    changed = [k for k in conditions if {r[k] for r in before if not r["error"]}
               != {r[k] for r in after if not r["error"]}]
    return dict(before=a, after=b, changedConditions=changed, afterMinusBefore=delta)


def sample(args):
    url = urlsplit(args.url)
    if url.scheme != "http" or not url.hostname or url.path not in ("", "/") or url.username or url.query or url.fragment:
        raise ValueError("请输入盒子的 HTTP 根地址")
    if not (.25 <= args.interval <= args.seconds <= 86400):
        raise ValueError("采样间隔至少 0.25 秒，时长至少为一次间隔且不超过一天")
    if args.out.exists() or args.out.suffix.lower() not in (".json", ".csv"):
        raise ValueError("请指定尚不存在的 .json 或 .csv 文件")
    args.out.parent.mkdir(parents=True, exist_ok=True)
    headers = {"X-Pin": os.environ["CYBERBOX_PIN"]} if os.getenv("CYBERBOX_PIN") else {}
    start = time.monotonic()
    rows = []
    try:
        for i in range(math.ceil(args.seconds/args.interval)):
            wait = start+i*args.interval-time.monotonic()
            if wait > 0:
                time.sleep(wait)
            elapsed = round((time.monotonic()-start)*1000)
            conn = http.client.HTTPConnection(url.hostname, url.port, timeout=3)
            status = -1
            try:
                if wait <= -args.interval:
                    status = -2
                    raise ValueError()
                conn.request("GET", "/state", headers=headers)
                response = conn.getresponse()
                if response.status in (401, 403):
                    raise SystemExit("设备拒绝访问，请检查 CYBERBOX_PIN")
                if response.status != 200:
                    status = response.status
                    raise ValueError()
                rows.append(snapshot(json.loads(response.read(131073)), elapsed))
            except (OSError, ValueError, AttributeError, http.client.HTTPException):
                rows.append(dict.fromkeys(FIELDS))
                rows[-1].update(elapsedMs=elapsed, error=status)
            finally:
                conn.close()
    except KeyboardInterrupt:
        pass
    finally:
        if rows:
            write(args.out, rows)
    if not any(not r["error"] for r in rows):
        raise SystemExit("未获得有效样本，请核对设备地址和连接")
    return summarize(rows)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    subs = cli.add_subparsers(dest="command", required=True)
    run = subs.add_parser("sample", help="从盒子只读采样")
    run.add_argument("--url", required=True)
    run.add_argument("--out", type=Path, required=True)
    run.add_argument("--seconds", type=float, default=30)
    run.add_argument("--interval", type=float, default=1)
    diff = subs.add_parser("compare", help="离线比较两份 CSV 或 JSON")
    diff.add_argument("before", type=Path)
    diff.add_argument("after", type=Path)
    args = cli.parse_args()
    try:
        result = sample(args) if args.command == "sample" else compare(read(args.before), read(args.after))
    except (ValueError, KeyError, OSError) as exc:
        cli.error(str(exc))
    print(json.dumps(result, indent=2, ensure_ascii=False))


if __name__ == "__main__":
    main()
