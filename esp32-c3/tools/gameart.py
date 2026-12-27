"""C3 六玩法与九玩法共用美术。逐行解码背景，精灵和星座字幕直接读 Flash。"""
from array import array
import hashlib
import json
from pathlib import Path
import re
import struct
import sys
import zlib

from PIL import Image

S3 = Path(__file__).resolve().parents[2] / "esp32-s3"
STAR_COUNT = 24
SPRITES = (*range(18, 24), *range(128, 137), 140)
PET_SPRITES = (*range(24, 38), *range(100, 128), *range(137, 144))
EXTRA_WORLDS = (6, 7, 8, 9, 10, 11, 18, 12, 13, 14, 15, 16, 17, 19)


def pack_row(row):
    """每行 240 个 RGB565。短行程保留字面值，长行程为长度和颜色。"""
    out = []
    i = start = 0
    while i < len(row):
        end = i + 1
        while end < len(row) and row[i] == row[end]:
            end += 1
        if end - i >= 4:
            if start < i:
                out.append(i - start)
                out.extend(row[start:i])
            out.extend((0x8000 | (end - i), row[i]))
            start = end
        i = end
    if start < i:
        out.append(i - start)
        out.extend(row[start:i])
    if len(out) >= 240:
        out = [240, *row]
    # 逐行独立解码，验证跨度、颜色和边界。
    pixels = []
    i = 0
    while i < len(out):
        n = out[i]
        i += 1
        if n & 0x8000:
            pixels.extend([out[i]] * (n & 0x7fff))
            i += 1
        else:
            pixels.extend(out[i:i+n])
            i += n
    if i != len(out) or pixels != list(row):
        raise ValueError("背景回读失败")
    return out


def rgb(c):
    r, g, b = c >> 11, c >> 5 & 63, c & 31
    return (r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2)


def pack_extra(pixels):
    """每幅独立调色板。超过色差上限的像素保留 RGB565，255 表示重复上一颜色。"""
    if len(pixels) != 240*240:
        raise ValueError("扩展背景尺寸错误")
    source = Image.new("RGB", (240, 240))
    colors = {v: rgb(v) for v in set(pixels)}
    source.putdata([colors[v] for v in pixels])
    palette = source.quantize(colors=254, method=Image.Quantize.MEDIANCUT)
    ids = source.quantize(palette=palette, dither=Image.Dither.NONE).tobytes()
    values = bytes(palette.getpalette()).ljust(254*3, b"\0")
    table = [(r >> 3) << 11 | (g >> 2) << 5 | b >> 3
             for r, g, b in struct.iter_unpack("BBB", values[:254*3])]
    lookup = {}
    for v, i in zip(pixels, ids):
        if v in lookup:
            continue
        delta = [abs(a-b) for a,b in zip(colors[v], rgb(table[min(i,253)]))]
        if i >= 254 or max(delta) > 16:
            lookup[v] = (254, v, 0, 0)
        else:
            lookup[v] = (i, table[i], sum(delta), max(delta))
    offsets, encoded = [], bytearray()
    error = worst = 0
    for y in range(240):
        offsets.append(len(encoded))
        prior = last = -1
        repeated = 0
        for v in pixels[y*240:y*240+240]:
            code, value, diff, peak = lookup[v]
            error += diff
            worst = max(worst, peak)
            if value == prior:
                repeated += 1
                continue
            if repeated == 1 and last < 254:
                encoded.append(last)
            elif repeated:
                encoded.extend((255, repeated))
            repeated = 0
            encoded.append(code)
            if code == 254:
                encoded.extend((v & 255, v >> 8))
            prior = value
            last = code
        if repeated == 1 and last < 254:
            encoded.append(last)
        elif repeated:
            encoded.extend((255, repeated))
    return table, offsets, encoded, error, worst


def expansion(picture, background, table, out):
    palettes, rows, data = [], [], bytearray()
    error = worst = 0
    for i in range(20):
        pixels = picture(6+i)[2] if i < 6 else background(6 + EXTRA_WORLDS[i-6])
        colors, offsets, encoded, diff, peak = pack_extra(pixels)
        palettes.extend(colors)
        rows.extend(len(data)+offset for offset in offsets)
        data.extend(encoded)
        error += diff
        worst = max(worst, peak)
    sprites, spans, atlas = ["{0,0,0}"] * 144, [], array("H")
    for i in PET_SPRITES:
        w, h, pixels = picture(i)
        sprites[i] = "{%d,%d,%d}" % (len(spans), w, h)
        for y in range(h):
            row = pixels[y*w:y*w+w]
            first, end = 0, w
            while first < w and row[first] == 0xf81f:
                first += 1
            while end > first and row[end-1] == 0xf81f:
                end -= 1
            if end > 127 or len(atlas) >= 1 << 18:
                raise ValueError("萌宠行索引越界")
            # 每行只保存可见段，透明孔洞保持原值。18 位偏移和两个 7 位坐标。
            spans.append(len(atlas) | first << 18 | end << 25)
            atlas.extend(row[first:end])
    table("uint16_t", "extraColors", palettes)
    table("uint32_t", "extraRows", rows)
    table("uint8_t", "extraBackgrounds", data)
    table("Sprite", "extraSprites", sprites)
    table("uint32_t", "extraSpans", spans)
    table("uint16_t", "extraAtlas", atlas)
    out.write("""
static void decodeExtraRows(int index,int first,int count,uint16_t *target){
    const auto *colors=extraColors+index*254;
    for(int y=first;y<first+count;++y){
        const auto *p=extraBackgrounds+extraRows[index*240+y];
        uint16_t *end=target+240,prior=0;
        while(target<end){
            unsigned code=*p++;
            if(code==255){
                for(unsigned n=*p++;n;--n)*target++=prior;
            }else{
                if(code==254){prior=p[0]|(p[1]<<8);p+=2;}
                else prior=colors[code];
                *target++=prior;
            }
        }
    }
}
static inline uint16_t extraPixel(int id,int x,int y){
    const uint32_t row=extraSpans[extraSprites[id].offset+y];
    const int start=(row>>18)&127;
    if(x<start||x>=int(row>>25))return 0xf81f;
    return extraAtlas[(row&0x3ffff)+x-start];
}
""")
    size = 2*len(palettes)+4*len(rows)+len(data)
    pets = 4*len(sprites)+4*len(spans)+2*len(atlas)
    print(f"扩展 20 幅背景 {size} B，RGB 通道平均绝对偏差 {error/(20*57600*3):.3f}/255，"
          f"最大 {worst}/255，萌宠无损精灵 {pets} B", flush=True)
    return size + pets


