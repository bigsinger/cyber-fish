"""CBR1 离线打包工具。不会连接设备。支持仅从资源包重新生成数据镜像。"""
import argparse
import hashlib
from io import BytesIO
from pathlib import Path
import struct
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

import build_bank as s3

LUA_LICENSE = "LICENSE-Lua.txt"
VOICE_LICENSES = {
    "LICENSE-ESP-SR.txt": "wakenet9/LICENSE",
    "LICENSE-Apache-2.0.txt": "wakenet9/APACHE-2.0.txt",
}


def voice_notices(app):
    """旧扬声器包只有本地音效，需同时确认扬声器和语音路由。"""
    if b"speaker-v1" not in app or b"/asr" not in app:
        return ()
    if b"xiaole_20220719" in app:
        raise ValueError("旧应用仍含本地合成音库，请重新构建后打包")
    return tuple(VOICE_LICENSES)


def voice_notice_bytes(name):
    root = s3.ROOT / "third_party"
    return (root / VOICE_LICENSES[name]).read_bytes()


def include_lua_license(files):
    """新发行物附带 Lua 许可，已有同名文件时也必须与随源码提供的原文相同。"""
    notice = (s3.ROOT / "third_party/lua/LICENSE").read_bytes()
    if not notice or files.setdefault(LUA_LICENSE, notice) != notice:
        raise ValueError("Lua 许可文件不一致")


def include_licenses(files):
    """只给实际使用相应组件的固件附许可，许可文件不写入闪存。"""
    include_lua_license(files)
    notices = voice_notices(files["app-0x010000.bin"])
    unexpected = set(VOICE_LICENSES) - set(notices)
    if unexpected.intersection(files):
        raise ValueError("引擎与语音组件许可不匹配")
    for name in notices:
        notice = voice_notice_bytes(name)
        if not notice or files.setdefault(name, notice) != notice:
            raise ValueError(f"语音组件许可文件不一致 {name}")


def validate_partitions(raw, offline=False):
    rows=[
        (1,2,0x9000,0x6000,b"nvs"),(1,1,0xf000,0x1000,b"phy_init"),
        (0,0,0x10000,s3.MAXAPP,b"factory"),(1,0x43,s3.START,s3.CAPACITY,b"resources"),
        (1,0x41,0x800000,0x200000,b"themes"),(1,0x40,0xa00000,0x40000,b"fishnotes"),
        (1,0x42,0xb00000,0x500000,b"boxart")]
    if offline:
        rows[2:3]=[(0,0,0x10000,0x1D0000,b"factory"),(1,0x44,0x1E0000,0x220000,b"mnmodel")]
    records=b"".join(struct.pack("<HBBII16sI",0x50aa,*r,0) for r in rows)
    check=b"\xeb\xeb"+b"\xff"*14+hashlib.md5(records).digest()
    if raw!=(records+check).ljust(3072,b"\xff"):
        raise ValueError("需要 S3 16 MiB CBR1 分区表")


def write_new(directory,files):
    directory=Path(directory)
    if directory.is_symlink():
        raise ValueError("请选择独立输出目录")
    directory.mkdir(parents=True,exist_ok=True)
    for name in files:
        p=directory/name
        if p.is_symlink() or (p.exists() and (not p.is_file() or p.read_bytes()!=files[name])):
            raise ValueError(f"已有同名文件且内容不同，请使用新输出目录 {p}")
    for name,data in files.items():
        p=directory/name
        if not p.exists():
            with p.open("xb") as f:
                f.write(data)


