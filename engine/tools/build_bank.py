"""独立的 S3 通用资源构建。输出到仓库外的新目录，无串口或在线安装操作。"""
import argparse
import hashlib
from functools import lru_cache
from pathlib import Path
import re
import sys
import zlib

import build
import bundlepack
from extract_resources import extract
import split_art

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
import resourcebank as bank

START=0x400000
CAPACITY=0x400000
MAXAPP=START-0x10000
LABEL="resources"
VARIANTS=("speaker","xiaozhi","external")
assert bank.IDS==bundlepack.IDS
archive=lru_cache(maxsize=1)(build.theme_archive)


def partition_table(work):
    """仅从原应用区末尾划出只读区，保留其余地址。"""
    ini=work/"platformio.ini"
    text=ini.read_text("utf8")
    if text.count("8323072")!=1 or text.count("-DCYBERBOX_S3=1")!=1:
        raise ValueError("S3 构建参数已变化")
    text=text.replace("8323072",str(MAXAPP)).replace("-DCYBERBOX_S3=1","-DCYBERBOX_S3=1\n    -DCYBER_S3_BANK=1")
    ini.write_bytes(text.encode())
    csv=work/"partitions.csv"
    data=csv.read_text("utf8")
    old="factory, app, factory, 0x10000, 0x7f0000,"
    if data.count(old)!=1:
        raise ValueError("请核对 S3 分区")
    csv.write_bytes(data.replace(old,"factory, app, factory, 0x10000, 0x3f0000,\n"
                                  "resources, data, 0x43, 0x400000, 0x400000,").encode())


@lru_cache(maxsize=2)
def _world_tiles(mode):
    # CBR1 的兼容布局仍使用初版图块。量化只改变 CBP2，基础记录不能取自压缩后的图。
    original=tuple(bundlepack.image(ROOT/"art/worlds"/f"{i:02d}.webp",240)
                   for i in bundlepack.IMAGES[mode])
    return original,tuple(bundlepack.official_tiles(mode,original))


def check_play(mode,data,modules=False,app=None):
    # 链接出厂运行包时只接受规范化的官方目录。自定义包走控制台导入。
    from io import BytesIO
    from zipfile import ZipFile, ZIP_STORED
    if not 100<=len(data)<=bundlepack.MAX_SIZE:
        raise ValueError("运行包大小异常")
    with ZipFile(BytesIO(data)) as z:
        # 3.4 空板套件的 API 2 只有模块。旧套件重新链接时仍按其原始清单逐字节比较。
        extra=list(bundlepack.module_names(mode)) if modules else []
        if modules and "policy.bin" in z.namelist():
            extra.insert(0,"policy.bin")
        if any(f.file_size>len(data) or f.compress_type!=ZIP_STORED for f in z.infolist()):
            raise ValueError("运行包目录不匹配")
        scenes=bundlepack.read_tiles(z,mode)
        names=["manifest.json"]+([bundlepack.SCENE_MASK] if None in scenes else [])
        names+=[f"scenes/{i}.rgbz" for i,t in enumerate(scenes) if t is not None]
        if z.namelist()!=names+extra:
            raise ValueError("运行包目录不匹配")
        payload={k:z.read(k) for k in extra}
    for scene in scenes:
        if scene is not None:
            split_art._inflate(scene,240*240*2)
    base=bundlepack.manifest(mode)
    meta=base
    if "policy.bin" in payload:
        meta,policy=bundlepack.official_policy(mode)
        if payload["policy.bin"]!=policy:
            raise ValueError(bank.IDS[mode]+" 出厂策略与源码不一致")
    if bundlepack.build(meta,scenes,payload)!=data:
        raise ValueError("运行包与当前原生玩法不一致")
    # 模块更新不改 CBR1 layout。空板组合仍须匹配这次构建编入应用的官方摘要。
    if extra and app is not None and hashlib.sha256(payload["play.bin"]).digest() not in app:
        raise ValueError(bank.IDS[mode]+" 运行包不是该引擎配套的出厂模块")
    if modules and bank.IDS[mode] in bundlepack.SCENE_SLOTS:
        original,expected=_world_tiles(mode)
        if None not in scenes:
            # 兼容 3.4 全图包，以及同布局的全图量化包。
            expected=original if tuple(scenes)==original else tuple(bundlepack.compact(t) for t in original)
        if tuple(scenes)!=expected:
            raise ValueError(bank.IDS[mode]+" 大底图与出厂源图不匹配")
        scenes=original
    return bundlepack.build(base,scenes) if extra else data


