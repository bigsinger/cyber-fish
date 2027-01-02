"""离线为已安装的 CBP2/CBP3 玩法规划增量页和新目录。只读本地备份，不开串口。

仅迁移官方旧包或刷新已知版本的原生模块。保留现有槽、目录标记、上传的图片、回滚副本和其他包。
旧目录的所有数据页都保持原样。写新目录前，先写并核对新数据页。
"""
import argparse
import hashlib
import json
from io import BytesIO
from pathlib import Path
import struct
import zipfile
import zlib
import plugcatalog

PAGE=4096
SLOTS=17
PAGES=766
DIR=0x860000
START=148
IDS=('aquarium','fireworks','farm','pets','grassland','space','market','city','faith')


def offset(i):
    if not 0<=i<PAGES:
        raise ValueError('页号越界')
    return DIR+(i+2)*PAGE if i<414 else 0xba0000+(i-414)*PAGE


def u32(b,pos):
    return struct.unpack_from('<I',b,pos)[0]


def entries(raw):
    with zipfile.ZipFile(BytesIO(raw)) as z:
        if (len(set(z.namelist()))!=len(z.namelist()) or len(z.namelist())>18 or
                any(i.compress_type or i.file_size>1048576 for i in z.infolist())):
            raise ValueError('不是受支持的 CBP2 运行包')
        return {k:z.read(k) for k in z.namelist()}


def directory(raw):
    if len(raw)!=0x1000000:
        raise ValueError('仅支持 16 MiB 小智 S3 完整备份')
    pos,h=plugcatalog.checked(raw)
    revision=u32(h,8)
    if revision==0xffffffff:
        raise ValueError('玩法目录修订号已达上限')
    return revision,pos,h


def payload(raw,h,slot):
    parts=[raw[offset(i):offset(i)+PAGE] for i,v in enumerate(h[START:START+PAGES]) if v==slot+1]
    b=b''.join(parts)[:u32(h,12+slot*4)]
    if zlib.crc32(b)!=u32(h,80+slot*4):
        raise ValueError('旧包校验失败')
    return b


def plan(raw,packages):
    rev,address,h=directory(raw)
    changed={}
    for slot in range(SLOTS):
        old=payload(raw,h,slot)
        if not old or not 1<=slot<=8:
            continue
        tag=IDS[slot]
        new=(packages/(tag+'.zip')).read_bytes()
        if new==old:
            continue
        before,after=entries(old),entries(new)
        # 对 3.0/3.1 首次迁移，只追加实机与预览模块。保留当时的清单和全彩图块，
        # 以便复用旧数据页。新一代小图只供新装或用户明确更新整个玩法时使用。
        if 'policy.bin' in after and 'play.bin' not in before:
            import bundlepack as bp
            if not all(name in after for name in bp.MODULE_NAMES):
                raise ValueError('缺少出厂模块 '+tag)
            scenes=[bp.image(bp.ROOT/"art/worlds"/f"{i:02d}.webp",240) for i in bp.IMAGES[slot]]
            if bp.SCENE_MASK in before:
                # 只追加模块时沿用该版官方策略包的原图号，不把缺省槽补回去。
                scenes=bp.official_tiles(slot,scenes)
            policy,code=bp.official_policy(slot)
            meta,extra=(policy,{"policy.bin":code}) if 'policy.bin' in before else (bp.manifest(slot),{})
            if bp.build(meta,scenes,extra)!=old:
                raise ValueError('需要人工检查定制内容或版本 '+tag)
            new=bp.build(meta,scenes,{**extra,**{k:after[k] for k in bp.MODULE_NAMES}})
            after=entries(new)
        if (len(new)>1048576 or 'play.bin' in before or set(after)-set(before)!={'play.bin','view.bin'} or
                any(after.get(k)!=v for k,v in before.items()) or
                after['play.bin'][:8]!=struct.pack('<4sHH',b'CBM1',1,slot)):
            raise ValueError('需要人工检查定制内容或版本 '+tag)
        # 增量迁移只接受与当前发行源码配套的两份模块。普通签名更新走控制台。
        trusted=Path(__file__).resolve().parents[2]/'themes/modules'/tag
        if any(after[k]!=(trusted/k).read_bytes() for k in ('play.bin','view.bin')):
            raise ValueError('升级文件与出厂模块不一致 '+tag)
        changed[slot]=new
    if not changed:
        raise ValueError('没有需要迁移的玩法')
    return _stage(raw,rev,address,h,changed)


