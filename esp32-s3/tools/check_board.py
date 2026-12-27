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


def check_schedule(state):
    if (any(state.get(key) not in (0, 1) for key in ("cycle", "styleCycle")) or
            any(type(state.get(key)) is not int or not 1 <= state[key] <= 32767
                for key in ("sceneMinutes", "styleMinutes"))):
        raise SystemExit("自动换景或自动换画风设置无效")
    print(f"自动换景间隔 {state['sceneMinutes']} 分钟，自动换画风间隔 {state['styleMinutes']} 分钟。")


def check_notes(notes, menu, builtins=6, mode=None):
    # 可编辑的列表和出厂预设分开校验，避免将改过的预设当成损坏数据。
    names, lists, custom, defaults = (menu.get(k) for k in ("names", "lists", "custom", "defaults"))
    if (notes.get("rev") is None or notes["rev"] != menu.get("rev") or
            not isinstance(names, list) or not builtins <= len(names) <= builtins + 6 or
            any(not isinstance(s, str) or not s.strip() or len(s) > 16 for s in names) or
            len(set(names)) != len(names) or
            any(not isinstance(a, list) or len(a) != len(names) for a in (lists, custom, defaults))):
        raise SystemExit("温馨提示类型或版本无效")
    minutes, mask = notes.get("minutes"), notes.get("mask")
    if (type(minutes) is not int or minutes not in (1, 5, 10, 15, 30) or notes.get("wait") not in range(60*minutes + 1) or
            not isinstance(mask, int) or not 0 <= mask < 1 << len(names) or
            notes.get("direction") not in range(5) or
            any(notes.get(k) not in (0, 1) for k in ("enabled", "writable", "running", "shuffle"))):
        raise SystemExit("温馨提示播放设置无效")
    if "follow" in notes:
        if notes["follow"] not in (0, 1) or mode not in range(9) or builtins != 16:
            raise SystemExit("跟随玩法设置无效")
        if notes["follow"]:
            mask = (mask & ~0x7fc0) | (1 << (mode + 6))
        if mask != notes.get("effective"):
            raise SystemExit("跟随玩法列表与所选通用类型不匹配")
    used = count = 0
    for f, (lines, flags, preset) in enumerate(zip(lists, custom, defaults)):
        if (any(not isinstance(a, list) for a in (lines, flags, preset)) or
                len(lines) != len(flags) or len(preset) != ({9:16, 15:24}.get(f, 8) if 1 <= f < builtins else 0) or
                any(not isinstance(t, str) or not t.strip() or len(t) > 64 for t in lines + preset) or
                any(flag not in (0, 1) for flag in flags)):
            raise SystemExit("温馨提示条目无效")
        free = [line for line, flag in zip(lines, flags) if not flag]
        if len(set(free)) != len(free) or not set(free) <= set(preset):
            raise SystemExit("温馨提示引用的预设无效")
        used += sum(flags)
        if mask & (1 << f):
            count += len(lines)
    if used > 32 or used != menu.get("used") or count != notes.get("count"):
        raise SystemExit("自编留言总数或已选条数错误")
    folder, playing = notes.get("folder"), notes.get("playing")
    if (folder not in range(len(names)) or playing not in range(-1, len(names)) or
            count and (not mask & (1 << folder) or notes.get("next") not in range(len(lists[folder]))) or
            playing >= 0 and (notes.get("index") not in range(len(lists[playing])) or
                              notes.get("heading") not in range(4))):
        raise SystemExit("温馨提示播放位置无效")
    print(f"温馨提示共 {len(names)} 类，已选 {count} 条，自编 {used} 条，存储区" +
          ("可用。" if notes["writable"] else "只读。"))


