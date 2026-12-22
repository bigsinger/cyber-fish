"""对比完整帧与 C3 的 48 行条带或 ESP8266 的 8 行条带，全部在桌面进行。"""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

SOURCE = Path(__file__).resolve().with_name("renderer.cpp")


def check(compiler, root, extra, small):
    src = root / "src"
    if not (src / "packedart.h").is_file() or not (src / "pixels.h").is_file():
        raise SystemExit(f"请先准备 {root} 的源码及构建资源")
    print(f"正在检查 {root.name}", flush=True)
    msvc = Path(compiler).stem.lower() in ("cl", "clang-cl")
    with tempfile.TemporaryDirectory(prefix="c3-render-") as temp:
        def build(full):
            name = "reference" if full else "bands"
            exe = str(Path(temp) / (name + (".exe" if os.name == "nt" else "")))
            defines = ["FISH_C3=1", f"FISH_EXTRA={int(extra)}"]
            if full:
                defines.append("FISH_FULL_TEST=1")
            elif small:
                # 以 C3 整帧为参考，验证 ESP8266 专用分支与 30 条带的合成。
                defines.append("FISH_8266=1")
            if msvc:
                flags = ["/nologo", "/std:c++14", "/utf-8", "/O2", "/EHsc", "/UNDEBUG",
                         "/I"+str(src), "/Fe"+exe] + ["/D"+d for d in defines]
            else:
                flags = ["-std=c++14", "-O2", "-UNDEBUG", "-I", str(src),
                         "-o", exe] + ["-D"+d for d in defines]
            subprocess.run([compiler, *flags, str(SOURCE)], cwd=temp, check=True)
            return exe

        full, strips = build(True), build(False)
        with tempfile.TemporaryFile(dir=temp) as frames:
            subprocess.run([full], cwd=temp, stdout=frames, check=True)
            frames.seek(0)
            subprocess.run([strips], cwd=temp, stdin=frames, check=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--work", type=Path, required=True, help="build_c3.py 的 --work 根目录")
    cli.add_argument("--art", choices=("local", "public"), default="local")
    cli.add_argument("--mode", choices=("base", "extra", "both"), default="both")
    cli.add_argument("--esp8266", action="store_true", help="对比 ESP8266 八行路径和 C3 整帧")
    args = cli.parse_args()
    cxx = os.environ.get("CXX") or shutil.which("cl") or shutil.which("g++") or shutil.which("clang++")
    if not cxx:
        cli.error("请在 C++ 开发人员终端中运行，或把 CXX 设为编译器路径")
    for mode in ("base", "extra"):
        if args.mode in ("both", mode):
            check(cxx, args.work.resolve() / f"{args.art}-{mode}", mode == "extra", args.esp8266)
