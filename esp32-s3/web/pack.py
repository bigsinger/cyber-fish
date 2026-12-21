"""Build an offline board-hosted site. All URLs are relative to the device."""
from pathlib import Path
import gzip,struct,zlib
from PIL import Image
here = Path(__file__).resolve().parent
src = here.parent/'src'
themes=(here.parent/'art/themes.bin').read_bytes()
assert len(themes)==2073600
def write_rows(out, values, width):
    for start in range(0,len(values),width):
        out.write(','.join(map(str,values[start:start+width]))+',\n')


# 这四张内置底图独立于外置的 18 张主题包，预览与固件共用同一批像素。
with Image.open(here/'meadow.png') as img:
    assert img.size==(240,240)
    vals=[(r>>3)<<11|(g>>2)<<5|(b>>3) for r,g,b in img.convert('RGB').getdata()]
plates=[]
for file in ('garden','abyss','lagoon'):
    with Image.open(here/(file+'.png')) as img:
        assert img.size==(240,240)
        if img.mode!='P':img=img.convert('RGB').quantize(256)
        pal=img.getpalette()
        tones=[(r>>3)<<11|(g>>2)<<5|(b>>3) for r,g,b in zip(pal[0::3],pal[1::3],pal[2::3])]
        data=img.tobytes()
        assert max(data)<len(tones)<=256
        plates.append((tones+[0]*(256-len(tones)),data))

# 与 scenestorage.h 的 Images 一一对应。zlib 封装带 Adler-32 校验。
raw=bytearray(struct.pack('<57600H',*vals))
for tones,data in plates:
    raw.extend(struct.pack('<256H',*tones))
    raw.extend(data)
packed=zlib.compress(raw,9)
assert len(raw)==289536 and zlib.decompress(packed)==raw
with (src/'meadowdata.h').open('w', encoding='ascii',newline='\n') as out:
    out.write('#pragma once\n#include "scenestorage.h"\n')
    out.write('#if defined(CONFIG_IDF_TARGET_ESP32S3)\nnamespace sceneStorage {\n')
    out.write('static const uint8_t packed[]={\n')
    write_rows(out,packed,64)
    out.write('};\ninline bool begin(){return unpack(packed,sizeof(packed));}\n}\n')
    out.write('#else\nnamespace meadow { static const uint16_t backdrop[240*240]={\n')
    write_rows(out,vals,32)
    out.write('}; }\nnamespace habitat { static const Plate plates[3]={\n')
    for tones,data in plates:
        out.write('{{'+','.join(map(str,tones))+'},{\n')
        write_rows(out,data,64)
        out.write('}},\n')
    out.write('}; }\n#endif\n')
assets=['index.html','garden.png','abyss.png','lagoon.png','pcyber.png','meadow.png','pond-atlas.png']+['pets%d.png'%i for i in range(4)]+['themes/%s%d.%s'%(key,i,ext) for key,ext in [('p','png'),('r','webp')] for i in range(9)]
with (src/'webdata.h').open('w',encoding='ascii') as f:
    f.write('#pragma once\nnamespace webdata {\nconstexpr uint32_t artCrc=0x%08x;\n'%zlib.crc32(themes))
    pages=[]
    for i,path in enumerate(assets):
        b=(here/path).read_bytes()
        if not i:b=gzip.compress(b,compresslevel=9,mtime=0)
        url='/'+path if i else '/'
        mime='text/html; charset=utf-8' if not i else 'image/'+path.split('.')[-1]
        f.write('static const uint8_t f%d[]={\n'%i)
        for offset in range(0,len(b),40):f.write(','.join(map(str,b[offset:offset+40]))+',\n')
        f.write('};\n')
        pages.append('{"%s","%s",f%d,sizeof(f%d)}'%(url,mime,i,i))
    f.write('struct File{const char *url,*mime;const uint8_t *data;size_t size;};\nstatic const File files[]={\n'+',\n'.join(pages)+'};\n}\n')