def generate(work, expanded=False):
    work = Path(work)
    target = work / "src/c3gameart.h"
    raw = zlib.decompress((S3 / "art/box.z").read_bytes())
    magic, length, crc, count = struct.unpack_from("<4sIII", raw)
    if (magic, length, crc, count) != (b"BOX1", len(raw), zlib.crc32(raw[12:]), 180):
        raise ValueError("原图集校验失败")

    def picture(index):
        pos, w, h = struct.unpack_from("<IHH", raw, 16 + 8 * index)
        if pos < 16 + count * 8 or not w or not h or pos + w*h*2 > len(raw):
            raise ValueError("美术索引错误")
        values = array("H", raw[pos:pos + w*h*2])
        if sys.byteorder != "little":
            values.byteswap()
        return w, h, values

    def background(index):
        if index < 6:
            w, h, values = picture(index)
            if (w,h) != (240,240):
                raise ValueError("底图尺寸不符")
            return values
        with Image.open(S3 / "art/worlds" / ("%02d.webp" % (index - 6))) as img:
            im = img.convert("RGB").resize((240,240), Image.LANCZOS)
            return array("H", ((r & 248)<<8 | (g & 252)<<3 | b>>3 for r,g,b in im.getdata()))

    rows, packed = [], array("H")
    for index in range(12):
        pixels = background(index)
        for y in range(240):
            rows.append(len(packed))
            packed.extend(pack_row(pixels[y*240:y*240+240]))
    sprites, atlas = [], array("H")
    for index in SPRITES:
        w, h, pixels = picture(index)
        sprites.append("{%d,%d,%d}" % (len(atlas), w, h))
        atlas.extend(pixels)
    if len(atlas) > 65535:
        raise ValueError("精灵图集超出 16 位偏移")

    src = (S3 / "docs/prototype/space.js").read_text("utf-8")
    titles = re.findall(r"\['([^']+座)','([^']+)','([^']+)'\]", src)
    figures = json.loads(src.split("const figures=",1)[1].split(";",1)[0])
    labels = (S3 / "art/skytext.z").read_bytes()
    names = json.dumps(titles,ensure_ascii=False,separators=(",",":")).encode()
    if len(figures)!=88 or hashlib.sha256(names).digest()!=labels[:32]:
        raise ValueError("星图与字幕不匹配")
    masks = zlib.decompress(labels[32:])
    stride = 228 * 44 // 2
    if len(masks) != 89 * stride:
        raise ValueError("星图字幕尺寸错误")
    masks = masks[:STAR_COUNT * stride] + masks[-stride:]
    charts, points = [], bytearray()
    for dots, path in figures[:STAR_COUNT]:
        if not (2<=len(dots)<=26 and re.fullmatch("[a-z]{2,}( [a-z]{2,})*", path)
                and set(path.replace(" ",""))==set("abcdefghijklmnopqrstuvwxyz"[:len(dots)])):
            raise ValueError("星图路径不完整")
        charts.append('{skyDots+%d,"%s",%d}' % (len(points), path, len(dots)))
        for dot in dots:
            points.extend(dot)
    with target.open("w",encoding="ascii",newline="\n") as out:
        def table(kind, name, values):
            out.write("static const %s %s[]={\n" % (kind,name))
            for i in range(0,len(values),48):
                out.write(",".join(map(str,values[i:i+48]))+",\n")
            out.write("};\n")
        out.write("#pragma once\nnamespace c3games {\n")
        table("uint32_t", "rows", rows)
        table("uint16_t", "backgrounds", packed)
        out.write("struct Sprite {uint16_t offset;uint8_t w,h;};\n")
        table("Sprite", "sprites", sprites)
        table("uint16_t", "atlas", atlas)
        table("uint8_t", "skyDots", points)
        table("uint8_t", "captions", masks)
        out.write("struct SkyFigure {const uint8_t *dots;const char *paths;uint8_t count;};\n")
        table("SkyFigure", "skyFigures", charts)
        extra = expansion(picture, background, table, out) if expanded else 0
        out.write("}\n")
    bg_bytes = len(rows)*4 + len(packed)*2
    art_bytes = len(atlas)*2 + len(sprites)*4
    sky_bytes = len(points) + len(masks) + sum(12+len(path)+1 for _,path in figures[:STAR_COUNT])
    print(f"C3 新增 12 幅原色背景 {bg_bytes} B，16 个精灵 {art_bytes} B，"
          f"24 星座及问答字幕 {sky_bytes} B", flush=True)
    return bg_bytes + art_bytes + sky_bytes + extra
