"""赛博盒子统一发行入口。纯离线，按一个硬件清单选择运行包，不连接串口。"""
import argparse
import hashlib
import json
import struct
import sys
from io import BytesIO
from pathlib import Path
from zipfile import BadZipFile, ZipFile, ZIP_DEFLATED, ZipInfo

# 硬件适配器只提供布局和镜像校验。所有芯片共用发行清单、CBR1 及 CBP2。
sys.path.insert(0, str(Path(__file__).resolve().parent/"tools"))
import bank_release as release

adapter = release.s3
play = adapter.bundlepack
CORE = ("bootloader-0x000000.bin", "partitions-0x008000.bin", "app-0x010000.bin")
ENGINE = CORE + (release.LUA_LICENSE,)
ENGINE_MEMBERS = set(ENGINE) | set(release.VOICE_LICENSES)
BASE = ("resources-0x400000.bin", "themes-0x800000.bin", "box-0xb00000.bin")
SLOTS = ("bundles-a-0x860000.bin", "bundles-b-0xba0000.bin")
LIMIT = 16*1024*1024


def compress(files):
    buf = BytesIO()
    with ZipFile(buf, "w") as z:
        for name, data in files.items():
            z.writestr(ZipInfo(name), data, compress_type=ZIP_DEFLATED, compresslevel=9)
    return buf.getvalue()


def unpack(raw, names=None, *, engine=False):
    with ZipFile(BytesIO(raw)) as z:
        members = set(z.namelist())
        if (len(z.namelist()) != len(members) or
                sum(e.file_size for e in z.infolist()) > LIMIT or
                (names is not None and members != set(names)) or
                (engine and not set(CORE) <= members <= ENGINE_MEMBERS)):
            raise ValueError("发行包目录或大小异常")
        files = {k: z.read(k) for k in z.namelist()}
    # 兼容原来只有三段 BIN 的引擎。许可不参与地址或写入字节统计。
    if engine and members != set(CORE):
        if members != set(ENGINE) | set(release.voice_notices(files[CORE[2]])):
            raise ValueError("引擎许可文件不完整或与固件不匹配")
        release.include_licenses(files)
        files = {name: files[name] for name in CORE}
    return files


def record(data):
    return dict(bytes=len(data), sha256=hashlib.sha256(data).hexdigest())


def _factory(raw, resources):
    if isinstance(raw, (str, Path)):
        raw = Path(raw).read_bytes()
    plan, parts = adapter.bank.read(resources)
    files = unpack(raw)
    release.include_licenses(files)
    offline=b"/asr-model" in files[CORE[2]]
    release.validate_partitions(files[CORE[1]],offline)
    app = files[CORE[2]]
    adapter.build.validate_app(files[CORE[0]], maximum=0x8000)
    adapter.build.validate_app(app, maximum=0x1D0000 if offline else adapter.MAXAPP)
    linked = adapter.assemble(resources, app=app)
    if (("CBR1-"+plan["layout"]).encode() not in app or
            (b"speaker-v1" in app) != (plan["target"] == "s3-speaker") or
            (b"XiaoZhi 1.54 ST7789" in app) != (plan["target"] != "s3-external") or
            {k for k in files if k.endswith(".bin")} != set(CORE) | set(linked) or
            any(files[k] != b for k, b in linked.items())):
        raise ValueError("资源包与引擎不匹配")
    return plan, parts, files


