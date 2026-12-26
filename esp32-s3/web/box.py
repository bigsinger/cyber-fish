"""只在 S3 的独立打包副本内组合实机控制台。沿用原有认证、鱼缸、组件和联网逻辑。"""
from pathlib import Path
import json
import re

here = Path(__file__).resolve().parent
proto = here.parent / 'docs' / 'prototype'


def between(text, a, b):
    start = text.index(a)
    return text[start:text.index(b, start + len(a))]


def enhance(html):
    def change(a, b):
        nonlocal html
        if html.count(a) != 1:
            raise ValueError('S3 控制台模板有变化，请检查 ' + a[:60])
        html = html.replace(a, b)

    # 复用原型的结构、标题、图标和样式。不引入模拟数据、机型切换或本地存档。
    page = (proto / 'index.html').read_text('utf-8')
    for a, b in (('<header>', '<main>'), ('<nav id="nav"', '</nav>'),
                 ('<section id="layout"', '<section id="components"'),
                 ('<section id="interact"', '<section id="settings"')):
        change(between(html, a, b), between(page, a, b))
    decor = '<div id="noteBox">'
    change(decor, between(page, '<div id="decor">', decor) + decor)
    change('本地原型', '连接中')
    change('玩法帮助与机型预览', '玩法帮助、帧率与资源')
    change('<section id="components" hidden>', '<section id="components" hidden><div class="shared">组件和留言在所有玩法中同步显示</div>')
    change('<section id="settings" hidden>', '<section id="settings" hidden><div class="shared">网络与访问码由所有玩法共用</div>')
    change('<title>浅湾 · 赛博鱼缸</title>', '<title>赛博盒子 · 控制台</title>')
    html = html.replace('浅湾', '赛博盒子').replace('直连鱼缸', '直连设备').replace('鱼缸屏幕', '设备屏幕')
    for word in ['输入鱼缸访问码', '进入鱼缸', '鱼缸联网后', '控制鱼缸', '鱼缸正在连接', '都能访问鱼缸', '鱼缸热点', '鱼缸保存的家庭网络', '等待鱼缸连接', '等待鱼缸数据']:
        html = html.replace(word, word.replace('鱼缸', '盒子'))
    change('放大鱼缸，点画面喂食', '放大预览')
    change(between(html, '<p>轻点鱼缸喂食', '</dialog>'), """<p id="gameHint"></p>
<section id="memory" hidden><b>设备资源</b>
<div><span>程序分区</span><strong id="slotLeft"></strong></div>
<div><span>片内可用堆</span><strong id="sramLeft"></strong></div>
<div><span>可用 PSRAM</span><strong id="psramLeft"></strong></div>
<small>最低值为本次启动以来的可用空间低点</small></section>
<p>点顶部玩法名称切换。点画面互动，右下角可截图或放大。设置自动保存，请等 3 秒再断电。</p>
<p>在「全局」开启自动切换主题，依次体验各玩法。关闭后可分别设置换景和换画风。点缀、烟花效果和节日背景在「组件」中设置，所有玩法共用。点选烟花花型即可燃放，可多选。点「放一朵」立即试放，清空后停止。</p>
<p>在「组件」勾选提示类型，点名称查看、试播或批量编辑。开启「跟随当前玩法」，玩法提示语会随玩法切换，已选通用类型一起参与轮播。要定时播放，请打开「温馨提示」右侧的独立开关。</p>""")
    css = (proto / 'prototype.css').read_text('utf8')
    css = '\n'.join(row for row in css.splitlines() if not row.startswith((
        '#noteList', '#status:before', '#categories button', '#settings .address', '#helpBox #profileHint')))
    change('</style>', css + '\n' + (here / 'box.css').read_text('utf8') + '\n</style>')

    change("['pets','layout','components','interact','settings']", "['pets','layout','interact','components','global','settings']")
    if (here.parent / '.cyber-fish-work').read_text().strip().endswith('-xiaozhi-154'):
        change('<h3>左右镜像</h3>', '<h3>仅翻转场景</h3>')
        change('aria-label="左右镜像"', 'aria-label="仅翻转场景"')
        change("['mirror',s.mirror]", "['mirror',s.mirror],['reflect',s.reflect]")
        change('<small>调节画面明暗，背光保持常亮。</small>', """<small>调节画面明暗，背光保持常亮。</small>
<div class="row div"><h3>分光镜整屏校正</h3><button class="wSwitch" id="reflect" role="switch" aria-label="分光镜整屏校正" aria-checked="false" data-flip="reflect"></button></div>
<small>看镜中反射时开启，直视屏幕时关闭。画面和文字一起校正，网页预览保持原方向。</small>
<h3 class="div">分光镜增亮</h3>
<div class="grid four" id="prism" role="group" aria-label="分光镜增亮" style="margin:10px 0">
</div><small>只提亮实屏的暗部和中间色，预览与截图保留原色。</small>""")
        change("for(let i=0;i<4;i++)makeButton('angles',",
               "['关闭','柔和','明亮','强效'].forEach((label,i)=>makeButton('prism',label,()=>command('prism',i)));\n"
               "for(let i=0;i<4;i++)makeButton('angles',")
        change(" if(!dragging){$('bright').value=s.brightness;",
               " all('#prism button').forEach((b,i)=>choose(b,i===s.prism));\n"
               " if(!dragging){$('bright').value=s.brightness;")
    change("let S,tab='components'", "let S,tab='pets'")
    change('End:4,ArrowLeft:(i+4)%5,ArrowRight:(i+1)%5',
           'End:tabs.length-1,ArrowLeft:(i+tabs.length-1)%tabs.length,ArrowRight:(i+1)%tabs.length')
    change('if(modelChanged)catalog();', 'box.enter(s,modelChanged);')
    change("$('care').textContent=s.oxygen", "if(!s.game.mode)$('care').textContent=s.oxygen")
    change(" $('tcount').textContent='缸中宠物 ", " if(!s.game.mode){\n $('tcount').textContent='缸中宠物 ")
    change(" all('#angles button')", " }\n all('#angles button')")
    change(' watchPreview(changed);', ' box.paint(s);\n watchPreview(changed);')
    change(' noteLocks();\n if(!S||busy||!online)return;', ' noteLocks();\n if(!S||busy||!online){box.locks();return}')
    change(" $('disconnect').disabled=S.scan===1;", " $('disconnect').disabled=S.scan===1;\n box.locks();")
    change(" $('cinema').close();$('helpBox').close();", " box.hide();$('cinema').close();$('helpBox').close();")
    change("s.setup?'已连接 · 热点':'已连接 · 局域网'", "s.setup?'直连热点':'局域网'")
    # 仅 S3 支持随玩法选取提示语，手动勾选与实际播放列表由设备分别返回。
    heading = '<div class="row"><h3>播放内容</h3>'
    change(heading, between(page, '<div class="row" id="noteFollowRow">', heading) + heading)
    change("['noteAuto','noteDir'", "['noteFollow','noteAuto','noteDir'")
    change("check.onchange=()=>selectNotes(S.notes.mask^(1<<f));", "check.onchange=()=>box.chooseNote(f);")
    change(" $('noteAuto').setAttribute", " box.followNotes(n);\n $('noteAuto').setAttribute")
    change("el.checked=!!(n.mask&", "el.checked=!!(n.effective&")
    change('library.names.length>=12', 'library.names.length>=18')
    change('hidden=fresh||f<6', 'hidden=fresh||!f||!!d.lib.defaults[f]?.length')
    change("!s.automatic?'自动事件已关':", '')
    change('library=data;showGroups();paintNotes(S);noteLocks();',
           'library=data;showGroups();box.markNotes();paintNotes(S);noteLocks();')

    # 常规鱼缸继续使用位姿 + WebAssembly，其余画面跟随实屏，切换时作废旧请求。
    change(" const live=S.live===1&&typeof WebAssembly==='object';",
           " const live=!box.direct()&&S.live===1&&typeof WebAssembly==='object';")
    change('const key=JSON.stringify([S.build,!!S.locked,live,S.c3,S.esp8266]);',
           """const key=JSON.stringify([S.build,!!S.locked,S.c3,S.esp8266]);
 if(stream&&stream.live!==live)stopPreview();""")
    change("  $('shot').textContent='正在同步鱼群';", "  $('shot').textContent=live?'正在同步鱼群':'正在同步实屏';")
    change("  display(image);rates();s.ready=true;\n  $('shot').textContent='实屏同步 · 点画面喂食';",
           """  display(image);box.report(s);s.ready=true;
  $('shot').textContent='实屏同步 · '+frame.title;""")
    change('s.live?520:S.esp8266?480:240', 's.live?520:box.direct()?36:240')
    change('Math.max(10,delay-(performance.now()-start))',
           'Math.max(!s.live&&box.direct()?0:10,delay-(performance.now()-start))')
    change("$('frame').onclick=e=>{",
           "$('frame').onclick=e=>{\n if(box.tap(e))return;")
    change("a.download='cyber-fish-'", "a.download='赛博盒子-'")
    change(between(html, " const data=await binary(s,'/screen'", " if(save){"),
           """ const data=!save&&box.direct()&&typeof boxFrame==='function'?await boxFrame(s):
   new Uint16Array((await binary(s,'/screen',5500)).buffer);
 const image=convert(data,240,s);
""")

    source = (proto / 'controls.js').read_text('utf8')
    data = between(source, 'const modes={', 'const holidays=')
    data = data.replace('F.scenes', '[]').replace('F.kinds', 'kinds').replace('shoal.space.names', 'stars.map(a=>a[0])')
    space = (proto / 'space.js').read_text('utf8')
    stars = re.findall(r"\['([^']+座)','([^']+)',", space)
    charts = json.loads(between(space, 'const figures=', ';').split('=', 1)[1])
    if len(stars) != 88 or len(charts) != 88:
        raise ValueError('请核对 88 个星座的名称和连线')
    script = (here / 'box.js').read_text('utf8').replace(
        '/* PLAYLIST */', 'const stars=' + json.dumps(stars, ensure_ascii=False)
        + ',charts=' + json.dumps(charts, separators=(',', ':')) + ';\n' + data)
    icons = (proto / 'icons.js').read_text('utf8')
    change('\nrefresh();\n</script>', '\n' + icons + '\n' + script + '\nrefresh();\n</script>')
    return html
