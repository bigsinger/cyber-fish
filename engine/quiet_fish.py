"""用公开分包生成小智无声单鱼缸离线初装包。只写本地文件，不接触开发板。"""
import argparse
import json
from pathlib import Path

import pack


def single(folder, guide):
    parts, stats = pack.compose(folder, hardware="s3-xiaozhi", flash=16)
    fish_bytes=(Path(folder)/"aquarium.zip").stat().st_size
    if stats["themes"] != ["aquarium"] or stats["audio"] or stats["occupied"] != ((fish_bytes+4095)//4096)*4096:
        raise ValueError("无声单鱼缸需要一个鱼缸运行包，不能含声音或其他玩法")
    if set(parts) != set(pack.CORE + pack.BASE + pack.SLOTS[:1]):
        raise ValueError("初装镜像段不符")
    rows = "".join(f"<tr><td><code>{name}</code></td><td>{len(data):,} B</td></tr>"
                   for name, data in parts.items())
    parts["先读我.html"] = f"""<!doctype html><html lang="zh-CN">
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>赛博盒子 · 无声单鱼缸</title><style>body{{font:17px/1.7 system-ui;color:#173655;
max-width:44rem;padding:1rem;margin:auto}}td{{padding:.4rem;border-bottom:1px solid #aecbd9}}
code{{overflow-wrap:anywhere}}strong{{color:#963309}}</style>
<h1>赛博盒子 · 无声单鱼缸</h1>
<p><strong>仅适用于小智 1.54 英寸一体屏 ESP32-S3，16 MiB 闪存、8 MiB PSRAM 的空板。</strong>
请勿刷入 4 MiB 板、C3、ESP8266 或其他屏幕接线的板子。本包已离线验证，未在无声实机上验收。</p>
<p>只安装赛博鱼缸。未启用扬声器，未预装声音。需要声音的盒子请使用匹配的带喇叭版本。</p>
<h2>空板安装</h2><p>核对 SHA256SUMS，选择 ESP32-S3。逐段使用文件名末尾的十六进制偏移。
布局号为 {stats['layout']}。总写入 {stats['total']:,} 字节，不包含地址空隙。</p><table>{rows}</table>
<p>已有设备请勿用初装目录覆盖原有玩法、留言或个人资源。请勿把不同版本的映射和应用混用。</p>
<p>初次连接热点 <b>CyberBox</b>，密码 <b>12345678</b>，在浏览器打开
<a href="http://192.168.4.1/">http://192.168.4.1/</a>。
<a href="使用说明.html">查看完整说明</a>，其中语音和喇叭功能仅适用于有声版。</p>
<p><a href="LICENSE-Lua.txt">Lua MIT 许可</a>仅供随包查阅，无需写入设备。</p></html>""".encode()
    pack.release.include_lua_license(parts)
    parts["使用说明.html"] = guide.read_bytes()
    parts["清单.json"] = json.dumps(stats, ensure_ascii=False, indent=2).encode()
    parts["SHA256SUMS"] = pack.release.sums(parts)
    return pack.compress(parts)


if __name__ == "__main__":
    root = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--packages", type=Path, default=root/"packages")
    parser.add_argument("--out", type=Path, required=True, help="用于发布的空目录")
    args = parser.parse_args()
    if args.out.exists() and any(args.out.iterdir()):
        parser.error("请使用空目录")
    blob = single(args.packages, root/"engine/docs/赛博鱼缸使用说明.html")
    files = {"esp32-s3-bank-aquarium.zip": blob}
    files["esp32-s3-bank-aquarium.zip.sha256"] = pack.release.sums(files)
    pack.release.write_new(args.out, files)
