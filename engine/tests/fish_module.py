"""离线比较两套鱼缸实现。使用 x64 Native Tools 开发者命令行或安装有 g++ 的终端。

在仓库根目录运行，若已有 S3 构建工作目录可直接用于第二步。
python -B engine/tools/build_bank.py --prepare-only --work E:\\temp\\fish-art
python -B engine/tests/fish_module.py --prepared E:\\temp\\fish-art

桌面测试不读取硬件、私钥或网络。另用 play_modules.py --check 验证 Xtensa 发行件。
"""
import argparse
import ctypes as ct
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
ENGINE = HERE.parent
SUFFIX = ".dll" if os.name == "nt" else ".so"


def build(cxx, prepared, work):
    # freestanding 的内存函数由设备宿主提供。桌面动态库直接链接 CRT。
    raw = (ENGINE / "modules/fish.cpp").read_text("utf8")
    lines = [line for line in raw.splitlines() if not line.startswith((
        'extern "C" void *mem', 'extern "C" size_t strlen', '#define fabsf'))]
    export = '__declspec(dllexport)' if os.name == "nt" else '__attribute__((visibility("default")))'
    marker = 'extern "C" int play('
    if raw.count(marker) != 1:
        raise ValueError("请检查鱼缸模块的入口名")
    src = "\n".join(lines).replace(marker, f'extern "C" {export} int play(')
    unit = work / "unit.cpp"
    unit.write_bytes(src.encode())
    msvc = Path(cxx).stem.lower() in ("cl", "clang-cl")
    includes = [ENGINE / "src", prepared / "src"]
    for name, code in (("unit", unit), ("builtin", HERE / "fish_module.cpp"),
                       ("module", HERE / "fish_module.cpp")):
        target = work / (name + SUFFIX)
        if msvc:
            flags = ["/nologo", "/LD", "/O2", "/EHsc", "/utf-8", "/std:c++17",
                     "/Fo"+name+".obj", "/Fe"+str(target)]
        else:
            flags = ["-std=c++17", "-O2", "-fPIC", "-shared", "-fvisibility=hidden",
                     "-o", str(target)]
        if name == "module":
            flags.append(("/D" if msvc else "-D") + "CYBER_FISH_ABI=1")
        flags.extend(("/I" if msvc else "-I")+str(d) for d in includes)
        subprocess.run([cxx, *flags, str(code)], cwd=work, check=True)


def compare(work, prepared):
    art = (prepared / "art/themes.bin").read_bytes()
    images = ct.create_string_buffer(art)
    unit = ct.CDLL(str(work / ("unit"+SUFFIX)))
    entry = ct.cast(unit.play, ct.c_void_p)
    drivers = []
    for name, pointer in (("builtin", None), ("module", entry)):
        lib = ct.CDLL(str(work / (name+SUFFIX)))
        lib.openTank.argtypes = [ct.c_void_p, ct.c_void_p, ct.c_uint]
        lib.stepTank.argtypes = [ct.c_uint]+[ct.c_void_p]*4
        if not lib.openTank(pointer, images, len(art)):
            raise RuntimeError(f"{name} 初始化失败")
        drivers.append((lib, ct.create_string_buffer(240*240*2), ct.create_string_buffer(8192),
                        ct.create_string_buffer(1464), (ct.c_uint32*4)()))
    for n in range(2400):
        outputs = []
        for lib, frame, sample, save, counters in drivers:
            size = lib.stepTank(n, frame, sample, save, counters)
            if not 0 < size <= len(sample):
                raise AssertionError(f"第 {n} 帧的位姿长度异常")
            outputs.append((frame.raw, sample[:size], save.raw, list(counters)))
        if outputs[0] != outputs[1]:
            for i, key in enumerate(("像素", "网页位姿", "养成存档", "事件状态")):
                if outputs[0][i] != outputs[1][i]:
                    raise AssertionError(f"第 {n} 帧的{key}不同")
    if not all(outputs[1][-1][2:]):
        raise AssertionError("钓鱼应覆盖上钩和脱钩")
    if not drivers[1][0].checkRelease():
        raise AssertionError("卸载后仍在运行鱼缸")
    print("2,400 帧、138,240,000 个像素、位姿包、养成存档、事件和卸载检查通过")


def main():
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    cli.add_argument("--prepared", required=True, type=Path, help="已有 S3 素材的工作目录")
    args = cli.parse_args()
    prepared = args.prepared.resolve()
    if not all((prepared / f).is_file() for f in ("src/meadowdata.h", "src/reefdata.h", "art/themes.bin")):
        cli.error("请先按 --help 运行 build.py --prepare-only")
    cxx = os.environ.get("CXX") or shutil.which("cl") or shutil.which("g++")
    if not cxx:
        cli.error("需要 MSVC x64 开发者命令行或 g++")
    # Windows 上用子进程独占 DLL，退出后临时目录可以正常删除。
    with tempfile.TemporaryDirectory(prefix="fish-module-") as tmp:
        work = Path(tmp).resolve()
        build(cxx, prepared, work)
        subprocess.run([sys.executable, "-B", "-c",
                        "import sys;from pathlib import Path;from fish_module import compare;"
                        "compare(Path(sys.argv[1]),Path(sys.argv[2]))",
                        str(work), str(prepared)], cwd=HERE, check=True)


if __name__ == "__main__":
    main()
