"""赛博盒子 2.0 原生玩法包。ZIP 只存储已压缩图块，板端可以直接按偏移读取。"""
from pathlib import Path
from array import array
from zipfile import ZipFile, ZipInfo, ZIP_STORED
from io import BytesIO
import hashlib, json, re, struct, sys, zlib
from PIL import Image
from compact_worlds import compact

ROOT = Path(__file__).resolve().parents[1]
IDS = ("aquarium", "fireworks", "farm", "pets", "grassland", "space", "market", "city", "faith")
NAMES = ("赛博鱼缸", "赛博烟花", "赛博农场", "赛博萌宠", "赛博草原", "赛博星海", "赛博夜市", "赛博之城", "信仰之光")
IMAGES = ((), (), (), range(20,26), range(3), (), range(3,6), range(6,10), (10,11,18,12,13,14,15,16,17,19))
# 保留图号与初版 CBR1 基准，CBP2 只安装选定的槽位。
SCENE_SLOTS = {"pets": (0,3,5), "faith": (0,2,3,4,7,8)}
SCENE_MASK = "scenes/mask.bin"
MASKS = (0,0x7fcf,63,0xc3,63,0,0x5c7,255,9)
# 毫秒，顺序与每个玩法的八个动作一致。烟花手动编排、钓鱼等由原生时钟覆盖。
TIMES = (
    (5500,8900,7200,4000,2800,4800,9000,4800),
    (3100,3800,3300,3750,3850,3650,4350,6100),
    (2600,3800,3000,3200,6000,5000,4500,6000),
    (3600,3300,4500,4200,4200,4000,4900,4800),
    (5400,4500,4500,5400,4800,5300,5400,4200),
    (2200,2200,2400,5200,2900,3200,3200,8000),
    (4600,5000,4500,4800,4800,5000,5200,4000),
    (7000,7000,5400,5400,7200,7200,7400,7400),
    (4100,4600,4200,4500,4200,5200,4800,4500))
SECTOR=4096
FIRST,SECOND=0x1a0000,0x160000
PAGES=(FIRST+SECOND)//SECTOR-2
MAX_SIZE=1024*1024

def image(src, side):
    with Image.open(src) as im:
        raw=im.convert("RGBA").resize((side,side),Image.Resampling.LANCZOS)
    rgb=array("H", ((0xf81f if side==64 and a<128 else
                     ((r&248)<<8)|((g&252)<<3)|(b>>3)) for r,g,b,a in raw.getdata()))
    if sys.byteorder!="little":
        rgb.byteswap()
    return zlib.compress(rgb.tobytes(),9)

MODULE_NAMES=("play.bin","view.bin")


def module_names(mode):
    return MODULE_NAMES if mode else MODULE_NAMES+("fish-ui.json",)


def module_bytes(blob,limit):
    decoder=zlib.decompressobj()
    try:
        data=decoder.decompress(blob,limit+1)
    except zlib.error as exc:
        raise ValueError("模块数据损坏") from exc
    if len(data)>limit or not decoder.eof or decoder.unused_data:
        raise ValueError("模块数据过大、截断或尾部多余")
    return data


def validate_modules(mode,files):
    # 构建工具按模式检查封装。签名由模块构建器和设备端独立校验。
    play,view=(files[k] for k in MODULE_NAMES)
    if (not 0<=mode<len(IDS) or not 201<=len(play)<=(35000 if mode else 57545) or len(view)>98304 or
            play[:8]!=struct.pack("<4sHH",b"CBM1",1,mode)):
        raise ValueError("原生模块版本或玩法不匹配")
    entry,text,init,total,count,packed=struct.unpack_from("<6I",play,8)
    if (not 1<=packed<=(34000 if mode else 57344) or not entry<text<=(24576 if mode else 49152) or not init<=total<=8192 or (text|entry|init)&3 or
            not 1<=count<=(256 if mode else 1024) or len(play)!=32+packed+96+73 or
            not 1<=play[-1]<=72 or any(play[-73+play[-1]:-1])):
        raise ValueError("CBM1 数据或签名长度错误")
    size=text+init+count*4
    if len(module_bytes(play[32:-169],size))!=size:
        raise ValueError("实机模块解压长度错误")
    if not mode:
        dc=zlib.decompressobj(31)
        wasm=dc.decompress(view,MAX_SIZE+1)
        ui=files.get("fish-ui.json",b"")
        if (not 0<len(ui)<=8192 or not wasm.startswith(b"\x00asm") or len(wasm)>MAX_SIZE or
                not dc.eof or dc.unused_data or hashlib.sha256(wasm).hexdigest().encode() not in ui or
                b"".join(hashlib.sha256(b).digest() for b in (view,ui,wasm))!=play[-169:-73]):
            raise ValueError("鱼缸菜单、预览与实机模块不匹配")
        json.loads(ui)
        return
    data=module_bytes(view,MAX_SIZE)
    if len(data)<16 or data[:8]!=struct.pack("<4sI",b"VWX1",mode):
        raise ValueError("预览模块版本或玩法不匹配")
    if hashlib.sha256(view).digest()+hashlib.sha256(data).digest()!=play[-169:-105]:
        raise ValueError("实机和网页模块来自不同的构建")


