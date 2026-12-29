"""从本地控制台模板导出鱼缸包的数据。只传数值、文字和图标几何，不下发 JS 或 HTML。"""
import argparse
import ast
import hashlib
import json
from pathlib import Path
import re
import xml.etree.ElementTree as ET

WEB = Path(__file__).resolve().parents[1]
ARRAYS = ('kinds', 'colors', 'names', 'looks', 'meets', 'spectra', 'inks', 'extras', 'captions')


def catalog():
    src = (WEB / 'worldbase.js').read_text('utf8')
    return json.loads(src.split('const viewCatalog=', 1)[1].strip().rstrip(';'))


def compact(data):
    return json.dumps(data, ensure_ascii=False, separators=(',', ':'))


def icon(svg):
    """仅保留固定种类的图形，不复制任意 SVG 标签及属性。"""
    node = ET.fromstring(svg)
    result = [int(node.attrib['viewBox'].split()[-1])]
    for item in node.iter():
        if item.tag == 'path':
            result.append([item.attrib['d'], int(item.get('stroke-width', '0'))])
        elif item.tag == 'circle':
            result.append([float(item.attrib[k]) for k in ('cx', 'cy', 'r')] +
                          [int(item in node.findall('g/circle'))])
        elif item.tag not in ('svg', 'g'):
            raise ValueError('鱼缸图标只支持路径与圆')
    return result


def write_controls(raw, target, wasm=None):
    item = catalog()['menu']['fish']
    ui = {key: item[key] for key in ('act', 'extra', 'hint')}
    for field in ARRAYS:
        literal = re.search(r'\b'+field+r'=(\[[^\n\]]*\])', raw)[1]
        ui[field] = ast.literal_eval(literal)
    ui['names'].append('赛博之夜')
    ui['captions'] = [s.replace('在组件中开启时间', '在全局中开启时间') for s in ui['captions']]
    ui['groups'] = ['像素背景', '仿真背景', '字符背景', '星露谷背景', '生态鱼缸', '深海探照', '珊瑚表盘']
    ui['activity'] = ['正在喂食', '受惊游开', '鲸鱼来访', '鱼群游过', '未选元素']
    ui['automatic'] = '随机喂食、钓鱼和鱼群来访'
    ui['tip'] = '点卡片选择鱼种，点等级可查看详情、改名和互动。'
    ui['catch'] = '先放入一条可咬钩的鱼，例如金龙鱼、海里的鱼或小丑鱼'
    page = (WEB.parent / 'docs/prototype/index.html').read_text('utf8')
    actions = page.split('<div class="grid four actions">', 1)[1].split('<button class="wSwitch" id="air"', 1)[0]
    ui['icons'] = [icon(s) for s in re.findall(r'<svg .*?</svg>', actions)]
    if len(ui['icons']) != 9:
        raise ValueError('请核对鱼缸八个互动图标和开关图标')
    packet = {'api': 1, 'ui': ui}
    if wasm is not None:
        packet['viewer'] = hashlib.sha256(wasm).hexdigest()
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_bytes(compact(packet).encode())


def bind_viewer(target, wasm):
    """模块在网页之后编译。导出包时由外层签名同时覆盖 JSON 和压缩模块。"""
    packet = json.loads(target.read_text('utf8'))
    packet['viewer'] = hashlib.sha256(wasm).hexdigest()
    target.write_bytes(compact(packet).encode())


def short_catalog():
    data = catalog()
    data['externalFish'] = True
    data['menu']['fish'] = {k: data['menu']['fish'][k] for k in ('name', 'desc')}
    return 'const viewCatalog=' + compact(data) + ';\n'


def detach(html):
    """仅修改 S3 模块版页面。非模块版和小屏控制台仍使用原来的内联目录。"""
    def edit(pattern, replacement, n=1):
        nonlocal html
        html, count = re.subn(pattern, replacement, html)
        if count != n:
            raise ValueError('鱼缸控制台模板有变化：'+pattern[:72])

    for field in ARRAYS:
        edit(r'\b'+field+r'=\[[^\n\]]*\]', field+'=[]')
    edit(r'const traits=.*\n', '')
    edit(r'n===3\?\'赛博之夜\':names', 'names')
    edit(r'const labels=\[\'像素背景\'.*\];', 'const labels=aquariumUI.current.groups;')
    edit(r" reason\[3\]=base\?.*\n if\(!c3\)reason\[3\]=.*\n",
         " if(S.game.mode||!nativeViews.ready(0))return;\n reason[3]=aquariumUI.current.catch;\n")
    edit(r'先勾选金鱼、孔雀鱼、灯鱼、斗鱼、神仙鱼、魔鬼鱼、鲨鱼或小丑鱼', '请先选择可互动的元素')
    edit(r"('随机喂食、钓鱼和鱼群来访')", "''")
    edit(r"'点卡片选择鱼种，点等级可查看详情、改名和互动。'", "aquariumUI.current.tip")
    edit(r'(\<button (?:id="\w+" )?data-op="\w+"(?: id="\w+")?\>)<svg .*?</svg>[^<]+</button>',
         r'\1</button>', 8)
    edit(r'<h3><svg [^>\n]+>.*?</svg>打氧</h3><button class="wSwitch" id="air"',
         '<h3></h3><button class="wSwitch" id="air"')
    edit(r'aria-label="打氧"', 'aria-label="互动开关"')
    edit(r'\<b\>赛博鱼缸\</b\>', '<b>选择玩法</b>')
    edit(r" const variant=s\.c3\?.*?\n", """ if(!s.game.mode&&nativeViews.ready(0)){
 const variant=aquariumUI.query();
""")
    edit(r" \$\('activity'\)\.textContent=s\.activity===1\?.*\n",
         """ const text=aquariumUI.current.activity;
 $('activity').textContent=s.activity===1?text[0]:s.shake?text[1]:s.whale?text[2]:s.meeting?meets[s.meeting]:s.visiting?text[3]:s.tank.length?'':text[4];
 }
""")
    edit(r" if\(!s.game.mode\)\{\n if\(\$\('sheet'\)", " if(!s.game.mode&&nativeViews.ready(0)){\n if($('sheet')")
    edit(r'else pic.src=urlOf\(scene\);', 'else pic.src=urlOf(scene)+aquariumUI.query();')
    edit(r"pic\.style\.backgroundImage='url\(/pets'\+i\+'\.webp\)'",
         "pic.style.backgroundImage='url(/pets'+i+'.webp'+aquariumUI.query()+')'")
    edit(r" const cached=resource&&assets\.version;", """ if(resource&&!S.game.mode&&!path.startsWith('/world.wasm')){
  path+=(path.includes('?')?'&':'?')+aquariumUI.query().slice(1);
 }
 const cached=resource&&assets.version;""")
    edit(r" const wasm=await binary\(s,'/viewer',5500,true\);",
         """ const wasm=await binary(s,'/viewer',5500,true);
 await nativeViews.verifyViewer(wasm);
 if(s!==stream)throw Error();""")
    return html


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--work', type=Path, required=True, help='已生成 viewer/viewer.wasm 的构建目录')
    args = cli.parse_args()
    viewer = args.work / 'viewer'
    target = viewer / 'fish-ui.json'
    write_controls((WEB / 'index.html').read_text('utf8'), target, (viewer / 'viewer.wasm').read_bytes())
    print(target, target.stat().st_size, 'B')
