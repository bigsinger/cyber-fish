"""CBR1 资源链接器。只按清单读取 ZIP 字节，不提取或执行包内文件。"""
import argparse
import hashlib
import json
import re
import struct
import zlib
from io import BytesIO
from pathlib import Path
from zipfile import ZipFile, ZipInfo, ZIP_STORED

HERE = Path(__file__).resolve().parent
IDS = ("aquarium", "fireworks", "farm", "pets", "grassland", "space", "market", "city", "faith")
OWNERS = ("common",) + IDS
LIMIT = 16 * 1024 * 1024


def encode(o):
    return (json.dumps(o, ensure_ascii=False, sort_keys=True, separators=(",", ":")) + "\n").encode()


def digest(b):
    return hashlib.sha256(b).hexdigest()


def safe(path):
    return (isinstance(path, str) and 0 < len(path.encode()) < 256 and
            all(ord(c)>=32 and ord(c)!=127 for c in path) and
            not any(x in path for x in ("\0", "\\", ":")) and
            not any(k in ("", ".", "..") for k in path.split("/")))


def valid_id(name):
    # 标识直接用于工作目录中的文件名。各目标可声明独立的渲染器清单和顺序。
    return (isinstance(name,str) and re.fullmatch("[a-z][a-z0-9_-]{0,30}",name)
            and not re.fullmatch("con|prn|aux|nul|com[0-9]|lpt[0-9]",name))


def file_record(owner, name, data, key=""):
    if not valid_id(owner) or not safe(name) or name == "resource.json":
        raise ValueError(f"资源路径无效 {owner}/{name}")
    if not isinstance(data, bytes) or not 0 < len(data) <= LIMIT:
        raise ValueError(f"资源数据无效 {name}")
    return dict(owner=owner, path=name, key=key, size=len(data), sha256=digest(data), crc=zlib.crc32(data))


def meta(plan, owner):
    return dict(format="CBR1", target=plan["target"], owner=owner, layout=plan["layout"],
                requires=[] if owner=="common" else ["common"])


def package(plan, owner, entries):
    # 两个固定的起始条目供控制台读取版本和已有的 CBP2 运行包。
    buf=BytesIO()
    with ZipFile(buf,"w",ZIP_STORED,allowZip64=False) as z:
        z.writestr(ZipInfo("resource.json"),encode(meta(plan,owner)))
        for path in sorted(entries,key=lambda p:(p!="play.zip",p)):
            z.writestr(ZipInfo(path),entries[path])
    return buf.getvalue()


def choose(plan, selected):
    if not 1<=len(plan["themes"])<=16:
        raise ValueError("此映射版本支持 1 至 16 个主题槽")
    for key in ("themes","required"):
        if (not isinstance(plan[key],list) or any(not valid_id(k) or k=="common" for k in plan[key])
                or len(set(plan[key]))!=len(plan[key])):
            raise ValueError("主题标识无效或重复")
    wanted=plan["themes"] if selected is None else list(selected)
    take=set(wanted)
    if not take or len(wanted)!=len(take) or take-set(plan["themes"]) or set(plan["required"])-take:
        raise ValueError("所选主题不存在或缺少当前机型的必要资源")
    return ["common"]+[s for s in plan["themes"] if s in take]


def layout_id(plan):
    # play.zip 位于 CBP2，不映射到 CBR1。模块可能变大，重新量化的底图也可能使包变小。
    # 只用基准记录计算固定区标识，新包的实际长度、CRC 和内容仍逐项核对。
    if "basePlays" not in plan:
        return digest(encode(plan))[:8]
    rows=plan["entries"].copy()
    bases=plan["basePlays"]
    if not isinstance(bases,dict) or not bases:
        raise ValueError("基础玩法目录无效")
    used=set()
    for i,item in enumerate(rows):
        owner=item["owner"]
        if item["path"]!="play.zip" or owner not in bases:
            continue
        base=bases[owner]
        if (item["key"] or owner not in plan["themes"] or not isinstance(base,dict)
                or set(base)!=set(item) or not 0<base["size"]<=LIMIT or not 0<item["size"]<=LIMIT
                or any(base[k]!=item[k] for k in ("owner","path","key"))):
            raise ValueError("只能沿用同一非映射玩法的基础记录")
        used.add(owner)
        rows[i]=base
        # 16 号底图只在可替换的 CBP2 包内。计算历史 CBR1 布局号时沿用首发
        # 底图的基准指纹，避免已装设备重刷完全相同的映射区。包校验仍使用实际内容。
        if owner=="faith" and base["sha256"]=="25dc481659e514b40948951fe1534d5f1aadbb023200a03c30568b55cf41147f":
            rows[i]=dict(base,size=822775,crc=2960227309,
                         sha256="4363d8fc5e559b76f76f6730f5efbb856e67b8bca4b7447b20e0f63d46cf6757")
    if used!=set(bases):
        raise ValueError("基础玩法缺少对应的运行包")
    legacy={k:v for k,v in plan.items() if k!="basePlays"}
    legacy["entries"]=rows
    return digest(encode(legacy))[:8]