def official_tiles(mode,scenes):
    slots=SCENE_SLOTS.get(IDS[mode])
    if slots is None:
        return scenes
    return [compact(tile) if i in slots else None for i,tile in enumerate(scenes)]


def read_tiles(z,mode):
    """旧包默认所有槽位有图。新包按位图恢复列表，空位不会使后续图号前移。"""
    count=len(IMAGES[mode])
    full=mask=(1<<count)-1
    entries=[f for f in z.infolist() if f.filename.startswith("scenes/")]
    if SCENE_MASK in z.namelist():
        if IDS[mode] not in SCENE_SLOTS or z.getinfo(SCENE_MASK).file_size!=2:
            raise ValueError("背景位图无效")
        mask=struct.unpack("<H",z.read(SCENE_MASK))[0]
        if not 0<mask<full:
            raise ValueError("背景位图为空、越界或冗余")
    names=[f"scenes/{i}.rgbz" if mask&(1<<i) else None for i in range(count)]
    expected={n for n in names if n}
    if mask!=full:
        expected.add(SCENE_MASK)
    if (len(entries)!=len(expected) or any(f.filename not in expected or
            f.compress_type!=ZIP_STORED or not 0<f.file_size<=MAX_SIZE for f in entries)):
        raise ValueError("背景目录与位图不符")
    return [z.read(n) if n else None for n in names]


def build(meta,scenes,extra=None,*,modules=False):
    mode=IDS.index(meta["renderer"])
    if (set(meta)!=set(manifest(mode)) or
        (meta["id"].startswith("cyber.") and meta["id"]!="cyber."+meta["renderer"]) or
        any(ord(c)<32 or ord(c)==127 or c in '<>' for c in meta["name"]) or
        not re.fullmatch(r"[a-z][a-z0-9.-]{0,30}",meta["id"]) or
        len(scenes)!=len(IMAGES[mode]) or not 1<=len(meta["name"].encode())<=45 or
        not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+",meta["version"]) or len(meta["version"])>15 or
        not 0<=meta["elements"]<(1<<(24,15,6,18,6,0,12,8,6)[mode]) or
        any(type(meta[k]) is not int for k in ("elements","api","width","height")) or
        meta["api"]!=(3 if extra and "policy.bin" in extra else 2) or meta["width"]!=240 or meta["height"]!=240):
        raise ValueError("包名称、ID、版本、接口、元素或背景数量无效")
    if not re.fullmatch(r"[1-9][0-9]{2,4}(?:,[1-9][0-9]{2,4}){7}",meta["durations"]):
        raise ValueError("八个时长请用英文逗号分隔，不加空格或前导零")
    durations=list(map(int,meta["durations"].split(",")))
    if len(meta["durations"])>53 or len(durations)!=8 or not all(500<=n<=60000 for n in durations):
        raise ValueError("请为八个动作各填写 500～60000 毫秒的时长")
    entries={"manifest.json":json.dumps(meta,ensure_ascii=False,indent=2).encode()}
    if b"\\" in entries["manifest.json"] or len(entries["manifest.json"])>1024:
        raise ValueError("清单禁止转义字符，最大 1024 字节")
    if extra and any(n.startswith("scenes/") for n in extra):
        raise ValueError("附件不能覆盖背景目录")
    if None in scenes:
        mask=sum(1<<k for k,tile in enumerate(scenes) if tile is not None)
        if not mask or meta["api"]!=3 or IDS[mode] not in SCENE_SLOTS:
            raise ValueError("当前玩法不允许空背景槽")
        entries[SCENE_MASK]=struct.pack("<H",mask)
    for k,packed in enumerate(scenes):
        if packed is None:
            continue
        if len(zlib.decompress(packed))!=115200:
            raise ValueError("底图尺寸无效")
        entries[f"scenes/{k}.rgbz"]=packed
    if extra:
        entries.update(extra)
    if modules and meta["id"]=="cyber."+IDS[mode]:
        folder=ROOT.parent/"themes/modules"/IDS[mode]
        entries.update({k:(folder/k).read_bytes() for k in module_names(mode)})
    if "fish-ui.json" in entries and (mode or "play.bin" not in entries):
        raise ValueError("鱼缸菜单仅可随官方鱼缸模块发布")
    if any(k in entries for k in MODULE_NAMES):
        if not all(k in entries for k in MODULE_NAMES) or meta["id"]!="cyber."+IDS[mode]:
            raise ValueError("出厂玩法模块必须成对提供且对应原生 ID")
        validate_modules(mode,entries)
    if "refs.bin" in entries:
        import resource_refs
        resource_refs.validate(entries["refs.bin"], entries)
    out=BytesIO()
    with ZipFile(out,"w",ZIP_STORED) as z:
        for name,content in entries.items():
            entry=ZipInfo(name)
            # 统一 ZIP 平台标识。CBR1 布局基准与 PLY3 成品在各主机上保持相同字节。
            entry.create_system=0
            z.writestr(entry,content)
    data=out.getvalue()
    if len(data)>MAX_SIZE:
        raise ValueError("单包最大 1 MiB")
    return data

