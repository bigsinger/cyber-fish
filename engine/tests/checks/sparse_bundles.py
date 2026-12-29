"""S3 可选初装玩法离线验证。可传 --prepared 指向 build_bank.py 的工作目录。

不访问设备。默认使用仓库的九个玩法、CBX1、合成鱼缸背景和小型映射样本。
验证只读区固定，CBP2 两段按需生成，并用固件真实挂载和添加逻辑读写内存。
"""
import argparse
from io import BytesIO
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
from zipfile import ZipFile
import zlib

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import build_bank
import bundlepack
import split_art

A, B = "bundles-a-0x860000.bin", "bundles-b-0xba0000.bin"
FIXED = {"resources-0x400000.bin", "themes-0x800000.bin", "box-0xb00000.bin"}


def prepare(work, prepared):
    if prepared:
        packs = {name: (prepared / "bundles" / (name + ".zip")).read_bytes() for name in bundlepack.IDS}
    else:
        from boxpack import package
        from test_split_art import background_fixture
        prepared = work / "generated"
        packs = bundlepack.official()
        box = split_art.compact(package(ROOT / "art/box.z"))
        extra = split_art.split(box, *background_fixture())
        for name, data in packs.items():
            extra[name]["play.zip"] = data
        files = {name.upper(): (name, "图片/样本.bin", name.encode()) for name in extra}
        build_bank.bank.build(prepared, "s3-speaker", files, build_bank.CAPACITY, build_bank.LABEL,
                              extra=extra, required=bundlepack.IDS)
    # 每个块先由 Python 解压。宿主的 sceneStorage::decode 仅接受已验证的精确字节。
    with (work / "images.dat").open("wb") as out:
        for name, data in packs.items():
            (work / (name + ".zip")).write_bytes(data)
            with ZipFile(BytesIO(data)) as z:
                for entry in z.namelist():
                    if not entry.endswith(".rgbz"):
                        continue
                    block = z.read(entry)
                    if len(zlib.decompress(block)) != 115200:
                        raise ValueError("底图尺寸错误")
                    out.write(struct.pack("<I", len(block)) + block)
    return prepared / "resources", packs


def compile_reader(work, cxx):
    # 原样编译固件分区适配、挂载、nextSlot、image 和 bundleio.h 中的 Store。
    # 后半部的活动玩法设置依赖 NVS 和动画引擎，不属于本测试范围。
    src = (ROOT / "src/bundles.h").read_text("utf8")
    code = src[src.index("namespace packages {"):src.index("struct Profile {")]
    (work / "reader.h").write_bytes((code + "}\n").encode())
    binary = work / ("sparse.exe" if os.name == "nt" else "sparse")
    if Path(cxx).stem.lower() in ("cl", "clang-cl"):
        flags = ["/nologo", "/std:c++14", "/O2", "/EHsc", "/utf-8", "/D_CRT_SECURE_NO_WARNINGS",
                 "/I.", "/I" + str(ROOT / "src"), "/Fe" + str(binary)]
    else:
        flags = ["-std=c++14", "-O2", "-I.", "-I", str(ROOT / "src"), "-o", str(binary)]
    env = dict(os.environ, TEMP=str(work), TMP=str(work), TMPDIR=str(work))
    subprocess.run([cxx, *flags, str(HERE / "sparse_bundles.cpp")], check=True, cwd=work, env=env)
    return binary


def run(work, binary, folder, packs):
    full = build_bank.assemble(folder)
    def keys(selected):
        size=8192+sum((len(packs[k])+4095)//4096*4096 for k in selected)
        return FIXED | ({A,B} if size>bundlepack.FIRST else {A})

    if set(full) != keys(packs) or full != build_bank.assemble(folder, list(bundlepack.IDS)):
        raise AssertionError("未指定玩法时应生成完整的出厂镜像")
    for invalid in ([], ["city", "city"], ["unknown"]):
        try:
            bundlepack.seed_data(packs, invalid)
        except ValueError:
            continue
        raise AssertionError(f"未拒绝无效列表 {invalid}")
    # 单一首槽、单一末槽、留孔、多大图。旧全图包跨两段，精简版只占首段。
    for selected in (["aquarium"], ["faith"], ["city", "farm", "faith"],
                     ["pets", "grassland", "market", "city", "faith"]):
        image = build_bank.assemble(folder, install=selected)
        if set(image) != keys(selected):
            raise AssertionError(f"初装镜像段数异常 {selected}")
        if any(image[name] != full[name] for name in FIXED):
            raise AssertionError("初装筛选改变了固定映射或基础图集")
        expected = bundlepack.seed_data(packs, selected[::-1])
        if (image[A], image.get(B, b"")) != expected:
            raise AssertionError("镜像受输入顺序影响，或与运行包字节不符")
        mask = sum(1 << bundlepack.IDS.index(name) for name in selected)
        case = work / str(mask)
        case.mkdir()
        for name, path in ((A, "a.bin"), (B, "b.bin")):
            if name in image:
                (case / path).write_bytes(image[name])
        subprocess.run([str(binary), str(mask)], check=True, cwd=case)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prepared", type=Path, help="build_bank.py 准备好的 S3 工作目录")
    args = parser.parse_args()
    cxx = os.environ.get("CXX") or shutil.which("cl") or shutil.which("g++") or shutil.which("clang++")
    if not cxx:
        parser.error("请在 C++ 开发环境中运行，或设置 CXX")
    with tempfile.TemporaryDirectory(prefix="sparse-cbp2-") as temp:
        work = Path(temp)
        run(work, compile_reader(work, cxx), *prepare(work, args.prepared))


if __name__ == "__main__":
    main()
