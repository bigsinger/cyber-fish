"""在 MSVC x64 开发人员命令行或安装了 GCC 的环境运行 python -B engine/tests/scene_host.py。
传 --preview 输出.png 可另存四幅由引擎渲染的园艺截图。测试不访问硬件。
"""
import argparse
import ctypes as ct
from io import BytesIO
import os
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from zipfile import ZipFile, ZipInfo
import zlib

from PIL import Image
from test_scene_pack import sample, scene_pack
import native_pack
from test_resource_refs import check_packages

ENGINE = Path(__file__).resolve().parents[1]
GARDEN = ENGINE.parent / "packages/themes/garden.zip"
INFLATE = ct.CFUNCTYPE(ct.c_int, ct.c_void_p, ct.c_uint, ct.c_void_p, ct.c_uint)


@INFLATE
def inflate(src, length, dst, expected):
    """对照 S3 解压接口，拒绝截断、额外尾部和输出长度不符。"""
    try:
        decoder = zlib.decompressobj()
        pixels = decoder.decompress(ct.string_at(src, length), expected+1)
        if not decoder.eof or decoder.unused_data or len(pixels) != expected:
            return 0
        ct.memmove(dst, pixels, expected)
        return 1
    except zlib.error:
        return 0


def compile_host(work):
    includes = [ENGINE / "src", ENGINE / "third_party"]
    core = sorted((ENGINE / "third_party/lua").glob("*.c"))
    source = ENGINE / "tests/scene_host.cpp"
    if os.name == "nt":
        if not shutil.which("cl"):
            raise SystemExit("请使用 Visual Studio x64 开发人员命令行运行。")
        library = work / "scene_host.dll"
        subprocess.run(["cl", "/nologo", "/LD", "/O2", "/EHsc", "/utf-8",
                        *("/I"+str(p) for p in includes), "/Fo"+str(work)+"\\", "/Fe"+str(library),
                        *core, source, "/link", "/IMPLIB:"+str(work/"scene_host.lib")], check=True)
    else:
        library = work / "scene_host.so"
        objects = []
        for path in core:
            obj = work / (path.stem+".o")
            subprocess.run(["cc", "-fPIC", "-O2", "-c", path, "-o", obj], check=True)
            objects.append(obj)
        subprocess.run(["c++", "-shared", "-fPIC", "-O2", "-std=c++17",
                        *("-I"+str(p) for p in includes), source, *objects, "-o", library], check=True)
    return library


def archive(entries):
    out = BytesIO()
    with ZipFile(out, "w") as z:
        for name, value in entries.items():
            z.writestr(ZipInfo(name), value)
    return out.getvalue()


def bad_packages(entries):
    # 变更后重建 ZIP 和校验和，分别覆盖场景表、图块和上传时的 Lua 检查。
    table = entries["scene.bin"]
    first = 24 + 32*(sum(table[4:8])+3)
    rules = first + table[8]*30
    for reason, offset, byte in [
        ("背景数", 4, 0), ("点击动作", 10, 8), ("名称", 24, 60),
        ("图帧数", first+12, 0), ("元素索引", first+13, 16),
        ("变量下标", first+14, 12), ("位移模式", first+20, 5),
        ("规则事件", rules, 11), ("写入变量", rules+4, 12), ("规则概率", rules+7, 0)
    ]:
        altered = table[:offset] + bytes([byte]) + table[offset+1:]
        yield reason, {**entries, "scene.bin": altered}
    yield "缺少图集", {k: v for k, v in entries.items() if k != "atlas.rgbz"}
    yield "图集尺寸", {**entries, "atlas.rgbz": zlib.compress(bytes(8192))}
    yield "背景尾部", {**entries, "scenes/0.rgbz": entries["scenes/0.rgbz"]+b"!"}
    yield "未知文件", {**entries, "extra": b"x"}
    yield "保留 ID", {**entries, "manifest.json": entries["manifest.json"].replace(b"studio.", b"cyber.")}
    for reason, script in [
        ("语法错误", b"function on("), ("脚本过长", b" " * 8193),
        ("缺少回调", b"x=1"), ("二进制头", b"\x1bLua"), ("超出指令预算", b"while true do end")
    ]:
        yield reason, {**entries, "main.lua": script}


