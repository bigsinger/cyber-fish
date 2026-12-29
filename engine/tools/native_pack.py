"""用原生渲染器及已有底图组装 PLY3。只改调度与控制台文案时无需重新编码图片。"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
from zipfile import ZipFile
import bundlepack as bp

ROOT = Path(__file__).resolve().parents[2]


def label(text, size=32):
    if (not isinstance(text, str) or not 0 < len(text.encode()) < size or
            any(c in '<>&"\\' or ord(c) < 32 or ord(c) == 127 for c in text)):
        raise ValueError(f"标题须为可显示文字且 UTF-8 不超过 {size - 1} 字节")
    return text.encode().ljust(size, b"\0")


def policy(row):
    if set(row) != {"manifest", "autoMs", "spread", "autoBits", "taps", "actions", "extra", "hint"}:
        raise ValueError("策略字段不完整或存在未知键")
    ms, spread, bits = row["autoMs"], row["spread"], row["autoBits"]
    taps, actions = row["taps"], row["actions"]
    if (not isinstance(taps, list) or len(taps) != 8 or
            any(type(v) is not int for v in [ms, spread, bits, *taps]) or
            not 500 <= ms <= 60000 or not 0 <= spread <= 60 or not 0 <= bits <= 255 or
            any(not 0 <= t <= 7 and t != 255 for t in taps) or
            not isinstance(actions, list) or len(actions) != 8):
        raise ValueError("自动事件参数、触摸区域或八个动作无效")
    return (struct.pack("<4sHBB8B", b"PLY3", ms, spread, bits, *taps) +
            b"".join(label(x) for x in actions) + label(row["extra"]) + label(row["hint"], 160))


def build(row, source, *, assets=None, modules=False):
    data = policy(row)
    meta = row["manifest"]
    mode = bp.IDS.index(meta["renderer"])
    with ZipFile(source) as z:
        if json.loads(z.read("manifest.json"))["renderer"] != meta["renderer"]:
            raise ValueError("源包与原生渲染器不匹配")
        tiles = [z.read(f"scenes/{k}.rgbz") for k in range(len(bp.IMAGES[mode]))]
        extras = {k: z.read(k) for k in ("effect.wav", "element.rgbz", "refs.bin") if k in z.namelist()}
    if assets is not None:
        extras = bp.attachments(assets, extras)
    return bp.build(meta, tiles, {"policy.bin": data, **extras}, modules=modules)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--source", type=Path, help="单份策略 JSON，默认打包全部九份")
    cli.add_argument("--base", type=Path, default=ROOT / "packages", help="原生底图包所在目录")
    cli.add_argument("--out", type=Path, required=True, help="输出目录，不能与原始包目录相同")
    cli.add_argument("--assets", type=Path, help="单份策略的 resources.json、element.png、effect.wav 所在目录")
    cli.add_argument("--modules", action="store_true", help="为鱼缸以外的八个官方 ID 加入实机和网页模块")
    args = cli.parse_args()
    if args.assets is not None and (not args.source or not args.assets.is_dir()):
        cli.error("请为 --assets 指定现有目录，并用 --source 选择一份策略")
    if args.out.resolve() == args.base.resolve():
        cli.error("请保留原始包，另选输出目录")
    args.out.mkdir(exist_ok=True, parents=True)
    files = [args.source] if args.source else [ROOT / "themes/native" / (n + ".json") for n in bp.IDS]
    for path in files:
        row = json.loads(path.read_text("utf8"))
        name = row["manifest"]["renderer"]
        if name not in bp.IDS:
            cli.error("渲染器不存在")
        blob = build(row, args.base / (name + ".zip"), assets=args.assets, modules=args.modules)
        dest = args.out / (path.stem + ".zip")
        dest.write_bytes(blob)
        print(dest.name, len(blob), hashlib.sha256(blob).hexdigest())


if __name__ == "__main__":
    main()
