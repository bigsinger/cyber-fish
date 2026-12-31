"""离线生成 S3 玩法包，用真实的 ZIP 解析器和目录逻辑模拟闪存。无设备或网络访问。"""
from io import BytesIO
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZIP_STORED, ZipFile, ZipInfo
import argparse
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import warnings
import wave
import zlib

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import bundlepack as pack
import plugcatalog


def archive(entries, compression=ZIP_STORED):
    out = BytesIO()
    with warnings.catch_warnings(), ZipFile(out, "w") as z:
        warnings.simplefilter("ignore", UserWarning)  # 重复条目属于故意构造的反例
        for name, data in entries:
            z.writestr(ZipInfo(name), data, compress_type=compression)
    return out.getvalue()


def make_negative_cases(tiny, asset):
    # 对清单重新计算 ZIP CRC，确保失败来自语义校验。
    with ZipFile(BytesIO(tiny)) as z:
        raw = z.read("manifest.json")
    meta = json.loads(raw)
    for k, v in (("api", 3), ("width", 239), ("height", 241), ("id", "cyber.farm"),
                 ("id", "_test"), ("id", "a" * 32), ("elements", 1 << 15),
                 ("name", "花" * 16), ("name", "<b>"), ("version", "2.0."),
                 ("durations", "1000,1000"), ("durations", "1000," * 7 + "60001"),
                 ("durations", "499," + "1000," * 6 + "1000"), ("renderer", "missing"),
                 ("unexpected", 1)):
        data = json.dumps({**meta, k: v}, ensure_ascii=False).encode()
        yield archive([("manifest.json", data)])
    for data in (b"{}", b'{"api":2,' + raw[1:], b"\xff", raw + b"!", raw.ljust(1025),
                 raw.replace(meta["name"].encode(), b"\xc0\x80"),
                 raw.replace(meta["name"].encode(), b"\xed\xa0\x80")):
        yield archive([("manifest.json", data)])
    entry = ("manifest.json", raw)
    yield archive([entry, entry])
    yield archive([entry], ZIP_DEFLATED)
    for name, data in (("bad/path", b"1"), ("main.lua", b"x"), ("effect.wav", b"RIFF"),
                       ("element.rgbz", zlib.compress(b"bad")), ("scenes/0.rgbz", asset),
                       ("scenes/10.rgbz", asset)):
        yield archive([entry, (name, data)])
    grass = json.dumps(pack.manifest(4), ensure_ascii=False).encode()
    yield archive([("manifest.json", grass)])
    yield archive([("manifest.json", grass)] + [(f"scenes/{i}.rgbz", asset) for i in range(3)])
    yield tiny[:-1]
    yield tiny + b"!"
    yield tiny[:60]
    yield tiny.ljust(pack.MAX_SIZE + 1)
    # 本地文件头、负载、中央目录、记录偏移、EOCD 数量和大小发生变化。
    central = tiny.index(b"PK\x01\x02")
    for offset in (0, 6, 8, 28, 44, central, central + 16, central + 24, central + 42,
                   central + 46, -22, -18, -14, -12, -10, -6, -2):
        data = bytearray(tiny)
        data[offset] ^= 1
        yield data


def invalid_scene_masks(data):
    """每个变体都有合法 ZIP 校验值，板端必须按原槽号和位图一一匹配。"""
    with ZipFile(BytesIO(data)) as z:
        files = {k:z.read(k) for k in z.namelist()}
    key = pack.SCENE_MASK
    if key not in files:
        return
    mask = files[key]
    bits = int.from_bytes(mask,"little")
    for bad in (mask[:1],mask+b"!",b"\0\0",b"\xff\xff",(bits & (bits-1)).to_bytes(2,"little")):
        yield archive({**files,key:bad}.items())
    yield archive([*files.items(),(key,mask)])
    yield archive([(n,v) for n,v in files.items() if n != key])
    yield archive([(n,v) for n,v in files.items() if n != "scenes/0.rgbz"])
    yield archive([*files.items(),("scenes/1.rgbz",files["scenes/0.rgbz"])])


