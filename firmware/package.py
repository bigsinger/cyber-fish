"""从已有的构建输出创建指定平台固件压缩包。不枚举串口、读取私有备份或连接设备。"""
import argparse
import hashlib
from io import BytesIO
from pathlib import Path
import struct
import sys
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

OUT=Path(__file__).resolve().parent
ROOT=OUT.parent
sys.path[:0]=[str(ROOT/"ports/esp8266/tools"),str(ROOT/"ports/esp32-c3/tools"),str(ROOT/"engine/tools")]
from build_8266 import validate
from build import validate_app, unpack_themes

def digest(b):
    return hashlib.sha256(b).hexdigest()

def manifest(entries):
    return "".join(digest(v)+"  "+k+"\n" for k,v in sorted(entries.items())).encode("utf-8")

def package(kind,mode,work):
    record=(work/".cyber-fish-work").read_text().strip()
    expected={"esp8266":"8266-","esp32-c3":"c3-","esp32-s3":""}[kind]+mode
    if kind=="esp32-s3" and record in (expected+"-xiaozhi-154",expected+"-speaker-xiaozhi-154"):
        mode=expected=record
    if record!=expected:
        raise ValueError(f"目录标记 {record} 与目标 {expected} 不符")
    # 只接受明确的构建文件。不会递归打包整个工作目录。
    obj=work/".pio/build/aquarium"
    app=(obj/"firmware.bin").read_bytes()
    if kind=="esp32-s3" and (b"XiaoZhi 1.54 ST7789" in app)!=mode.endswith("-xiaozhi-154"):
        raise ValueError("固件的屏幕接法与工作目录不一致，请重新编译")
    if kind=="esp32-s3" and (b"speaker-v1" in app)!=mode.endswith("-speaker-xiaozhi-154"):
        raise ValueError("扬声器扩展与工作目录不一致，请重新编译")
    if kind=="esp8266":
        validate(app)
        contents={"aquarium-0x000000.bin":app}
        guide=ROOT/"ports/esp8266/使用说明.html"
    else:
        c3=kind=="esp32-c3"
        chip=5 if c3 else 9
        length=0x3b0000 if c3 else 0x7f0000
        validate_app(app,chip,length)
        boot=(obj/"bootloader.bin").read_bytes()
        validate_app(boot,chip,0x8000)
        part=(obj/"partitions.bin").read_bytes()
        token=struct.pack("<HBBII",0x50aa,0,0,0x10000,length)
        if not any(part[i:].startswith(token) for i in range(0,len(part),32)):
            raise ValueError("应用分区不匹配")
        contents={"bootloader-0x000000.bin":boot,"partitions-0x008000.bin":part,"app-0x010000.bin":app}
        if c3:
            guide=ROOT/"ports/esp32-c3/使用说明.html"
        else:
            guide=ROOT/"engine/docs/赛博鱼缸使用说明.html"
            from build import theme_archive,validate_partitions
            validate_partitions(part)
            art=(work/"art/themes.bin").read_bytes()
            blob=theme_archive(art)
            if len(art)!=2073600 or unpack_themes(blob)!=art:
                raise ValueError("S3 主题校验失败")
            contents["themes-0x800000.bin"]=blob
            from boxpack import package as pack_box
            box=(work/"art/box.bin").read_bytes()
            if pack_box(work/"art/box.z")!=box:
                raise ValueError("多玩法美术包校验失败")
            contents["box-0xb00000.bin"]=box
            from bundlepack import checked_parts
            contents.update(checked_parts(work,app,blob,box))
    contents["使用说明.html"]=guide.read_bytes()
    contents["SHA256SUMS"]=manifest(contents)
    buf=BytesIO()
    with ZipFile(buf,"w") as z:
        for k,v in contents.items():
            z.writestr(ZipInfo(k),v,compress_type=ZIP_DEFLATED,compresslevel=9)
    output=OUT/f"{kind}-{mode}.zip"
    if output.is_symlink():
        raise ValueError("拒绝覆盖链接")
    output.write_bytes(buf.getvalue())
    with ZipFile(output) as z:
        if {k:z.read(k) for k in z.namelist()}!=contents:
            raise ValueError("发布包读回失败")
    print(f"{output.name}  应用 {len(app)} B  ZIP {len(buf.getvalue())} B",flush=True)


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("board",choices=["esp8266","esp32-c3","esp32-s3"])
    p.add_argument("--work",required=True,type=Path,help="该板的构建目录。S3 指向单版本，另两种指向包含两档的父目录")
    p.add_argument("--art",choices=["local","public"],default="local")
    p.add_argument("--box",action="store_true",help="打包 ESP32-C3 六玩法基础版和九玩法扩展版")
    a=p.parse_args()
    if a.box and a.board!="esp32-c3":
        p.error("--box 仅用于 C3")
    if a.box:
        for suffix in ("box-base","box-extra"):
            key=a.art+"-"+suffix
            package(a.board,key,a.work/key)
    elif a.board=="esp32-s3":
        package(a.board,a.art,a.work)
    else:
        for suffix in ("base","extra"):
            key=a.art+"-"+suffix
            package(a.board,key,a.work/key)
    (OUT/"SHA256SUMS").write_bytes(manifest({p.name:p.read_bytes() for p in OUT.glob("esp*.zip")}))
