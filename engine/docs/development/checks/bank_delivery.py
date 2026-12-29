"""离线验证仓库中的十个 CBR1 包与小智 S3 开发版的八段 BIN。无需构建环境或设备。"""
import json
import os
from pathlib import Path
from zipfile import ZipFile
import struct
import sys

ENGINE=Path(__file__).resolve().parents[3]
ROOT=ENGINE.parent
sys.path.insert(0,str(ENGINE/"tools"))
import bank_release as release
import build_bank as target


def check(value,title):
    if not value:
        raise ValueError(title)


def verify():
    folder=Path(os.getenv("CYBERBOX_BANK_RESOURCES", ROOT/"assets/bundles"))
    firmware=Path(os.getenv("CYBERBOX_SPEAKER_ZIP", ROOT/"firmware/engine/esp32-s3-bank-speaker.zip"))
    check(release.sums({firmware.name:firmware.read_bytes()})==firmware.with_suffix(".zip.sha256").read_bytes(),
          "固件校验失败")
    names=[n+".zip" for n in target.bank.OWNERS]+["plan.json"]
    check(release.sums({k:(folder/k).read_bytes() for k in names})==(folder/"SHA256SUMS").read_bytes(),
          "十包清单不一致")
    release_dir=Path(os.getenv("CYBERBOX_TEST_PACKAGES", ROOT/"packages"))
    published={f.name:f.read_bytes() for f in release_dir.glob("*.zip")}
    published["catalog.json"]=(release_dir/"catalog.json").read_bytes()
    check(release.sums(published)==(release_dir/"SHA256SUMS").read_bytes(),"发行包清单不一致")
    plan,parts=target.bank.read(folder)
    check(plan["target"]=="s3-speaker","非扬声器版")
    modules="basePlays" in plan
    check(json.loads(published["catalog.json"]).get("playABI")== (1 if modules else None),
          "发行清单与独立玩法模块不一致")
    official=target.bundlepack.official(modules=modules)
    count=0
    for owner,entries in parts.items():
        for path,raw in entries.items():
            if path.endswith(".phr"):
                lines=entries[path[:-4]+".txt"].decode().splitlines()
                check(struct.unpack_from("<H",raw)[0]==68*len(lines),"语录数量不符")
                for i,line in enumerate(lines):
                    start=68*i+struct.unpack_from("<H",raw,68*i)[0]
                    value=raw[start:raw.index(0,start)].decode().replace("\n","\\n")
                    check(value==line,path+" 语录文本与板端内容不同")
                count+=len(lines)
        if owner!="common":
            check(entries["play.zip"]==published[owner+".zip"]==official[owner],
                  owner+" 与独立运行包不一致")
    with ZipFile(firmware) as z:
        check(len(set(z.namelist()))==len(z.namelist()),"固件 ZIP 重名")
        files={k:z.read(k) for k in z.namelist()}
    manifest=files.pop("SHA256SUMS")
    check(manifest==release.sums(files),"固件内部校验失败")
    check(b'id="bank"' in files["使用说明.html"],"缺少使用说明")
    data=target.assemble(folder,app=files["app-0x010000.bin"])
    for k,raw in data.items():
        check(files[k]==raw,k+" 重组不一致")
    release.validate_partitions(files["partitions-0x008000.bin"])
    app=files["app-0x010000.bin"]
    target.build.validate_app(app,maximum=target.MAXAPP)
    target.build.validate_app(files["bootloader-0x000000.bin"],maximum=0x8000)
    check(("CBR1-"+plan["layout"]).encode() in app and b"speaker-v1" in app and
          b"XiaoZhi 1.54 ST7789" in app,"版本或机型不匹配")
    intervals=sorted((int(k[:-4].split("-")[-1],16),len(raw)) for k,raw in files.items() if k.endswith(".bin"))
    check(len(intervals)==8,"空板发行包需要八段")
    stop=0
    for (start,length),limit in zip(intervals,[0x8000,0x9000,0x400000,0x800000,0x860000,0xa00000,0xba0000,0xd00000]):
        check(start>=stop and start%4096==0 and length>0,"段地址不合法")
        stop=start+((length+4095)//4096)*4096
        check(stop<=limit,"扇区重叠或侵占用户数据")
    print("PASS",plan["layout"],"语录",count,"条，十包复原五段，运行包一致，八段共",
          sum(n for _,n in intervals),"B")


if __name__=="__main__":
    verify()
