"""主机逐字节对照原生内嵌数据与 CBR1 映射内容。接受 build_bank.py 或 build.py 的工作目录。"""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT.parent / "engine")]
import extract_resources
import resourcebank as bank


def prepare(work, prepared):
    src = work / "src"
    src.mkdir()
    for header in (prepared / "src").glob("*.h"):
        shutil.copyfile(header, src / header.name)
    marker = ".cyber-fish-work"
    shutil.copyfile(prepared / marker, work / marker)
    if (src / "webdata.h").read_text("utf8").startswith(extract_resources.MARK):
        folder = prepared
    else:
        # 老版 build.py 目录没有 CBR1。只在测试副本内提取、打包。
        folder = work
        files = extract_resources.extract(work)
        bank.build(work, "s3-test", files, 0x400000, "resources", required=bank.IDS)
    plan, parts = bank.read(folder / "resources")
    data = bank.image(plan, parts)
    if data != (folder / "art/resources.bin").read_bytes():
        raise ValueError("资源包重组结果与映射镜像不一致")
    (work / "resources.bin").write_bytes(data)
    speaker = "speaker" in (work / marker).read_text("utf8")
    print(f"{plan['target']}  {len(bank.mapped(plan))} 项，映射镜像 {len(data):,} 字节", flush=True)
    return speaker


def compare(work, compiler, speaker):
    msvc = Path(compiler).stem.lower() in ("cl", "clang-cl")
    cpp = str(HERE / "resource_content.cpp")
    for name in ("embedded", "mapped"):
        defs = ["CYBERBOX_S3"]
        if speaker:
            defs.append("TEST_SPEAKER")
        if name == "mapped":
            defs.append("CYBER_S3_BANK")
        binary = work / (name + (".exe" if os.name == "nt" else ""))
        if msvc:
            flags = ["/nologo", "/std:c++14", "/O2", "/EHsc", "/utf-8", "/D_CRT_SECURE_NO_WARNINGS",
                     "/Isrc", "/Fe" + str(binary)]
        else:
            flags = ["-std=c++14", "-O2", "-Isrc", "-o", str(binary)]
        flags += [("/D" if msvc else "-D") + d for d in defs]
        subprocess.run([compiler, *flags, cpp], cwd=work, check=True)
        subprocess.run([str(binary), name+".dat"], cwd=work, check=True)
    embedded = (work / "embedded.dat").read_bytes()
    mapped = (work / "mapped.dat").read_bytes()
    if embedded != mapped:
        raise ValueError("映射读出的内容与原生数组不同")
    print("原生与映射版本逐项一致，含网页图集、田园图集、星图、语录与字模" +
          ("、预置音频" if speaker else ""))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prepared", type=Path, required=True, help="准备好的 S3 工作目录")
    args = parser.parse_args()
    compiler = os.environ.get("CXX") or shutil.which("cl") or shutil.which("g++") or shutil.which("clang++")
    if not compiler:
        parser.error("请使用 C++ 开发者命令行或指定 CXX")
    default = "E:/temp" if os.name == "nt" else tempfile.gettempdir()
    with tempfile.TemporaryDirectory(prefix="cbp-content-", dir=os.environ.get("CYBER_TEST_TMP", default)) as tmp:
        work = Path(tmp)
        compare(work, compiler, prepare(work, args.prepared.resolve()))


if __name__ == "__main__":
    main()
