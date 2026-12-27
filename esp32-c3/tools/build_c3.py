"""在仓库外构建，不调用上传器或串口。默认使用公开素材。"""
import argparse
import gzip
import hashlib
import re
from io import BytesIO
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from PIL import Image
import zopfli.gzip

ROOT = Path(__file__).resolve().parents[1]
S3 = ROOT.parent / "esp32-s3"
VIEWER = S3 / "web/viewer"
sys.path[0:0] = [str(S3/"tools"), str(VIEWER)]
from build import validate_app, GENERATED
from compile_wasm import compile_viewer
import portable_art

APP_SIZE = 0x3B0000
EXTRAS = ("meadow.png", "garden.png", "abyss.png", "lagoon.png")


def write(path, data):
    if path.is_symlink():
        raise ValueError("输出文件不能为链接 " + str(path))
    path.write_bytes(data.encode("utf-8") if isinstance(data, str) else data)


def array(b):
    return "".join(",".join(map(str,b[i:i+64]))+",\n" for i in range(0,len(b),64))


def clock_only_page(page):
    # 保留时间、日期、天气禁用提示及三项组件的固定编号。只处理基础版的构建副本。
    for begin, end in [
        ('<div id="weatherOptions"', '<div class="widgetRow">'),
        ('function weatherMessage(', 'function paintWidgets('),
        (' fold.hidden=!widgetOn(1)', '\n}\nwidgetRows.forEach('),
        ('async function savePlace(', "all('[data-tab]').forEach("),
    ]:
        if page.count(begin) != 1:
            raise ValueError("请核对共享控制台的天气模块边界 " + begin)
        start = page.index(begin)
        page = page[:start] + page[page.index(end, start):]
    page = page.replace('let placeTask=0;\n', '')
    page = re.sub(r'<button id="weatherFold"[^>]*></button>', '', page)
    page = page.replace("const w=S.weather,fold=$('weatherFold'),available=", "const available=")
    if any(key in page for key in ("open-meteo.com", "navigator.geolocation", "$('weatherFold')")):
        raise ValueError("C3 基础版仍有天气定位或城市查询代码")
    return page


def web_assets(work,extra,small=False):
    web = work/"web"
    # 预览和背景选择页从 FSR 图集解码，共用同一份底图。
    files = ["index.html","pets2.png","pond-atlas.png"]
    lines = ["#pragma once\nnamespace webdata {\n"]
    pages = []
    sizes = {}
    for i, name in enumerate(files):
        data = (web/name).read_bytes()
        if not i:
            content = zopfli.gzip.compress(data, numiterations=6)
            assert gzip.decompress(content) == data
            mime, url = "text/html; charset=utf-8", "/"
        else:
            mime, url = "image/webp", "/"+name[:-4]+".webp"
            out = BytesIO()
            with Image.open(BytesIO(data)) as img:
                rgba = img.convert("RGBA")
            if name=="pond-atlas.png":
                # 图标仍按共享 HTML 的 20 列、9 行寻址。只编码可选画风和旧存档会用的图块。
                if rgba.size!=(20*64,9*64):
                    raise ValueError("图标网格已改变")
                icons = Image.new("RGBA",rgba.size)
                for row in ([0,4,5,6,7,8] if extra else [2,4,5]):
                    box=(14*64 if row in (0,2) else 0,row*64,20*64,(row+1)*64)
                    icons.paste(rgba.crop(box),box)
                rgba=icons
            rgba.save(out, "WEBP", lossless=True, method=6, exact=True)
            content = out.getvalue()
            if Image.open(BytesIO(content)).convert("RGBA").tobytes() != rgba.tobytes():
                raise ValueError("WebP 像素不同 "+name)
            write(web/url[1:], content)
        target=" PROGMEM" if small else ""
        lines.append("static const uint8_t f%d[]%s={\n%s};\n"%(i,target,array(content)))
        pages.append('{"%s","%s",f%d,sizeof(f%d)}'%(url,mime,i,i))
        sizes[url] = len(content)
    lines.append("struct File{const char *url,*mime;const uint8_t *data;size_t size;};\n"
                 "static const File files[]={\n"+",\n".join(pages)+"};\n}\n")
    write(work/"src/webdata.h","".join(lines))
    return sizes