def _check_pictures(raw,h):
    # 第 18/19 个 owner 是用户点缀图，不能当作回滚槽或空闲扇区。
    table=h[START:START+PAGES]
    for i in range(2):
        at=START+PAGES+50*i
        data=b''.join(raw[offset(p):offset(p)+PAGE] for p,v in enumerate(table) if v==18+i)
        if len(data)!=(8192 if h[at] else 0) or (data and zlib.crc32(data)!=u32(h,at+46)):
            raise ValueError('用户点缀图校验失败')
    if u32(h,1014)>>30:
        raise ValueError('点缀隐藏状态越界')


def _pair(files,slot):
    tag=IDS[slot]
    meta=json.loads(files.get('manifest.json',b'{}'))
    if (not isinstance(meta,dict) or meta.get('id')!='cyber.'+tag or meta.get('renderer')!=tag or
            files.get('play.bin',b'')[:8]!=struct.pack('<4sHH',b'CBM1',1,slot) or not files.get('view.bin')):
        raise ValueError('不是对应原生玩法的模块包 '+tag)
    parts=('play.bin','view.bin') if slot else ('play.bin','view.bin','fish-ui.json')
    if not all(files.get(name) for name in parts):
        raise ValueError('模块缺少配套预览 '+tag)
    return {name:files[name] for name in parts}


# 4.10.0 的官方签发模块。摘要按 IDS 顺序绑定 play.bin、view.bin 和鱼缸的 fish-ui.json。
# 清单版本由用户维护，不能据此判断模块版本。仅保存摘要，不打包旧资源或私钥。
_MOTION_410=(
    "71816efb7db9ccef0750c4edb515bf93f6038d8210faa206cd38c1316154c8dd",  # aquarium
    "a8a333e0541508a8333679be5daeae08d4d9ab7412416bf28b009ec7536e5b98",  # fireworks
    "e2d50e8100ba79108bf22e4221f5094cd34905f1fd0a77ad3f511acf4d76fff4",  # farm
    "044db6fd13aaae93939c5acd633fbd186de8cea83443b01816eba886130b1af9",  # pets
    "f5b9ec4140523c932e6bf6eeeed6ebac2f4499861f8abbe55f4825ac05c0ec90",  # grassland
    "0d8fd0f52122031cd1e0f1f292d1dfc6bda1b5ecbec40e2ddd6449504f2d8575",  # space
    "6de73e5c6189f180a1f054828c2b969107b2114ed1800708fe92a87c3eaaae00",  # market
    "83b3f13120ffd745cea2d045d2761727e4c90259bb4fdfcbbed6cce6bd08a4ab",  # city
    "1d2633ebf24de2dfda9a02a0e54028e4d9a84645c87e17ec8797136a76cbfdf3",  # faith
)
_MOTION_411="28e58c068c6d45420b59ccb1c46d6f74a448035b5ef37367cc7fe988cfc810d6"


def _module_id(pair):
    return hashlib.sha256(b''.join(hashlib.sha256(data).digest() for data in pair.values())).digest()


def _replace_modules(old,before,replacements,slot):
    # 保留清单、图像、策略、条目顺序和时间戳，以便复用内容相同的前缀页。
    files={**before,**replacements}
    buf=BytesIO()
    with zipfile.ZipFile(BytesIO(old)) as src, zipfile.ZipFile(buf,'w') as out:
        out.comment=src.comment
        for info in src.infolist():
            out.writestr(info,files[info.filename])
    result=buf.getvalue()
    if len(result)>1048576 or entries(result)!=files:
        raise ValueError('模块替换后玩法大小或内容异常 '+IDS[slot])
    return result


