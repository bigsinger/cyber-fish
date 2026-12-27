"""验证实际 C3 盒子构建的控制、轮换及存档，并逐像素对照鱼缸外各玩法的整帧与条带。"""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile


def check(work):
    work = work.resolve()
    tests = Path(__file__).resolve().parent
    src = work.resolve() / "src"
    if not (src / "c3gameart.h").exists():
        raise SystemExit("请指定已生成 C3 盒子资源的工作副本，如 local-box-base 或 local-box-extra")
    expanded = "-DCYBERBOX_C3_EXPANDED=1" in (work / "platformio.ini").read_text("utf-8")
    compiler = os.getenv("CXX") or shutil.which("cl") or shutil.which("g++") or shutil.which("clang++")
    if not compiler:
        raise SystemExit("请使用 C++ 开发者终端或配置 CXX")
    msvc = Path(compiler).stem.lower() in ("cl", "clang-cl")
    with tempfile.TemporaryDirectory(prefix="games-",dir=work) as tmp:
        def build(name):
            source = tests / ("modes.cpp" if name=="modes" else "games.cpp")
            out = str(Path(tmp).resolve() / (name + (".exe" if os.name == "nt" else "")))
            defines = ["FISH_C3=1", "FISH_EXTRA=0", "FISH_NO_WEATHER=1", "CYBERBOX_C3=1"]
            if expanded:
                defines.append("CYBERBOX_C3_EXPANDED=1")
            if name=="whole":
                defines.append("FISH_FULL_TEST=1")
            if msvc:
                flags = ["/nologo", "/std:c++14", "/utf-8", "/O2", "/EHsc", "/UNDEBUG", "/D_CRT_SECURE_NO_WARNINGS",
                         "/I"+str(src), "/Fe"+out] + ["/D"+d for d in defines]
            else:
                flags = ["-std=c++14", "-O2", "-UNDEBUG", "-I", str(src),
                         "-o", out] + ["-D"+d for d in defines]
            subprocess.run([compiler,*flags,str(source)],cwd=tmp,check=True)
            return out
        subprocess.run([build("modes")],cwd=tmp,check=True)
        reference, bands = build("whole"), build("strips")
        with tempfile.TemporaryFile(dir=tmp) as frames:
            subprocess.run([reference],cwd=tmp,stdout=frames,check=True)
            frames.seek(0)
            subprocess.run([bands],cwd=tmp,stdin=frames,check=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("work",type=Path)
    check(parser.parse_args().work)
