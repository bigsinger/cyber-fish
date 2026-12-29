"""离线为已安装的 CBP2 玩法规划增量页和新目录。只读本地备份，不开串口。

仅迁移官方旧包。保留现有槽、目录标记、上传的图片、回滚副本和其他包。
旧目录的所有数据页都保持原样。写新目录前，先写并核对新数据页。
"""
import argparse
from io import BytesIO
from pathlib import Path
import struct
import zipfile
import zlib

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
    valid=[]
    for pos in (DIR,DIR+PAGE):
        h=raw[pos:pos+1024]
        if h[:8]!=b'CBP2\x02\0\0\0' or u32(h,1020)!=zlib.crc32(h[:1020]):
            continue
        table=h[START:START+PAGES]
        if max(table)>19 or any(table.count(i+1)!=(u32(h,12+i*4)+PAGE-1)//PAGE for i in range(SLOTS)):
            raise ValueError('目录页数不符')
        valid.append((u32(h,8),pos,h))
    if not valid or max(valid)[0]>=0xffffffff or (len(valid)==2 and abs(valid[0][0]-valid[1][0])>0x7fffffff):
        raise ValueError('未找到明确的 CBP2 活动目录')
    return max(valid)


def payload(raw,h,slot):
    parts=[raw[offset(i):offset(i)+PAGE] for i,v in enumerate(h[START:START+PAGES]) if v==slot+1]
    b=b''.join(parts)[:u32(h,12+slot*4)]
    if zlib.crc32(b)!=u32(h,80+slot*4):
        raise ValueError('旧包校验失败')
    return b


def plan(raw,packages):
    rev,address,h=directory(raw)
    dest=DIR+PAGE if address==DIR else DIR
    table=h[START:START+PAGES]
    nextdir=bytearray(h)
    output={}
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
        # 只复用连续相同的完整前缀。页号按正序读取，所有新页都在该前缀之后。
        last=-1
        for i,v in enumerate(table):
            if v==slot+1:
                nextdir[START+i]=0
        pos=0
        for i,v in enumerate(table):
            if v!=slot+1:
                continue
            if new[pos:pos+PAGE]!=raw[offset(i):offset(i)+PAGE]:
                break
            nextdir[START+i]=slot+1
            pos+=PAGE
            last=i
        for i in range(last+1,PAGES):
            if pos>=len(new):
                break
            if table[i] or nextdir[START+i]:
                continue
            nextdir[START+i]=slot+1
            output[offset(i)]=new[pos:pos+PAGE].ljust(PAGE,b'\xff')
            pos+=PAGE
        if pos<len(new):
            raise ValueError('可用尾页不足，未修改备份')
        struct.pack_into('<I',nextdir,12+slot*4,len(new))
        struct.pack_into('<I',nextdir,80+slot*4,zlib.crc32(new))
        changed[slot]=new
    if not changed:
        raise ValueError('没有需要迁移的玩法')
    struct.pack_into('<I',nextdir,8,rev+1)
    struct.pack_into('<I',nextdir,1020,zlib.crc32(nextdir[:1020]))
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