def read(folder, selected=None):
    folder=Path(folder)
    if (folder/"plan.json").stat().st_size>LIMIT:
        raise ValueError("清单过大")
    plan=json.loads((folder/"plan.json").read_bytes())
    if (plan["format"]!="CBR1" or not 0 < plan["capacity"] <= LIMIT or
            len(plan["entries"])>4096):
        raise ValueError("资源清单规格无效")
    layout=plan.pop("layout")
    if layout!=layout_id(plan):
        raise ValueError("清单与布局标识不匹配")
    plan["layout"]=layout
    owners=choose(plan,selected)
    parts={}
    seen=set()
    keys=set()
    for r in plan["entries"]:
        path=(r["owner"],r["path"])
        if (r["owner"] not in ["common",*plan["themes"]] or not safe(path[1]) or
                path in seen or path[1]=="resource.json" or not 0<r["size"]<=LIMIT):
            raise ValueError("重复路径、归属或尺寸不合法")
        seen.add(path)
        if r["key"]:
            if not re.fullmatch("[A-Z][A-Z0-9_]*",r["key"]) or r["key"] in keys:
                raise ValueError("重复或无效的映射标识")
            keys.add(r["key"])
    if not keys:
        raise ValueError("缺少映射资源")
    for owner in owners:
        path=folder/(owner+".zip")
        check={r["path"]:r for r in plan["entries"] if r["owner"]==owner}
        if path.stat().st_size>LIMIT:
            raise ValueError("资源包过大")
        payload=parts[owner]={}
        with ZipFile(path) as z:
            names=z.namelist()
            if set(names)!=set(check)|{"resource.json"} or len(names)!=len(check)+1:
                raise ValueError(f"{owner} 条目缺失、重复或多余")
            for f in z.infolist():
                if f.orig_filename!=f.filename or not safe(f.filename) or f.compress_type!=ZIP_STORED or f.flag_bits&~0x800:
                    raise ValueError("资源包路径、编码或压缩方式不匹配")
                if f.filename=="resource.json":
                    if f.file_size>1024 or z.read(f)!=encode(meta(plan,owner)):
                        raise ValueError("资源与机型或布局不匹配")
                    continue
                r=check[f.filename]
                if f.file_size!=r["size"] or f.compress_size!=f.file_size:
                    raise ValueError(f"{owner} 资源长度有误")
                data=z.read(f)
                if file_record(owner,f.filename,data,r["key"])!=r:
                    raise ValueError(f"{owner} 资源校验失败 {f.filename}")
                payload[f.filename]=data
    return plan,parts


def mapped(plan):
    return [r for r in plan["entries"] if r["key"]]


def image(plan, parts):
    rows=mapped(plan)
    data=bytearray(32+len(rows)*8)
    for i,r in enumerate(rows):
        if r["owner"] not in parts:
            continue
        data.extend(bytes(-len(data)%16))
        struct.pack_into("<II",data,32+i*8,len(data),r["size"])
        data.extend(parts[r["owner"]][r["path"]])
    if len(data)>plan["capacity"]:
        raise ValueError(f"映射区需要 {len(data)} B，超过预算 {plan['capacity']} B")
    mask=sum(1<<i for i,name in enumerate(plan["themes"]) if name in parts)
    struct.pack_into("<4s6I",data,0,b"CBR1",1,int(plan["layout"],16),len(rows),mask,len(data),zlib.crc32(data[32:]))
    struct.pack_into("<I",data,28,zlib.crc32(data[:28]))
    return bytes(data)


