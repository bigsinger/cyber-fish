"""离线重组小智 S3 扬声器套件。设置 CYBERBOX_BANK_RESOURCES 可额外核对十个源包。"""
import json
import os
from pathlib import Path
import struct
import sys

ENGINE=Path(__file__).resolve().parents[2]
ROOT=ENGINE.parent
sys.path.insert(0,str(ENGINE/"tools"))
import bank_release as release
import build_bank as target
import pack


def check(value,title):
    if not value:
        raise ValueError(title)


def verify_sources(folder,files,official,modules,layout):
    plan,parts=target.bank.read(folder)
    check(plan["target"]=="s3-speaker" and plan["layout"]==layout,"源包与扬声器版布局不匹配")
    check(("basePlays" in plan)==modules,"发行清单与独立玩法模块不一致")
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
            check(entries["play.zip"]==official[owner],
                  owner+" 与独立运行包不一致")
    data=target.assemble(folder,app=files[pack.CORE[2]])
    check(data=={k:v for k,v in files.items() if k not in pack.CORE},"十个源包与发行资源不一致")
    print("PASS 语录",count,"条，十包复原",len(data),"段")


def verify():
    release_dir=Path(os.getenv("CYBERBOX_TEST_PACKAGES", ROOT/"packages"))
    firmware=Path(os.getenv("CYBERBOX_SPEAKER_ZIP", ROOT/"packages/firmware/esp32-s3-bank-speaker.zip"))
    catalog=json.loads((release_dir/"catalog.json").read_bytes())
    modules=catalog.get("playABI")==1
    official=target.bundlepack.official(modules=modules)
    for name,raw in official.items():
        check((release_dir/"themes"/(name+".zip")).read_bytes()==raw,name+" 运行包与源码不一致")
    # compose 验证所选包、机型、分区与应用。另核对扬声器组合未读取的无声引擎。
    if "engine-speaker.zip" in catalog["packages"]:
        check(pack.record((release_dir/"engine.zip").read_bytes())==catalog["packages"]["engine.zip"],
              "无声引擎与发行清单不一致")
    data,stats=pack.compose(release_dir,hardware="s3-speaker",audio=True)
    files=pack.unpack(firmware.read_bytes())
    check(b'id="bank"' in files["使用说明.html"],"缺少使用说明")
    release.include_lua_license(files)
    check({k:v for k,v in files.items() if k.endswith(".bin")}==data,"发行包重组与空板固件不一致")
    folder=os.getenv("CYBERBOX_BANK_RESOURCES")
    if folder:
        verify_sources(Path(folder),data,official,modules,stats["layout"])
    intervals=sorted((int(k[:-4].split("-")[-1],16),len(raw)) for k,raw in data.items())
    stop=0
    for (start,length),limit in zip(intervals,[0x8000,0x9000,0x400000,0x800000,0x860000,0xa00000,0xba0000,0xd00000]):
        check(start>=stop and start%4096==0 and length>0,"段地址不合法")
        stop=start+((length+4095)//4096)*4096
        check(stop<=limit,"扇区重叠或侵占用户数据")
    print("PASS",stats["layout"],"运行包一致，",len(intervals),"段共",
          sum(n for _,n in intervals),"B")


if __name__=="__main__":
    verify()
