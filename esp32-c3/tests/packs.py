"""核对 C3 六/九玩法镜像的素材和裁减项。参数为构建目录、应用 bin 或发布 ZIP。"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import sys
import wave
from zipfile import ZipFile
import zlib

from PIL import Image

C3 = Path(__file__).resolve().parents[1]
S3 = C3.parent / "esp32-s3"
sys.path[:0] = [str(C3 / "tools"), str(S3 / "tools")]
from boxpack import package
from build import validate_app
from gameart import pack_row, pack_extra, rgb


def application(path):
    if path.is_dir():
        path = path / ".pio/build/aquarium/firmware.bin"
    if path.suffix.lower() == ".zip":
        with ZipFile(path) as z:
            manifest = {name: digest for digest, name in
                        (line.split("  ", 1) for line in z.read("SHA256SUMS").decode().splitlines())}
            if sorted(z.namelist()) != sorted([*manifest, "SHA256SUMS"]):
                raise ValueError("发布包目录与清单不符")
            for name, digest in manifest.items():
                if hashlib.sha256(z.read(name)).hexdigest() != digest:
                    raise ValueError("发布包校验失败 " + name)
            app = z.read("app-0x010000.bin")
    else:
        app = path.read_bytes()
    validate_app(app, 5, 0x3B0000)
    return app


def check(app, data, name, required=True):
    if (data in app) != required:
        raise ValueError(("缺少或像素不符 " if required else "未裁减 ") + name)


def check_pets(app, picture, expanded):
    sprites, spans, atlas = bytearray(144*4), bytearray(), bytearray()
    for i in (*range(24, 38), *range(100, 128), *range(137, 144)):
        w, h, pixels = picture(i)
        struct.pack_into("<HBB", sprites, i*4, len(spans)//4, w, h)
        for row in struct.iter_unpack(f"<{w}H", pixels):
            visible = [x for x, c in enumerate(row) if c != 0xf81f]
            start, end = (visible[0], visible[-1]+1) if visible else (w,w)
            spans.extend(struct.pack("<I", len(atlas)//2 | start<<18 | end<<25))
            atlas.extend(struct.pack(f"<{end-start}H", *row[start:end]))
        if not expanded and i != 140:  # 农场与萌宠共用爱心
            check(app, pixels, f"萌宠精灵 {i}", False)
            check(app, zlib.compress(pixels, 9), f"萌宠精灵压缩块 {i}", False)
    check(app, sprites, "萌宠索引", expanded)
    check(app, spans, "萌宠行跨度", expanded)
    check(app, atlas, "萌宠无损图集", expanded)


def check_extension(app, backgrounds, expanded):
    palettes, rows, payload = bytearray(), bytearray(), bytearray()
    total = peak = 0
    for i, pixels in enumerate(backgrounds):
        source = struct.unpack("<57600H", pixels)
        table, offsets, encoded, error, worst = pack_extra(source)
        check(app, encoded, f"扩展背景 {i}", expanded)
        if not expanded:
            continue
        palettes.extend(struct.pack("<254H", *table))
        rows.extend(struct.pack("<240I", *(len(payload)+v for v in offsets)))
        payload.extend(encoded)
        # 逐行从字节流重建，验证每行可以直接寻址，逐像素核算色差。
        at = diff = maximum = 0
        changes = {}
        for y in range(240):
            if offsets[y] != at:
                raise ValueError("扩展背景行索引异常")
            line = []
            while len(line) < 240:
                code = encoded[at]
                at += 1
                if code == 255:
                    line.extend([line[-1]] * encoded[at])
                    at += 1
                elif code == 254:
                    line.append(struct.unpack_from("<H", encoded, at)[0])
                    at += 2
                else:
                    line.append(table[code])
            if len(line) != 240:
                raise ValueError("背景行溢出")
            for a,b in zip(source[y*240:y*240+240], line):
                if a == b:
                    continue
                if (a,b) not in changes:
                    d = [abs(x-y) for x,y in zip(rgb(a),rgb(b))]
                    changes[a,b] = sum(d), max(d)
                amount, delta = changes[a,b]
                diff += amount
                maximum = max(maximum,delta)
        if at != len(encoded) or (diff, maximum) != (error, worst) or maximum > 16:
            raise ValueError("扩展背景解码或色差异常")
        total += diff
        peak = max(peak, maximum)
    if expanded:
        check(app, palettes, "扩展调色板")
        check(app, rows, "扩展行索引")
        check(app, payload, "萌宠、城市、信仰连续背景")
        print(f"扩展背景通道平均绝对偏差 {total/(20*57600*3):.3f}/255，最大 {peak}/255")


def check_art(app, expanded):
    # 走 S3 的目录和解压路径得到参考像素，避免用 C3 的头文件自证。
    box = package(S3 / "art/box.z")

    def picture(i):
        pos, n, w, h = struct.unpack_from("<IIHH", box, 16 + i*12)
        return w, h, zlib.decompress(box[pos:pos+n])

    # 固件中精灵索引的偏移以 16 位像素为单位。
    index, atlas = bytearray(), bytearray()
    for i in (*range(18, 24), *range(128, 137), 140):
        w, h, pixels = picture(i)
        index.extend(struct.pack("<HBB", len(atlas)//2, w, h))
        atlas.extend(pixels)
    check(app, index, "16 个精灵的索引")
    check(app, atlas, "作物、田地、小鸡、蝴蝶和爱心")
    check_pets(app, picture, expanded)

    # 比较完整图块，包含背景顺序与全部 2880 行的随机访问偏移。
    rows, data = bytearray(), bytearray()

    def background(name, pixels, keep):
        encoded = bytearray()
        for row in struct.iter_unpack("<240H", pixels):
            if keep:
                rows.extend(struct.pack("<I", (len(data) + len(encoded))//2))
            words = pack_row(row)
            encoded.extend(struct.pack(f"<{len(words)}H", *words))
        check(app, encoded, name, keep)
        if keep:
            data.extend(encoded)
        else:
            check(app, zlib.compress(pixels, 9), name + " 的 S3 压缩块", False)

    extra = []
    for i in range(12):
        pixels = picture(i)[2]
        background(f"CBX1 背景 {i}", pixels, i < 6)
        if i >= 6:
            extra.append(pixels)
    # 按 S3 worldpack 的尺寸与 RGB565 标准重建 20 张参考图。
    for i in (*range(12), 18, *range(12,18), 19):
        with Image.open(S3 / "art/worlds" / f"{i:02}.webp") as source:
            img = source.convert("RGB").resize((240, 240), Image.LANCZOS)
            pixels = [(r>>3)<<11 | (g>>2)<<5 | b>>3 for r, g, b in img.getdata()]
        raw = struct.pack("<57600H", *pixels)
        background(f"worldart 背景 {i}", raw, i < 6)
        if i >= 6:
            extra.append(raw)
    check(app, rows, "背景行索引")
    check(app, data, "烟花、农场、草原、夜市连续背景")
    check_extension(app, extra, expanded)


def check_sky(app):
    source = (S3 / "docs/prototype/space.js").read_text("utf8")
    charts = json.loads(source.split("const figures=", 1)[1].split(";", 1)[0])
    points = bytearray()
    for i, (dots, path) in enumerate(charts[:24]):
        for dot in dots:
            points.extend(dot)
        check(app, path.encode() + b"\0", f"星图连线 {i}")
    check(app, points, "24 张星图的星点")
    stride = 228 * 44 // 2
    labels = zlib.decompress((S3 / "art/skytext.z").read_bytes()[32:])
    check(app, labels[:24*stride] + labels[-stride:], "24 组星图字幕和问答提示")


def check_limits(app):
    check(app, b'"weatherAvailable":0', "天气禁用标志")
    # 共享 CSP 白名单可能保留域名。检查实际请求路径、音频驱动设置和素材字节。
    for key in (b"/v1/forecast?", b"speaker-v1", b"alarm-v1", b"CyberBox sound library"):
        check(app, key, key.decode(), False)
    for path in (S3 / "art/speaker").glob("*.wav"):
        with wave.open(str(path), "rb") as clip:
            check(app, clip.readframes(clip.getnframes()), path.name, False)
    for match in re.finditer(b"\x1f\x8b\x08", app):
        try:
            page = zlib.decompress(app[match.start():], 31)
        except zlib.error:
            continue
        if page.lower().startswith(b"<!doctype html"):
            expanded = "赛博萌宠".encode() in page
            for name in ("赛博鱼缸", "赛博烟花", "赛博农场", "赛博草原", "赛博星海", "赛博夜市"):
                check(page, name.encode(), name)
            for name in ("赛博萌宠", "赛博之城", "信仰之光"):
                check(page, name.encode(), name, expanded)
            for key in (b"open-meteo.com", b"navigator.geolocation", b"soundList", b"soundVolume"):
                check(page, key, "控制台 " + key.decode(), False)
            return expanded
    raise ValueError("应用缺少压缩的控制台首页")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("path", type=Path, nargs="+")
    for target in parser.parse_args().path:
        image = application(target)
        expanded = check_limits(image)
        if ("-box-extra" in target.name and not expanded) or ("-box-base" in target.name and expanded):
            raise ValueError("包名和玩法版本不符")
        check_art(image, expanded)
        check_sky(image)
        print(f"{target.name} 通过，应用 {len(image)} B，{32 if expanded else 12} 幅背景、"
              f"{65 if expanded else 16} 个精灵、24 张星图及裁减项已核对")