def run(library, preview):
    test = ct.CDLL(str(library)).sceneTest
    test.argtypes = [ct.c_char_p, ct.c_uint, ct.c_uint, INFLATE, ct.c_void_p]
    test.restype = ct.c_int
    shots = ct.create_string_buffer(4*240*240*2)
    signal, garden = scene_pack.build(*sample()), GARDEN.read_bytes()
    for mode, data in enumerate((signal, garden), 1):
        if not test(data, len(data), mode, inflate, shots):
            raise AssertionError(f"有效示例 {mode} 被拒绝")
    with ZipFile(BytesIO(garden)) as z:
        entries = {name: z.read(name) for name in z.namelist()}
    failing = b"function on(e) if e==3 then set(0,17) set(12,1) end end"
    runtime = archive({**entries, "main.lua": failing})
    if not test(runtime, len(runtime), 3, inflate, None):
        raise AssertionError("有效的回调声明在上传时被拒绝")
    invalid = [(reason, archive(broken)) for reason, broken in bad_packages(entries)]
    root = ENGINE.parent
    for name in native_pack.bp.IDS:
        row = json.loads((root / "themes/native" / (name + ".json")).read_text("utf8"))
        base = root / "packages/themes" / (name + ".zip")
        raw = native_pack.build(row, base)
        upgraded = native_pack.build(row, base, modules=True)
        published = (GARDEN.parent / (name + ".zip")).read_bytes()
        if published != upgraded or not test(raw, len(raw), 0, inflate, None):
            raise AssertionError(f"{name} 策略与发布包不一致或解析失败")
        with ZipFile(BytesIO(raw)) as z, ZipFile(base) as old:
            files = {k: z.read(k) for k in z.namelist()}
            for k in old.namelist():
                if k != "manifest.json" and k not in native_pack.bp.module_names(native_pack.bp.IDS.index(name)) and files[k] != old.read(k):
                    raise AssertionError(f"{name} 迁移改变了 {k}")
        if not test(upgraded, len(upgraded), 0, inflate, None):
            raise AssertionError(f"{name} 追加策略模块后解析失败")
        with ZipFile(BytesIO(upgraded)) as z:
            if any(z.read(k) != v for k, v in files.items()):
                raise AssertionError(f"{name} 追加模块改变已有策略或素材")
            for key in native_pack.bp.module_names(native_pack.bp.IDS.index(name)):
                if z.read(key) != (root / "themes/modules" / name / key).read_bytes():
                    raise AssertionError(f"{name} 模块与源码目录不符")
        if name == "farm":
            policy = files["policy.bin"]
            for pos, val in ((0, 0), (6, 61), (8, 8), (16, 0), (304, 0)):
                bad = policy[:pos] + bytes([val]) + policy[pos+1:]
                invalid.append((f"无效策略 {pos}", archive({**files, "policy.bin": bad})))
    damaged = bytearray(garden)
    damaged[30+len("manifest.json")] ^= 1
    invalid.extend([("内容校验", bytes(damaged)), ("目录截断", garden[:-1])])
    check_packages(archive, lambda raw: test(raw, len(raw), 0, inflate, None))
    for reason, broken in invalid:
        if test(broken, len(broken), 0, inflate, None):
            raise AssertionError(f"应拒绝：{reason}")
    if preview:
        sheet = Image.new("RGB", (960, 240))
        for i in range(4):
            frame = shots[i*115200:(i+1)*115200]
            sheet.paste(Image.frombytes("RGB", (240, 240), frame, "raw", "BGR;16"), (240*i, 0))
        sheet.save(preview)
    print(f"九份原生策略、信号灯、养花、状态恢复、绘制、Lua 回调及 {len(invalid)} 个异常包拒绝测试通过")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--preview", type=Path)
    cli.add_argument("--worker", type=Path, help=argparse.SUPPRESS)
    args = cli.parse_args()
    if args.worker:
        run(args.worker, args.preview)
    else:
        with tempfile.TemporaryDirectory(prefix="scn3-") as tmp:
            dll = compile_host(Path(tmp))
            # 在单独的进程加载动态库，确保进程退出后 Windows 可以清理临时目录。
            cmd = [sys.executable, "-B", __file__, "--worker", dll]
            if args.preview:
                cmd.extend(["--preview", args.preview])
            subprocess.run(cmd, check=True)