def _publish(plan, parts, files, out, sound=None, hardware=None):
    hardware = hardware or plan["target"]
    portable = hardware in adapter.PORTS
    engine = platform_files(hardware) if portable else ENGINE + release.voice_notices(files[CORE[2]])
    base = (art_file(hardware),) if portable else BASE
    groups = {"engine.zip": compress({k: files[k] for k in engine}),
              "common.zip": compress({k: files[k] for k in base})}
    themes = {name+".zip": parts[name]["play.zip"] for name in plan["themes"]}
    records = {k: record(data) for k, data in groups.items()}
    records.update({"themes/"+k: record(data) for k, data in themes.items()})
    meta = dict(format="CBR1+CBP2", hardware=hardware, flash=LIMIT//4 if portable else LIMIT, layout=plan["layout"])
    if portable:
        meta["policyABI"] = 3
    elif "basePlays" in plan:
        meta["playABI"] = 1
    if sound:
        extra, groups["engine-speaker.zip"], groups["audio.zip"] = sound
        meta["audio"] = extra
        for key in ("engine-speaker.zip","audio.zip"):
            records[key] = record(groups[key])
    meta["packages"] = records
    groups["catalog.json"] = (json.dumps(meta, ensure_ascii=False, indent=2)+"\n").encode()
    release.write_new(out, groups)
    release.write_new(Path(out)/"themes", themes)
    return meta


def publish(raw, resources, out):
    """兼容单目标构建，按所给硬件原样发行。"""
    return _publish(*_factory(raw, resources), out)


def _link_audio(base, raw, spec):
    """按发版顺序复用无声底座中的原始块，交给同一个 CBR1 链接器重建有声映射。"""
    rows = spec["rows"]
    if (not 32 <= len(base) <= adapter.CAPACITY or not isinstance(rows, list) or len(rows) > 4096 or
            any(not isinstance(row, list) or len(row) != 3 or
                not all(isinstance(v, str) and v for v in row) for row in rows)):
        raise ValueError("固定资源目录无效")
    count, = struct.unpack_from("<I", base, 12)
    names = [path for key, owner, path in rows if key.startswith("RS_SND_")]
    if (len(set(names)) != 13 or len(names) != 13 or count+len(names) != len(rows) or
            32+count*8 > len(base) or
            any(not adapter.bank.safe(p) or not p.endswith(".wav") for p in names)):
        raise ValueError("音频包与固定资源数量或路径不匹配")
    sounds = unpack(raw, names)
    plan = dict(entries=[], themes=play.IDS, layout=spec["layout"], capacity=adapter.CAPACITY)
    parts = {owner:{} for owner in ("common", *play.IDS)}
    pos, end = 32, 32+count*8
    for key, owner, path in rows:
        if key.startswith("RS_SND_"):
            data = sounds[path]
            if data[:4] != b"RIFF" or data[8:12] != b"WAVE":
                raise ValueError("需要原始 WAV 文件")
        else:
            start, length = struct.unpack_from("<II", base, pos)
            pos += 8
            if start != (end+15)//16*16 or not length or start+length > len(base):
                raise ValueError("无声底座映射越界或对齐不符")
            end = start+length
            data = base[start:end]
        if owner not in parts or path in parts[owner]:
            raise ValueError("资源归属错误或重复")
        parts[owner][path] = data
        plan["entries"].append(dict(key=key, owner=owner, path=path, size=len(data)))
    result = adapter.bank.image(plan, parts)
    if end != len(base) or record(result) != spec["bank"]:
        raise ValueError("音频重组结果与扬声器原厂镜像不一致")
    return result


def publish_pair(silent_raw, silent_resources, speaker_raw, speaker_resources, out):
    """同源双构建。只发行一份无声底座，另附有声引擎、原始 WAV 和映射顺序。"""
    plan, parts, files = _factory(silent_raw, silent_resources)
    voice, sources, full = _factory(speaker_raw, speaker_resources)
    if (plan["target"], voice["target"]) != ("s3-xiaozhi", "s3-speaker"):
        raise ValueError("需要同版小智无声和扬声器两套构建")
    rows = adapter.bank.mapped(voice)
    if ([r for r in rows if not r["key"].startswith("RS_SND_")] != adapter.bank.mapped(plan) or
            any(files.get(k) != full.get(k) for k in BASE[1:]+SLOTS)):
        raise ValueError("两套构建的公共素材或玩法不一致")
    wav = compress({r["path"]: sources[r["owner"]][r["path"]] for r in rows
                    if r["key"].startswith("RS_SND_")})
    spec = dict(hardware=voice["target"], layout=voice["layout"], bank=record(full[BASE[0]]),
                rows=[[r["key"], r["owner"], r["path"]] for r in rows])
    if _link_audio(files[BASE[0]], wav, spec) != full[BASE[0]]:
        raise ValueError("无法无损还原扬声器原厂镜像")
    speaker = compress({k: full[k] for k in ENGINE + release.voice_notices(full[CORE[2]])})
    return _publish(plan, parts, files, out, (spec, speaker, wav))


def platform_files(hardware):
    return CORE if hardware=="esp32-c3" else ("app-0x000000.bin",)


def art_file(hardware):
    return f"resources-0x{adapter.PORTS[hardware]:06x}.bin"


def publish_plugins(work, out, key=None):
    """发行与这一次链接的引擎匹配的原生 ZIP。绝不复用上一次的插件或调试文件。"""
    import servicebank, check_xip
    work=Path(work)
    inputs=work/"plugins"
    check_xip.check(inputs/"symbols.elf")
    app=(work/".pio/build/aquarium/firmware.bin").read_bytes()
    build=servicebank.build_id(app)
    if not build or build==bytes(range(128,160)) or build!=(inputs/"engine.id").read_bytes():
        raise ValueError("插件拆分未完成，拒绝发行。请清理构建目录后重新编译")
    key=Path(key) if key else Path.home()/".cyberbox/publisher-s3.pem"
    files={}
    if servicebank.TTS_MARKER not in app or servicebank.slots_for(app)!=len(servicebank.TTS_NAMES):
        raise ValueError("原生服务数量与目标固件不符")
    import subprocess
    subprocess.run(["node", str(Path(__file__).resolve().parent/"plugins/tts/build.cjs"), str(inputs/"tts.bin")], check=True)
    for i, name in enumerate((*servicebank.LOCAL_SERVICES, "tts")):
        image=(inputs/(name+".bin")).read_bytes()
        if len(image)<1024 or image[128:1024] in app:
            raise ValueError("原生插件仍在主应用中或插件不完整")
        if key.is_file():
            blob=servicebank.make_zip(i,image,servicebank.TTS_ABI if i == 3 else build,key,version=0x040c01)
        else:
            # 没有发行密钥时，仅可复用逐字节等价的同构建官方产物。
            existing=Path(__file__).resolve().parents[1]/"packages/plugins"/(name+".zip")
            if not existing.is_file():
                raise ValueError("生成自定义插件需要与引擎公钥匹配的签发密钥")
            blob=existing.read_bytes()
        info=servicebank.inspect_zip(blob,build)
        if info["id"]!=i or info["image"]!=image:
            raise ValueError("插件与链接产物不匹配")
        files[name+".zip"]=blob
    if not servicebank.offline(app):
        raise ValueError("需要离线 ASR 引擎")
    model=servicebank.read_model(Path(__file__).resolve().parents[1]/"packages/models")
    release.write_new(Path(out)/"models",{servicebank.MODEL_NAME:model})
    release.write_new(Path(out)/"plugins",files)
    return files


def publish_build(work,hardware):
    """统一发行步骤。未通过目标平台镜像检查时不输出初装文件。"""
    out=work/"packages"
    if hardware not in adapter.PORTS:
        if hardware=="s3-speaker":
            publish_plugins(work,out)
        raw=release.export(work,work/"release")
        return publish(raw,work/"resources",out)
    engine=adapter.driver(hardware).verify_bank(work)
    plan,parts=adapter.bank.read(work/"resources")
    if plan["target"]!="portable" or plan["themes"]!=["aquarium"]:
        raise ValueError("目标硬件的资源布局不一致")
    engine[art_file(hardware)]=adapter.bank.image(plan,parts)
    meta=_publish(plan,parts,engine,out,hardware=hardware)
    files,stats=compose(out,hardware=hardware)
    files["清单.json"]=json.dumps(stats,ensure_ascii=False,indent=2).encode()
    release.write_new(work/"release",files)
    return meta


def _portable(target,load):
    hardware=target["hardware"]
    keys=platform_files(hardware)
    files=unpack(load("engine"),keys)
    if hardware=="esp32-c3":
        adapter.build.validate_app(files[CORE[0]],5,0x8000)
        adapter.build.validate_app(files[CORE[2]],5,0x1f0000)
        adapter.driver(hardware).validate_layout(files[CORE[1]])
    else:
        adapter.driver(hardware).validate(files[keys[0]])
    art=art_file(hardware)
    fixed=unpack(load("common"),(art,))[art]
    layout=target["layout"]
    import zlib
    if not 48<len(fixed)<=adapter.ART_BYTES:
        raise ValueError("固定资源尺寸异常")
    if (struct.unpack_from("<4s7I",fixed)!=(b"CBR1",1,int(layout,16),1,1,len(fixed),
            zlib.crc32(fixed[32:]),zlib.crc32(fixed[:28])) or
            struct.unpack_from("<II",fixed,32)!=(48,len(fixed)-48) or fixed[48:52]!=b"FSR1" or
            ("CBR1-"+layout).encode() not in files[keys[-1]]):
        raise ValueError("固定资源与引擎不匹配")
    fish=load("themes/aquarium")
    adapter.check_play(0,fish,modules=True)
    if len(fish)>adapter.PLAY_LIMIT:
        raise ValueError("鱼缸包超出可回滚的容量上限")
    library,rest=play.seed_data({"aquarium":fish},["aquarium"])
    if rest or len(library)>adapter.PLAY_BYTES:
        raise ValueError("CBP2 玩法区超出预算")
    files[art]=fixed
    files[f"bundles-a-0x{adapter.PLAY_START:06x}.bin"]=library
    return files,dict(hardware=hardware,layout=layout,themes=["aquarium"],
        engine=sum(len(files[k]) for k in keys),common=len(fixed),audio=0,
        directory=8192,occupied=len(library)-8192,capacity=adapter.PLAY_BYTES-8192,
        free=adapter.PLAY_BYTES-len(library),total=sum(map(len,files.values())))


def compose(folder, selected=None, flash=None, hardware=None, audio=False):
    folder = Path(folder)
    manifest = json.loads((folder/"catalog.json").read_bytes())
    def load(name):
        file = folder/(name+".zip")
        if file.stat().st_size > LIMIT:
            raise ValueError("压缩包超限")
        data = file.read_bytes()
        if record(data) != manifest["packages"][name+".zip"]:
            raise ValueError(file.name+" 与发行清单不一致")
        return data

    if manifest["hardware"] in adapter.PORTS:
        if (manifest["format"]!="CBR1+CBP2" or manifest["flash"]!=LIMIT//4 or
                manifest.get("policyABI")!=3 or hardware not in (None,manifest["hardware"]) or
                (flash is not None and flash<4) or audio or
                (selected is not None and list(selected)!=["aquarium"])):
            raise ValueError("4 MiB 无 PSRAM 目标仅支持匹配的无声鱼缸，不能混装")
        return _portable(manifest,load)
    if (manifest["format"] != "CBR1+CBP2" or manifest["flash"] != LIMIT or
            ("playABI" in manifest and (type(manifest["playABI"]) is not int or manifest["playABI"] != 1)) or
            manifest["hardware"] not in ["s3-"+v for v in adapter.VARIANTS]):
        raise ValueError("不支持的引擎或布局")
    with_audio = audio and "audio" in manifest
    target = manifest["audio"] if with_audio else manifest
    if with_audio and (manifest["hardware"], target["hardware"]) != ("s3-xiaozhi", "s3-speaker"):
        raise ValueError("音频扩展仅适用于匹配的小智引擎")
    if audio and target["hardware"] != "s3-speaker":
        raise ValueError("此发行目录没有匹配的扬声器引擎与音频包")
    if hardware is not None and hardware != target["hardware"]:
        raise ValueError("目标硬件与引擎不匹配")
    if flash is not None and flash*1024*1024 < manifest["flash"]:
        raise ValueError("此引擎的分区表要求 16 MiB，减少玩法数量不能改变分区地址")
    if selected is None:
        selected = play.IDS if target["hardware"]=="s3-speaker" else ["aquarium"]
    if not selected or len(selected) != len(set(selected)) or set(selected)-set(play.IDS):
        raise ValueError("玩法列表为空、重复或含未知名称")

    files = unpack(load("engine-speaker" if with_audio else "engine"), engine=True)
    base = unpack(load("common"), BASE)
    common_size = sum(map(len, base.values()))
    files.update(base)
    bank = files[BASE[0]]
    if bank[:4] != b"CBR1" or int.from_bytes(bank[8:12], "little") != int(manifest["layout"], 16):
        raise ValueError("公共包布局不匹配")
    if with_audio:
        files[BASE[0]] = _link_audio(bank, load("audio"), target)
    offline=b"/asr-model" in files[CORE[2]]
    release.validate_partitions(files[CORE[1]],offline)
    adapter.build.validate_app(files[CORE[0]], maximum=0x8000)
    app = files[CORE[2]]
    adapter.build.validate_app(app, maximum=0x1D0000 if offline else adapter.MAXAPP)
    layout = target["layout"]
    bank = files[BASE[0]]
    if (("CBR1-"+layout).encode() not in app or bank[:4] != b"CBR1" or
            int.from_bytes(bank[8:12], "little") != int(layout,16) or
            (b"speaker-v1" in app) != (target["hardware"] == "s3-speaker") or
            (b"XiaoZhi 1.54 ST7789" in app) != (target["hardware"] != "s3-external")):
        raise ValueError("引擎、硬件与公共包版本不匹配")
    packs = {}
    for mode, name in enumerate(play.IDS):
        if name in selected:
            packs[name] = load("themes/"+name)
            adapter.check_play(mode, packs[name], modules="playABI" in manifest, app=app)
    segments = play.seed_data(packs, selected)
    files.update({k: v for k, v in zip(SLOTS, segments) if v})
    limits = (0x8000,0x9000,0x400000,0x800000,0x860000,0xba0000,0xa00000,0xd00000)
    for k, limit in zip(CORE+BASE+SLOTS, limits):
        start = int(k[:-4].split("-")[-1],16)
        if k in files and not 0 < len(files[k]) <= limit-start:
            raise ValueError(k+" 为空或将覆盖保留区")
    stats = dict(hardware=target["hardware"], layout=layout, themes=list(packs),
                 engine=sum(len(files[k]) for k in CORE), common=common_size,
                 audio=len(files[BASE[0]])-len(base[BASE[0]]),
                 directory=8192, occupied=sum(map(len,segments))-8192, capacity=play.PAGES*play.SECTOR)
    stats["free"] = stats["capacity"]-stats["occupied"]
    stats["total"] = sum(map(len,files.values()))
    return files, stats


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--publish-pair", type=Path, nargs=2, metavar=("XIAOZHI", "SPEAKER"),
                        help="从两套原生构建目录生成可选声音的发行目录，须指定 --out")
    parser.add_argument("--packages", type=Path, default=Path(__file__).resolve().parents[1]/"packages")
    parser.add_argument("--include", nargs="+", choices=play.IDS, help="无声默认只装赛博鱼缸，带喇叭默认九个玩法。手动列出时只装所选玩法")
    parser.add_argument("--audio", action="store_true", help="选用小智扬声器引擎并链接 13 个音频素材")
    parser.add_argument("--flash", type=int, help="核对板载闪存大小，单位 MiB")
    parser.add_argument("--hardware", help="可选，要求匹配指定的硬件标识")
    parser.add_argument("--out", type=Path, help="写入空板初始化文件，省略时只看预算")
    args = parser.parse_args()
    try:
        if args.publish_pair:
            if not args.out or args.audio or args.include or args.flash or args.hardware:
                raise ValueError("--publish-pair 需要 --out，不能同时选择音频、玩法或硬件")
            silent, speaker = args.publish_pair
            meta = publish_pair(silent/"release/esp32-s3-bank-xiaozhi.zip", silent/"resources",
                                speaker/"release/esp32-s3-bank-speaker.zip", speaker/"resources",
                                args.out)
            print("已生成无声底座和可选扬声器包", meta["layout"], meta["audio"]["layout"])
            return
        files, s = compose(args.packages, args.include, args.flash, args.hardware, args.audio)
        print(s["hardware"], s["layout"], " · ".join(s["themes"]))
        print("引擎 {engine:,} B，公共底座 {common:,} B，选装声音 {audio:,} B，目录 {directory:,} B，"
              "玩法占用 {occupied:,} B，玩法区剩余 {free:,} B，总写入 {total:,} B".format(**s))
        if args.out:
            if args.out.exists() and any(args.out.iterdir()):
                raise ValueError("请使用新的空目录，避免混入其他版本的镜像")
            if s["hardware"] not in adapter.PORTS:
                release.include_licenses(files)
            files["清单.json"] = json.dumps(s, ensure_ascii=False, indent=2).encode()
            release.write_new(args.out, files)
            print("仅供空板初始化。文件名包含分段地址。已有个人数据的设备请从控制台增删玩法。")
    except (OSError, ValueError, KeyError, BadZipFile) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
