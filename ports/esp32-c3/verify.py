"""ESP32-C3 的布局与镜像校验。由统一入口加载。"""
import hashlib
import re
import struct
from pathlib import Path

from build import validate_app

APP_SIZE = 0x200000 - 0x10000


def memory(map_file):
    # C3 上指令与数据共用 SRAM。PlatformIO 的静态 RAM 只统计 data 与 bss。
    text=map_file.read_text("utf-8",errors="replace")
    def region(name):
        found=re.search(r"^"+re.escape(name)+r"\s+(0x[\da-f]+)\s+(0x[\da-f]+)",text,re.M)
        if not found:
            raise ValueError("链接布局已变化，请核对 "+name)
        return tuple(int(n,16) for n in found.groups())
    start,n=region("dram0_0_seg")
    static=sum(region(".dram0."+seg)[1] for seg in ("data","bss"))
    mark,reserved=region(".dram0.heap_start")
    tail=start+n-mark-reserved
    print(f"链接 RAM {static} B，指令占位 {region('.dram0.dummy')[1]} B，"
          f"DRAM 区末端余量 {tail} B（未扣运行时分配）",flush=True)
    return static,tail


def validate_layout(part):
    layout=[
        (1,2,0x9000,0x6000,b"nvs"),
        (1,1,0xf000,0x1000,b"phy_init"),
        (0,0,0x10000,APP_SIZE,b"factory"),
        (1,0x43,0x200000,0x30000,b"boxres"),
        (1,0x44,0x280000,0x50000,b"boxplay"),
        (1,0x40,0x3c0000,0x40000,b"fishnotes"),
    ]
    records=b"".join(struct.pack("<HBBII16sI",0x50aa,*row,0) for row in layout)
    md5=b"\xeb\xeb"+b"\xff"*14+hashlib.md5(records).digest()
    if part!=(records+md5).ljust(3072,b"\xff"):
        raise ValueError("C3 分区表与 4 MiB 资源布局不一致")


def verify_bank(work: Path) -> dict:
    out=work/".pio/build/aquarium"
    app=(out/"firmware.bin").read_bytes()
    validate_app(app,5,APP_SIZE)
    static,tail=memory(out/"firmware.map")
    if static>96*1024 or tail<160*1024:
        print("超出 C3 的内存优化目标，请复核运行余量。",flush=True)
    part=(out/"partitions.bin").read_bytes()
    validate_layout(part)
    boot=(out/"bootloader.bin").read_bytes()
    validate_app(boot,5,0x8000)
    if boot[3]>>4!=2:
        raise ValueError("引导镜像的 Flash 容量标记不是 4 MiB")
    print(f"ESP32-C3 应用 {len(app)} B，应用区剩余 {APP_SIZE-len(app)} B",flush=True)
    return {"bootloader-0x000000.bin":boot,"partitions-0x008000.bin":part,"app-0x010000.bin":app}
