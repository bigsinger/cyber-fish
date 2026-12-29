"""无 PSRAM 硬件共用的控制台、条带图集和源码准备。"""
import gzip
import hashlib
from io import BytesIO
from pathlib import Path
import subprocess
import sys

from PIL import Image
import zopfli.gzip

ENGINE = Path(__file__).resolve().parents[1]
REPO = ENGINE.parent
VIEWER = ENGINE / "web/viewer"
sys.path[0:0] = [str(ENGINE/"tools"), str(VIEWER)]
from build import GENERATED
from compile_wasm import compile_viewer
import portable_art
# 只在载入页面模板时加入 web，避免遮蔽统一发布入口 engine/pack.py。
sys.path.insert(0,str(ENGINE/"web"))
try:
    from portable import enhance
finally:
    sys.path.pop(0)


def write(path, data):
    if path.is_symlink() or path.resolve()!=path:
        raise ValueError("输出文件不能为链接 " + str(path))
    path.write_bytes(data.encode("utf-8") if isinstance(data, str) else data)


def array(b):
    return "".join(",".join(map(str,b[i:i+64]))+",\n" for i in range(0,len(b),64))


def web_assets(work,small=False):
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
                for row in (2,4,5):
                    box=(14*64 if row == 2 else 0,row*64,20*64,(row+1)*64)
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


def resources(work, local, small):
    web = work/"web"
    write(web/"index.html",enhance((ENGINE/"web/index.html").read_text("utf-8")))
    write(web/"pond-atlas.png",(ENGINE/"web/pond-atlas.png").read_bytes())
    if local:
        from art_archive import pixel_art
        raw, icons = pixel_art()
        images = portable_art.basic_images(raw)
        write(web/"pets2.png",icons)
    else:
        import public_art
        subprocess.run([sys.executable,str(ENGINE/"art/free-art.py"),"--out",str(work)],check=True)
        images = public_art.basic(work)
    base = bytes(portable_art.encode(images))
    portable_art.check(base,images)
    write(work/"base.fsr",base)
    sizes = web_assets(work,small)
    # WASM 使用网页从设备读取的同一份图集。设备端只引用由 CBR1 挂载的指针。
    target=work/"viewer"
    write(target/"bundle.h", "#pragma once\n#include <stdint.h>\nstatic uint8_t bundle[%d];\n"%len(base))
    header = ("#pragma once\n#include <stdint.h>\nnamespace packedArt {\n"
              "constexpr unsigned baseBytes=%d,extraBytes=0;\n"%len(base))
    write(target/"packedart.h",header+'static auto &bytes=bundle;\n}\n')
    write(work/"src/packedart.h",header+'extern const uint8_t *bytes;\n}\n')
    flags=["-DFISH_C3=1", "-DFISH_EXTRA=0"]
    module, packed = compile_viewer(VIEWER,work,target,flags)
    key = hashlib.sha256(module+base+(web/"pond-atlas.webp").read_bytes()+
                         (web/"pets2.webp").read_bytes()).hexdigest()[:16]
    write(work/"src/viewerdata.h",'#pragma once\nnamespace live {\nstatic constexpr char build[]="'+key+
          '";\nstatic const uint8_t module[]'+(' PROGMEM' if small else '')+'={\n'+array(packed)+'};\n}\n')
    print(f"网页与图标 {sum(sizes.values())} B，预览模块 {len(packed)} B，独立 FSR 图集 {len(base)} B",flush=True)
    return base


def prepare_port(work: Path, local: bool, board: Path) -> bytes:
    """构建目录由统一入口分配。两块板共用条带渲染、基础图集和预览。"""
    work=work.resolve()
    if REPO in work.parents or work==REPO or work in REPO.parents:
        raise ValueError("请使用与仓库分开的构建目录")
    work.mkdir(parents=True,exist_ok=True)
    for folder in ("src","viewer","web","web/themes","art",".pio","zig-cache","zig-local"):
        p=work/folder
        if p.is_symlink() or p.resolve()!=p:
            raise ValueError("输出目录有外部链接")
        p.mkdir(exist_ok=True)
    small=board.name=="esp8266"
    write(work/"platformio.ini",(board/"platformio.ini").read_bytes())
    if not small:
        write(work/"partitions.csv",(board/"partitions.csv").read_bytes())
    for f in [*(ENGINE/"src").glob("*.h"),ENGINE/"tools/portable/rows.h"]:
        if f.name in GENERATED or f.name=="fishdata.h":
            continue
        for path in (work/"src",work/"viewer"):
            write(path/f.name,f.read_bytes())
    for f in (board/"src").glob("*.h"):
        write(work/"src"/f.name,f.read_bytes())
    write(work/"src/main.cpp",((board if small else ENGINE)/"src/main.cpp").read_bytes())
    return resources(work,local,small)
