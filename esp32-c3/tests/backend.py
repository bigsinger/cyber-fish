"""在桌面编译并执行 C3 后台检查。无需 PlatformIO、网络或 USB。"""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
SHARED = HERE.parents[1] / "esp32-s3"
SRC = SHARED / "src"
CHECKS = SHARED / "docs/development/checks"


def read(path):
    return path.read_text(encoding="utf-8")


def replace(text, old, new):
    if text.count(old) != 1:
        raise ValueError(f"请核对测试模板与共享源码是否同步，找不到唯一标记 {old!r}")
    return text.replace(old, new)


def extract(template, header, blocks):
    text, source = read(HERE / template), read(SRC / header)
    for name, start, end in blocks:
        offset = source.index(start)
        part = source[offset:source.index(end, offset)]
        text = replace(text, "// INSERT_" + name, part)
    return text


def prepare_flash(tmp):
    # 复用 S3 的 NOR 单向写入、掉电故障及真实目录测试，只替换分区和映射内存的生命周期。
    mock = read(CHECKS / "notestore_mock.h")
    begin = mock.index("constexpr int ESP_PARTITION_TYPE_DATA=")
    end = mock.index("static size_t esp_partition_find", begin)
    mock = mock[:begin] + read(HERE / "flash_mock.h") + "\n" + mock[end:]
    mock = replace(mock, "0xa00000", "0x3c0000")
    mock = replace(mock, "0x1000000", "0x400000")
    mock = replace(mock, '#include "notestore.h"', '''static int esp_partition_mmap(
    const Partition *part,unsigned offset,size_t n,int mode,const void** out,int* handle){
    assert(part->address==start && !offset && n==span && mode==SPI_FLASH_MMAP_DATA);
    *out=flash.data(); *handle=42;
    return ESP_OK;
}
#include "notestore.h"''')
    (tmp / "notestore_mock.h").write_bytes(mock.encode("utf-8"))
    test = read(CHECKS / "notes.cpp")
    test = replace(test, "for(auto *p:ns::book->custom)free(p);",
                   "for(auto *p:ns::book->custom)if(p)assert(p>=flash.data()&&p<flash.data()+flash.size());")
    test = replace(test, "assert(notestore::begin());\n    ns::Legacy original",
                   "verifyPartitions(notestore::begin);\n    ns::Legacy original")
    return test


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--only", choices=["screen", "notes", "weather"], help="仅运行指定测试组")
    parser.add_argument("--tmp", type=Path, default=Path(r"E:\temp") if os.name == "nt" else None)
    args = parser.parse_args()
    compiler = os.getenv("CXX") or shutil.which("cl") or shutil.which("g++") or shutil.which("clang++")
    if not compiler:
        parser.error("请使用 Visual Studio 开发者终端，或将 CXX 指向支持 C++14 的编译器")
    msvc = Path(compiler).stem.lower() in ("cl", "clang-cl")
    if args.tmp:
        args.tmp.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="fish-c3-check-", dir=args.tmp) as folder:
        tmp = Path(folder).resolve()
        env = dict(os.environ, TMP=str(tmp), TEMP=str(tmp), TMPDIR=str(tmp))

        def run(name, code):
            print(f"[{name}]", flush=True)
            file = tmp / (name + ".cpp")
            file.write_bytes(code.encode("utf-8"))
            binary = tmp / (name + (".exe" if os.name == "nt" else ""))
            if msvc:
                flags = ["/nologo", "/EHsc", "/O2", "/utf-8", "/std:c++14", "/UNDEBUG",
                         "/DFISH_C3=1", "/D_CRT_SECURE_NO_WARNINGS", "/I" + str(SRC), "/Fe" + str(binary)]
            else:
                flags = ["-std=c++14", "-O2", "-pthread", "-UNDEBUG", "-DFISH_C3=1",
                         "-I", str(SRC), "-o", str(binary)]
            subprocess.run([compiler, *flags, str(file)], cwd=tmp, env=env, check=True)
            subprocess.run([str(binary)], cwd=tmp, env=env, timeout=60, check=True)

        if args.only in (None, "screen"):
            run("screen", extract("screen.cpp", "remote.h", [
                ("ROWS", "constexpr int captureRows=", "#else"),
                ("CAPTURE", "static void capture(", "static void live("),
                ("SCREEN", "static esp_err_t screen(", "static bool readBody("),
            ]))
        if args.only in (None, "notes"):
            run("storage", prepare_flash(tmp))
            run("library", extract("library.cpp", "remote.h", [
                ("JSON", "struct Json {", "static esp_err_t json("),
                ("LIST", "static esp_err_t listNotes(", "static esp_err_t post("),
            ]))
            data = json.loads(read(tmp / "notes.json"))
            if (len(data["names"]) != 12 or data["used"] != 32 or
                    data["lists"][0] != ["🐠" * 64] * 32 or sum(map(len, data["lists"])) != 72):
                raise ValueError("分块传输的分类或正文不完整")
        if args.only in (None, "weather"):
            clock = read(SRC / "weather.h").replace("#pragma once", "")
            clock = replace(clock, "#include <sys/time.h>", "")
            run("clock", replace(read(HERE / "clock.cpp"), "// INSERT_CLOCK", clock))
            run("weather", extract("weather.cpp", "weather.h", [
                ("TYPES", "namespace weather {", "inline esp_err_t receive("),
                ("WORKER", "inline bool roomForTls(", "#else\ninline void worker("),
                ("PLACE", "inline void reset(){", "inline bool clock("),
                ("TICK", "inline void tick(", "inline void load("),
            ]))
    print("PASS")


if __name__ == "__main__":
    main()
