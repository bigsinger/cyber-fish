"""Build an offline board-hosted site. All URLs are relative to the device."""
from pathlib import Path
import gzip,zlib
from PIL import Image
here = Path(__file__).resolve().parent
src = here.parent/'src'
themes=(here.parent/'art/themes.bin').read_bytes()
assert len(themes)==2073600
# The original external theme pack stays untouched on existing boards.
with Image.open(here/'meadow.png') as img:
    assert img.size==(240,240)
    vals=[(r>>3)<<11|(g>>2)<<5|(b>>3) for r,g,b in img.convert('RGB').getdata()]
with (src/'meadowdata.h').open('w', encoding='ascii',newline='\n') as out:
    out.write('#pragma once\nnamespace meadow { static const uint16_t backdrop[240*240]={\n')
    for start in range(0,len(vals),32):
        out.write(','.join(map(str,vals[start:start+32]))+',\n')
    out.write('}; }\n')
    # Store three indexed frames in the app. The external 18-scene block stays intact.
    out.write('namespace habitat { struct Plate {uint16_t rgb[256];uint8_t ink[57600];};\n')
    out.write('static const Plate plates[3]={\n')
    for file in ('garden','abyss','lagoon'):
        with Image.open(here/(file+'.png')) as img:
            assert img.size==(240,240)
            if img.mode!='P':img=img.convert('RGB').quantize(256)
            pal=img.getpalette()
            tones=[(r>>3)<<11|(g>>2)<<5|(b>>3) for r,g,b in zip(pal[0::3],pal[1::3],pal[2::3])]
            data=img.tobytes()
            assert max(data)<len(tones)<=256
            out.write('{{'+','.join(map(str,tones))+'},{\n')
            for i in range(0,len(data),64):
                out.write(','.join(map(str,data[i:i+64]))+',\n')
            out.write('}},\n')
    out.write('}; }\n')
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