def export(work,output):
    """交付完整的出厂包。分区和资源必须来自同一构建。"""
    work=Path(work)
    obj=work/".pio/build/aquarium"
    boot=(obj/"bootloader.bin").read_bytes()
    part=(obj/"partitions.bin").read_bytes()
    app=(obj/"firmware.bin").read_bytes()
    s3.build.validate_app(boot,maximum=0x8000)
    offline=b"/asr-model" in app
    validate_partitions(part,offline)
    s3.build.validate_app(app,maximum=0x1D0000 if offline else s3.MAXAPP)
    if b"CyberBox4Api:" in app:
        import servicebank, check_xip
        check_xip.check(work/"plugins/symbols.elf")
        ident=servicebank.build_id(app)
        if servicebank.TTS_MARKER not in app or ident==bytes(range(128,160)) or ident!=(work/"plugins/engine.id").read_bytes():
            raise ValueError("插件拆分或引擎绑定未完成，不能发行")
    plan,_=s3.bank.read(work/"resources")
    if (b"XiaoZhi 1.54 ST7789" in app)!=(plan["target"]!="s3-external") or (
            b"speaker-v1" in app)!=(plan["target"]=="s3-speaker"):
        raise ValueError("S3 屏幕或扬声器类型不符")
    if (("CBR1-"+plan["layout"]).encode() not in app or b"CBP2-S3" not in app
            or b"CBR1: install matching resources.bin" not in app):
        raise ValueError("应用与固定资源版本不匹配")
    data=s3.assemble(work/"resources",app=app)
    official=s3.bundlepack.official(modules="basePlays" in plan)
    for clip,check in zip(("bundles-a-0x860000.bin","bundles-b-0xba0000.bin"),
                          s3.bundlepack.seed_data(official)):
        if data.get(clip,b"")!=check:
            raise ValueError("玩法库与本机源码不一致")
    for key,filename in zip(("resources-0x400000","themes-0x800000","box-0xb00000",
                             "bundles-a-0x860000","bundles-b-0xba0000"),
                            ("resources.bin","themes.cfz","box.bin","bundles-a.bin","bundles-b.bin")):
        if data.get(key+".bin",b"")!=(work/"art"/filename).read_bytes():
            raise ValueError("构建素材与发行包不一致 "+key)
    files={"bootloader-0x000000.bin":boot,"partitions-0x008000.bin":part,"app-0x010000.bin":app,**data}
    include_licenses(files)
    files["使用说明.html"]=(s3.ROOT.parent/"docs/赛博鱼缸使用说明.html").read_bytes()
    files["先读我.html"]=("""<!doctype html><html lang="zh-CN"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>赛博盒子 · CBR1 开发版</title><style>body{max-width:42em;margin:3em auto;padding:0 1em;
font:17px/1.8 system-ui;color:#133449}strong{color:#a43722}code{background:#edf5f5}</style>
<h1>赛博盒子 · CBR1 开发版</h1>
<p>仅适用于 ESP32-S3 16 MiB 和 8 MiB PSRAM。目标 <code>"""+plan["target"]+
        "</code>，布局 <code>"+plan["layout"]+"""</code>。请先核对机型及布局。实机验证范围见<a href="https://github.com/bigsinger/cyber-fish/tree/main/packages/firmware">发行说明</a>。</p>
<p><strong>请勿直接套用稳定版的刷机步骤。</strong>首次空板初始化共 """+str(len(data)+3)+""" 个 BIN，逐个使用文件名中的地址。
禁止全片擦除或将文件间的空洞补齐后覆盖写入。不可额外写入 0xE000。</p>
<p>已有 2.0 设备先备份。分区表、应用、固定资源、基础图集必须配套。
bundles 文件只供空板初始化，写入会覆盖已安装玩法、回滚记录与点缀。
仅有旧分区表或旧应用时不能单独更新 resources。保留稳定版整套镜像以便恢复。</p>
<p><a href="使用说明.html#bank">查看控制台说明</a> ·
<a href="https://github.com/bigsinger/cyber-fish/blob/main/engine/README.md">查看布局与版本限制</a></p>
<p><a href="LICENSE-Lua.txt">Lua MIT 许可</a>仅供随包查阅，无需写入设备。</p>
</html>\n""").encode()
    if voice_notices(app):
        links = " · ".join(f'<a href="{name}">{name}</a>' for name in voice_notices(app))
        files["先读我.html"] = files["先读我.html"].replace(
            b"</html>", f"<p>语音组件许可仅供随包查阅，无需写入设备。<br>{links}</p></html>".encode())
    dst=BytesIO()
    with ZipFile(dst,"w") as z:
        for name,payload in files.items():
            z.writestr(ZipInfo(name),payload,compress_type=ZIP_DEFLATED,compresslevel=9)
    raw=dst.getvalue()
    with ZipFile(BytesIO(raw)) as z:
        if z.namelist()!=list(files) or any(z.read(k)!=v for k,v in files.items()):
            raise ValueError("输出包校验失败")
    name="esp32-"+plan["target"].replace("s3-","s3-bank-")+".zip"
    write_new(output,{name:raw})
    print(name,plan["layout"],"应用",len(app),"B，",len(data)+3,"段合计",len(boot)+len(part)+len(app)+sum(map(len,data.values())),"B")
    return raw


def main():
    cli=argparse.ArgumentParser(description=__doc__)
    group=cli.add_mutually_exclusive_group(required=True)
    group.add_argument("--work",type=Path,help="已编译的 S3 构建目录，生成出厂固件 ZIP")
    group.add_argument("--relink",type=Path,help="含 plan.json 的十包目录，只生成数据镜像")
    cli.add_argument("--install",nargs="+",choices=s3.bank.IDS,help="仅筛选空板预装的运行包，默认全部")
    cli.add_argument("--out",type=Path,required=True,help="空输出目录")
    args=cli.parse_args()
    if args.work:
        if args.install:
            cli.error("--install 只适用于 --relink")
        export(args.work,args.out)
    else:
        data=s3.assemble(args.relink,args.install)
        write_new(args.out,data)
        for name,payload in data.items():
            print(name,len(payload),"B")


if __name__=="__main__":
    main()
