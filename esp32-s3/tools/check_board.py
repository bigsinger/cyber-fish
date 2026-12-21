"""只读检查同一局域网或鱼缸热点里的真实设备。无需在电脑上运行 Web 服务。"""
import argparse
import getpass
import gzip
import json
from pathlib import Path
from urllib import request, parse


class LocalOnly(request.HTTPRedirectHandler):
    def redirect_request(self, *args, **kwargs):
        raise SystemExit("设备返回重定向，请确认输入的地址。")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("url", help="鱼缸地址，如 http://192.168.4.1/")
    parser.add_argument("--work", type=Path, help="对照同一版本的临时构建目录，核对网页资源")
    parser.add_argument("--pin", action="store_true", help="运行时从键盘输入屏幕上的六位码")
    args = parser.parse_args()
    uri = parse.urlsplit(args.url)
    if (uri.scheme != "http" or not uri.hostname or uri.username or uri.password or
            uri.port not in (None, 80) or uri.path not in ("", "/") or uri.query or uri.fragment):
        parser.error("请输入鱼缸的完整 HTTP 根地址")
    opener = request.build_opener(request.ProxyHandler({}), LocalOnly)
    headers = {}
    if args.pin:
        pin = getpass.getpass("六位访问码 ")
        if len(pin) != 6 or not pin.isdigit() or not pin.isascii():
            parser.error("需要六位数字")
        headers["X-Pin"] = pin

    def get(name, cache=None):
        req = request.Request(args.url.rstrip("/") + "/" + name, headers=headers)
        with opener.open(req, timeout=8) as r:
            policy = r.getheader("Cache-Control", "")
            if cache is True and ("immutable" not in policy or "private" not in policy):
                raise SystemExit("应缓存的版本化资源没有正确标记")
            if cache is False and "no-store" not in policy:
                raise SystemExit("动态数据或未匹配的资源不应缓存")
            body = r.read()
            return gzip.decompress(body) if r.getheader("Content-Encoding") == "gzip" else body

    state = json.loads(get("state"))
    if not (0 <= state["scene"] < 28 and 0 <= state["style"] < 9 and 0 <= state["design"] <= 256):
        raise SystemExit("主题编号、画风或造型无效")
    if (state.get("tankLimit"),state.get("boxLimit")) != (9,20) or len(state["tank"])>9 or len(state["box"])>20:
        raise SystemExit("鱼缸或仓库容量不匹配")
    mask, positions = state.get("widgetMask"), state.get("positions")
    if (not isinstance(mask, int) or mask not in range(8) or
            not isinstance(positions, list) or len(positions) != 3 or
            any(i not in range(6) for i in positions)):
        raise SystemExit("组件状态格式错误")
    enabled = [pos for i, pos in enumerate(positions) if mask & (1 << i)]
    if len(set(enabled)) != len(enabled):
        raise SystemExit("已启用的组件位置重叠")
    if state.get("weather", {}).get("status") not in range(7):
        raise SystemExit("天气状态错误")
    print(f"组件状态正常，已开启 {len(enabled)} 项。")
    notes = state.get("notes", {})
    if (notes.get("folder") not in range(6) or notes.get("direction") not in range(5) or
            notes.get("wait") not in range(301) or notes.get("enabled") not in (0, 1)):
        raise SystemExit("温馨提示设置无效")
    menu = json.loads(get("notes"))
    lists = menu.get("lists", [])
    if (len(lists) != 6 or len(lists[0]) > 32 or any(len(x) != 8 for x in lists[1:]) or
            any(not isinstance(t,str) or not 0 < len(t) <= 64 for group in lists for t in group)):
        raise SystemExit("温馨提示列表无效")
    print(f"温馨提示有 40 条预设、{len(lists[0])} 条自定义留言，存储区" +
          ("可用。" if notes.get("writable") else "只读。"))
    if not state["saved"] or not state["assets"]:
        raise SystemExit("请检查设备存储状态及背景包")
    print(f"存储与背景包正常，缸内 {len(state['tank'])} 只，仓库 {len(state['box'])} 只。")
    for route, width in [("screen", 240), ("medium", 120), ("fast", 80)]:
        data = get(route)
        if len(data) != 2 * width * width:
            raise SystemExit(f"{route} 画面长度异常")
        print(f"{route} · {width} × {width} · {len(data):,} 字节")
    if state.get('live') == 1:
        wasm, sprites = get('viewer'), get('sprites')
        if not wasm.startswith(b'\x00asm') or not sprites:
            raise SystemExit("浏览器渲染器或图集为空")
        version = state.get("build")
        if version:
            if len(version) != 16 or not all(c in "0123456789abcdef" for c in version):
                raise SystemExit("预览资源版本号异常")
            cache = not state.get("locked")
            if get("viewer?v=" + version, cache) != wasm or get("sprites?v=" + version, cache) != sprites:
                raise SystemExit("带版本号的预览模块或图集内容不一致")
            get("viewer?v=stale", False)
            print("预览资源版本与缓存策略正确。")
        frame = get('motion', False)
        if len(frame) < 819 or frame[3] != 1 or frame[0] >= 28 or frame[1] >= 9 or frame[2] > 9:
            raise SystemExit("动画数据格式错误")
        if len(frame) != 819 + 51 * frame[792] or frame[792] > 64:
            raise SystemExit("提示字形长度不符")
        scene = frame[0]
        if scene not in range(19,24):
            plate = get(f'plate?id={scene}', False)
            if len(plate) != 115200:
                raise SystemExit("当前场景底图长度有误")
            if version and get(f"plate?id={scene}&v={version}", cache) != plate:
                raise SystemExit("带版本号的底图内容不一致")
        if args.work:
            viewer = args.work / "viewer"
            if wasm != (viewer/"viewer.wasm").read_bytes() or sprites != gzip.decompress((viewer/"sprites.gz").read_bytes()):
                raise SystemExit("动画模块或图集与固件构建目录不符")
        print(f"实时预览模块 {len(wasm):,} 字节，图集 {len(sprites):,} 字节，当前动作包 {len(frame)} 字节。")
        print(f"实屏 {state['fps10']/10:.1f} 帧/秒，DMA {'开启' if state.get('dma') else '未开启'}。")
    if args.work:
        files = ["index.html", "garden.png", "abyss.png", "lagoon.png", "pcyber.png", "meadow.png", "pond-atlas.png"] + [f"pets{i}.png" for i in range(4)]
        files += [f"themes/{p}{i}.{ext}" for p, ext in [("p", "png"), ("r", "webp")] for i in range(9)]
        for i, name in enumerate(files):
            if get(name if i else "") != (args.work / "web" / name).read_bytes():
                raise SystemExit("与本次构建不一致的资源为 " + name)
        print(f"板上 {len(files)} 份网页资源与构建结果一致。")


if __name__ == "__main__":
    main()
