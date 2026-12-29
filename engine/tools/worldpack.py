"""S3 联合背景图集。构建时压缩，运行时仅解码当前画面。"""
from pathlib import Path
from PIL import Image
from array import array
import base64, io, sys, zlib

def pack(root,work):
    data=bytearray()
    offsets=[0]
    thumbs=[]
    for i in range(26):
        src=Image.open(root/'art/worlds'/('%02d.webp'%i)).convert('RGB')
        raw=src.resize((240,240),Image.LANCZOS)
        pixels=array('H',((r&248)<<8 | (g&252)<<3 | b>>3 for r,g,b in raw.getdata()))
        if sys.byteorder!='little':
            pixels.byteswap()
        data.extend(zlib.compress(pixels.tobytes(),9))
        offsets.append(len(data))
        buffer=io.BytesIO()
        src.resize((80,80),Image.LANCZOS).save(buffer,'WEBP',quality=64)
        thumbs.append('data:image/webp;base64,'+base64.b64encode(buffer.getvalue()).decode('ascii'))
    (work/'web/worldtiles.js').write_text('const worldTiles='+str(thumbs)+';\n',encoding='utf8')
    print('原生包底图 %d B'%len(data))
    return [bytes(data[a:b]) for a,b in zip(offsets, offsets[1:])]

if __name__ == '__main__':
    import argparse, json
    parser=argparse.ArgumentParser(description='将 26 幅场景图嵌入本地试玩页面')
    parser.add_argument('--check',action='store_true',help='仅核对现有文件')
    args=parser.parse_args()
    root=Path(__file__).resolve().parents[1]
    output=root.parent/'docs/prototype/worldart.js'
    images=[]
    for i in range(26):
        data=(root/'art/worlds'/('%02d.webp'%i)).read_bytes()
        images.append('data:image/webp;base64,'+base64.b64encode(data).decode('ascii'))
    script=('window.worldArt='+json.dumps(images)+';\n').encode('ascii')
    if args.check:
        if not output.exists() or output.read_bytes()!=script:
            raise SystemExit('试玩底图与素材不一致，请运行 tools/worldpack.py')
    else:
        output.write_bytes(script)
    print('试玩底图 %d 张，%d B'%(len(images),len(script)))