def check_resources(res, work):
    if (any(type(res.get(k)) is not int for k in ("app", "slot", "themes", "box"))
            or not 0 < res["app"] <= res["slot"] or not 0 < res["box"] <= 0x500000):
        raise SystemExit("程序分区或多玩法图包长度异常")
    if work:
        for key, filepath in [("app", ".pio/build/aquarium/firmware.bin"), ("box", "art/box.bin")]:
            path = work / filepath
            if path.is_file() and path.stat().st_size != res[key]:
                raise SystemExit("设备和构建目录的镜像长度不同 " + path.name)
    print(f"应用 {res['app']:,} B，剩余 {res['slot'] - res['app']:,} B，玩法图包 {res['box']:,} B。")
    for key in ("sram", "psram"):
        h = res.get(key, {})
        if (any(type(h.get(k)) is not int for k in ("free", "min", "total", "largest"))
                or not 0 <= h["min"] <= h["free"] <= h["total"]
                or not 0 <= h["largest"] <= h["free"]):
            raise SystemExit(key + " 堆统计异常")
        print(f"{key.upper()} 可用 {h['free']:,} B，开机最低 {h['min']:,} B，最大连续块 {h['largest']:,} B。")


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
    if not (0 <= state["scene"] < 29 and 0 <= state["style"] < 9 and 0 <= state["design"] <= 256):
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
    check_schedule(state)
    if "resources" in state:
        check_resources(state["resources"], args.work)
    menu = json.loads(get("notes", False))
    if menu.get("rev") != state.get("notes", {}).get("rev"):
        # 两次请求之间可能恰巧有另一台设备保存了新版本。
        state = json.loads(get("state"))
    game = state.get("game")
    check_notes(state.get("notes", {}), menu, 16 if game is not None else 6, (game or {}).get("mode"))
    if game is not None:
        if not game.get("ready"):
            raise SystemExit("多玩法美术包未加载，请核对 0xB00000 的 CBX1 包")
        mode = game.get("mode")
        if mode not in range(9) or game.get("fest") not in range(6):
            raise SystemExit("玩法或节日编号不正确")
        if mode and (game.get("style") not in range(3) or game.get("bg") not in range((0, 6, 6, 9, 6, 1, 6, 7, 13)[mode])):
            raise SystemExit("玩法背景或画风不正确")
        if mode == 5 and "skyMasks" in game:
            masks, star = game["skyMasks"], game.get("star")
            if (not isinstance(masks, list) or len(masks) != 3 or
                    not all(isinstance(x, int) and 0 <= x < (1 << bits) for x, bits in zip(masks, (32, 32, 24)))
                    or not any(masks) or game.get("mask") != masks[0]):
                raise SystemExit("星座轮播范围异常")
            if game.get("quiz"):
                if star != 255:
                    raise SystemExit("认星时应隐藏答案")
            elif star not in range(88) or not masks[star >> 5] & (1 << (star & 31)):
                raise SystemExit("当前星座没有被选中")
            print(f"星海已选 {sum(bin(x).count('1') for x in masks)} / 88 座。")
        elif mode and not 0 < game.get("mask", 0) < 1 << (0, 15, 6, 18, 6, 24, 12, 8, 6)[mode]:
            raise SystemExit("玩法角色选择不正确")
        props = game.get("props", [])
        if (len(props) > 3 or any(len(p) != 3 or p[0] not in range(30) or
                any(v not in range(240) for v in p[1:]) for p in props) or
                len({p[0] for p in props}) != len(props)):
            raise SystemExit("全局点缀坐标或种类异常")
        if "fx" in game and (game["fx"] not in (0, 1) or game.get("burst") not in (0, 1)
                             or not 0 <= game.get("fxMask", -1) < 1 << 15
                             or bool(game["fxMask"]) != bool(game["fx"])):
            raise SystemExit("全局烟花选择与播放状态不符")
        if "tour" in game:
            if game["tour"] not in (0, 1) or game["tour"] and not (state["cycle"] and state["styleCycle"]):
                raise SystemExit("自动切换主题未联动换景和画风")
            if game["tour"] and not 1 <= game["step"] <= game["total"] == (243, 18, 18, 27, 18, 3, 18, 21, 39)[mode]:
                raise SystemExit("组合轮换进度异常")
        print(f"多玩法包已加载，当前为{('鱼缸', '烟花', '农场', '萌宠', '草原', '星海', '夜市', '之城', '信仰之光')[mode]}。")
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
        if len(frame) < 819 or frame[3] != 1 or frame[0] >= 29 or frame[1] >= 9 or frame[2] > 9:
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
        files = ["index.html", "garden.png", "abyss.png", "lagoon.png", "ocean.png", "pcyber.png", "meadow.png", "pond-atlas.png"] + [f"pets{i}.png" for i in range(4)]
        files += [f"themes/{p}{i}.{ext}" for p, ext in [("p", "png"), ("r", "webp")] for i in range(9)]
        if game is not None:
            files.append("box.webp")
        for i, name in enumerate(files):
            if name not in ("garden.png","abyss.png","lagoon.png","ocean.png","meadow.png"):
                name = name.replace(".png", ".webp")
            if get(name if i else "") != (args.work / "web" / name).read_bytes():
                raise SystemExit("与本次构建不一致的资源为 " + name)
        print(f"板上 {len(files)} 份网页资源与构建结果一致。")


if __name__ == "__main__":
    main()
