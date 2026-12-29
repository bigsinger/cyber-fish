"""将 SCN3 主题目录打包，不执行用户脚本。"""
import argparse
from array import array
from io import BytesIO
import json
from pathlib import Path
import re
import struct
import sys
from zipfile import ZipFile, ZipInfo, ZIP_STORED
import zlib

from PIL import Image
from bundlepack import attachments

HEADER = struct.Struct("<4s8B12B")
SPRITE = struct.Struct("<4H2h10B2h2H")
RULE = struct.Struct("<8B")
GROUPS = {"backgrounds": (1, 6), "styles": (1, 3), "elements": (1, 16),
          "actions": (8, 8), "labels": (3, 3)}


def integer(key, value, low=0, high=255, *, optional=False):
    if type(value) is not int or not (low <= value <= high or (optional and value == 255)):
        raise ValueError(f"{key} 应为 {low}～{high} 的整数" + (" 或 255" if optional else ""))
    return value


def name_bytes(s, limit):
    if (not isinstance(s, str) or not 1 <= len(s.encode()) <= limit or
            any(ord(c) < 32 or ord(c) == 127 or c in '"\\<>&' for c in s)):
        raise ValueError(f"名称无效或超过 {limit} 字节：{s!r}")
    return s.encode()


def manifest(meta, element_count):
    fixed = {"renderer": "scene", "api": 3, "width": 240, "height": 240}
    if (not isinstance(meta, dict) or
            set(meta) != fixed.keys() | {"id", "name", "version", "elements", "durations"} or
            any(type(meta[k]) is not type(v) or meta[k] != v for k, v in fixed.items()) or
            any(type(meta[k]) is not str for k in ("id", "version", "durations")) or
            not re.fullmatch(r"[a-z][a-z0-9.-]{0,30}", meta["id"]) or meta["id"].startswith("cyber.") or
            len(meta["version"]) > 15 or not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", meta["version"])):
        raise ValueError("请核对 manifest.json 的字段、ID、版本及接口")
    name_bytes(meta["name"], 45)
    integer("elements", meta["elements"], 0, (1 << element_count) - 1)
    times = meta["durations"].split(",")
    if len(times) != 8 or any(not re.fullmatch("[1-9][0-9]{2,4}", n) or
                              not 500 <= int(n) <= 60000 for n in times):
        raise ValueError("请用英文逗号分隔 8 个 500～60000 毫秒的时长")
    return json.dumps(meta, ensure_ascii=False, indent=2).encode()


def record(row, fields):
    values = []
    for key, low, high, *default in fields:
        value = row.get(key, default[0] if default else None)
        values.append(integer(key, value, low, high, optional=default == [255] and high < 255))
    extra = row.keys() - {f[0] for f in fields}
    if extra or row.get("lo", 0) > row.get("hi", 255):
        raise ValueError(f"多余字段 {sorted(extra)} 或 lo 大于 hi")
    return values


FX_FIELDS = {"keyframes", "playback", "particles"}
EASE = ("linear", "hold", "easeIn", "easeOut", "easeInOut", "smoothstep")
PLAYBACK = ("once", "loop", "pingpong")


def effects(sprites):
    """将扩展属性编为稀疏的 FX01 记录。普通精灵不额外占用字节。"""
    tail = bytearray()
    count = particles = pixels = 0
    for index, row in enumerate(sprites):
        if not FX_FIELDS.intersection(row):
            continue
        count += 1
        if count > 64:
            raise ValueError("最多 64 个精灵可使用 FX01")
        keys = row.get("keyframes", [])
        if ("keyframes" in row and (not isinstance(keys, list) or not 2 <= len(keys) <= 16)
                or not keys and "playback" in row):
            raise ValueError(f"sprites[{index}] 请设置 2～16 个关键帧")
        playback = row.get("playback", "once")
        if playback not in PLAYBACK:
            raise ValueError(f"sprites[{index}] playback 应为 {PLAYBACK}")
        tail.extend((index, PLAYBACK.index(playback), len(keys), int("particles" in row)))
        previous = -1
        for i, key in enumerate(keys):
            if not isinstance(key, dict) or key.get("ease", "linear") not in EASE:
                raise ValueError(f"sprites[{index}] 关键帧应为对象，ease 应为 {EASE}")
            key = key.copy()
            ease = EASE.index(key.pop("ease", "linear"))
            ms, dx, dy, alpha = record(key, [
                ("atMs", 0, 60000), ("dx", -512, 512, 0), ("dy", -512, 512, 0),
                ("alpha", 0, 255, 255)])
            if (not i and ms != 0) or ms <= previous:
                raise ValueError(f"sprites[{index}] atMs 必须从 0 开始严格递增")
            previous = ms
            tail.extend(struct.pack("<HhhBB", ms, dx, dy, alpha, ease))
        if "particles" not in row:
            continue
        emitter = row["particles"]
        if not isinstance(emitter, dict) or emitter.get("mode", "stream") not in ("stream", "burst"):
            raise ValueError(f"sprites[{index}] particles 应为对象，mode 应为 stream 或 burst")
        emitter = emitter.copy()
        emitter["mode"] = int(emitter.get("mode") == "burst")
        values = record(emitter, [
            ("count", 1, 64), ("mode", 0, 1), ("lifeMs", 100, 10000, 1000), ("seed", 0, 65535, 1),
            ("spreadX", 0, 240, 0), ("spreadY", 0, 240, 0),
            ("vx", -512, 512, 0), ("vy", -512, 512, 0),
            ("jitterX", 0, 512, 0), ("jitterY", 0, 512, 0),
            ("gravity", -1024, 1024, 0), ("fadeMs", 0, 10000, 0)])
        if values[-1] > values[2] or row["w"] > 32 or row["h"] > 32:
            raise ValueError(f"sprites[{index}] 淡出不能超过寿命，粒子图块最大 32×32")
        particles += values[0]
        pixels += values[0]*row["w"]*row["h"]
        if particles > 128 or pixels > 49152:
            raise ValueError("每个场景至多 128 个粒子，所有粒子矩形面积之和不能超过 49152")
        tail.extend(struct.pack("<BBHHBBhhHHhH", *values))
    return b"FX01"+bytes([count])+tail if count else b""


def sprite(row, backgrounds, styles, elements):
    fields = {k: v for k, v in row.items() if k not in FX_FIELDS}
    values = record(fields, [
        ("sx", 0, 511), ("sy", 0, 511), ("w", 1, 240), ("h", 1, 240),
        ("x", -512, 512), ("y", -512, 512), ("frameCount", 1, 16, 1),
        ("element", 0, elements - 1, 255), ("variable", 0, 11, 255),
        ("lo", 0, 255, 0), ("hi", 0, 255, 255), ("op", 0, 7, 255),
        ("bgMask", 0, (1 << backgrounds) - 1, 0), ("styleMask", 0, (1 << styles) - 1, 0),
        ("motion", 0, 5, 0), ("phase", 0, 255, 0), ("dx", -512, 512, 0),
        ("dy", -512, 512, 0), ("periodMs", 100, 60000, 2000), ("frameMs", 40, 60000, 150)])
    sx, sy, w, h, x, y, frames = values[:7]
    if sx + w * frames > 512 or sy + h > 512:
        raise ValueError("图集坐标或横排帧越界")
    if row.get("motion") == 5 and row.get("op", 255) == 255:
        raise ValueError("motion=5 需要指定动作 op")
    return SPRITE.pack(*values)


def rule(row):
    return RULE.pack(*record(row, [
        ("event", 0, 10), ("conditionVar", 0, 11, 255), ("lo", 0, 255, 0),
        ("hi", 0, 255, 255), ("targetVar", 0, 11), ("kind", 0, 3),
        ("value", 0, 255), ("probability", 1, 100, 100)]))


def extensions(scene):
    """SCX1 紧随规则，长度由顶点数、面数及画风数唯一确定。"""
    clock = scene.get("wallClock", False)
    if type(clock) is not bool:
        raise ValueError("wallClock 应为布尔值")
    if "mesh" not in scene:
        return b"SCX1" + bytes([1, 0, 0, 255, 0, 0]) if clock else b""
    m = scene["mesh"]
    if not isinstance(m, dict) or set(m) != {"vertices", "faces", "colors", "element", "x", "y"}:
        raise ValueError("mesh 字段无效")
    v, f, colors = m["vertices"], m["faces"], m["colors"]
    if (not isinstance(v, list) or not 4 <= len(v) <= 16 or
            not isinstance(f, list) or not 4 <= len(f) <= 12 or
            not isinstance(colors, list) or len(colors) != len(scene["styles"])):
        raise ValueError("请检查 mesh 的顶点、面和配色数")
    data = bytearray(b"SCX1")
    data.extend([2 + int(clock), len(v), len(f), integer("element", m["element"], 0,
                 len(scene["elements"])-1, optional=True), integer("x", m["x"], 0, 239),
                 integer("y", m["y"], 0, 239)])
    for point in v:
        if not isinstance(point, list) or len(point) != 3:
            raise ValueError("需要三维整数坐标")
        data.extend(integer("坐标", a, -64, 64) + 64 for a in point)
    for face in f:
        if not isinstance(face, list) or len(face) not in (3, 4):
            raise ValueError("仅支持三角面或四边形")
        indices = [integer("顶点", i, 0, len(v)-1) for i in face]
        if len(set(indices)) != len(indices):
            raise ValueError("顶点索引重复")
        data.extend(indices + [255] * (4-len(indices)))
    for palette in colors:
        if not isinstance(palette, list) or len(palette) != len(f)+1:
            raise ValueError("每面一种颜色，末尾增加描边颜色")
        for c in palette:
            if not isinstance(c, str) or not re.fullmatch("#[0-9a-fA-F]{6}", c):
                raise ValueError("颜色示例 #45DAFC")
            r, g, b = bytes.fromhex(c[1:])
            data.extend(struct.pack("<H", (r & 248) << 8 | (g & 252) << 3 | b >> 3))
    return bytes(data)


def scene_bin(scene):
    if not isinstance(scene, dict) or set(scene) - GROUPS.keys() - {
            "initial", "clickOp", "autoMask", "sprites", "rules", "mesh", "wallClock"}:
        raise ValueError("scene.json 字段无效")
    names = bytearray()
    for field, (low, high) in GROUPS.items():
        group = scene.get(field)
        if not isinstance(group, list) or not low <= len(group) <= high:
            raise ValueError(f"{field} 应有 {low}～{high} 个名称")
        for name in group:
            names.extend(name_bytes(name, 31).ljust(32, b"\0"))
    initial = scene.get("initial", [0] * 12)
    sprites, rules = scene.get("sprites"), scene.get("rules", [])
    if not isinstance(initial, list) or len(initial) != 12:
        raise ValueError("initial 应为 12 项整数")
    if (not isinstance(sprites, list) or not 1 <= len(sprites) <= 160 or
            not isinstance(rules, list) or len(rules) > 64):
        raise ValueError("精灵应有 1～160 项，规则至多 64 项")
    counts = [len(scene[k]) for k in GROUPS]
    data = bytearray(HEADER.pack(
        b"SCN3", *counts[:4], len(sprites), len(rules),
        integer("clickOp", scene.get("clickOp", 255), 0, 7, optional=True),
        integer("autoMask", scene.get("autoMask", 0)), *(integer("initial", n) for n in initial)))
    data.extend(names)
    for field, rows, encode in (("sprites", sprites, lambda s: sprite(s, *counts[:3])),
                                ("rules", rules, rule)):
        for i, row in enumerate(rows):
            if not isinstance(row, dict):
                raise ValueError(f"{field}[{i}] 应为对象")
            try:
                data.extend(encode(row))
            except ValueError as exc:
                raise ValueError(f"{field}[{i}] {exc}") from exc
    data.extend(extensions(scene))
    data.extend(effects(sprites))
    if len(data) > 8192:
        raise ValueError("scene.bin 超过 8192 字节")
    return bytes(data)


def rgbz(image, side):
    if image.size != (side, side):
        raise ValueError(f"图片须为 {side} × {side} 像素")
    pixels = array("H")
    for r, g, b, a in image.convert("RGBA").getdata():
        value = (r & 248) << 8 | (g & 252) << 3 | b >> 3
        if side == 512:
            if a < 128:
                value = 0xf81f
            elif value == 0xf81f:
                value = 0xf81e  # 避免不透明的洋红色量化为透明键
        pixels.append(value)
    if sys.byteorder != "little":
        pixels.byteswap()
    return zlib.compress(pixels.tobytes(), 9)


def build(meta, scene, backgrounds, atlas, lua=None, *, assets=None):
    """用 Pillow 图像和可选的 UTF-8 源码字节生成 ZIP，供程序化主题复用。"""
    tables = scene_bin(scene)
    if len(backgrounds) != len(scene["backgrounds"]):
        raise ValueError("背景名称与图片数量不一致")
    entries = {"manifest.json": manifest(meta, len(scene["elements"])), "scene.bin": tables}
    for i, image in enumerate(backgrounds):
        entries[f"scenes/{i}.rgbz"] = rgbz(image, 240)
    entries["atlas.rgbz"] = rgbz(atlas, 512)
    if lua is not None:
        if (not 1 <= len(lua) <= 8192 or any(c < 9 or 13 < c < 32 or c == 127 for c in lua)
                or lua.startswith(b"\xef\xbb\xbf")):
            raise ValueError("main.lua 应为不带 BOM 的 UTF-8 源文件，1～8192 字节")
        lua.decode("utf8")
        entries["main.lua"] = lua
    if assets is not None:
        entries.update(attachments(assets))
    out = BytesIO()
    with ZipFile(out, "w", ZIP_STORED) as archive:
        for name, data in entries.items():
            entry = ZipInfo(name)
            entry.create_system = 0  # 各主机统一生成 DOS 标识
            archive.writestr(entry, data)
    if out.tell() > 1024 * 1024:
        raise ValueError("单包最大 1 MiB")
    return out.getvalue()


def pack(folder):
    def read(name):
        return json.loads((folder / name).read_text(encoding="utf8"))

    def image(path):
        with Image.open(path) as im:
            return im.convert("RGBA")

    meta, scene = read("manifest.json"), read("scene.json")
    scene_bin(scene)
    backgrounds = [image(folder / "scenes" / f"{i}.png") for i in range(len(scene["backgrounds"]))]
    script = folder / "main.lua"
    return build(meta, scene, backgrounds, image(folder / "atlas.png"),
                 script.read_bytes() if script.is_file() else None, assets=folder)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--source", type=Path, required=True, help="包含 manifest.json 和 scene.json 的目录")
    cli.add_argument("--out", type=Path, required=True, help="输出 ZIP")
    args = cli.parse_args()
    try:
        payload = pack(args.source)
        args.out.write_bytes(payload)
        print(args.out, len(payload), "B")
    except (OSError, ValueError) as error:
        cli.error(str(error))