def manifest(i):
    return dict(api=2,id="cyber."+IDS[i],name=NAMES[i],version="2.0.0",
                renderer=IDS[i],width=240,height=240,elements=MASKS[i],
                durations=",".join(map(str,TIMES[i])))

def label(text, size=32):
    if (not isinstance(text, str) or not 0 < len(text.encode()) < size or
            any(c in '<>&"\\' or ord(c) < 32 or ord(c) == 127 for c in text)):
        raise ValueError(f"标题须为可显示文字且 UTF-8 不超过 {size - 1} 字节")
    return text.encode().ljust(size, b"\0")


def policy(row):
    if set(row) != {"manifest", "autoMs", "spread", "autoBits", "taps", "actions", "extra", "hint"}:
        raise ValueError("策略字段不完整或存在未知键")
    ms, spread, bits = row["autoMs"], row["spread"], row["autoBits"]
    taps, actions = row["taps"], row["actions"]
    if (not isinstance(taps, list) or len(taps) != 8 or
            any(type(v) is not int for v in [ms, spread, bits, *taps]) or
            not 500 <= ms <= 60000 or not 0 <= spread <= 60 or not 0 <= bits <= 255 or
            any(not 0 <= t <= 7 and t != 255 for t in taps) or
            not isinstance(actions, list) or len(actions) != 8):
        raise ValueError("自动事件参数、触摸区域或八个动作无效")
    return (struct.pack("<4sHBB8B", b"PLY3", ms, spread, bits, *taps) +
            b"".join(label(x) for x in actions) + label(row["extra"]) + label(row["hint"], 160))


def official_policy(mode):
    """从源策略生成运行清单和 PLY3，不依赖已发行的 ZIP。"""
    key=IDS[mode]
    row=json.loads((ROOT.parent/"themes/native"/(key+".json")).read_bytes())
    meta=row["manifest"]
    if meta["renderer"]!=key or meta["id"]!="cyber."+key:
        raise ValueError(key+" 策略归属不符")
    return meta,policy(row)


def official(tiles=None,*,modules=False):
    if tiles is None:
        tiles=[image(ROOT/"art/worlds"/f"{i:02d}.webp",240) for i in range(26)]
    packs={}
    for mode,key in enumerate(IDS):
        scenes=[tiles[n] for n in IMAGES[mode]]
        if modules:
            scenes=official_tiles(mode,scenes)
            meta,data=official_policy(mode)
            packs[key]=build(meta,scenes,{"policy.bin":data},modules=True)
        else:
            packs[key]=build(manifest(mode),scenes)
    return packs

