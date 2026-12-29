"""从校验过的 ESP8266 干净安装包导出美术原件和索引。不连接设备、不读取整片备份。"""
import argparse
import json
from pathlib import Path
import sys

from littlefs import LittleFS, UserContext

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "ports/esp8266/reference"))
import backup  # 只复用干净版摘要、分区尺寸和 digest。不会调用恢复或解密函数。


APP = "app-0x000000.bin"
FS = "littlefs-0x100000.bin"
PIXEL = (0, 1, 2, 4, 5, 6, 7, 8, 9)
PHOTO = tuple(range(23, 32))
NAMES = "金鱼 孔雀鱼 灯鱼 斗鱼 神仙鱼 虾 螃蟹 龟 水母 河蚌 海星 章鱼 蝾螈 螺".split()


def read_kit(folder):
    """只接受原厂中文普通版。先检查目录和长度，再校验两份文件的内容。"""
    if {p.name for p in folder.iterdir()} != {APP, FS}:
        raise ValueError("请选择只含两个指定文件的 clean-esp8266ex 目录。")

    def checked(name, size, digest):
        path = folder / name
        if path.is_symlink() or not path.is_file() or path.stat().st_size != size:
            raise ValueError(f"输入类型或长度不匹配 {name}")
        data = path.read_bytes()
        if backup.digest(data) != digest:
            raise ValueError(f"原厂摘要不匹配 {name}")
        return data

    return checked(APP, backup.APP_SIZE, backup.APP_HASH), checked(FS, backup.FS_SIZE, backup.FS_HASH)


def pet_index():
    # 索引顺序与 src/petart.h 的 selectPose、hdFirst 一致。空值表示无独立动作。
    hd = (0, 8, 16, 24, 32, 40, 58, 61, 79, 82, 88, 94, 100, 118, 124)
    stroke = {5: 14, 7: 22, 12: 18}
    feeding = {5: 26, 7: 27, 9: 28, 10: 29, 11: 30, 12: 31, 13: 32}
    return [dict(id=k, name=name, idleGroup=k, strokeGroup=stroke.get(k),
                 feedingGroup=feeding.get(k), photoFirst=hd[k], photoCount=hd[k+1]-hd[k])
            for k, name in enumerate(NAMES)]


def collect(app, image):
    fs = LittleFS(context=UserContext(buffer=bytearray(image)), block_size=8192,
                  block_count=381, name_max=32, mount=False, disk_version=0x00020000)
    payload = {}
    entries = []

    def add(name, group, raw, **meta):
        payload[name] = raw
        entries.append(dict(file=name, group=group, bytes=len(raw), sha256=backup.digest(raw), **meta))

    def graphic(name, group, slot, width, height):
        with fs.open(f"/fish-ui-{slot}", "rb") as source:
            add(name, group, source.read(), slot=slot, width=width, height=height)

    fs.mount()
    try:
        expected = {f"fish-ui-{i}" for i in (*range(10), *range(22, 34))}
        if set(fs.listdir("/")) != expected:
            raise ValueError("文件目录与干净版不同，停止导出。")
        for i, slot in enumerate(PIXEL):
            graphic(f"themes/p{i}.png", "pixel", slot, 120, 120)
        for i, slot in enumerate(PHOTO):
            graphic(f"themes/r{i}.webp", "photo", slot, 320, 320)
        graphic("pets/pixel.png", "pixel", 3, 96, 6270)
        graphic("pets/photo.png", "photo", 22, 128, 984)
    finally:
        fs.unmount()

    # 严格沿用 art/pack-pets.py 已核对的三段美术数据，保持原始字节序。
    for name, group, offset, size in (
        ("pets/photo.rgb565le", "photo", 517388, 14*10*96*2),
        ("pets/q.rgb565le", "q", 642308, 10*4*2),
        ("pets/q.2bpp", "q", 642388, 99*152),
    ):
        add(name, group, app[offset:offset+size], appOffset=offset)

    totals = {g: sum(e["bytes"] for e in entries if e["group"] == g) for g in ("pixel", "photo", "q")}
    index = dict(version=1, totalBytes=sum(totals.values()), groupBytes=totals,
                 pets=pet_index(), files=entries)
    payload["index.json"] = (json.dumps(index, ensure_ascii=False, indent=2) + "\n").encode("utf-8")
    return payload, totals


def export(kit, out):
    out = out.resolve()
    if REPO == out or REPO in out.parents:
        raise ValueError("原始文件请导出到仓库外的新目录，版本库只收录压缩归档。")
    if out.exists() and (not out.is_dir() or any(out.iterdir())):
        raise ValueError("输出位置已存在，请选择新目录或空目录。")
    payload, totals = collect(*read_kit(kit))
    out.mkdir(parents=True, exist_ok=True)
    for name, raw in payload.items():
        target = out / name
        target.parent.mkdir(exist_ok=True)
        with target.open("xb") as dest:
            dest.write(raw)
        if target.read_bytes() != raw:
            raise ValueError(f"写后读回不一致 {name}")
    print(f"已核对 {len(payload)-1} 项美术资源，共 {sum(totals.values())} B，分组 {totals}")
    print(f"索引另计 {len(payload['index.json'])} B。仅用于移植开发，不能直接烧录。")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--kit", type=Path, default=REPO / "ports/esp8266/reference/private/clean-esp8266ex",
                     help="原厂干净安装包目录")
    cli.add_argument("--out", type=Path, required=True, help="仓库外的新目录或空目录")
    args = cli.parse_args()
    try:
        export(args.kit, args.out)
    except (ValueError, OSError) as error:
        raise SystemExit(str(error))
