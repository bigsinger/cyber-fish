"""构建原生玩法预览。仅在开发机运行，输入是仓库中的源码和图像，不执行 ZIP 内容。"""
import base64
import hashlib
import io
import json
from pathlib import Path
import re
import struct
import subprocess
import zlib

from PIL import Image

IDS = ('aquarium', 'fireworks', 'farm', 'pets', 'grassland', 'space', 'market', 'city', 'faith')
KEYS = ('fish', 'fireworks', 'farm', 'pets', 'grass', 'space', 'market', 'city', 'faith')


def encode(obj):
    return json.dumps(obj, ensure_ascii=False, separators=(',', ':')).encode()


def b64(data):
    return base64.b64encode(data).decode('ascii')


def compile_view(root, temp, env, command, mode):
    # switch 的原始分支来自实屏 worldDraw。仅将模式常量化，保留各分支原有的数值运算。
    include = temp / str(mode)
    include.mkdir()
    source = (root/'src/worlddraw.h').read_text('utf8')
    match = 'int m=data.mode,op=action[m];'
    if source.count(match) != 1:
        raise ValueError('请核对 worldDraw 的玩法分发')
    source = source.replace(match, f'int m={mode},op=action[m];')
    (include/'worlddraw.h').write_bytes(source.encode())
    output = include/'view.wasm'
    subprocess.run([command[0], 'c++', '-I'+str(include), f'-DWORLD_MODE={mode}', *command[2:],
                    str(root/'tools/worldview.cpp'), '-o', str(output)], cwd=temp, env=env, check=True)
    return output.read_bytes()


def index_base(base):
    # 用公共预览的所有连续 14 字节作为查找键。只在构建时查找，网页只需顺序拷贝。
    index = {}
    for i in range(len(base)-13):
        bucket = index.setdefault(base[i:i+14], [])
        if len(bucket) < 64:
            bucket.append(i)
    return index


def delta(base, index, target):
    """小端 16 位长度。高位置一时后接 24 位公共模块偏移，否则紧跟等长原始字节。"""
    out = bytearray()

    def literal(left, right):
        while left < right:
            size = min(right-left, 32767)
            out.extend(struct.pack('<H', size))
            out.extend(target[left:left+size])
            left += size

    i = start = 0
    while i < len(target):
        longest = position = 0
        for ref in index.get(target[i:i+14], ()):
            size = 14
            limit = min(32767, len(base)-ref, len(target)-i)
            while size < limit and base[ref+size] == target[i+size]:
                size += 1
            if size > longest:
                longest, position = size, ref
        if not longest:
            i += 1
            continue
        literal(start, i)
        out.extend(struct.pack('<HHB', longest | 32768, position & 65535, position >> 16))
        i += longest
        start = i
    literal(start, i)
    return bytes(out)


def thumbnail(root, i):
    with Image.open(root/'art/worlds'/f'{i:02d}.webp') as img:
        output = io.BytesIO()
        img.convert('RGB').resize((80, 80), Image.LANCZOS).save(output, 'WEBP', quality=64)
        return 'data:image/webp;base64,'+b64(output.getvalue())


