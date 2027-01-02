"""用户明确同意后才在项目私有目录安装驱动依赖。不会自动烧录。"""
import argparse
import os
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]


def ready():
    try:
        import esptool
        from cryptography.hazmat.primitives import serialization
        from serial.tools.list_ports import comports
        import serial
        return (esptool.__version__.startswith("4.14.") and serial.VERSION == "3.5"
                and callable(comports) and callable(serialization.load_der_public_key))
    except (AttributeError, ImportError, OSError):
        return False


def main():
    parser = argparse.ArgumentParser(description="小智 S3 刷机和换机向导")
    parser.add_argument("mode", choices=("flash", "transfer"))
    parser.add_argument("--check", action="store_true", help="只离线检查环境和固件包，不枚举串口")
    args = parser.parse_args()
    if sys.version_info < (3, 8):
        raise SystemExit("请使用 Python 3.8 或更新版本。")
    if sys.platform == "win32":
        import ctypes
        ctypes.windll.user32.SetProcessDPIAware()
    import tkinter as tk
    from tkinter import messagebox
    if not ready():
        if args.check:
            raise SystemExit("缺少依赖，请先运行向导或按 tools/README.md 配置环境。")
        choice = messagebox.askokcancel(
            "赛博盒子 · 首次启动",
            "向导需要 esptool 4.14、pyserial 3.5 和插件验签库 cryptography。\n\n是否通过 pip 下载到本项目的 .local/flash-env？"
            "\n这不会更改系统 Python，也不会连接设备。")
        if not choice:
            return 0
        env = ROOT / ".local" / "flash-env"
        py = env / ("Scripts/python.exe" if os.name == "nt" else "bin/python")
        if not py.is_file():
            subprocess.run([sys.executable, "-m", "venv", str(env)], check=True)
        subprocess.run([str(py), "-m", "pip", "install", "-r", str(HERE/"requirements.txt")],
                       check=True)
        return subprocess.call([str(py), "-X", "utf8", "-B", str(Path(__file__).resolve()), args.mode])
    import wizard
    if args.check:
        import firmware
        import device
        import transfer
        import nvs_sync
        print("向导模块已加载，串口未打开。")
        for path in firmware.packages_in(ROOT):
            f = firmware.inspect_package(path)
            print(f.hardware, f.layout, f.app_size, path.name)
            plan = firmware.make_plan(f, "upgrade")
            bank = device.servicebank
            build = bank.build_id(plan.segments[0x10000])
            if build is not None:
                for i, name in enumerate(bank.bundle_names(plan.segments[0x10000])[:f.native_count]):
                    data = (plan.plugins / name).read_bytes()
                    if bank.inspect_zip(data, build)["id"] != i:
                        raise ValueError("插件类型不匹配 " + name)
                    print("配套插件已核对", name, len(data))
        return 0
    window = tk.Tk()
    wizard.Wizard(window, args.mode)
    window.mainloop()
    return 0


if __name__ == "__main__":
    sys.exit(main())
