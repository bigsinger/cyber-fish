"""用原生渲染器及已有底图组装 PLY3。只改调度与控制台文案时无需重新编码图片。"""
import argparse
import json
from pathlib import Path
from zipfile import ZipFile
import bundlepack as bp

ROOT = Path(__file__).resolve().parents[2]


def build(row, source=None, *, assets=None, modules=False):
    data = bp.policy(row)
    meta = row["manifest"]
    mode = bp.IDS.index(meta["renderer"])
    if source is None:
        tiles = [bp.image(bp.ROOT/"art/worlds"/f"{i:02d}.webp",240) for i in bp.IMAGES[mode]]
        if modules:
            tiles = bp.official_tiles(mode, tiles)
        extras = {}
    else:
        with ZipFile(source) as z:
            source_meta = json.loads(z.read("manifest.json"))
            if source_meta["renderer"] != meta["renderer"]:
                raise ValueError("源包与原生渲染器不匹配")
            if bp.SCENE_MASK in z.namelist() and source_meta.get("api") != 3:
                raise ValueError("稀疏底图需要 API 3 源包")
            tiles = bp.read_tiles(z, mode)
            extras = {k: z.read(k) for k in ("effect.wav", "element.rgbz", "refs.bin") if k in z.namelist()}
    if assets is not None:
        extras = bp.attachments(assets, extras)
    return bp.build(meta, tiles, {"policy.bin": data, **extras}, modules=modules)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--source", type=Path, help="单份策略 JSON，默认打包全部九份")
    cli.add_argument("--base", type=Path, help="可选的底图包目录。默认直接从源图构建")
    cli.add_argument("--out", type=Path, required=True, help="输出目录，不能与原始包目录相同")
    cli.add_argument("--assets", type=Path, help="单份策略的 resources.json、element.png、effect.wav 所在目录")
    cli.add_argument("--modules", action="store_true", help="为九个官方 ID 加入实机和网页模块")
    args = cli.parse_args()
    if args.assets is not None and (not args.source or not args.assets.is_dir()):
        cli.error("请为 --assets 指定现有目录，并用 --source 选择一份策略")
    if args.base and args.out.resolve() == args.base.resolve():
        cli.error("请保留原始包，另选输出目录")
    args.out.mkdir(exist_ok=True, parents=True)
    files = [args.source] if args.source else [ROOT / "themes/native" / (n + ".json") for n in bp.IDS]
    for path in files:
        row = json.loads(path.read_text("utf8"))
        name = row["manifest"]["renderer"]
        if name not in bp.IDS:
            cli.error("渲染器不存在")
        blob = build(row, args.base / (name + ".zip") if args.base else None, assets=args.assets, modules=args.modules)
        dest = args.out / (path.stem + ".zip")
        dest.write_bytes(blob)
        print(dest.name, len(blob), "B")


if __name__ == "__main__":
    main()