def plan_bundled_refresh(raw,seed,app,log=None):
    """向导保留升级。只读取已核验的有声固件 ZIP 自带的九个原生槽。"""
    if b'CBXIP4T1' not in app:
        return {}
    # firmware._load 已逐包核对目录、页面、CRC 和应用模块表。额外锁定本次发布，
    # 单独下载的出厂固件可以独立使用，不读取旁边的主题目录或源码工作树。
    if len(seed)<2*PAGE or not seed.startswith(plugcatalog.LEGACY):
        raise ValueError('原生玩法出厂目录不完整')
    pos=2*PAGE
    target=[]
    for slot in range(len(IDS)):
        size=u32(seed,12+slot*4)
        if not 0<size<=1048576 or pos+size>len(seed):
            raise ValueError('原生玩法出厂分段不完整 '+IDS[slot])
        pair=_pair(entries(seed[pos:pos+size]),slot)
        if hashlib.sha256(pair['play.bin']).digest() not in app:
            raise ValueError('出厂玩法与目标应用不匹配 '+IDS[slot])
        target.append(pair)
        pos+=((size+PAGE-1)//PAGE)*PAGE
    if hashlib.sha256(b''.join(map(_module_id,target))).hexdigest()!=_MOTION_411:
        if log:
            log('目标玩法不属于 4.11.0 配套模块，保留现有玩法。')
        return {}

    rev,address,h=directory(raw)
    changed={}
    skipped=[]
    for slot,new in enumerate(target):
        old=payload(raw,h,slot)
        if not old:
            continue
        try:
            before=entries(old)
            current=_pair(before,slot)
        except (ValueError,zipfile.BadZipFile):
            skipped.append(IDS[slot])
            continue
        if current==new:
            continue
        if _module_id(current).hex()!=_MOTION_410[slot]:
            skipped.append(IDS[slot])
            continue
        changed[slot]=_replace_modules(old,before,new,slot)
    if skipped and log:
        log('下列玩法与旧版签发模块不一致，保留原样。'+'、'.join(skipped))
    if not changed:
        return {}
    _check_pictures(raw,h)
    blocks=_stage(raw,rev,address,h,changed)
    if log:
        log('已核对将更新的原生玩法及配套预览。'+'、'.join(IDS[i] for i in changed))
    return blocks


def plan_refresh(raw,packages,previous,*,scenes=None):
    """更新原生槽 0～8 的实机和预览模块。两个目录均传入包含运行 ZIP 的路径。

    scenes 可指定 {(槽号, 编号): 已核实的新底图}，仅替换仍与上一版发行包相同的图。
    根据设备自己的目录规划写入。仅使用活动目录未占用的页，调用方须最后
    单独写入返回值末尾的备用目录。已更新的包跳过，无需更新时返回空字典。
    """
    rev,address,h=directory(raw)
    _check_pictures(raw,h)
    changed={}
    for slot in range(SLOTS):
        old=payload(raw,h,slot)
        if not old or slot>=len(IDS):
            continue
        tag=IDS[slot]
        before=entries(old)
        current=_pair(before,slot)
        updated=entries((packages/(tag+'.zip')).read_bytes())
        new=_pair(updated,slot)
        trusted=Path(__file__).resolve().parents[2]/'themes/modules'/tag
        if any(data!=(trusted/k).read_bytes() for k,data in new.items()):
            raise ValueError('升级文件与出厂模块不一致 '+tag)
        requested={f'scenes/{i}.rgbz':data for (owner,i),data in (scenes or {}).items() if owner==slot}
        if current==new and all(before.get(k)==v for k,v in requested.items()):
            continue
        prior=entries((previous/(tag+'.zip')).read_bytes())
        if current!=new and current!=_pair(prior,slot):
            raise ValueError('设备上的原生模块与指定旧版不一致 '+tag)
        for k,v in requested.items():
            if not v or updated.get(k)!=v or k not in before or before[k] not in (prior.get(k),v):
                raise ValueError('设备底图与指定发行版不一致 '+tag+' '+k)
            new[k]=v
        changed[slot]=_replace_modules(old,before,new,slot)
    return _stage(raw,rev,address,h,changed) if changed else {}


def _stage(raw,rev,address,h,changed):
    dest=DIR+PAGE if address==DIR else DIR
    table=h[START:START+PAGES]
    nextdir=bytearray(h)
    output={}
    # 只复用连续相同的完整前缀。页号按正序读取，尾部受限最紧的玩法先选空页。
    prefixes={}
    for slot,new in changed.items():
        prefix=prefixes[slot]=[]
        same=True
        for i,v in enumerate(table):
            if v==slot+1:
                nextdir[START+i]=0
                pos=len(prefix)*PAGE
                same=same and new[pos:pos+PAGE]==raw[offset(i):offset(i)+PAGE]
                if same:
                    prefix.append(i)
    free=[i for i,v in enumerate(table) if not v]
    for slot in sorted(changed,key=lambda s:prefixes[s][-1] if prefixes[s] else -1,reverse=True):
        new=changed[slot]
        prefix=prefixes[slot]
        # 尾部已满时可减少复用的页数，改用靠前的空页。绝不回收仍在用的旧页。
        pages=(len(new)+PAGE-1)//PAGE
        while True:
            available=[i for i in free if not prefix or i>prefix[-1]]
            if len(available)>=pages-len(prefix):
                break
            if not prefix:
                raise ValueError('可用尾页不足，未修改备份')
            prefix.pop()
        for i in prefix:
            nextdir[START+i]=slot+1
        for j,i in enumerate(available[:pages-len(prefix)],len(prefix)):
            free.remove(i)
            nextdir[START+i]=slot+1
            output[offset(i)]=new[j*PAGE:(j+1)*PAGE].ljust(PAGE,b'\xff')
        struct.pack_into('<I',nextdir,12+slot*4,len(new))
        struct.pack_into('<I',nextdir,80+slot*4,zlib.crc32(new))
    struct.pack_into('<I',nextdir,8,rev+1)
    struct.pack_into('<I',nextdir,1020,zlib.crc32(nextdir[:1020]))
    if h[:8]==plugcatalog.SHARED:
        struct.pack_into('<I',nextdir,1024,(plugcatalog.sequence(h)+1)&0xffffffff)
        struct.pack_into('<I',nextdir,len(nextdir)-4,zlib.crc32(nextdir[:-4]))
    trial=bytearray(raw)
    blocks={}
    end=0
    for start,page in sorted(output.items()):
        trial[start:start+PAGE]=page
        if start==end:
            blocks[base]+=page
        else:
            base=start
            blocks[base]=page
        end=start+PAGE
    if any(payload(trial,h,i)!=payload(raw,h,i) for i in range(SLOTS)):
        raise ValueError('写入会影响现有活动目录')
    blocks[dest]=bytes(nextdir).ljust(PAGE,b'\xff')
    trial[dest:dest+PAGE]=blocks[dest]
    if directory(trial)!=(rev+1,dest,nextdir):
        raise ValueError('新目录验证失败')
    for i in range(SLOTS):
        if payload(trial,nextdir,i)!=changed.get(i,payload(raw,h,i)):
            raise ValueError('迁移结果不一致')
    return blocks


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--backup',type=Path,required=True)
    parser.add_argument('--packages',type=Path,default=Path(__file__).resolve().parents[2]/'packages/themes')
    parser.add_argument('--out',type=Path,required=True)
    args=parser.parse_args()
    blocks=plan(args.backup.read_bytes(),args.packages)
    args.out.mkdir(parents=True,exist_ok=False)
    for i,(start,b) in enumerate(blocks.items()):
        (args.out/f'{i:02d}-0x{start:06x}.bin').write_bytes(b)
        print(hex(start),len(b),'B')
