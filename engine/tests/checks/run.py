"""Compile host-only checks without hardware, network access, or generated media."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent


def run():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=HERE.parents[1],
                        help="Project directory containing src/, preview/, art/")
    parser.add_argument("--basic", action="store_true",
                        help="Run the original offline renderer and pet storage checks only")
    args = parser.parse_args()
    root = args.root.resolve()
    compiler = os.environ.get("CXX") or next(
        (path for name in ("cl", "g++", "clang++") if (path := shutil.which(name))), None)
    if not compiler:
        parser.error("Use a C++ developer shell or set CXX to a compiler executable")
    msvc = Path(compiler).stem.lower() in ("cl", "clang-cl")
    ext = ".exe" if os.name == "nt" else ""

    with tempfile.TemporaryDirectory(prefix="fish-check-") as scratch:
        def check(name, source, *argv, defines=(), includes=()):
            binary = Path(scratch) / (name + ext)
            if msvc:
                flags = ["/nologo", "/std:c++14", "/O2", "/EHsc", "/utf-8", "/UNDEBUG",
                         "/I" + str(root / "src"), "/Fe" + str(binary)]
                flags.extend("/D" + item for item in defines)
            else:
                flags = ["-std=c++14", "-O2", "-UNDEBUG", "-I", str(root / "src"),
                         "-o", str(binary)]
                flags.extend("-D" + item for item in defines)
            flags.extend(("/I" if msvc else "-I") + str(path) for path in includes)
            if name == "bands" and not msvc and os.name != "nt":
                flags.append("-pthread")
            print(f"[{name}]", flush=True)
            subprocess.run([compiler, *flags, str(source)], cwd=scratch, check=True)
            subprocess.run([str(binary), *argv], cwd=root, check=True)

        check("first-light", HERE.parents[2] / "docs/history/first-light/preview/preview.cpp",
              os.devnull, "240", defines=("_CRT_SECURE_NO_WARNINGS",))
        check("care", HERE / "care.cpp")
        check("frameprep", HERE / "frameprep.cpp")
        check("workdays", HERE / "workdays.cpp")
        check("quiet", HERE / "quiet.cpp", defines=("_CRT_SECURE_NO_WARNINGS",))
        # 用虚拟时钟和 Wi-Fi 适配器执行真实联网流程，禁止连接真实设备。
        lan = (root / "src/network.h").read_text(encoding="utf-8")
        lan = lan[lan.index("namespace lan {"):lan.index("#ifndef FISH_8266\n// IDF can return")] + "}"
        remote = (root / "src/remote.h").read_text(encoding="utf-8")
        start = remote.index("static esp_err_t configure(")
        net = Path(scratch) / "network.cpp"
        mock = (HERE / "network.cpp").read_text(encoding="utf-8")
        mock = mock.replace("// INSERT_LAN", lan).replace("// INSERT_CONFIGURE", remote[start:remote.index("// Fetch the text", start)])
        net.write_bytes(mock.encode("utf-8"))
        check("network", net, defines=("_CRT_SECURE_NO_WARNINGS",))
        if args.basic:
            return
        if not (root / "src/meadowdata.h").is_file():
            parser.error("Prepare the project with src/meadowdata.h before running the full suite")
        if (root / "src/sounddata.h").is_file():
            check("alarm", HERE / "alarm.cpp", defines=("_CRT_SECURE_NO_WARNINGS",),
                  includes=(HERE / "speaker-driver/mock", HERE / "soundstore/mock"))
        # Reuse the actual startup and save functions with an in-memory NVS.
        main = (root / "src/tankstore.h").read_text(encoding="utf-8").replace("#pragma once", "")
        storage = Path(scratch) / "storage.cpp"
        mock = (HERE / "storage.cpp").read_text(encoding="utf-8")
        storage.write_bytes(mock.replace("// INSERT_BOARD_STORAGE", main).encode("utf-8"))
        check("storage", storage, defines=("_CRT_SECURE_NO_WARNINGS",))
        if (root / "art/bundles-a.bin").exists():
            subprocess.run([sys.executable, "-B", str(HERE / "bundles.py"), "--prepared", str(root)], check=True)
            subprocess.run([sys.executable, "-B", str(HERE / "packprofiles.py"), "--prepared", str(root),
                            "--interrupted"], check=True)
        check("elements", HERE / "elements.cpp", "art/themes.bin", defines=("_CRT_SECURE_NO_WARNINGS",))
        # 用实际的工作区、应答、截图函数配合可控的信号量时序。
        source = (root / "src/remote.h").read_text(encoding="utf-8")
        remote = Path(scratch) / "remote.cpp"
        mock = (HERE / "remote.cpp").read_text(encoding="utf-8")
        for name, start, end in (
            ("WORKSPACE", "struct Workspace {", "static QueueHandle_t requests"),
            ("CAPTURE", "static void capture(", "static void live("),
            ("PUBLISH", "void publish(", "static esp_err_t fail("),
            ("JSON", "struct Json {", "static esp_err_t json("),
            ("SCREEN", "static esp_err_t screen(", "static bool readBody("),
        ):
            offset = source.index(start)
            block = source[offset:source.index(end, offset)]
            mock = mock.replace("// INSERT_" + name, block)
        remote.write_bytes(mock.encode("utf-8"))
        check("remote", remote)
        check("widgets", HERE / "widgets.cpp")
        # 校时、闹钟依赖与旧存档兼容性，无需联网。
        source = (root / "src/clockservice.h").read_text(encoding="utf-8")
        source = source.replace("#pragma once", "").replace("#include <sys/time.h>", "")
        mock = (HERE / "clockservice.cpp").read_text(encoding="utf-8")
        clock = Path(scratch) / "clockservice.cpp"
        clock.write_bytes(mock.replace("// INSERT_CLOCK", source).encode("utf-8"))
        check("clockservice", clock, defines=("_CRT_SECURE_NO_WARNINGS",))
        check("noteart", HERE / "noteart.cpp")
        check("noteart-fast", HERE / "noteart-fast.cpp")
        check("notestore", HERE / "notestore.cpp")
        check("notes", HERE / "notes.cpp")
        check("notes-s3", HERE / "notes.cpp", defines=("CYBERBOX_S3", "_CRT_SECURE_NO_WARNINGS"))
        check("events", HERE / "events.cpp")
        check("boxkeys", HERE / "boxkeys.cpp")
        check("tour", HERE / "tour.cpp")
        check("skypick", HERE / "skypick.cpp")
        check("fireworks", HERE / "fireworks.cpp")
        # 原样编译存档迁移、玩法指令、背景轮换和面板状态。用内存代替板载 NVS。
        source = (root / "src/boxgame.h").read_text(encoding="utf-8")
        logic = source[source.index("enum Mode {"):source.index("} // namespace boxgame")]
        mock = (HERE / "boxarchive.cpp").read_text(encoding="utf-8")
        archive = Path(scratch) / "boxarchive.cpp"
        archive.write_bytes(mock.replace("// INSERT_BOXGAME", logic).encode("utf-8"))
        check("boxarchive", archive)
        art = root / "src/petart.h"
        atlas = (root / "src/petdata.h").is_file() and art.is_file()
        flags = ["CHECK_POSE_INDEX"] if atlas else []
        check("ascii", HERE / "ascii.cpp")
        check("meadow", HERE / "meadow.cpp")
        check("ocean", HERE / "ocean.cpp", defines=("_CRT_SECURE_NO_WARNINGS",))
        check("school", HERE / "school.cpp")
        check("poses", HERE / "poses.cpp", defines=flags)
        if atlas:
            check("atlas", HERE / "atlas.cpp")
        pack = root / "art/themes.bin"
        if not pack.is_file():
            parser.error("Generate art/themes.bin before running the full suite")
        check("detail", HERE / "detail.cpp", "art/themes.bin")
        check("themes", HERE / "themes.cpp", "art/themes.bin")
        check("glide", HERE / "glide.cpp")
        check("turns", HERE / "turns.cpp", defines=("_CRT_SECURE_NO_WARNINGS",))
        fish = (root / "src/fishbody.h").read_text(encoding="utf-8")
        if "namespace bands {" in fish:
            start = fish.index("namespace bands {")
            code = fish[start:fish.index("} // namespace bands", start) + 1]
            bands = Path(scratch) / "bands.cpp"
            mock = (HERE / "bands.cpp").read_text(encoding="utf-8")
            bands.write_bytes(mock.replace("// INSERT_BANDS", code).encode("utf-8"))
            check("bands", bands)
        check("habitats", HERE / "habitats.cpp", "art/themes.bin", defines=("_CRT_SECURE_NO_WARNINGS",))
        check("preview", root / "preview/preview.cpp", "--test", "art/themes.bin",
              defines=("_CRT_SECURE_NO_WARNINGS",))


if __name__ == "__main__":
    try:
        run()
    except subprocess.CalledProcessError as exc:
        print(f"Check failed: {Path(exc.cmd[0]).name}, exit {exc.returncode}", file=sys.stderr)
        sys.exit(1)
    print("PASS")