def assemble(folder,install=None,*,app=None):
    """从十个包生成只读区、两个基础图集和两段出厂目录。热安装使用 play.zip。"""
    plan,parts=bank.read(folder)
    if (plan["target"] not in ("s3-"+v for v in VARIANTS) or plan["partition"]!=LABEL or
            plan["capacity"]!=CAPACITY or tuple(plan["themes"])!=bank.IDS or
            set(plan["required"])!=set(bank.IDS)):
        raise ValueError("资源与 S3 布局不匹配")
    mapped=bank.image(plan,parts)
    box,fish=split_art.restore(parts)
    if len(box)>0xa0000 or len(fish)>0x60000:
        raise ValueError("基础图集越过玩法区")
    active={name:parts[name]["play.zip"] for name in bank.IDS}
    bases=plan.get("basePlays",{})
    if bases and set(bases) not in (set(bank.IDS[1:]),set(bank.IDS)):
        raise ValueError("独立玩法基础包数量不符")
    for mode,name in enumerate(bank.IDS):
        plain=check_play(mode,active[name],modules=name in bases,app=app)
        if name in bases and bank.file_record(name,"play.zip",plain)!=bases[name]:
            raise ValueError(name+" 运行包基础内容与原版不一致")
    a,b=bundlepack.seed_data(active,install)
    result={"resources-0x400000.bin":mapped, "themes-0x800000.bin":fish,
            "box-0xb00000.bin":box,"bundles-a-0x860000.bin":a,"bundles-b-0xba0000.bin":b}
    return {key:data for key,data in result.items() if data}


def configure(work,variant,themes,art):
    """在网页和图集生成后将构建副本的数组换成运行时绑定。"""
    if variant not in VARIANTS:
        raise ValueError("未知板型")
    ini=work/"platformio.ini"
    flags=["CYBER_PLAY_ABI","CYBER_FISH_ABI"]
    if variant!="external":
        flags.append("CYBERBOX_XIAOZHI_154")
    if variant=="speaker":
        flags.append("CYBERBOX_SPEAKER")
    text=ini.read_text("utf8")
    ini.write_bytes(text.replace("-DCYBERBOX_S3=1","-DCYBERBOX_S3=1"+"".join(
        "\n    -D"+k+"=1" for k in flags if "-D"+k+"=1" not in text)).encode())
    partition_table(work)
    # 沿用原版图号和像素。删除经审计的闲置槽，保留存档、9 玩法和所有兜底图。
    box=split_art.compact((work/"art/box.bin").read_bytes())
    version=work/"src/boxversion.h"
    value=f"#define BOX_CRC 0x{zlib.crc32(box[16:]):08x}u"
    data,n=re.subn(r"#define BOX_CRC 0x[0-9a-f]+u",value,version.read_text("utf8"))
    if n!=1:
        raise ValueError("未找到唯一的 CBX1 编译标识")
    version.write_bytes(data.encode())
    extra=split_art.split(box,themes,art)
    bases={}
    for mode,name in enumerate(bank.IDS):
        data=(work/"bundles"/(name+".zip")).read_bytes()
        extra[name]["play.zip"]=data
        bases[name]=check_play(mode,data,modules=True)
    files=extract(work,extra)
    plan=bank.build(work,"s3-"+variant,files,CAPACITY,LABEL,extra=extra,required=bank.IDS,base_plays=bases)
    linked=assemble(work/"resources")
    checks=[(box,"box-0xb00000.bin"),(art,"themes-0x800000.bin"),
            ((work/"art/bundles-a.bin").read_bytes(),"bundles-a-0x860000.bin"),
            ((work/"art/bundles-b.bin").read_bytes(),"bundles-b-0xba0000.bin"),
            ((work/"art/resources.bin").read_bytes(),"resources-0x400000.bin")]
    if any(data!=linked.get(file,b"") for data,file in checks):
        raise ValueError("重组结果与输入不一致")
    (work/"art/box.bin").write_bytes(box)
    (work/"art/themes.cfz").write_bytes(art)
    print("CBR1",plan["layout"],"映射项",len(bank.mapped(plan)),"资源字节",len(linked["resources-0x400000.bin"]))
    return plan


def prepare(work,variant,local):
    mode="local" if local else "public"
    mode+={"external":"","speaker":"-speaker-xiaozhi-154","xiaozhi":"-xiaozhi-154"}[variant]
    path=Path(work).expanduser().resolve()
    if ROOT.parent==path or ROOT.parent in path.parents:
        raise ValueError("请在整个仓库以外构建")
    work=build.workspace(path,mode)
    for path in ("resources","art/themes.cfz","release","src/resource_bindings.h","src/resource_bank.h","src/resource_map.h"):
        f=work/path
        if f.is_symlink() or work not in f.resolve().parents:
            raise ValueError(f"工作目录中不应包含外部链接 {path}")
    themes=build.prepare(work,local,variant=="speaker",modules=True)
    configure(work,variant,themes,archive(themes))
    return work


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--work",required=True,type=Path)
    p.add_argument("--variant",choices=VARIANTS,default="speaker")
    p.add_argument("--local-art",action="store_true")
    p.add_argument("--prepare-only",action="store_true")
    p.add_argument("--jobs",type=int,default=2,choices=range(1,9))
    args=p.parse_args()
    # prepare 本身需要一次 Zopfli 压缩，资源链接直接复用同一个结果。
    build.theme_archive=archive
    work=prepare(args.work,args.variant,args.local_art)
    if args.prepare_only:
        return
    build.python("-m","platformio","run","-d",work,"-j",args.jobs,cwd=work)
    from bank_release import export
    raw=export(work,work/"release")
    from pack import publish
    publish(raw,work/"resources",work/"packages")


if __name__=="__main__":
    main()