def fixtures(work, prepared):
    (work / "art").mkdir()
    modules = False
    if prepared:
        with ZipFile(prepared / "bundles/farm.zip") as source:
            modules = "play.bin" in source.namelist()
    packs = pack.official(modules=modules)
    pack.seed(packs, work)
    if prepared:
        for name in ("art/bundles-a.bin", "art/bundles-b.bin", *("bundles/" + x + ".zip" for x in packs)):
            if (work / name).read_bytes() != (prepared / name).read_bytes():
                raise AssertionError("构建产物不匹配 " + name)

    # 用实际打包工具创建第十个玩法，包含独立音效与透明图块。音频全为数字零。
    folder = work / "custom"
    folder.mkdir()
    obj = dict(pack.manifest(2), id="test.garden", name="测试小花园", version="1.0.0")
    (folder / "manifest.json").write_text(json.dumps(obj, ensure_ascii=False), encoding="utf8")
    with wave.open(str(folder / "effect.wav"), "wb") as f:
        f.setparams((1, 2, 16000, 0, "NONE", ""))
        f.writeframes(bytes(32000))
    # 仅用于测试透明像素和原生 RGB565 色键，临时目录退出即销毁。
    from PIL import Image
    with Image.new("RGBA", (64, 64), (255, 120, 0, 255)) as im:
        im.putpixel((0, 0), (0, 0, 0, 0))
        im.save(folder / "element.png")
    first = pack.custom(folder)
    # 用真实的原始全彩图块验证空间不足时的行为，不假设压缩包仍然很大。
    legacy = pack.build(pack.manifest(8), [pack.image(ROOT/"art/worlds"/f"{i:02d}.webp", 240)
                                           for i in pack.IMAGES[8]])
    (work / "full-color.zip").write_bytes(legacy)
    (work / "garden.zip").write_bytes(first)
    (work / "upgrade.zip").write_bytes(pack.build(dict(obj, version="1.0.1", elements=1), []))
    (work / "wrong.zip").write_bytes(pack.build(dict(pack.manifest(1), id=obj["id"]), []))
    for slot in range(7):
        (work / f"extra{slot}.zip").write_bytes(pack.build(dict(obj, id=f"test.extra{slot}"), []))

    # 宿主没有 ESP ROM 的 miniz。Python 先逐字节解压验证，C++ 模拟层仅接收
    # 这些已验证的原始压缩块和指定的输出长度，图像错误不会误过。
    with (work / "images.dat").open("wb") as out:
        for data in (*packs.values(), first, legacy):
            with ZipFile(BytesIO(data)) as z:
                for name in z.namelist():
                    if not name.endswith(".rgbz"):
                        continue
                    block = z.read(name)
                    expected = 8192 if name == "element.rgbz" else 115200
                    assert len(zlib.decompress(block)) == expected
                    out.write(struct.pack("<II", expected, len(block)) + block)
    with ZipFile(BytesIO(first)) as z:
        asset = z.read("element.rgbz")
        assert zlib.decompress(asset)[:4] == struct.pack("<HH", 0xf81f, 0xfbc0)
        assert z.read("effect.wav")[44:] == bytes(32000)
    # 合法图号、压缩块和校验值也不能越过版本或渲染器限制。
    with ZipFile(BytesIO(legacy)) as f:
        tile = f.read("scenes/0.rgbz")
    one = [(pack.SCENE_MASK, b"\1\0"), ("scenes/0.rgbz", tile)]
    grass, policy = pack.official_policy(4)
    invalid_modes = [archive([("manifest.json", json.dumps(pack.manifest(8), ensure_ascii=False).encode()), *one]),
                     archive([("manifest.json", json.dumps(grass, ensure_ascii=False).encode()), *one,
                              ("policy.bin", policy)])]
    with (work / "bad.dat").open("wb") as out:
        from itertools import chain
        for invalid in chain(make_negative_cases(packs["fireworks"], asset), invalid_modes,
                             invalid_scene_masks(packs["pets"]), invalid_scene_masks(packs["faith"])):
            out.write(struct.pack("<I", len(invalid)))
            out.write(invalid)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--prepared", type=Path, help="额外逐字节核对 S3 构建目录中的 9 个 ZIP 和两段初始镜像")
    args = ap.parse_args()
    cxx = os.environ.get("CXX") or next((shutil.which(c) for c in ("cl", "g++", "clang++") if shutil.which(c)), None)
    if not cxx:
        ap.error("请在 C++ 开发环境运行，或设置 CXX 指向编译器")
    with tempfile.TemporaryDirectory(prefix="box-bundle-") as temp:
        work = Path(temp)
        fixtures(work, args.prepared)
        binary = work / ("bundles.exe" if os.name == "nt" else "bundles")
        if Path(cxx).stem.lower() in ("cl", "clang-cl"):
            flags = ["/nologo", "/std:c++14", "/O2", "/EHsc", "/utf-8", "/D_CRT_SECURE_NO_WARNINGS",
                     "/I" + str(ROOT / "src"), "/Fe" + str(binary)]
        else:
            flags = ["-std=c++11", "-O2", "-I", str(ROOT / "src"), "-o", str(binary)]
        subprocess.run([cxx, *flags, str(HERE / "bundles.cpp")], cwd=work, check=True)
        subprocess.run([str(binary)], cwd=work, check=True)
        data = (work / "shared.bin").read_bytes()
        raw = bytearray(b"\xff" * 0x1000000)
        raw[0x860000:0xA00000] = data[:0x1A0000]
        raw[0xBA0000:0xD00000] = data[0x1A0000:]
        _, index = plugcatalog.checked(raw)
        assert index[:8] == plugcatalog.SHARED
        name, current, prior, *_ = plugcatalog.PLUGIN.unpack_from(index, 1028)
        assert name.rstrip(b"\0") == b"test.one"
        assert current == (work / "upgrade.zip").stat().st_size
        assert prior == (work / "garden.zip").stat().st_size
        print("PASS firmware CBP3 catalog and ZIPs verified by the migration tooling")


if __name__ == "__main__":
    main()
