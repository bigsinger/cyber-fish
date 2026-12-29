"""构建小智 S3 的九个独立玩法。仅对本地源码的构建结果签名，不接收外部 ELF。"""
from pathlib import Path
import argparse
import hashlib
import gzip
import json
import zlib
import struct
import subprocess
import tempfile
import sys

ROOT = Path(__file__).resolve().parents[1]
MODES = ('aquarium','fireworks','farm','pets','grassland','space','market','city','faith')
OUT = ROOT.parent/'themes/modules'
MAGIC = b'CBM1'
ABI = 1
TEXT, DATA = 0x41000000, 0x3d000000


def compile_mode(i, compiler, tmp):
    from elftools.elf.elffile import ELFFile
    path = tmp / f'{MODES[i]}.elf'
    cmd = [compiler, '-std=gnu++14', '-Os', '-Werror=array-bounds', '-fno-threadsafe-statics', '-mtext-section-literals',
           '-mlongcalls','-fno-exceptions','-fno-rtti','-ffunction-sections','-fdata-sections',
           '-fno-jump-tables','-fno-tree-switch-conversion','-nostdlib','-fno-builtin-memcpy',
           '-fno-builtin-memset','-Isrc',f'-DPLAY_ID={i}',
           '-Wl,--gc-sections,--emit-relocs,-Tmodules/module.ld','modules/play.cpp' if i else 'modules/fish.cpp',
           '-lgcc','-o',str(path)]
    subprocess.run(cmd, cwd=ROOT, check=True)
    with path.open('rb') as f:
        elf = ELFFile(f)
        section = elf.get_section_by_name
        text = section('.text').data()
        data = section('.data').data() if section('.data') else b''
        bss = section('.bss')
        total = bss['sh_addr'] + bss['sh_size'] - DATA
        entry = elf.header.e_entry - TEXT
        if not (0 <= entry < len(text) <= (24576 if i else 49152) and len(data) <= total <= 8192 and
                (len(text)|len(data)|entry) % 4 == 0):
            raise ValueError('模块超过当前 ABI 预算')
        if any(s['sh_flags'] & 2 and s.data_size and s.name not in ('.text','.data','.bss')
               for s in elf.iter_sections()) or section('.rela.data'):
            raise ValueError('未知节或不支持的数据重定位')
        # 只接受编译器生成的段内相对调用和指向本模块数据区的字面量。
        offsets = []
        for r in section('.rela.text').iter_relocations():
            if r['r_info_type'] in (0,20):
                continue
            pos = r['r_offset']-TEXT
            if (r['r_info_type']!=1 or pos%4 or not 0<=pos<=len(text)-4 or
                    not DATA<=struct.unpack_from('<I',text,pos)[0]<DATA+total):
                raise ValueError('模块依赖不在 ABI 之内')
            offsets.append(pos)
        if len(set(offsets))!=len(offsets) or not 0<len(offsets)<=(256 if i else 1024):
            raise ValueError('重定位表无效')
        content=text+data+struct.pack('<%dI'%len(offsets),*sorted(offsets))
        # 锁定 DEFLATE 块格式，输出由固定工具链构建并在设备端验签。
        body=zlib.compress(content,9)
        if len(body)>(34000 if i else 57344):raise ValueError('压缩后的模块超限')
        header=struct.pack('<4sHHIIIIII',MAGIC,ABI,i,entry,len(text),len(data),total,len(offsets),len(body))
        return header+body


def verify(raw, mode, public_key):
    from cryptography.hazmat.primitives import hashes
    from cryptography.hazmat.primitives.asymmetric import ec
    if raw[:8]!=struct.pack('<4sHH',MAGIC,ABI,mode) or not 1<=raw[-1]<=72 or any(raw[-73+raw[-1]:-1]):
        raise ValueError('签名格式或目标不符')
    public_key.verify(raw[-73:-73+raw[-1]],raw[:-73],ec.ECDSA(hashes.SHA256()))


