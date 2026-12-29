"""桌面验证 48 行和 8 行鱼缸渲染及 PLY3 定时动作。两个参数指向仅准备好资源的目录。"""
import argparse
from io import BytesIO
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
from zipfile import ZipFile

from portableplay import ENGINE, archive, bundlepack


def fixtures(work):
    raw = (ENGINE.parent / "packages/themes/aquarium.zip").read_bytes()
    a, b = bundlepack.seed_data({"aquarium": raw}, selected=["aquarium"])
    assert not b
    (work / "factory.bin").write_bytes(a)
    with ZipFile(BytesIO(raw)) as z:
        files = {k: z.read(k) for k in z.namelist()}
    policy = bytearray(files["policy.bin"])
    for i in range(9):
        policy[4:8] = struct.pack("<HBB", 500+125*i, 0, 1 << i if i < 8 else 0)
        data = archive({**files, "policy.bin": policy}.items())
        (work / f"event{i}.zip").write_bytes(data)


def run(cxx, work, prepared, small):
    source = Path(__file__).resolve().with_suffix(".cpp")
    binary = work / ("events.exe" if os.name == "nt" else "events")
    # 只复制生成的图集尺寸，避免混入工作目录中的旧引擎头文件。
    shutil.copyfile(prepared / "src/packedart.h", work / "packedart.h")
    includes = [ENGINE / "src", ENGINE / "tools/portable", work]
    defines = ["FISH_C3=1", "FISH_EXTRA=0", "CYBER_PORTABLE_BANK=1"]
    if small:
        defines.append("FISH_8266=1")
    if Path(cxx).stem.lower() in ("cl", "clang-cl"):
        flags = ["/nologo", "/std:c++14", "/O2", "/EHsc", "/utf-8", "/D_CRT_SECURE_NO_WARNINGS",
                 *("/D"+d for d in defines), *("/I"+str(p) for p in includes), "/Fe"+str(binary)]
    else:
        flags = ["-std=c++14", "-O2", *("-D"+d for d in defines),
                 *("-I"+str(p) for p in includes), "-o", binary]
    shutil.copyfile(prepared / "base.fsr", work / "base.fsr")
    subprocess.run([cxx, *flags, source], cwd=work, check=True)
    subprocess.run([binary], cwd=work, check=True)
    return (work / "frames.bin").read_bytes()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--c3", required=True, type=Path)
    p.add_argument("--esp8266", required=True, type=Path)
    args = p.parse_args()
    cxx = os.getenv("CXX") or shutil.which("cl") or shutil.which("c++") or shutil.which("g++")
    if not cxx:
        p.error("请在 C++ 开发人员终端中运行，或通过 CXX 指定编译器")
    with tempfile.TemporaryDirectory(prefix="portableevents-") as temp:
        work = Path(temp)
        fixtures(work)
        reference = run(cxx, work, args.c3, False)
        thin = run(cxx, work, args.esp8266, True)
        assert reference and reference == thin, "两种条带的输出画面不同"
        print(f"PASS {len(reference)//2} pixels identical")


if __name__ == "__main__":
    main()