def menus(root):
    proto = root.parent/'docs/prototype'
    space = (proto/'space.js').read_text('utf8')
    stars = re.findall(r"\['([^']+座)','([^']+)',", space)
    charts = json.loads(space.split('const figures=', 1)[1].split(';', 1)[0])
    if len(stars) != 88 or len(charts) != 88:
        raise ValueError('请核对原型星表')
    controls = (proto/'controls.js').read_text('utf8')
    icons = (proto/'icons.js').read_text('utf8')
    # 仅求值开发版原型中的静态声明。用户上传的玩法不参与构建。
    program = """
const split=s=>s.split(' '),F={scenes:[],kinds:[]},shoal={space:{names:[]}};
""" + controls[controls.index('const modes='):controls.index('function pickLimit(')] + '\n' + \
        icons[icons.index('const spark='):icons.index('window.sceneAccents=')] + """
process.stdout.write(JSON.stringify({modes,paths}));
"""
    data = json.loads(subprocess.check_output(['node', '-'], input=program.encode()))
    if tuple(data['modes']) != KEYS:
        raise ValueError('原生玩法顺序改变，请检查预览模块')
    modes = data['modes']
    modes['space'].update(stars=stars, charts=charts, list=[s[0] for s in stars])
    modes['market']['groups'] = {0: '摊位', 6: '游客'}
    modes['pets']['hint'] = modes['pets']['hint'].replace('最多 14 只。', '')
    modes['farm']['hint'] = modes['farm']['hint'].replace('种子袋只影响下一轮播种。', '')
    modes['market']['hint'] = '可分别勾选摊位和游客。'
    modes['city']['hint'] = modes['city']['hint'].replace('该站没有载具时会调入一辆。', '在「布置」中勾选对应载具。')
    modes['fireworks']['tips'] = re.search(r"const tips=(\[.*?\]);", controls)[1].replace("'", '"')
    modes['fireworks']['tips'] = json.loads(modes['fireworks']['tips'])
    short, full = {}, {}
    for i, (key, item) in enumerate(modes.items()):
        for name in ('noun', 'section', 'items', 'style'):
            item.pop(name, None)
        if i == 0:
            short[key] = item
            continue
        short[key] = {k: item.pop(k) for k in ('name', 'desc')}
        item['icons'] = data['paths'][key]
        if len(item['icons']) != 8 or any(not re.fullmatch(r'[MmLlHhVvAaCcSsQqTtZz0-9., +\-]+', path)
                                          for path in item['icons']):
            raise ValueError('请核对互动图标路径 '+key)
        if 'tiles' in item:
            first, *other = item.pop('tiles')
            short[key]['cover'] = thumbnail(root, first)
            item['thumbs'] = [thumbnail(root, k) for k in other]
        if key == 'fireworks':
            # 公共烟花点缀面板也使用这份花型名称。
            short[key]['list'] = item.pop('list')
        full[i] = item
    return short, full


def generate(root: Path, temp: Path, env, command, check):
    short, full = menus(root)
    # VWX1 增量引用已经发布的公共字典中的字节偏移，切勿用当前编译结果覆盖它。
    # worldbase.js 第一条声明是固定输入，第二条是生成的版本目录。不另存第二份 WASM。
    base = base64.b64decode((root/'web/worldbase.js').read_text('utf8').split("'")[1], validate=True)
    if hashlib.sha256(base).hexdigest() != 'e11c1fdad92ad8d19686634cec4c01156c417165b7548d9afe2c6e942c7fd9b4':
        raise ValueError('VWX1 公共字典与已发布的玩法不兼容')
    index = index_base(base)
    # 固定已发布的 3.2 公共 WASM。只有声明新能力的通用场景使用这份增量。
    extra = temp / 'scene'
    extra.mkdir()
    scene = compile_view(root, extra, env, [*command, '-DSCENE_EXTENSIONS=1'], 0)
    patch = delta(base, index, scene)
    scene_view = dict(size=len(scene), wasm=hashlib.sha256(scene).hexdigest(), delta=b64(patch))
    print(f'扩展场景 WASM {len(scene)} B，预览增量 {len(patch)} B')
    public = {'menu': short, 'hash': [None], 'wasm': [hashlib.sha256(base).hexdigest()]}
    files, hashes = {root/'web/scenepatch.js': b'const scenePatch='+encode(scene_view)+b';\n'}, [bytes(32)]
    total = 0
    for i, name in enumerate(IDS[1:], 1):
        target = compile_view(root, temp, env, command, i)
        data = encode(full[i])
        msg = struct.pack('<4sIII', b'VWX1', i, len(data), len(target)) + data + delta(base, index, target)
        payload = zlib.compress(msg, 9)
        path = root.parent/'themes/modules'/name/'view.bin'
        files[path] = payload
        hashes.append(hashlib.sha256(payload).digest())
        public['hash'].append(hashlib.sha256(msg).hexdigest())
        public['wasm'].append(hashlib.sha256(target).hexdigest())
        total += len(payload)
        print(f'{name} WASM {len(target)} B，菜单 {len(data)} B，view.bin {len(payload)} B')
    if total + 8 * 100 >= 300 * 1024:
        raise ValueError('八包预览超出 300 KiB 预算')
    files[root/'web/worldbase.js'] = ("const worldWasm='"+b64(base)+"';\nconst viewCatalog=").encode()+encode(public)+b';\n'
    files[root/'src/viewhash.h'] = ('#pragma once\n// tools/worldview.py --live --modules 生成，按原生玩法编号校验压缩包。\n'
        'static const uint8_t viewHash[9][32]={\n' +
        ''.join('    {'+','.join(str(b) for b in row)+'},\n' for row in hashes) + '};\n').encode()
    for path, data in files.items():
        if check:
            if not path.is_file() or path.read_bytes() != data:
                raise ValueError(f'{path.name} 与源码不同步，请重新生成 --live --modules')
        else:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
    print(f'公共 WASM {len(base)} B，八包预览合计 {total} B')