def array(data):
    return '{'+','.join(str(b) for b in data)+'}'


def build(args):
    from cryptography.hazmat.primitives import serialization as ser, hashes
    from cryptography.hazmat.primitives.asymmetric import ec
    public=ROOT/'modules/publisher.der'
    if args.init:
        if not args.key or args.key.exists() or public.exists() or args.check:
            raise ValueError('初始化只用于独立发行者，已有密钥或公钥时禁止覆盖')
        key=ec.generate_private_key(ec.SECP256R1())
        args.key.parent.mkdir(parents=True,exist_ok=True)
        with args.key.open('xb') as f:
            f.write(key.private_bytes(ser.Encoding.PEM,ser.PrivateFormat.PKCS8,ser.NoEncryption()))
        public.write_bytes(key.public_key().public_bytes(ser.Encoding.DER,ser.PublicFormat.SubjectPublicKeyInfo))
    pub=ser.load_der_public_key(public.read_bytes())
    if not args.check:
        key=ser.load_pem_private_key(args.key.read_bytes(),password=None)
        if key.public_key()!=pub:
            raise ValueError('签名密钥与构建信任根不匹配')
    digests=[]
    updates={}
    with tempfile.TemporaryDirectory() as folder:
        for i,name in enumerate(MODES):
            path=OUT/name/'play.bin'
            catalog=json.loads((ROOT/'web/worldbase.js').read_text('utf8').split('const viewCatalog=',1)[1].rstrip().rstrip(';'))
            view=(path.parent/'view.bin').read_bytes()
            if i:
                body=hashlib.sha256(zlib.decompress(view)).digest()
                if body.hex()!=catalog['hash'][i]:
                    raise ValueError('预览输入与模块目录不一致')
                proof=hashlib.sha256(view).digest()+body+bytes.fromhex(catalog['wasm'][i])
            else:
                ui=(path.parent/'fish-ui.json').read_bytes()
                wasm=gzip.decompress(view)
                if not wasm.startswith(b'\0asm') or hashlib.sha256(wasm).hexdigest().encode() not in ui:
                    raise ValueError('鱼缸预览界面与绘图程序不匹配')
                proof=hashlib.sha256(view).digest()+hashlib.sha256(ui).digest()+hashlib.sha256(wasm).digest()
            payload=compile_mode(i,args.cxx,Path(folder))+proof
            if args.check:
                raw=path.read_bytes()
                if payload!=raw[:-73]:
                    raise ValueError(name+' 的源代码与模块不一致')
            else:
                signature=key.sign(payload,ec.ECDSA(hashes.SHA256(),deterministic_signing=True))
                raw=payload+signature.ljust(72,b'\0')+bytes([len(signature)])
                updates[path]=raw
            verify(raw,i,pub)
            digests.append(hashlib.sha256(raw).digest())
            print(name,len(raw),'B')
    header=('#pragma once\n// 仅包含公开验签材料和官方已验证模块摘要。\n'
            'static const uint8_t publisher[]='+array(public.read_bytes())+';\n'
            'static const uint8_t approved[9][32]={\n'+',\n'.join(array(h) for h in digests)+'};\n')
    dest=ROOT/'src/playhash.h'
    if args.check:
        if dest.read_bytes()!=header.encode():
            raise ValueError('请更新验签头')
        return
    for target,blob in updates.items():
        target.parent.mkdir(parents=True,exist_ok=True)
        target.write_bytes(blob)
    dest.write_bytes(header.encode())


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--cxx',default='xtensa-esp32s3-elf-g++')
    p.add_argument('--key',type=Path,help='仓库外的发行者私钥')
    p.add_argument('--init',action='store_true')
    p.add_argument('--check',action='store_true')
    a=p.parse_args()
    if not a.check and (not a.key or ROOT.parent in a.key.resolve().parents):
        p.error('请指定仓库外的签名密钥，或使用 --check 离线校验')
    build(a)
