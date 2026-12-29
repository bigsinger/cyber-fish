"""从独立构建目录按需生成或核对含固定图集的鱼缸归档。"""
import argparse
from io import BytesIO
import hashlib
import json
from pathlib import Path
from zipfile import ZipFile, ZipInfo, ZIP_STORED

from build_bank import bank, bundlepack

ROOT = Path(__file__).resolve().parents[2]


def make(resources):
    meta, policy = bundlepack.official_policy(0)
    inner = bundlepack.build(meta, [], {"policy.bin": policy}, modules=True)
    if inner != (ROOT/"packages/themes/aquarium.zip").read_bytes():
        raise ValueError("先用 native_pack.py --modules 更新策略运行包")
    catalog = json.loads((ROOT/"packages/catalog.json").read_bytes())
    layouts = [catalog["layout"], catalog["audio"]["layout"]]
    plan, parts = bank.read(resources)
    if plan["layout"] not in layouts:
        raise ValueError("基础美术版本与当前引擎不匹配")
    src = parts["aquarium"]
    if src["play.zip"] != inner:
        raise ValueError("构建目录中的鱼缸运行包与当前发行包不一致，请重新准备资源")
    out = BytesIO()
    with ZipFile(out,"w",ZIP_STORED,allowZip64=False) as z:
        meta = json.loads(bank.encode(bank.meta(plan, "aquarium")))
        meta["layouts"] = layouts
        meta["playSha256"] = hashlib.sha256(inner).hexdigest()
        z.writestr(ZipInfo("resource.json"),json.dumps(meta,separators=(",",":")).encode())
        z.writestr(ZipInfo("play.zip"),inner)
        for key in sorted(set(src)-{"play.zip"}):
            z.writestr(ZipInfo(key),src[key])
    data=out.getvalue()
    if len(data)>bundlepack.MAX_SIZE:
        raise ValueError("完整包超出 1 MiB")
    return data


if __name__=="__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--resources",type=Path,required=True,help="build_bank.py 生成的 resources 目录")
    cli.add_argument("--out",type=Path,required=True,help="输出或待核对的完整鱼缸 ZIP 路径")
    cli.add_argument("--check",action="store_true",help="只核对已有归档，不写入")
    args=cli.parse_args()
    if args.resources.resolve() in args.out.resolve().parents:
        cli.error("请将完整鱼缸 ZIP 存到 resources 以外，避免覆盖源包")
    data=make(args.resources)
    if args.check:
        if data!=args.out.read_bytes():
            raise ValueError("鱼缸完整包与当前源码不一致")
    else:
        args.out.parent.mkdir(exist_ok=True,parents=True)
        args.out.write_bytes(data)
    print(args.out,len(data),"B")
