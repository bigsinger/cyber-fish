"""Build an offline board-hosted site. All URLs are relative to the device."""
from pathlib import Path
import gzip,struct,zlib
from io import BytesIO
import zopfli.gzip
import zopfli.zlib
from PIL import Image
here = Path(__file__).resolve().parent
if not (here.parent / '.cyber-fish-work').is_file():
    raise SystemExit('请用 tools/build_bank.py 在独立目录内打包。')
src = here.parent/'src'
themes=(here.parent/'art/themes.bin').read_bytes()
assert len(themes)==2073600
def write_rows(out, values, width):
    for start in range(0,len(values),width):
        out.write(','.join(map(str,values[start:start+width]))+',\n')


# 这些内置底图独立于外置的 18 张主题包，预览与固件共用同一批像素。
with Image.open(here/'meadow.png') as img:
    assert img.size==(240,240)
    vals=[(r>>3)<<11|(g>>2)<<5|(b>>3) for r,g,b in img.convert('RGB').getdata()]
plates=[]
for file in ('garden','abyss','lagoon','ocean'):
    with Image.open(here/(file+'.png')) as img:
        assert img.size==(240,240)
        assert img.mode=='P'
        pal=img.getpalette()
        tones=[(r>>3)<<11|(g>>2)<<5|(b>>3) for r,g,b in zip(pal[0::3],pal[1::3],pal[2::3])]
        data=img.tobytes()
        assert max(data)<len(tones)<=256
        plates.append((tones+[0]*(256-len(tones)),data))

# 五个扩展场景的网页缩略图与板上原图共用一份索引 PNG。
# 在构建时固定为 8 位索引、单 IDAT、无行滤波。板上不用通用 PNG 解码器。
def chunk(tag,data):
    return struct.pack('>I',len(data))+tag+data+struct.pack('>I',zlib.crc32(tag+data))

def indexed_png(path):
    with Image.open(path) as im:
        if im.mode!='P' or im.size!=(240,240) or 'transparency' in im.info:
            raise ValueError('扩展底图应为不透明的 240 方形索引 PNG '+path.name)
        palette=bytes(im.getpalette()).ljust(768,b'\0')
        values=im.tobytes()
        scan=b''.join(b'\0'+values[i:i+240] for i in range(0,len(values),240))
        packet=zopfli.zlib.compress(scan,numiterations=8)
        header=b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',240,240,8,3,0,0,0))
        colors=chunk(b'PLTE',palette)
        packed=header+colors+chunk(b'IDAT',packet)+chunk(b'IEND',b'')
        with Image.open(BytesIO(packed)) as test:
            if im.convert('RGBA').tobytes()!=test.convert('RGBA').tobytes():
                raise ValueError('PNG 像素不一致 '+path.name)
        return packed,len(header)+8,len(header)+len(colors)+8,len(packet)

assets=['index.html','garden.png','abyss.png','lagoon.png','ocean.png','pcyber.png','meadow.png','pond-atlas.png']+['pets%d.png'%i for i in range(4)]+['themes/%s%d.%s'%(key,i,ext) for key,ext in [('p','png'),('r','webp')] for i in range(9)]
# 只有 S3 构建工作区带多玩法资源，低配入口保持不变。
box_site=(here.parent/'art/box.bin').is_file() and (here.parent/'.cyber-fish-work').read_text().strip() in ('local','public','local-xiaozhi-154','public-xiaozhi-154','local-speaker-xiaozhi-154','public-speaker-xiaozhi-154')
if box_site:
    from box import enhance
    from zipfile import ZipFile
    # 构建的分区标记在资源组装之后才写入，出厂玩法包此时已经就绪。
    with ZipFile(here.parent/'bundles/fireworks.zip') as package:
        modules='view.bin' in package.namelist()
    index=here/'index.html'
    raw=index.read_text('utf-8')
    if modules:
        from viewer.fishui import write_controls
        write_controls(raw, here.parent/'viewer/fish-ui.json')
    html=enhance(raw,modules)
    frame=(here/'boxframe.js').read_text('utf-8')
    html=html.replace('<script>', '<script>\n'+frame+'\n',1)
    if 'function boxFrame(' not in html:
        raise ValueError('缺少多玩法预览解码器')
    index.write_bytes(html.encode('utf-8'))
    import base64
    wasm=base64.b64decode((here/('worldbase.js' if modules else 'worldlive.js')).read_text('utf8').split("'")[1],validate=True)
    (here/'world.wasm').write_bytes(wasm)
    assets.extend(['box.webp','world.wasm'])
extras={name+'.png':indexed_png(here/(name+'.png')) for name in ('meadow','garden','abyss','lagoon','ocean')}
with (src/'meadowdata.h').open('w', encoding='ascii',newline='\n') as out:
    out.write('#pragma once\n#include "scenestorage.h"\n')
    out.write('#if defined(CONFIG_IDF_TARGET_ESP32S3)\n#include "webdata.h"\nnamespace sceneStorage {\n')
    out.write('inline bool extra(unsigned i, uint16_t *out){switch(i){\n')
    for i,(name,(_,palette,stream,size)) in enumerate(extras.items()):
        f='webdata::f'+str(assets.index(name))
        out.write(f'case {i}:return expand({f}+{palette},{f}+{stream},{size},out);\n')
    out.write('default:return false;}}\n}\n')
    out.write('#else\nnamespace meadow { static const uint16_t backdrop[240*240]={\n')
    write_rows(out,vals,32)
    out.write('}; }\nnamespace habitat { static const Plate plates[4]={\n')
    for tones,data in plates:
        out.write('{{'+','.join(map(str,tones))+'},{\n')
        write_rows(out,data,64)
        out.write('}},\n')
    out.write('}; }\n#endif\n')
with (src/'webdata.h').open('w',encoding='ascii') as f:
    f.write('#pragma once\nnamespace webdata {\nconstexpr uint32_t artCrc=0x%08x;\n'%zlib.crc32(themes))
    pages=[]
    for i,path in enumerate(assets):
        b=(here/path).read_bytes()
        if not i:
            b=zopfli.gzip.compress(b,numiterations=8)
            assert gzip.decompress(b)==(here/path).read_bytes()
        elif path in extras:
            b=extras[path][0]
        elif path.endswith('.png'):
            # 只转换临时目录里的网页副本。连全透明位置的 RGB 值也必须一致。
            path=path[:-4]+'.webp'
            with Image.open(BytesIO(b)) as original:
                rgba=original.convert('RGBA')
            buf=BytesIO()
            rgba.save(buf,'WEBP',lossless=True,method=6,exact=True)
            b=buf.getvalue()
            with Image.open(BytesIO(b)) as test:
                if test.size!=rgba.size or test.convert('RGBA').tobytes()!=rgba.tobytes():
                    raise ValueError('WebP 像素不一致 '+path)
        if i:
            dest=here/path
            if dest.is_symlink():raise ValueError('拒绝写入符号链接 '+path)
            dest.write_bytes(b)
        url='/'+path if i else '/'
        mime='text/html; charset=utf-8' if not i else 'application/wasm' if path.endswith('.wasm') else 'image/'+path.split('.')[-1]
        f.write('static const uint8_t f%d[]={\n'%i)
        for offset in range(0,len(b),40):f.write(','.join(map(str,b[offset:offset+40]))+',\n')
        f.write('};\n')
        pages.append('{"%s","%s",f%d,sizeof(f%d)}'%(url,mime,i,i))
    f.write('struct File{const char *url,*mime;const uint8_t *data;size_t size;};\nstatic const File files[]={\n'+',\n'.join(pages)+'};\n}\n')
