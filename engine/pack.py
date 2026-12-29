"""赛博盒子统一发行入口。纯离线，按一个硬件清单选择运行包，不连接串口。"""
import argparse
import hashlib
import json
import sys
from io import BytesIO
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED, ZipInfo

# 现有硬件适配器提供分区校验、官方玩法格式和 CBP2 分页。选包逻辑不按芯片分叉。
sys.path.insert(0, str(Path(__file__).resolve().parents[1]/"esp32-s3/tools"))
import bank_release as release

adapter = release.s3
play = adapter.bundlepack
CORE = ("bootloader-0x000000.bin", "partitions-0x008000.bin", "app-0x010000.bin")
BASE = ("resources-0x400000.bin", "themes-0x800000.bin", "box-0xb00000.bin")
SLOTS = ("bundles-a-0x860000.bin", "bundles-b-0xba0000.bin")
LIMIT = 16*1024*1024


def compress(files):
    buf = BytesIO()
    with ZipFile(buf, "w") as z:
        for name, data in files.items():
            z.writestr(ZipInfo(name), data, compress_type=ZIP_DEFLATED, compresslevel=9)
    return buf.getvalue()


def unpack(raw, names=None):
    with ZipFile(BytesIO(raw)) as z:
        if (len(z.namelist()) != len(set(z.namelist())) or
                sum(e.file_size for e in z.infolist()) > LIMIT or
                (names is not None and set(z.namelist()) != set(names))):
            raise ValueError("发行包目录或大小异常")
        return {k: z.read(k) for k in z.namelist()}


def record(data):
    return dict(bytes=len(data), sha256=hashlib.sha256(data).hexdigest())


def publish(raw, resources, out):
    """从同一次构建输出引擎、链接后的公共底座和可直接热装的独立玩法。"""
    plan, parts = adapter.bank.read(resources)
    files = unpack(raw)
    if files.pop("SHA256SUMS") != release.sums(files):
        raise ValueError("固件校验失败")
    release.validate_partitions(files[CORE[1]])
    if (("CBR1-"+plan["layout"]).encode() not in files[CORE[2]] or
            any(files[k] != b for k, b in adapter.assemble(resources).items())):
        raise ValueError("资源包与引擎不匹配")
    groups = {"engine.zip": compress({k: files[k] for k in CORE}),
              "common.zip": compress({k: files[k] for k in BASE})}
    for name in play.IDS:
        groups[name+".zip"] = parts[name]["play.zip"]
    meta = dict(format="CBR1+CBP2", hardware=plan["target"], flash=LIMIT, layout=plan["layout"],
                packages={k: record(data) for k, data in groups.items()})
    groups["catalog.json"] = (json.dumps(meta, ensure_ascii=False, indent=2)+"\n").encode()
    release.write_new(out, groups)
    return meta


def compose(folder, selected=None, flash=None, hardware=None):
    folder = Path(folder)
    manifest = json.loads((folder/"catalog.json").read_bytes())
    if (manifest["format"] != "CBR1+CBP2" or manifest["flash"] != LIMIT or
            manifest["hardware"] not in ["s3-"+v for v in adapter.VARIANTS]):
        raise ValueError("不支持的引擎或布局")
    if hardware is not None and hardware != manifest["hardware"]:
        raise ValueError("目标硬件与引擎不匹配")
    if flash is not None and flash*1024*1024 < manifest["flash"]:
        raise ValueError("此引擎的分区表要求 16 MiB，减少玩法数量不能改变分区地址")
    if selected is None:
        selected = play.IDS
    if not selected or len(selected) != len(set(selected)) or set(selected)-set(play.IDS):
        raise ValueError("玩法列表为空、重复或含未知名称")

    def load(name):
        file = folder/(name+".zip")
        if file.stat().st_size > LIMIT:
            raise ValueError("压缩包超限")
        data = file.read_bytes()
        if record(data) != manifest["packages"][file.name]:
            raise ValueError(file.name+" 与发行清单不一致")
        return data

    files = unpack(load("engine"), CORE)
    files.update(unpack(load("common"), BASE))
    release.validate_partitions(files[CORE[1]])
    adapter.build.validate_app(files[CORE[0]], maximum=0x8000)
    app = files[CORE[2]]
    adapter.build.validate_app(app, maximum=adapter.MAXAPP)
    layout = manifest["layout"]
    bank = files[BASE[0]]
    if (("CBR1-"+layout).encode() not in app or bank[:4] != b"CBR1" or
            int.from_bytes(bank[8:12], "little") != int(layout,16) or
            (b"speaker-v1" in app) != (manifest["hardware"] == "s3-speaker") or
            (b"XiaoZhi 1.54 ST7789" in app) != (manifest["hardware"] != "s3-external")):
        raise ValueError("引擎、硬件与公共包版本不匹配")
    packs = {}
    for mode, name in enumerate(play.IDS):
        if name in selected:
            packs[name] = load(name)
            adapter.check_play(mode, packs[name])
    segments = play.seed_data(packs, selected)
    files.update({k: v for k, v in zip(SLOTS, segments) if v})
    limits = (0x8000,0x9000,0x400000,0x800000,0x860000,0xba0000,0xa00000,0xd00000)
    for k, limit in zip(CORE+BASE+SLOTS, limits):
        start = int(k[:-4].split("-")[-1],16)
        if k in files and not 0 < len(files[k]) <= limit-start:
            raise ValueError(k+" 为空或将覆盖保留区")
    stats = dict(hardware=manifest["hardware"], layout=layout, themes=list(packs),
                 engine=sum(len(files[k]) for k in CORE), common=sum(len(files[k]) for k in BASE),
                 directory=8192, occupied=sum(map(len,segments))-8192, capacity=play.PAGES*play.SECTOR)
    stats["free"] = stats["capacity"]-stats["occupied"]
    stats["total"] = sum(map(len,files.values()))
    return files, stats


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--packages", type=Path, default=Path(__file__).resolve().parents[1]/"packages")
    parser.add_argument("--include", nargs="+", choices=play.IDS, help="玩法名，默认全选")
    parser.add_argument("--flash", type=int, help="核对板载闪存大小，单位 MiB")
    parser.add_argument("--hardware", help="可选，要求匹配指定的硬件标识")
    parser.add_argument("--out", type=Path, help="写入空板初始化文件，省略时只看预算")
    args = parser.parse_args()
    try:
        files, s = compose(args.packages, args.include, args.flash, args.hardware)
        print(s["hardware"], s["layout"], " · ".join(s["themes"]))
        print("引擎 {engine:,} B，公共底座 {common:,} B，目录 {directory:,} B，"
              "玩法占用 {occupied:,} B，玩法区剩余 {free:,} B，总写入 {total:,} B".format(**s))
        if args.out:
            if args.out.exists() and any(args.out.iterdir()):
                raise ValueError("请使用新的空目录，避免混入其他版本的镜像")
            files["清单.json"] = json.dumps(s, ensure_ascii=False, indent=2).encode()
            files["SHA256SUMS"] = release.sums(files)
            release.write_new(args.out, files)
            print("仅供空板初始化。文件名包含分段地址。已有个人数据的设备请从控制台增删玩法。")
    except (OSError, ValueError, KeyError) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