def link(folder, selected=None):
    return image(*read(folder,selected))


def headers(work, plan):
    rows=mapped(plan)
    flags=lambda k:sum(1<<plan["themes"].index(s) for s in plan[k])
    text=["#pragma once","#include <stdint.h>","namespace resource_map {",
          f'constexpr char partitionName[]="{plan["partition"]}";',
          f'constexpr uint32_t layoutId=0x{plan["layout"]}u, capacity={plan["capacity"]}u;',
          f'constexpr char layoutTag[]="CBR1-{plan["layout"]}";',
          f'constexpr unsigned allowedModes={flags("themes")}, requiredModes={flags("required")};',
          "enum Id {",*[f'    {r["key"]},' for r in rows],"    fileCount","};",
          "struct Expected {uint32_t group,bytes,crc;};","constexpr Expected expected[]={"]
    for r in rows:
        group=0 if r["owner"]=="common" else 1<<plan["themes"].index(r["owner"])
        text.append(f'    {{{group},{r["size"]},0x{r["crc"]:08x}u}},')
    text+=["};","}",'#include "resource_bank.h"']
    (work/"src/resource_map.h").write_bytes(("\n".join(text)+"\n").encode())
    (work/"src/resource_bank.h").write_bytes((HERE/"resource_bank.h").read_bytes())


def build(work, target, files, capacity, partition, selected=None, *, extra=None, required=(), themes=IDS, base_plays=None):
    """files 为 {C++ 枚举名: (归属, 相对路径, 内容)}。extra 由目标适配层重组到其他分区。"""
    work=Path(work)
    if not re.fullmatch("[a-z][a-z0-9_]{0,14}",partition) or not files:
        raise ValueError("需要有效的资源分区名与映射条目")
    plan=dict(format="CBR1", target=target, partition=partition, capacity=capacity,
              themes=list(themes), required=list(required), entries=[])
    parts={s:{} for s in choose(plan,None)}
    def put(owner,path,content,key=""):
        item=file_record(owner,path,content,key)
        if owner not in parts or path in parts[owner]:
            raise ValueError(f"归属冲突 {owner}/{path}")
        parts[owner][path]=content
        plan["entries"].append(item)
    for key,record in sorted(files.items()):
        if not re.fullmatch("[A-Z][A-Z0-9_]*",key):
            raise ValueError("资源 ID 须为大写 ASCII 枚举名")
        put(*record,key=key)
    for owner,entries in sorted((extra or {}).items()):
        for name,data in sorted(entries.items()):
            put(owner,name,data)
    if base_plays:
        plan["basePlays"]={k:file_record(k,"play.zip",data) for k,data in base_plays.items()}
    plan["layout"]=layout_id(plan)
    dest=work/"resources"
    for d in (dest,work/"src",work/"art"):
        d.mkdir(exist_ok=True,parents=True)
    outputs=[dest/"plan.json",work/"art/resources.bin",work/"src/resource_map.h",work/"src/resource_bank.h"]
    outputs.extend(dest/(owner+".zip") for owner in parts)
    if any(p.is_symlink() or work.resolve() not in p.resolve().parents for p in outputs):
        raise ValueError("资源输出应位于独立构建目录")
    (dest/"plan.json").write_bytes(encode(plan))
    for owner,entries in parts.items():
        (dest/(owner+".zip")).write_bytes(package(plan,owner,entries))
    data=link(dest,selected)
    headers(work,plan)
    (work/"art/resources.bin").write_bytes(data)
    return plan


if __name__=="__main__":
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("folder",type=Path)
    ap.add_argument("--out",required=True,type=Path)
    ap.add_argument("--themes",nargs="+",help="按 plan.json 选取主题 ID，自动包含公共包")
    args=ap.parse_args()
    blob=link(args.folder,args.themes)
    with args.out.open("xb") as f:
        f.write(blob)
    print(f"{len(blob):,} B  {args.out}")
