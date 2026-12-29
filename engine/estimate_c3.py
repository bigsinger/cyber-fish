"""只读估算 C3 4 MiB 的资源拆分空间。以已发布的九玩法镜像为样本，不编译、不写板。"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
from zipfile import BadZipFile, ZipFile

ROOT = Path(__file__).resolve().parents[1]
ZIP = ROOT / "firmware/esp32-c3-local-box-extra.zip"
APP = "app-0x010000.bin"
DIGEST = "02dbe04761692c18f7c73c84d88b01fdae1226a2155eacb6802101a5d276a2c3"
# ports/esp32-c3/partitions.csv 前 64 KiB 保留给启动和设置等，尾部 256 KiB 留给留言。
CAPACITY = 0x3C0000 - 0x10000
NAMES = ("鱼缸", "烟花", "农场", "萌宠", "草原", "星海", "夜市", "之城", "信仰之光")
BASE = ("鱼缸", "烟花", "农场", "草原", "星海", "夜市")


def align(n, boundary):
    return (n + boundary - 1) // boundary * boundary


def sample():
    with ZipFile(ZIP) as z:
        raw = z.read(APP)
    if hashlib.sha256(raw).hexdigest() != DIGEST:
        raise ValueError("基准镜像已变化，需要按对应 ELF 重新核对符号地址与大小")
    # 同一构建的 riscv32-esp-elf-nm -S -C firmware.elf 给出下列 DROM 地址与字节数。
    # 读取 ESP 应用的第一个段。只有在整个镜像的 SHA-256 匹配时才能复用这些地址。
    start, size = struct.unpack_from("<II", raw, 24)
    data = raw[32:32+size]
    files = {name: [] for name in ("公共", *NAMES)}
    spans = []

    def symbol(address, length):
        i = address - start
        if not (0 <= i < i+length <= size):
            raise ValueError("符号超出只读段")
        spans.append((i, i+length))
        return data[i:i+length]

    def add(name, address, length):
        files[name].append(len(symbol(address, length)))

    # 保留控制台程序 webdata::f0、预览模块 live::module 以及九种原生渲染器。
    add("鱼缸", 0x3C3255F0, 0x874)    # webdata::f1 宠物缩略图
    add("鱼缸", 0x3C325E64, 0x29FC)   # webdata::f2 背景缩略图
    add("鱼缸", 0x3C0D1EAC, 0x3C00)   # meadowpets::drawings
    add("鱼缸", 0x3C328930, 0x141E9)  # packedArt::bytes
    add("星海", 0x3C2F6F04, 0x249)    # c3games::skyDots
    add("星海", 0x3C2F7194, 0x1E9D8)  # c3games::captions
    add("农场", 0x3C2F7150, 0x40)     # c3games::sprites
    add("农场", 0x3C2EB644, 0xB87E)   # c3games::atlas

    # notepresets::alphabet 和 group0..4。旧版 72 B 记录带绝对指针，
    # 资源包按 S3 的 68 B 相对偏移记录及原有 UTF-8 字符串（含末尾零）计。
    add("公共", 0x3C0D6600, 0x2871)
    for group in range(5):
        records = symbol(0x3C0D5AAC + group*0x240, 0x240)
        length = 0
        for (ptr,) in struct.iter_unpack("<I68x", records):
            end = data.index(0, ptr-start) + start
            length += 68 + len(symbol(ptr, end-ptr+1))
        files["公共"].append(length)

    # 对应 ports/esp32-c3/tools/gameart.py。按行索引拆背景，避免按张数平均计算。
    # 12 张原色图用 16 位索引单位，20 张扩展图用字节索引，各有 254 色调色板。
    def backgrounds(groups, rows, pixels, length, unit):
        count = sum(n for _, n in groups) * 240
        table = symbol(rows, count*4)
        offsets = [v*unit for (v,) in struct.iter_unpack("<I", table)] + [length]
        if offsets[0] != 0 or any(a >= b for a, b in zip(offsets, offsets[1:])):
            raise ValueError("背景行索引错误")
        first = 0
        for name, n in groups:
            last = first + n*240
            add(name, pixels + offsets[first], offsets[last]-offsets[first])
            files[name].append(n*240*4)
            if unit == 1:
                add(name, 0x3C1C4A08 + first//240*508, n*508)  # extraColors
            first = last

    backgrounds([("烟花", 3), ("农场", 3), ("草原", 3), ("夜市", 3)],
                0x3C2E8940, 0x3C0E2CC4, 0xE1D44, 2)
    backgrounds([("萌宠", 6), ("之城", 4), ("信仰之光", 10)],
                0x3C315B6C, 0x3C1C721C, 0x121721, 1)
    spans.sort()
    if any(b > c for (_, b), (c, _) in zip(spans, spans[1:])):
        raise ValueError("出现重复计入的字节")
    residual = len(raw) - sum(end-begin for begin, end in spans)
    return len(raw), residual, files


def mapped_size(files, selected):
    # 同 resourcebank.image 的 CBR1 目录。未选文件也要留槽，数据按 16 B 对齐。
    size = 32 + 8*sum(len(lengths) for lengths in files.values())
    for name in ("公共", *selected):
        for n in files[name]:
            size = align(size, 16) + n
    return size


def scene_cost(path):
    """只读清单和 ZIP 目录，按 SCN3 实际的固定图集与存储页核算。"""
    size = path.stat().st_size
    if not 100 <= size <= 1024*1024:
        raise ValueError("单包应在 100 字节到 1 MiB 之间")
    with ZipFile(path) as z:
        names = set(z.namelist())
        if (not {"manifest.json", "scene.bin", "atlas.rgbz", "scenes/0.rgbz"} <= names or
                len(names) != len(z.infolist()) or len(names) > 14 or
                any(e.compress_type or e.flag_bits or e.file_size > size for e in z.infolist()) or
                z.getinfo("manifest.json").file_size > 1024):
            raise ValueError("需要未二次压缩的独立 SCN3 ZIP")
        m = json.loads(z.read("manifest.json"))
        if not isinstance(m, dict) or m.get("api") != 3 or m.get("renderer") != "scene":
            raise ValueError("仅估算新增的独立场景包")
        return align(size, 4096), z.getinfo("scene.bin").file_size, "main.lua" in names


def estimate(reserve_kib, scene=None):
    length, residual, files = sample()
    app = align(residual + reserve_kib*1024, 65536)
    print(f"旧九玩法应用 {length:,} B，扣除已定位素材后 {residual:,} B（含网页和预览程序）。")
    print(f"假设新增代码和重排预留 {reserve_kib} KiB，应用按 64 KiB 对齐后 {app:,} B，"
          f"资源区可用 {CAPACITY-app:,} B。")
    print(f"公共语录及字模净载荷 {sum(files['公共']):,} B。下表单位均为字节。")
    print("组合\t专属载荷\t含公共资源及目录\t应用预算加资源扇区\t剩余")
    for title, names in ([(name, (name,)) for name in NAMES] + [("六玩法", BASE), ("九玩法", NAMES)]):
        payload = sum(sum(files[name]) for name in names)
        mapped = mapped_size(files, names)
        used = app + align(mapped, 4096)
        print(f"{title}\t{payload:,}\t{mapped:,}\t{used:,}\t{CAPACITY-used:,}")
    if scene is not None:
        allocated, program, lua = scene_cost(scene)
        print(f"独立场景按页占用 {allocated:,} B。含双目录和一份等大更新备份时占 {8192+2*allocated:,} B。")
        for title, names in (("鱼缸", ("鱼缸",)), ("六玩法", BASE), ("九玩法", NAMES)):
            free = CAPACITY - app - align(mapped_size(files, names), 4096) - 8192 - allocated
            print(f"{title}加场景剩 {free:,} B，再留等大备份剩 {free-allocated:,} B。")
        print(f"当前场景代码表、图集和一张背景至少 {program+524288+115200:,} B，"
              "超过 C3 全部 SRAM，无法直接运行。")
        if lua:
            print("含 Lua。另计至多 96 KiB 脚本堆和 12 KiB 任务栈。请在代码预留中计入 Lua。")
    print("主表仅作容量估算。按 C3 精简美术与现有功能计算，无音频、天气、OTA 或多份资源暂存。")
    print("未验证新镜像链接布局、运行堆、映射窗口或帧率，不能直接刷入 S3 资源包。")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--reserve-kib", type=int, default=64, help="新增代码与链接布局变化的假设余量，默认 64 KiB")
    cli.add_argument("--scene", type=Path, help="另估一份 SCN3 场景 ZIP 的安装与更新空间，含双目录")
    args = cli.parse_args()
    if args.reserve_kib < 0:
        cli.error("余量必须为非负整数")
    try:
        estimate(args.reserve_kib, args.scene)
    except (OSError, ValueError, BadZipFile) as error:
        cli.error(str(error))
