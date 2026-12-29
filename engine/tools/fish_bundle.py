"""生成可直接在小智 3.4 上传的鱼缸完整包。固定图集在同布局设备上只保存一份。"""
import argparse
from io import BytesIO
import hashlib
import json
from pathlib import Path
from zipfile import ZipFile, ZipInfo, ZIP_STORED

import bundlepack
import native_pack

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "packages/full/aquarium.zip"


def make():
    row = json.loads((ROOT/"themes/native/aquarium.json").read_bytes())
    inner = native_pack.build(row, ROOT/"packages/aquarium.zip", modules=True)
    if inner != (ROOT/"packages/v3/aquarium.zip").read_bytes():
        raise ValueError("先用 native_pack.py --modules 更新策略运行包")
    catalog = json.loads((ROOT/"packages/catalog.json").read_bytes())
    layouts = [catalog["layout"], catalog["audio"]["layout"]]
    out = BytesIO()
    with ZipFile(ROOT/"assets/bundles/aquarium.zip") as src, ZipFile(out,"w",ZIP_STORED,allowZip64=False) as z:
        meta = json.loads(src.read("resource.json"))
        if meta["owner"]!="aquarium" or meta["layout"] not in layouts:
            raise ValueError("基础美术版本与当前引擎不匹配")
        meta["layouts"] = layouts
        meta["playSha256"] = hashlib.sha256(inner).hexdigest()
        z.writestr(ZipInfo("resource.json"),json.dumps(meta,separators=(",",":")).encode())
        z.writestr(ZipInfo("play.zip"),inner)
        for key in sorted(set(src.namelist())-{"resource.json","play.zip"}):
            z.writestr(ZipInfo(key),src.read(key))
    data=out.getvalue()
    if len(data)>bundlepack.MAX_SIZE:
        raise ValueError("完整包超出 1 MiB")
    return data


if __name__=="__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--check",action="store_true")
    cli.add_argument("--out",type=Path,default=OUTPUT)
    args=cli.parse_args()
    data=make()
    if args.check:
        if data!=args.out.read_bytes():
            raise ValueError("鱼缸完整包与当前源码不一致")
    else:
        args.out.parent.mkdir(exist_ok=True,parents=True)
        args.out.write_bytes(data)
        (args.out.parent/(args.out.name+".sha256")).write_bytes(
            (hashlib.sha256(data).hexdigest()+"  "+args.out.name+"\n").encode())
    print(args.out,len(data),"B")
