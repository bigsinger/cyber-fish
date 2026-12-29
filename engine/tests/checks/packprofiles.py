"""S3 包状态与按玩法存档回归，不接硬件。使用开发者终端或 CXX 指定编译器。"""
from pathlib import Path
import argparse
import json
import wave
import zlib
import os
import shutil
import subprocess
import sys
import tempfile
import time

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--prepared", type=Path, required=True, help="build.py 准备好的 S3 工作目录")
    cli.add_argument("--interrupted", action="store_true", help="另测切换途中模拟断电")
    args = cli.parse_args()
    prepared = args.prepared.resolve() / "src"
    if not (prepared / "meadowdata.h").is_file():
        cli.error("请先执行 S3 build.py --prepare-only")
    sys.path.insert(0, str(ROOT / "tools"))
    import bundlepack as pack
    compiler = os.environ.get("CXX") or shutil.which("cl") or shutil.which("g++")
    if not compiler:
        cli.error("请使用 C++ 开发者命令行")
    msvc = Path(compiler).stem.lower() in ("cl", "clang-cl")
    base = Path(tempfile.gettempdir())
    with tempfile.TemporaryDirectory(prefix="cbp-profile-", dir=base) as tmp:
        work = Path(tmp)
        for name in ("esp_partition.h", "esp_rom_crc.h"):
            (work / name).write_text("#pragma once\n", encoding="ascii")
        # 基础玩法均无图，主题小图另用固定图块校验。
        for i in (0, 1, 2, 5):
            (work / f"{i}.zip").write_bytes(pack.build(pack.manifest(i), []))
        for key, i, mask in (("a", 2, 3), ("b", 2, 5), ("c", 2, 9), ("fish", 0, 7)):
            meta = dict(pack.manifest(i), id="test." + key, name=key, elements=mask)
            (work / (key + ".zip")).write_bytes(pack.build(meta, []))
        (work / "element.rgbz").write_bytes(zlib.compress(bytes(8192)))
        with wave.open(str(work / "effect.wav"), "wb") as effect:
            effect.setparams((1, 2, 16000, 0, "NONE", ""))
            effect.writeframes(bytes(3200))
        refs = ["public/notes/2", "public/notes/3", "public/audio/2", "public/audio/5",
                "theme/effect.wav", "theme/element.rgbz"]
        refs.extend(dict(ref=f"public/decor/{n}", x=110, y=132) for n in (10, 11, 32, 40, 41))
        (work / "resources.json").write_text(json.dumps(refs), encoding="utf8")
        meta = dict(pack.manifest(2), id="test.resources")
        (work / "refs.zip").write_bytes(pack.build(meta, [], pack.attachments(work)))
        (work / "resources.json").write_text('["public/audio/6"]', encoding="utf8")
        (work / "update.zip").write_bytes(pack.build(meta, [], pack.attachments(work)))
        src = ROOT / "src"
        logic = (src / "boxgame.h").read_text("utf8")
        logic = logic[logic.index("enum Mode {"):logic.index("} // namespace boxgame")]
        stub = (HERE / "packprofiles.cpp").read_text("utf8")
        unit = work / "packprofiles.cpp"
        unit.write_bytes(stub.replace("// INSERT_BOXGAME", logic).encode("utf8"))
        binary = work / ("profiles.exe" if os.name == "nt" else "profiles")
        if msvc:
            flags = ["/nologo", "/std:c++14", "/O2", "/EHsc", "/utf-8", "/D_CRT_SECURE_NO_WARNINGS",
                     "/Fe" + str(binary)]
        else:
            flags = ["-std=c++14", "-O2", "-o", str(binary)]
        flags.extend(("/I" if msvc else "-I") + str(d) for d in (work, src, prepared))
        subprocess.run([compiler, *flags, str(unit)], cwd=work, check=True)
        subprocess.run([str(binary)], cwd=work, check=True)
        if args.interrupted:
            subprocess.run([str(binary), "--interrupted"], cwd=work, check=True)
        # Windows 退出进程后可能延迟释放映像句柄，等待句柄关闭再交给临时目录清理。
        if os.name == "nt":
            for _ in range(20):
                try:
                    binary.unlink()
                    break
                except PermissionError:
                    time.sleep(.1)


if __name__ == "__main__":
    main()
