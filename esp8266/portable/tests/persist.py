"""离线编译存储测试。只操作临时文件和模拟的 NOR 数组。"""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tmp", type=Path, default=Path(r"E:\temp") if os.name == "nt" else None)
    args = parser.parse_args()
    here = Path(__file__).resolve().parent
    headers = [here.parent / "src", here.parents[2] / "esp32-s3" / "src"]
    compiler = os.getenv("CXX") or shutil.which("cl") or shutil.which("g++") or shutil.which("clang++")
    if not compiler:
        parser.error("请使用 Visual Studio 开发者终端，或将 CXX 指向支持 C++17 的编译器")
    if args.tmp:
        args.tmp.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="fish-8266-nor-", dir=args.tmp) as folder:
        tmp = Path(folder).resolve()
        env = dict(os.environ, TMP=str(tmp), TEMP=str(tmp), TMPDIR=str(tmp))
        binary = tmp / ("persist.exe" if os.name == "nt" else "persist")
        if Path(compiler).stem.lower() in ("cl", "clang-cl"):
            flags = ["/nologo", "/EHsc", "/O2", "/utf-8", "/std:c++17", "/UNDEBUG",
                     *("/I" + str(p) for p in headers), "/Fe" + str(binary)]
        else:
            flags = ["-std=c++17", "-O2", "-UNDEBUG", *("-I" + str(p) for p in headers), "-o", str(binary)]
        subprocess.run([compiler, *flags, str(here / "persist.cpp")], cwd=tmp, env=env, check=True)
        subprocess.run([str(binary)], cwd=tmp, env=env, timeout=60, check=True)


if __name__ == "__main__":
    main()
