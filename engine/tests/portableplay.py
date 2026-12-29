"""在主机上用正式鱼缸 ZIP 和 CBP2 镜像测试 4 MiB 读取器。无需开发板或 PlatformIO。"""
from io import BytesIO
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
from zipfile import ZIP_DEFLATED, ZIP_STORED, ZipFile, ZipInfo

ENGINE = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ENGINE / "tools"))
import bundlepack


def archive(entries, method=ZIP_STORED):
    buf = BytesIO()
    with ZipFile(buf, "w") as out:
        for name, data in entries:
            out.writestr(ZipInfo(name), data, compress_type=method)
    return buf.getvalue()


def fixtures(work):
    raw = (ENGINE.parent / "packages/themes/aquarium.zip").read_bytes()
    a, b = bundlepack.seed_data({"aquarium": raw}, selected=["aquarium"])
    assert not b and len(a) <= 0x50000
    (work / "factory.bin").write_bytes(a)
    (work / "original.zip").write_bytes(raw)
    with ZipFile(BytesIO(raw)) as z:
        files = {k: z.read(k) for k in z.namelist()}
    meta = json.loads(files["manifest.json"])
    policy = files["policy.bin"]

    def changed(**fields):
        return json.dumps({**meta, **fields}, ensure_ascii=False).encode()

    fresh = bytearray(policy)
    fresh[4:8] = struct.pack("<HBB", 9345, 5, 129)
    fresh[8] = 4
    fresh[16:48] = bundlepack.label("测试动作")
    updated = {**files, "manifest.json": changed(version="9.8.7"), "policy.bin": fresh}
    (work / "update.zip").write_bytes(archive(reversed(list(updated.items()))))
    # 每条语义反例都重新计算 ZIP 内文件校验值，确认不会仅依赖 CRC 放行。
    invalid = [raw[:-1], raw+b"!", archive(files.items(), ZIP_DEFLATED)]
    for manifest in [changed(api=2), changed(id="studio.aquarium"), changed(width=241),
                     changed(durations="1,2,3"), files["manifest.json"].ljust(1025)]:
        invalid.append(archive({**files, "manifest.json": manifest}.items()))
    for index, value in [(0, 32), (6, 61), (8, 9), (16, 38), (303, 66), (463, 1)]:
        invalid.append(archive({**files, "policy.bin": policy[:index]+bytes([value])+policy[index+1:]}.items()))
    for key, data in [("policy.bin", policy[:-1]), ("play.bin", bytes(340)), ("view.bin", b"fake"),
                      ("../a", policy), ("fish-ui.json", bytes(8193))]:
        invalid.append(archive({**files, key: data}.items()))
    for key in files:
        invalid.append(archive((k, v) for k, v in files.items() if k != key))
    central = raw.index(b"PK\x01\x02")
    for offset in (0, 6, 8, 28, 43, central, central+16, central+42, central+46,
                   -22, -18, -14, -10, -6, -2):
        case = bytearray(raw)
        case[offset] ^= 1
        invalid.append(case)
    for i, data in enumerate(invalid):
        (work / f"invalid{i}.zip").write_bytes(data)
    return len(invalid)


def main():
    cxx = os.getenv("CXX") or shutil.which("cl") or shutil.which("c++") or shutil.which("g++")
    if not cxx:
        raise SystemExit("请在 Visual Studio 开发人员命令行运行，或通过 CXX 指定 C++ 编译器。")
    with tempfile.TemporaryDirectory(prefix="portableplay-") as temp:
        work = Path(temp)
        source = Path(__file__).resolve().with_suffix(".cpp")
        binary = work / ("portableplay.exe" if os.name == "nt" else "portableplay")
        if Path(cxx).stem.lower() in ("cl", "clang-cl"):
            flags = ["/nologo", "/std:c++14", "/O2", "/EHsc", "/utf-8",
                     "/I"+str(ENGINE / "src"), "/Fe"+str(binary)]
        else:
            flags = ["-std=c++14", "-O2", "-I", ENGINE / "src", "-o", binary]
        subprocess.run([cxx, *flags, source], check=True, cwd=work)
        subprocess.run([binary, str(fixtures(work))], check=True, cwd=work)


if __name__ == "__main__":
    main()