def resources(work, local, extra, small=False, box=False, expanded=False):
    web = work/"web"
    for name in ("index.html","pond-atlas.png",*EXTRAS):
        write(web/name,(S3/"web"/name).read_bytes())
    if not small and not extra:
        page = web/"index.html"
        content=clock_only_page(page.read_text("utf-8"))
        if box:
            from boxpage import enhance
            content=enhance(content,expanded)
        write(page,content)
    if local:
        from art_archive import pixel_art
        raw, icons = pixel_art()
        images = portable_art.basic_images(raw)
        write(web/"pets2.png",icons)
    else:
        import public_art
        subprocess.run([sys.executable,str(S3/"art/free-art.py"),"--out",str(work)],check=True)
        images = public_art.basic(work)
    base = bytes(portable_art.encode(images))
    portable_art.check(base,images)
    write(work/"base.fsr",base)
    additional = b""
    if extra:
        subprocess.run([sys.executable,str(S3/"art/reef_hd.py"),str(work)],check=True)
        images = portable_art.extras(work)
        additional = bytes(portable_art.encode_extra(images))
        portable_art.check_extra(additional,images)
        write(work/"extra.fsr",additional)
    sizes = web_assets(work,extra,small)
    raw = base+additional
    # 固件与网页的图集端点共用一份只读 Flash 数据，不再保留独立的解压副本。
    target=work/"viewer"
    write(target/"bundle.h", "#pragma once\n#include <stdint.h>\nstatic uint8_t bundle[%d];\n"%len(raw))
    header = ("#pragma once\n#include <stdint.h>\nnamespace packedArt {\n"
              "constexpr unsigned baseBytes=%d,extraBytes=%d;\n"%(len(base),len(additional)))
    write(target/"packedart.h",header+'static auto &bytes=bundle;\n}\n')
    declaration="alignas(4) static const uint8_t bytes[] FISH_ROM" if small else "static const uint8_t bytes[]"
    padding="0,0,0" if small else ""
    write(work/"src/packedart.h",header+declaration+"={\n"+array(raw)+padding+"};\n}\n")
    flags=["-DFISH_C3=1",f"-DFISH_EXTRA={int(extra)}"]
    module, packed = compile_viewer(VIEWER,work,target,flags)
    key = hashlib.sha256(module+raw+(web/"pond-atlas.webp").read_bytes()+
                         (web/"pets2.webp").read_bytes()).hexdigest()[:16]
    write(work/"src/viewerdata.h",'#pragma once\nnamespace live {\nstatic constexpr char build[]="'+key+
          '";\nstatic const uint8_t module[]'+(' PROGMEM' if small else '')+'={\n'+array(packed)+'};\n}\n')
    print(f"网页与宠物图标 {sum(sizes.values())} B，预览模块 {len(packed)} B，基础包 {len(base)} B，扩展包 {len(additional)} B",flush=True)
    return sum(sizes.values())+len(packed)+len(raw)


def prepare(work,mode,extra,local,other=None):
    expanded=mode.endswith("-box-extra")
    box=expanded or mode.endswith("-box-base")
    if box and (extra or other):
        raise ValueError("六玩法基础版只适用于 C3 独立构建目录")
    board=other or ROOT
    tag=("8266-" if other else "c3-")+mode
    if ROOT.parent in work.parents or work==ROOT.parent or work in ROOT.parents:
        raise ValueError("请使用与仓库分开的构建目录")
    work.mkdir(parents=True,exist_ok=True)
    marker=work/".cyber-fish-work"
    if marker.exists():
        if marker.read_text()!=tag:
            raise ValueError("请分开不同版本的构建目录")
    elif any(work.iterdir()):
        raise ValueError("首次构建请指定新目录")
    else:
        write(marker,tag)
    for folder in ("src","viewer","web","web/themes","art",".pio","zig-cache","zig-local"):
        p=work/folder
        if work not in p.resolve().parents:
            raise ValueError("输出目录有外部链接")
        p.mkdir(exist_ok=True)
    flags = ["-DFISH_C3=1", f"-DFISH_EXTRA={int(extra)}"]
    if not other and not extra:
        # C3 基础版保留校时，不编入天气客户端、证书和查询任务。
        flags.append("-DFISH_NO_WEATHER=1")
    if box:
        flags.append("-DCYBERBOX_C3=1")
        if expanded:
            flags.append("-DCYBERBOX_C3_EXPANDED=1")
    write(work/"platformio.ini",(board/"platformio.ini").read_text("utf8").replace(
        "-DFISH_C3=1","\n    ".join(flags)))
    if not other:
        write(work/"partitions.csv",(ROOT/"partitions.csv").read_bytes())
    # 直接取同一套源码。工作目录只用于 PlatformIO、原生回归和 WASM 构建。
    for f in [*(S3/"src").glob("*.h"),*(ROOT/"src").glob("*.h"),S3/"tools/portable/rows.h"]:
        if f.name in GENERATED or f.name=="fishdata.h":
            continue
        for path in (work/"src",work/"viewer"):
            write(path/f.name,f.read_bytes())
    if other:
        for f in (board/"src").glob("*.h"):
            write(work/"src"/f.name,f.read_bytes())
    write(work/"src/main.cpp",((other or S3)/"src/main.cpp").read_bytes())
    size=resources(work,local,extra,bool(other),box,expanded)
    if box:
        from gameart import generate
        size+=generate(work,expanded=expanded)
    return size


