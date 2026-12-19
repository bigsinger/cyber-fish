"""Build an offline board-hosted site. All URLs are relative to the device."""
from pathlib import Path
import gzip,zlib
here = Path(__file__).resolve().parent
src = here.parent/'src'
themes=(here.parent/'art/themes.bin').read_bytes()
assert len(themes)==2073600
assets=['index.html','pcyber.png']+['pets%d.png'%i for i in range(4)]+['themes/%s%d.%s'%(key,i,ext) for key,ext in [('p','png'),('r','webp')] for i in range(9)]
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
