"""桌面验证 FSR1、FSR2 和原始量化像素的一致性。"""
import argparse
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "tools"))
import portable_art as art


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--kit", type=Path, help="可选，校验指定的干净安装目录")
    cli.add_argument("--work", type=Path, required=True)
    cli.add_argument("--packages", type=Path, required=True)
    cli.add_argument("--public", action="store_true", help="使用 C3 自绘版资源，不读取原厂安装输入")
    args = cli.parse_args()
    compiler = os.environ.get("CXX") or shutil.which("cl") or shutil.which("g++") or shutil.which("clang++")
    if not compiler:
        cli.error("请在 C++ 开发人员终端执行，或通过 CXX 指定编译器。")
    if args.public:
        sys.path.insert(0, str(art.REPO / "ports/esp32-c3/tools"))
        import public_art
        basic = public_art.basic(args.work)
    elif args.kit:
        basic = art.basic(args.kit)
    else:
        from art_archive import pixel_art
        source, _ = pixel_art()
        basic = art.basic_images(source)
    extra = art.extras(args.work)
    data = bytearray()
    for source, images in (((args.packages/"base.fsr").read_bytes(), basic),
                           ((args.packages/"extra.fsr").read_bytes(), extra),
                           (art.encode(extra), extra)):
        data.extend(struct.pack("<I", len(source)))
        data.extend(source)
        for variants in images:
            for rows in variants:
                for row in rows:
                    for c in row:
                        data.extend(c.to_bytes(3, "little"))
    with tempfile.TemporaryDirectory(prefix="fsr-check-") as temp:
        binary = str(Path(temp) / ("check.exe" if os.name == "nt" else "check"))
        if Path(compiler).stem.lower() in ("cl", "clang-cl"):
            flags = ["/nologo", "/utf-8", "/EHsc", "/O2", "/UNDEBUG", "/Fe"+binary]
        else:
            flags = ["-std=c++11", "-O2", "-UNDEBUG", "-o", binary]
        subprocess.run([compiler, *flags, str(HERE/"portable.cpp")], cwd=temp, check=True)
        subprocess.run([binary], input=data, cwd=temp, check=True)


if __name__ == "__main__":
    main()