def memory(map_file):
    # C3 上指令与数据共用 SRAM。PlatformIO 的静态 RAM 只统计 data 与 bss。
    text=map_file.read_text("utf-8",errors="replace")
    def region(name):
        found=re.search(r"^"+re.escape(name)+r"\s+(0x[\da-f]+)\s+(0x[\da-f]+)",text,re.M)
        if not found:
            raise ValueError("链接布局已变化，请核对 "+name)
        return tuple(int(n,16) for n in found.groups())
    start,n=region("dram0_0_seg")
    static=sum(region(".dram0."+seg)[1] for seg in ("data","bss"))
    mark,reserved=region(".dram0.heap_start")
    tail=start+n-mark-reserved
    print(f"链接 RAM {static} B，指令占位 {region('.dram0.dummy')[1]} B，"
          f"DRAM 区末端余量 {tail} B（未扣运行时分配）",flush=True)
    return static,tail


def publish(work,mode,resource_size):
    out=work/".pio/build/aquarium"
    app=(out/"firmware.bin").read_bytes()
    validate_app(app,5,APP_SIZE)
    static,tail=memory(out/"firmware.map")
    # 六玩法、九玩法分别计入 12、32 张全分辨率背景。低配档继续检查静态 RAM。
    target=APP_SIZE if "-box-" in mode else 2*1024*1024
    if len(app)>target or static>96*1024 or tail<160*1024:
        print("超出所选 C3 版本的优化目标，请复核内存及体积。",flush=True)
    part=(out/"partitions.bin").read_bytes()
    for typ,sub,addr,size,label in [(0,0,0x10000,APP_SIZE,b"factory"),(1,0x40,0x3c0000,0x40000,b"fishnotes")]:
        token=struct.pack("<HBBII",0x50aa,typ,sub,addr,size)+label+b"\0"
        if not any(part[i:].startswith(token) for i in range(0,len(part),32)):
            raise ValueError("未找到指定分区 "+label.decode())
    boot=(out/"bootloader.bin").read_bytes()
    if len(boot)>0x8000 or boot[:1]!=b"\xe9" or boot[12:14]!=b"\x05\x00":
        raise ValueError("引导文件并非预期的 C3 格式")
    validate_app(boot,5,0x8000)
    if boot[3]>>4!=2:
        raise ValueError("引导镜像的 Flash 容量标记不是 4 MiB")
    files={"app-0x10000.bin":app,"bootloader-0x0.bin":boot,"partitions-0x8000.bin":part}
    release=ROOT/"firmware"/mode
    if release.resolve()!=release:
        raise ValueError("禁止写入链接目录")
    release.mkdir(parents=True,exist_ok=True)
    hashes=""
    for name,data in files.items():
        write(release/name,data)
        hashes+=hashlib.sha256(data).hexdigest()+"  "+name+"\n"
    write(release/"SHA256SUMS",hashes)
    print(f"ESP32-C3 {mode} 应用 {len(app)} B，内含美术及网页 {resource_size} B，剩余 {APP_SIZE-len(app)} B，三文件 {sum(map(len,files.values()))} B",flush=True)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--box",action="store_true",help="赛博盒子基础版，六种玩法，无音频和天气")
    p.add_argument("--extra",action="store_true",help="盒子增加萌宠、之城和信仰之光。单鱼缸增加四张背景、六种宠物和天气")
    p.add_argument("--local-art",action="store_true",help="使用随库归档的原厂素材与图标")
    p.add_argument("--prepare-only",action="store_true",help="只生成用于测试的素材、C++ 和 WASM")
    p.add_argument("--work",type=Path,default=Path(tempfile.gettempdir())/"cyber-c3")
    a=p.parse_args()
    mode=("local" if a.local_art else "public")+("-box" if a.box else "")+("-extra" if a.extra else "-base")
    work=(a.work/mode).resolve()
    print(f"构建目录 {work}",flush=True)
    size=prepare(work,mode,a.extra and not a.box,a.local_art)
    if not a.prepare_only:
        subprocess.run([sys.executable,"-m","platformio","run","-d",str(work),"-j","5"],cwd=work,check=True)
        publish(work,mode,size)


if __name__=="__main__":
    main()
