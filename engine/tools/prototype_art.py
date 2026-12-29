"""从 S3 本地构建副本同步试玩图集，保留原型内置的提示语。"""
import argparse
import base64
import json
from pathlib import Path

TARGET = Path(__file__).resolve().parents[2] / "docs/prototype/art.js"


def render(work):
    if (work / ".cyber-fish-work").read_text().strip() not in ("local", "local-xiaozhi-154", "local-speaker-xiaozhi-154"):
        raise ValueError("请指定 S3 使用原美术的完整构建目录")
    def embed(name):
        content = (work / "web" / name).read_bytes()
        mime = name.split(".")[-1]
        return "data:image/" + mime + ";base64," + base64.b64encode(content).decode("ascii")

    # 与设备编号一致，19 至 23 为程序绘制的字符场景。
    photos = [embed(f"themes/r{i}.webp") for i in range(9)]
    pixel = [embed(f"themes/p{i}.webp") for i in range(9)]
    scenes = photos[:3] + [embed("pcyber.webp")] + pixel + photos[3:] + [None]*5
    scenes += [embed(n + ".png") for n in ("meadow", "garden", "abyss", "lagoon", "ocean")]
    atlas = [embed(f"pets{i}.webp") for i in range(4)] + [embed("pond-atlas.webp")]
    before, marker, rest = TARGET.read_text("utf-8").partition("window.fishArt=")
    if not marker or not rest.splitlines()[0].endswith("};"):
        raise ValueError("原型图集结构已更改")
    gold = (TARGET.parents[2] / 'engine/art/arowana.webp').read_bytes()
    data = json.dumps(dict(scenes=scenes, atlas=atlas, gold="data:image/webp;base64," + base64.b64encode(gold).decode('ascii')))
    return (before + marker + data + ";\n" + rest.split("\n", 1)[1]).encode("utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("work", type=Path)
    parser.add_argument("--check", action="store_true")
    opts = parser.parse_args()
    result = render(opts.work)
    if opts.check:
        if result != TARGET.read_bytes():
            raise SystemExit("原型图集未同步")
    else:
        TARGET.write_bytes(result)
