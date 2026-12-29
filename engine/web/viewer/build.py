"""在独立构建副本内编译浏览器渲染器。大图集由板端按需发送，避免重复占用闪存。"""
import gzip
import zopfli.gzip
import hashlib
from pathlib import Path
import re
import shutil
import struct

here = Path(__file__).resolve().parent
root = here.parents[1]
src = root / 'src'
if not (root / '.cyber-fish-work').exists():
    raise SystemExit('请通过 tools/build_bank.py 在仓库外构建。')
target = root / 'viewer'
target.mkdir(exist_ok=True)
if target.resolve() != target:
    raise SystemExit('预览器工作目录不可为链接。')


def write(path, text):
    path.write_bytes(text.encode('utf-8'))


# 共享声明按 4 字节边界排列，图集的数量和长度来自本次构建的源文件。
members, parts = [], []
raw = bytearray()
declarations, binds = [], []
formats = {'uint32_t':'I', 'uint16_t':'H', 'uint8_t':'B', 'int8_t':'b', 'Span':'HBB'}

def replace_array(m):
    typ, name, values = m.groups()
    numbers = [int(v,0) for v in re.findall(r'-?(?:0x[\dA-Fa-f]+|\d+)', values)]
    fmt = formats[typ]
    total = len(numbers)//len(fmt)
    raw.extend(bytes(-len(raw)%4))
    offset = len(raw)
    raw.extend(struct.pack('<'+fmt*total,*numbers))
    if not total:
        raise ValueError(name)
    key = namespace + '_' + name
    members.append(f'alignas(4) {typ} {key}[{total}];')
    ref = namespace + '::' + name
    if namespace != 'aquatic':
        declarations.append(f'static const {typ} *{name};')
        binds.append(f'{ref}=reinterpret_cast<const petatlas::{typ}*>(data+{offset});' if typ=='Span' else
                     f'{ref}=reinterpret_cast<const {typ}*>(data+{offset});')
    else:
        binds.append(f'const auto *{name}=reinterpret_cast<const uint32_t*>(data+{offset});')
    parts.append('{'+f'{ref},sizeof({ref})'+'},')
    return f'static auto &{name}=bundle.{key};'


for f in src.glob('*.h'):
    if f.name not in ('packedart.h','spriteparts.h','reefdata.h','viewerdata.h','petdata.h','fishdata.h','meadowdata.h','webdata.h'):
        shutil.copyfile(f, target / f.name)
local = (src / 'petdata.h').exists()
for name, namespace, count in [('fishdata.h','aquatic',14),('petdata.h','petatlas',8),('reefdata.h','shoal',2)]:
    if name == 'petdata.h' and not local:
        continue
    text = (src / name).read_text('utf8')
    declarations.append('namespace '+namespace+' {')
    type_name = 'Sprite' if namespace=='aquatic' else 'Span'
    if namespace!='shoal':
        declarations.append(re.search('struct '+type_name+r' \{[^}]+\};', text)[0])
    text, n = re.subn(r'static constexpr ((?:u?int\d+_t|Span)) (\w+)\[\]\s*=\s*\{(.*?)\};', replace_array, text, flags=re.S)
    assert n == count, (name, n)
    if local and namespace == 'petatlas':
        text = re.sub(r'struct Span \{[^}]+\};', 'using Span = ::Span;', text)
    if namespace=='aquatic':
        # 确定上电后才可用的 PSRAM 指针。宽高和索引沿用源图集。
        views = re.findall(r'static constexpr Sprite (\w+)\[\]=\{(.*?)\};',text)
        assert len(views)==3
        for view, entries in views:
            items = re.findall(r'\{[^}]+\}',entries)
            assert len(items)==5
            declarations.append(f'static Sprite {view}[5];')
            binds.extend(f'aquatic::{view}[{i}]={v};' for i,v in enumerate(items))
    declarations.append('}')
    write(target / name, text)
raw.extend(bytes(-len(raw)%4))
archive = zopfli.gzip.compress(bytes(raw),numiterations=8)
assert archive[3]==0 and gzip.decompress(archive)==raw
(target/'sprites.gz').write_bytes(archive)
print(f'图集 {len(raw)} B，压缩 {len(archive)} B',flush=True)
write(src/'packedart.h','#pragma once\n#include <stdint.h>\n'+'\n'.join(declarations)+
      '\nnamespace packedArt {\ninline void bind(const uint8_t *data){\n'+'\n'.join(binds)+
      '\n}\nconstexpr unsigned rawSize='+str(len(raw))+';\nstatic const uint8_t gzip[]={\n'+
      ''.join(','.join(map(str,archive[i:i+64]))+',\n' for i in range(0,len(archive),64))+'};\n}\n')
write(target / 'bundle.h', '#include <stdint.h>\nstruct Span {uint16_t start; uint8_t left,count;};\nstruct Bundle {\n'+
      '\n'.join(members)+'\n};\nstatic Bundle bundle;\n')
write(src / 'spriteparts.h', '#pragma once\nnamespace live {\nstruct Part {const void *data; unsigned size;};\n'
      'static const Part parts[]={\n'+'\n'.join(parts)+'\n};\n}\n')
# 浏览器直接加载当前底图，无需将 29 个场景编入模块。
write(target / 'meadowdata.h', '#include "scenestorage.h"\nnamespace meadow{static const uint16_t *backdrop;}\n'
      'namespace habitat{static const Plate *plates;}\n')
from compile_wasm import compile_viewer
# 与实机和玩法预览共用纵向拖动边界，避免把装饰贴边时抖出画布。
table=(src/'boxgame.h').read_text('utf8').split('constexpr PropBounds propBounds[]=',1)[1].split(';',1)[0]
heights=re.findall(r'\{\s*\d+\s*,\s*(\d+)\s*\}', table)
# 30、31 为用户图像，由实屏路径提供像素，WASM 只绘制内置动态点缀。
if len(heights)!=44 or heights[30:32]!=["32","32"]:
    raise ValueError('请核对动态点缀的纵向边界')
data,compressed=compile_viewer(here, root, target, ['-DFISH_VIEWER=1','-DWORLD_PROP_HEIGHTS='+','.join(heights[9:])])
if '"externalFish":true' in (here.parent/'index.html').read_text('utf8'):
    from fishui import bind_viewer
    bind_viewer(target/'fish-ui.json', data)
# 版本只由静态资源决定，实时数据、用户内容和访问码不进入缓存键。
version=hashlib.sha256(data+archive+(root/'art/themes.bin').read_bytes()+
                      (src/'meadowdata.h').read_bytes()+
                      b''.join((root/'web'/f).read_bytes() for f in ('meadow.png','garden.png','abyss.png','lagoon.png','ocean.png'))+
                      b''.join(p.read_bytes() for p in sorted((root/'web/themes').glob('r*.webp')))).hexdigest()[:16]
write(src / 'viewerdata.h', '#pragma once\nnamespace live {\nstatic constexpr char build[]="'+version+'";\nstatic const uint8_t module[]={\n'+
      ''.join(','.join(map(str,compressed[i:i+64]))+',\n' for i in range(0,len(compressed),64))+'};\n}\n')
