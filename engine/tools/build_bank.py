"""赛博盒子统一构建入口。按硬件选择驱动、分区与资源预算。输出到仓库外的新目录，无串口或在线安装操作。"""
import argparse
import shutil
import importlib.util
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
        flags.extend(["CYBERBOX_SPEAKER","CYBERBOX_VOICE"])
    text=ini.read_text("utf8")
    if (work/"src/voice_zh.S").exists():
        # 旧工作区会留下自动生成的音库汇编。只排除构建输入，不删除用户文件。
        text=text.replace("[env:aquarium]", "[env:aquarium]\nbuild_src_filter = +<*> -<voice_zh.S>", 1)
    ini.write_bytes(text.replace("-DCYBERBOX_S3=1","-DCYBERBOX_S3=1"+"".join(
        "\n    -D"+k+"=1" for k in flags if "-D"+k+"=1" not in text)).encode())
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
    themes=build.prepare(work,local,variant=="speaker")
    configure(work,variant,themes,archive(themes))
    if variant=="speaker":
        # 原样嵌入 UTF-8 默认映射，只有带语音的固件才占用这部分空间。
        rules=(ROOT/"config/voice-commands.txt").read_text("utf-8-sig")
        if not 0<len(rules.encode())<=12288 or ')CBVR"' in rules or "\0" in rules:
            raise ValueError("语音映射表超出 12 KiB 或包含非法内容")
        (work/"src/voicecommands_default.h").write_bytes(
            ('static constexpr char voiceDefaults[]=R"CBVR('+rules+')CBVR";\n').encode())
        import voicewake, radio_net
        radio_net.prepare(work)
        shutil.copytree(ROOT/"third_party/radioaac",work/"radioaac",dirs_exist_ok=True,ignore=shutil.ignore_patterns("tests"))
        layout=work/"partitions.csv"
        original="factory, app, factory, 0x10000, 0x3f0000,"
        if original not in layout.read_text("utf8"):
            raise ValueError("无法识别 S3 应用区")
        layout.write_bytes(layout.read_text("utf8").replace(original,
            "factory, app, factory, 0x10000, 0x1d0000,\nmnmodel, data, 0x44, 0x1e0000, 0x220000,").encode())
        config=work/"platformio.ini"
        config.write_bytes(config.read_bytes().replace(b"maximum_size = 4128768",b"maximum_size = 1900544"))
        pinyin=(ROOT/"plugins/tts/zh.bin").read_bytes()
        if len(pinyin)!=41984:
            raise ValueError("拼音字表不完整")
        (work/"src/asr_dict.c").write_bytes(("#include <stdint.h>\nconst uint8_t asr_pinyin[41984] __attribute__((aligned(16)))={\n"+
            ",\n".join(",".join(map(str,pinyin[i:i+64])) for i in range(0,len(pinyin),64))+"};\n").encode())
        voicewake.prepare(work)
        shutil.copyfile(ROOT/"tools/linkservices.py", work/"linkservices.py")
        for plugin in ("radio","calendar","asr"):
            source=ROOT/"plugins"/plugin
            if source.is_dir():
                shutil.copytree(source,work/"src"/plugin,dirs_exist_ok=True,ignore=shutil.ignore_patterns("tests"))
        ini=work/"platformio.ini"
        ini.write_bytes(ini.read_bytes().replace(b"build_flags =",b"build_flags =\n    -Iradioaac\n    -Lradioaac\n    -lrecaac").replace(b"[env:aquarium]",b"[env:aquarium]\nextra_scripts = post:linkservices.py"))
    return work


# 目标名仅代表硬件、屏幕接线与扬声器。4 MiB 目标共享布局标识和资源内容。
PORTS={"esp32-c3":0x200000,"esp8266":0x0d0000}
HARDWARE=tuple("s3-"+name for name in VARIANTS)+tuple(PORTS)
ART_BYTES=0x30000
PLAY_START,PLAY_BYTES=0x280000,0x50000
PLAY_LIMIT=((PLAY_BYTES//4096-2)//3)*4096


@lru_cache(maxsize=2)
def driver(hardware):
    if hardware not in PORTS:
        raise ValueError("请选择支持的硬件")
    path=ROOT.parent/"ports"/hardware/"verify.py"
    spec=importlib.util.spec_from_file_location("verify_"+hardware.replace("-","_"),path)
    module=importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def portable_assets(work,hardware,rows):
    """运行包按 S3 同一份策略和模块源码产生。固定图集不受策略、版本号变化影响。"""
    if not rows.startswith(b"FSR1"):
        raise ValueError("条带图集格式不匹配")
    meta,policy=bundlepack.official_policy(0)
    fish=bundlepack.build(meta,[],{"policy.bin":policy},modules=True)
    base=check_play(0,fish,modules=True)
    if len(fish)>PLAY_LIMIT:
        raise ValueError("鱼缸包将挤占回滚或事务空间")
    plan=bank.build(work,"portable",{"FISH_ROWS":("common","images/fish.fsr",rows)},
                    ART_BYTES,"boxres",themes=["aquarium"],required=["aquarium"],
                    extra={"aquarium":{"play.zip":fish}},base_plays={"aquarium":base})
    layout=work/"src/portablelayout.h"
    if layout.is_symlink() or layout.resolve()!=layout:
        raise ValueError("硬件布局文件不能为链接")
    layout.write_bytes(("#pragma once\nnamespace portableplay {\n"
        f"constexpr unsigned artStart={PORTS[hardware]},playStart={PLAY_START},playBytes={PLAY_BYTES};\n"
        "}\n").encode())
    return plan


def prepare_target(path,hardware,local):
    if hardware not in PORTS:
        build.theme_archive=archive
        return prepare(path,hardware[3:],local)
    work=build.workspace(path,("local-" if local else "public-")+hardware)
    from portable_build import prepare_port
    rows=prepare_port(work,local,ROOT.parent/"ports"/hardware)
    plan=portable_assets(work,hardware,rows)
    print(hardware,"CBR1",plan["layout"],"CBP2 单包上限",PLAY_LIMIT)
    return work


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--work",required=True,type=Path)
    p.add_argument("--hardware",choices=HARDWARE,default="s3-speaker",help="按实际芯片和接线选择目标")
    p.add_argument("--local-art",action="store_true")
    p.add_argument("--prepare-only",action="store_true",help="只准备资源和源码，不运行平台编译器")
    p.add_argument("--jobs",type=int,default=2,choices=range(1,9))
    args=p.parse_args()
    work=prepare_target(args.work,args.hardware,args.local_art)
    if args.prepare_only:
        return
    build.python("-m","platformio","run","-d",work,"-j",args.jobs,cwd=work)
    from pack import publish_build
    publish_build(work,args.hardware)


if __name__=="__main__":
    sys.modules["build_bank"]=sys.modules[__name__]
    main()
