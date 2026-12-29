"""从控制台共用的 88 张星图和离线字幕生成 S3 只读矢量表。"""
import hashlib
import json
import re
import zlib


def build_sky(work):
    src=(work/'docs/prototype/space.js').read_text('utf8')
    titles=re.findall(r"\['([^']+座)','([^']+)','([^']+)'\]",src)
    figures=json.loads(src.split('const figures=',1)[1].split(';',1)[0])
    labels=(work/'art/skytext.z').read_bytes()
    check=json.dumps(titles,ensure_ascii=False,separators=(',',':')).encode()
    if len(set(t[1] for t in titles))!=88 or len(figures)!=88 or hashlib.sha256(check).digest()!=labels[:32]:
        raise ValueError("星座资料与字幕不匹配，修改文字后请运行 node tools/skytext.cjs")
    text=zlib.decompress(labels[32:])
    stride=228*44//2
    if len(text)!=89*stride:
        raise ValueError("星座字幕尺寸不符")
    data=bytearray()
    chart=[]
    for dots,paths in figures:
        if not (2<=len(dots)<=26 and all(len(p)==3 and all(type(n)==int for n in p)
                and 0<=p[0]<=254 and 0<=p[1]<=254 and 1<=p[2]<=5 for p in dots)
                and re.fullmatch('[a-z]{2,}( [a-z]{2,})*',paths) and
                set(paths.replace(' ',''))==set('abcdefghijklmnopqrstuvwxyz'[:len(dots)])):
            raise ValueError("星座坐标或描线错误 %d"%len(chart))
        chart.append('{skyData+%d,"%s",%d},'%(len(data),paths,len(dots)))
        for p in dots:
            data.extend(p)
    offsets=[]
    for i in range(89):
        offsets.append(len(data))
        data.extend(zlib.compress(text[i*stride:(i+1)*stride],9))
    offsets.append(len(data))
    lines=['#pragma once','static const uint8_t skyData[]={']
    lines.extend(','.join(map(str,data[i:i+32]))+',' for i in range(0,len(data),32))
    lines+=['};','struct SkyFigure {const uint8_t *dots;const char *paths;uint8_t count;};',
            'static const SkyFigure skyFigures[]={',*chart,'};',
            'static const uint32_t skyOffsets[]={'+','.join(map(str,offsets))+'};']
    (work/'src/skydata.h').write_bytes(('\n'.join(lines)+'\n').encode('ascii'))