def seed_data(packs, selected=None):
    sparse=selected is not None
    if sparse and (not selected or len(set(selected))!=len(selected) or set(selected)-set(IDS)):
        raise ValueError("初装玩法列表为空、重复或未知")
    sizes=[0]*17
    checks=[0]*17
    owners=bytearray(PAGES)
    pages=bytearray()
    for slot,key in enumerate(IDS):
        if sparse and key not in selected:
            continue
        data=packs[key]
        if not 0<len(data)<=MAX_SIZE or len(pages)+(len(data)+SECTOR-1)//SECTOR*SECTOR>PAGES*SECTOR:
            raise ValueError("出厂运行包尺寸或总量超出限制")
        sizes[slot]=len(data)
        checks[slot]=zlib.crc32(data)
        for offset in range(0,len(data),SECTOR):
            owners[len(pages)//SECTOR]=slot+1
            pages+=data[offset:offset+SECTOR].ljust(SECTOR,b"\xff")
    # 两个目录扇区。后续更新先写新数据，再提交带序号、CRC 的另一页目录。
    head=struct.pack("<4sII34I",b"CBP2",2,1,*sizes,*checks)+owners
    head=head.ljust(1020,b"\0")
    head+=struct.pack("<I",zlib.crc32(head))
    flash=head.ljust(8192,b"\xff")+pages
    if len(flash)>FIRST+SECOND:
        raise ValueError("核对出厂包布局")
    return bytes(flash[:FIRST]),bytes(flash[FIRST:])

def seed(packs,work):
    a,b=seed_data(packs)
    (work/"art/bundles-a.bin").write_bytes(a)
    (work/"art/bundles-b.bin").write_bytes(b)
    output=work/"bundles"
    output.mkdir(exist_ok=True)
    for key,data in packs.items():
        (output/(key+".zip")).write_bytes(data)

def checked_parts(work,app,art,box):
    if b"CBP2-S3" not in app or len(art)>0x60000 or len(box)>0xa0000:
        raise ValueError("应用或基础美术不支持 S3 2.0 玩法分区")
    packs={key:(work/"bundles"/(key+".zip")).read_bytes() for key in IDS}
    if packs!=official():
        raise ValueError("出厂玩法包与当前源码不一致，请重新准备并编译")
    result={}
    for expected,key,addr in zip(seed_data(packs),"ab",("860000","ba0000")):
        data=(work/f"art/bundles-{key}.bin").read_bytes()
        if data!=expected:
            raise ValueError("玩法镜像与九个 ZIP 不一致，请重新构建")
        result[f"bundles-{key}-0x{addr}.bin"]=data
    return result

def attachments(folder, base=None):
    """原生包与 SCN3 共用的点缀、音效与可选引用表。"""
    import resource_refs
    extra=dict(base or {})
    if (folder/"element.png").is_file():
        extra["element.rgbz"]=image(folder/"element.png",64)
    elif (folder/"element.rgbz").is_file():
        raw=(folder/"element.rgbz").read_bytes()
        if len(raw)>9000 or len(zlib.decompress(raw))!=8192:
            raise ValueError("element.rgbz 应为 64×64 的 RGB565 图块")
        extra["element.rgbz"]=raw
    if (folder/"effect.wav").is_file():
        import wave
        with wave.open(str(folder/"effect.wav")) as src:
            if (src.getframerate(),src.getnchannels(),src.getsampwidth())!=(16000,1,2) or not 1600<=src.getnframes()<=160000:
                raise ValueError("effect.wav 应为 16 kHz 单声道 PCM16，0.1～10 秒")
            pcm=src.readframes(src.getnframes())
            if len(pcm)!=src.getnframes()*2:
                raise ValueError("effect.wav 数据不完整")
        dest=BytesIO()
        with wave.open(dest,"wb") as writer:
            writer.setparams((1,2,16000,0,"NONE",""));writer.writeframes(pcm)
        extra["effect.wav"]=dest.getvalue()
    resource_refs.attach(folder, extra)
    return extra

def custom(folder, *, modules=False):
    obj=json.loads((folder/"manifest.json").read_text(encoding="utf8"))
    mode=IDS.index(obj["renderer"])
    extra=attachments(folder)
    scenes=[]
    for i,art in enumerate(IMAGES[mode]):
        f=folder/"scenes"/str(i)
        if f.with_suffix(".png").is_file():
            scenes.append(image(f.with_suffix(".png"),240))
        elif f.with_suffix(".rgbz").is_file():
            scenes.append(f.with_suffix(".rgbz").read_bytes())
        else:
            scenes.append(image(ROOT/"art/worlds"/f"{art:02d}.webp",240))
    return build(obj,scenes,extra,modules=modules)

if __name__=="__main__":
    import argparse
    ap=argparse.ArgumentParser(description="生成 S3 玩法 ZIP，不连接设备。")
    ap.add_argument("--out",type=Path,required=True)
    ap.add_argument("--source",type=Path,help="自定义包目录，省略时生成九个官方包")
    ap.add_argument("--modules",action="store_true",help="为九个官方原生玩法加入 PLY3 策略及配套的实机和预览模块")
    args=ap.parse_args()
    if args.source:
        args.out.write_bytes(custom(args.source,modules=args.modules))
    else:
        args.out.mkdir(parents=True,exist_ok=True)
        for key,data in official(modules=args.modules).items():
            (args.out/(key+".zip")).write_bytes(data)
            print(key,len(data))
