"""只在 S3 的独立打包副本内组合实机控制台。沿用原有认证、鱼缸和联网逻辑。"""
from pathlib import Path
import hashlib
import json
import re

here = Path(__file__).resolve().parent
proto = here.parent / 'docs' / 'prototype'


def between(text, a, b):
    start = text.index(a)
    return text[start:text.index(b, start + len(a))]


def legacy_catalog(source):
    """非分包固件保留原来的完整预览。只读取仓库里的原型，不依赖模块接口。"""
    data = between(source, 'const modes=', 'function pickLimit(')
    data = data.replace('F.scenes', '[]').replace('F.kinds', '[]').replace('shoal.space.names', 'stars.map(a=>a[0])')
    data = data.replace('最多 14 只。','').replace('种子袋只影响下一轮播种。','')
    data = data.replace('选 1 到 3 个摊位，可任意投放或撤回游客。先取消一摊即可换商品。','可分别勾选摊位和游客。')
    data = data.replace('摊位 · 任选 1 至 3 种','摊位').replace('游客 · 可多选或清空','游客')
    data = data.replace('该站没有载具时会调入一辆。','在「布置」中勾选对应载具。')
    space = (proto/'space.js').read_text('utf8')
    stars = re.findall(r"\['([^']+座)','([^']+)',", space)
    charts = json.loads(between(space, 'const figures=', ';').split('=', 1)[1])
    tips = between(source, 'const tips=', ';').split('=', 1)[1]
    return """const viewCatalog=(()=>{
 const split=s=>s.split(' ');
""" + (here/'worldtiles.js').read_text('utf8') + 'const stars=' + json.dumps(stars,ensure_ascii=False) + ';' + data + """
 modes.fireworks.tips=""" + tips + """;
 modes.space.stars=stars;modes.space.charts=""" + json.dumps(charts,separators=(',',':')) + """;
 for(const [key,m] of Object.entries(modes)){
  m.icons=window.modeIcons[key];
  if(m.tiles){m.cover=worldTiles[m.tiles[0]];m.thumbs=m.tiles.slice(1).map(i=>worldTiles[i])}
 }
 return {menu:modes}
})();
const nativeViews={ready:()=>true,select:()=>true,cancel(){},modeOf:()=>0,
 instance:async(n,bytes)=>(await WebAssembly.instantiate(bytes,{})).instance};"""


def enhance(html, modules=True):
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
    # S3 将全部可选元素并入布置页。保留选中鱼种的名称、等级和单独互动。
    change(between(html, '<button id="tab-pets"', '<button id="tab-layout"'), '')
    change(between(html, '<section id="pets"', '<section id="layout"'), '')
    change('<section id="layout" hidden><div class="panel">', '<section id="layout" hidden><div id="backdropBox" class="panel">')
    change('<h2>鱼缸背景</h2>', '<h2>背景</h2>')
    change('<h2>宠物画风</h2>', '<div class="row"><h2>画风</h2><small id="currentStyle"></small></div>')
    change('</section>\n<section id="global" hidden>', """<div id="elementBox" class="panel">
<div class="row"><h2>元素</h2><small id="tcount"></small></div><div class="row elementTools">
<p id="tip" class="note"></p>
<button type="button" id="elementsAll">全选</button><button type="button" id="elementsNone">全不选</button></div>
<div id="tank" class="pets" role="group" aria-label="玩法元素"></div>
<small id="progress"></small>
</div></section>
<section id="global" hidden>
<div id="bundleBox" class="div"></div>""")
    change('</svg>组件</button>', '</svg>资源</button>')
    change('<section id="interact" hidden>', """<section id="interact" hidden>
<div class="shared" id="references">仅应用于<b id="refScope"></b>，切换玩法后自动恢复各自设置</div>
<div id="actionsBox"><div class="row"><h2>互动动作</h2><small id="actStatus"></small></div>
<div id="sceneMeters" role="group" aria-label="场景状态" hidden></div>
<small id="sceneWarning" role="status" hidden></small>""")
    change('<small id="care"></small></div></section>',
           '<small id="care" aria-live="polite"></small></div></div></section>')
    change(between(html, '<div id="speciesFields">', '<label for="name">'), '')
    change(between(html, '<div id="replaceFields"', '<p id="error"'), """<div class="grid div">
<button type="button" id="react">互动</button><button type="button" class="primary" id="save">保存名称</button>
</div>""")
    decor = '<div id="noteBox">'
    change(decor, between(page, '<div id="decor">', decor) + decor)
    change('本地原型', '连接中')
    change('玩法帮助与机型预览', '玩法帮助、帧率与资源')
    change('<section id="settings" hidden>', '<section id="settings" hidden><div class="shared">网络与访问码由所有玩法共用</div>')
    change('<title>浅湾 · 赛博鱼缸</title>', '<title>赛博盒子 · 控制台</title>')
    html = html.replace('可在「组件」添加点缀', '可在「互动」添加点缀').replace('所有玩法共用</small></div><div id="fests"', '只替换当前背景</small></div><div id="fests"')
    html = html.replace('浅湾', '赛博盒子').replace('直连鱼缸', '直连设备').replace('鱼缸屏幕', '设备屏幕')
    for word in ['输入鱼缸访问码', '进入鱼缸', '鱼缸联网后', '控制鱼缸', '鱼缸正在连接', '都能访问鱼缸', '鱼缸热点', '鱼缸保存的家庭网络', '等待鱼缸连接', '等待鱼缸数据']:
        html = html.replace(word, word.replace('鱼缸', '盒子'))
    html = html.replace('在组件中开启时间', '在全局中开启时间')
    change('放大鱼缸，点画面喂食', '放大预览')
    change(between(html, '<button id="expand"', '</div>'),
           between(page, '<button id="expand"', '</div>'))
    change(between(html, '<p>轻点鱼缸喂食', '</dialog>'), """<p id="gameHint"></p>
<section id="memory" hidden><b>设备资源</b>
<div><span>程序分区</span><strong id="slotLeft"></strong></div>
<div><span>片内可用堆</span><strong id="sramLeft"></strong></div>
<div><span>可用 PSRAM</span><strong id="psramLeft"></strong></div>
<small>最低值为本次启动以来的可用空间低点</small></section>
<p>点顶部玩法名称切换。在「全局 → 玩法主题」管理主题包。「布置」中可勾选元素，支持全选和全不选。「互动」中可引用提示语、声音和场景点缀。点画面互动，右下角可截图、放大或临时收起预览。设置自动保存，请等 3 秒再断电。</p>
<p>在「全局」开启自动切换主题，依次体验各玩法。关闭后可分别设置换景和换画风。在「互动 → 场景点缀」里，选「节日」更换节日背景，选「烟花」挑选花型。点选一种或多种花型即可燃放。点「放一朵」立即试放，清空后停止。</p>
<p>「资源」管理所有玩法共用的素材。点提示类型可查看、编辑或批量导入。在「互动」中导入全局资源或添加本玩法专用内容。移除全局引用会保留原件，删除专用内容会释放对应空间。轮播间隔从播完后计算，0 分钟连续播放。自动互动不会触发音效。屏幕信息在「全局」。</p>""")
    speaker = (here.parent / '.cyber-fish-work').read_text().strip().endswith('-speaker-xiaozhi-154')
    css = (proto / 'prototype.css').read_text('utf8')
    # 在各自面板内共用播放器结构和图标，复用基础版的文字播放逻辑。
    change('<div id="player" hidden></div>', '')
    change(" $('player').hidden=target!=='components';", '')
    selection = '<div class="row" id="noteSelection">'
    change(selection, '<div id="player" class="componentPlayer" role="group" aria-label="提示语播放器"></div>'+selection)
    html = html.replace('#player #notePlay', '.componentPlayer .playerMain').replace('#player', '.componentPlayer')
    change('<button id="notePlay">', '<button class="playerMain" id="notePlay">')
    if speaker:
        markup = between(html, "$('player').innerHTML=", "noteDirections.forEach")
        change(markup, markup+"""$('soundPlayer').innerHTML=$('player').innerHTML.replace(/id="note/g,'id="sound');
 $('soundMode').setAttribute('aria-label','声效播放顺序');
 $('soundPrev').setAttribute('aria-label','上一条声效');
 $('soundNext').setAttribute('aria-label','下一条声效');
""")
        # 两处的图标状态由各自的播放列表驱动。
        for id,fn in [('noteOrder','orderIcon'),('notePlay','transportIcon')]:
            left="$('"+id+"').innerHTML="
            icon=between(html,left,';')[len(left):]
            flag='mode' if id=='noteOrder' else 'on'
            change(left+icon,left+fn+'('+flag+')')
            change("const noteIcon=path=>", "const "+fn+"="+flag+"=>"+icon+";\nconst noteIcon=path=>")
    start = '<div class="panel" id="widgets">'
    change(start, '<div id="displayBox"><div class="row"><h3>屏幕信息</h3><small>时间与日期</small></div>'+start)
    change('<div id="decor">', '</div><div id="decor">')
    css += """
#interact .componentPlayer{margin:6px 0 3px;padding:0 9px;height:56px;background:#0a202f;border:1px solid var(--rim);border-radius:12px}
#interact .componentPlayer .playerMain{background:var(--accent);width:40px;height:40px}
#interact .componentPlayer label{color:var(--accent)}
@media(max-width:365px){
 #interact .componentPlayer{padding-inline:5px}
 #interact .componentPlayer select{padding-inline:24px 18px;font-size:14px}
 #interact .componentPlayer button{width:34px}
}
"""
    if not speaker:
        change(between(html, '<div id="volumeBox" hidden>', '</section>'), '')
    if speaker:
        change('时间与日期','时间、日期与电量')
        change('试玩仅保存设置，不控制设备。','')
        button_hint = '查看地址和访问码时，按住 BOOT 3 秒。已开启语音时，请连按两次，第二次按住 3 秒。'
        change('按住 BOOT 3 秒可再次显示。', button_hint)
        change('开启后，按住 BOOT 约 3 秒，在设备屏幕上查看访问码。', button_hint)
        change('设置自动保存，请等 3 秒再断电。', '在「插件」管理日期时间、ASR 离线语音、TTS 语音合成和网络电台。识别与待机需点保存。其他设置自动保存，请等 3 秒再断电。')
        plugin_tab = '<button id="tab-components"'
        change(plugin_tab, """<button id="tab-plugins" role="tab" aria-controls="plugins" data-tab="plugins"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M8 3v5m8-5v5M5 8h14v3a7 7 0 0 1-14 0zM12 18v4"/></svg>插件</button>
""" + plugin_tab)
        change('屏幕信息在「全局」。', '屏幕信息在「全局」。在「插件 → 日期时间」设置闹钟、调休和纪念日。闹钟和日期提醒可以引用全局音效，也可以只在屏幕上提示。')
        for style in ('plugins','calendar','soundpicker'):
            css += '\n'+(here/(style+'.css')).read_text('utf8')
        css += '\n'+(here/'asr.css').read_text('utf8')
        change('</div></div><div id="decor">', """<div id="powerRow" class="row" hidden>
<h3><svg viewBox="0 0 24 24" aria-hidden="true"><rect x="2" y="6" width="18" height="12" rx="2"/><path d="M23 10v4M6 10v4m4-4v4"/></svg>电量显示</h3>
<small id="powerState"></small><button class="wSwitch" id="powerEnable" role="switch" aria-label="电量显示" aria-checked="false"></button></div></div></div>
<div id="alarmBox" class="div" hidden>
<div class="row"><small id="alarmState" role="status"></small><button id="alarmStop" hidden>停止</button>
<button type="button" id="alarmAdd" aria-controls="alarmEditor" aria-expanded="false">＋ 添加闹钟</button></div>
<div id="alarmList" role="group" aria-label="闹钟列表"></div>
<div id="alarmEditor" role="group" aria-labelledby="alarmTitle" hidden>
<div class="row"><h3 id="alarmTitle">添加闹钟</h3><button id="alarmEnable" class="wSwitch" type="button" role="switch" aria-label="启用此闹钟" aria-checked="true"></button></div>
<div class="row"><label for="alarmName">备注名</label><input type="text" id="alarmName" placeholder="选填，最多 8 个字" maxlength="16" autocomplete="off"></div>
<div class="row"><label for="alarmHour">时间 · 24 小时</label><div class="alarmTime"><select id="alarmHour" aria-label="闹钟小时"></select>∶<select id="alarmMinute" aria-label="闹钟分钟"></select></div></div>
<div class="row"><label for="alarmRepeat">重复</label><select id="alarmRepeat"><option value="0">只一次</option><option value="1" selected>法定工作日</option><option value="2">每天</option></select></div>
<small id="alarmRule"></small>
<div class="row"><label id="alarmDuration" for="alarmSeconds">提醒时长</label><div class="alarmTime"><input id="alarmSeconds" type="number" inputmode="numeric" min="1" max="300" step="1" required value="30">秒</div></div>
<div id="alarmSound"><div class="row"><span>铃声</span></div></div>
<small>移除引用会保留原件。未选铃声、电台或 TTS 时仅在屏幕上提示。</small>
<small id="alarmWarn" role="alert" hidden></small>
<div class="row alarmActions"><button id="alarmDelete" type="button">删除</button><button id="alarmCancel" type="button">取消</button><button id="alarmSave" type="button">保存</button></div>
</div>
<small id="alarmHint"></small>
</div><div id="decor">""")
        change('if((r.widgetMask||r.scene===25', 'if((r.sound?.alarm?.enabled||r.widgetMask||r.scene===25')
        change("await get(net?'/network'", "await get(net==='sound'||net==='mp3'?'/'+net:net?'/network'")
        change('undefined,body instanceof Uint8Array?25000:5500', "undefined,net==='sound'||net==='mp3'?90000:body instanceof Uint8Array?25000:5500")
        change("  if(e===400||e===403){message(", """  if(net==='sound'||net==='mp3'){
   $(owner?'soundUseState':'uploadState').textContent=({400:net==='mp3'?'盒子无法读取这段 MP3，请尝试「兼容转码」。':'音频格式或名称无效。',403:'请通过设备控制台上传。',409:'列表或空间已变化，请刷新后重试。',413:'文件过大，或剩余空间不足。',503:'存储区忙或暂不可用，请稍后再试。'})[e]||'未收到确认，请刷新列表后再试。';
   return
  }
  if(e===400||e===403){message(""")
        tail = '</section>\n<section id="interact" hidden>'
        change(tail, """<div id="soundBox" class="div" hidden>
<div class="row"><h2><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M3 9h4l5-4v14l-5-4H3z M16 9q3 3 0 6 M19 6q6 6 0 12"/></svg>语音声效</h2>
<small id="soundState" role="status"></small><button class="wSwitch" role="switch" id="soundEnable" aria-controls="soundBoxContent" aria-label="语音声效" aria-checked="false"></button></div>
<div id="soundControls">

<div id="soundOptions">
<button class="wSwitch" role="switch" id="soundLink" aria-label="手动互动时播放音效" aria-checked="false"></button>
<button class="wSwitch" role="switch" id="soundTimer" aria-label="自动轮播声效" aria-checked="false"></button>
</div>
<div class="row" id="soundStorage"><div><h3>我的音频</h3><small id="soundFree"></small></div>
<button type="button" id="soundUpload">＋ 上传</button><input hidden id="soundFile" type="file" accept=".wav,.mp3,audio/wav,audio/mpeg"></div>
<div class="row" id="mp3Row"><label for="mp3Mode">MP3 上传方式</label><select id="mp3Mode" aria-describedby="uploadHint"><option value="native">原生播放</option><option value="convert">兼容转码</option></select></div>
<small id="uploadHint">MP3 原生播放会去掉封面和标签，音频限 256～1,920,000 字节。WAV 和兼容转码的源文件限 12 MiB。每条 0.1～120 秒，最多 20 条。保存后可在「互动」中导入，删除自定义音频会释放空间。</small>
<small id="uploadState" role="status"></small>
<div id="soundPlayer" class="componentPlayer" role="group" aria-label="声效播放器"></div>
<small id="soundHint"></small>
<div id="soundList" role="group" aria-label="声效列表"></div>
<details id="soundRestore" hidden><summary>恢复已移除的预置声音</summary><div></div></details>
</div></div>""" + tail)
        css += """
#soundBox h2{display:flex;align-items:center;gap:10px;font-size:17px}
#soundBox h2 svg{width:21px;height:21px;fill:none;stroke:currentColor;stroke-width:1.7;stroke-linecap:round;stroke-linejoin:round}
#soundState{margin-left:auto}
#soundBox .row{min-height:42px}
#soundVolume{display:block;width:100%;padding:0;accent-color:var(--glow);min-height:32px}
#volumeBox #soundPercent{min-width:45px;text-align:right;color:var(--glow);font-variant-numeric:tabular-nums}
#soundHint{overflow-wrap:anywhere}
#soundHint{margin:4px 0 8px}
#powerRow{order:2;min-height:42px}
#powerRow h3{display:flex;align-items:center;gap:9px;font-weight:500;font-size:15px}
#powerRow svg{width:21px;height:21px;fill:none;stroke:currentColor;stroke-width:1.8;stroke-linecap:round}
#powerState,#alarmState{margin-left:auto;min-width:0;font-variant-numeric:tabular-nums}
#alarmBox .row{min-height:48px}
#alarmBox .alarmTime{display:flex;align-items:center;gap:6px;font-size:16px}
.alarmTime select{width:65px;font-variant-numeric:tabular-nums;padding:6px}
#alarmBox label,#alarmEditor h3{font-size:15px;color:inherit;margin:0;white-space:nowrap;font-weight:500}
#alarmSeconds{width:79px;text-align:center}
#alarmStop{font-size:14px;padding:6px 14px;min-height:36px;color:#031d28;background:var(--glow)}
#alarmHint{margin-top:9px}
#calendarBox #alarmBox .alarmItem{display:flex;min-width:0;align-items:center;flex-wrap:nowrap;gap:6px;min-height:47px;border-bottom:1px solid var(--rim);white-space:nowrap;line-height:1.25}
#alarmList .alarmItem>b{font-size:18px;font-variant-numeric:tabular-nums;letter-spacing:.2px;flex:none}
#alarmList .alarmName,#alarmList .alarmSummary{min-width:0;overflow:hidden;text-overflow:ellipsis}
#alarmList .alarmName{flex:1;font-size:14px;font-weight:500}
#alarmList .alarmSummary{color:var(--quiet);font-size:12px;flex:0 1 auto;max-width:34%}
#alarmList .alarmItem:not(.named) .alarmSummary{flex:1;max-width:none}
#alarmList .alarmEdit,#alarmList .alarmDismiss{flex:none;min-height:37px;line-height:1.2;padding:5px 7px;font-size:13px;color:var(--glow);border-radius:9px;background:#123942;border:1px solid #30615e}
#alarmList .alarmDismiss{border:0;padding:4px;background:none;font-size:12px;color:#ffcc85}
#alarmList .alarmItem:not(.named) .alarmDismiss{margin-right:auto}
#alarmList .off>b,#alarmList .off .alarmName{color:var(--quiet)}
#alarmList .active>b,#alarmList .active .alarmSummary,#alarmList .editing>b{color:var(--glow)}
#alarmList .alarmItem.editing{background:#1552523b;border-bottom-color:#3a8177}
#alarmBox #alarmState{margin:0 auto 0 0}
#alarmBox #alarmAdd{color:var(--glow);white-space:nowrap;padding:6px 10px;min-height:38px;font-size:14px}
#alarmName{flex:1;min-width:0;width:0;font-size:16px;margin:0;max-width:74%}
@media(max-width:380px){
 #calendarBox #alarmBox .alarmItem{gap:4px}
 #alarmList .alarmItem>b{font-size:17px}
 #alarmList .alarmEdit{padding-inline:5px}
 #alarmList .alarmDismiss{padding-inline:2px}
}
#alarmEditor{min-width:0;padding:4px 9px 9px;border:1px solid #31645f;border-radius:12px;background:#102a3b88;margin:5px 0 10px}
#alarmEditor .row{gap:6px}
#alarmEditor label,#alarmEditor h3{margin-right:auto}
#alarmEditor select{min-width:0;margin:0;font-size:16px}
#alarmEditor .alarmTime{gap:3px}
#alarmEditor .alarmTime select{width:60px}
#alarmEditor .alarmActions{justify-content:flex-end;margin-top:6px}
#alarmEditor .alarmActions button{padding:5px 10px;min-height:38px;font-size:14px}
#alarmDelete{margin-right:auto;color:#ffb6a2;background:transparent;border-color:transparent}
#alarmSave{background:var(--glow);color:#062432}
#alarmEditor #alarmTitle{font-weight:650;color:var(--glow)}
#alarmWarn{color:#ffd493;margin:6px 0}
#soundStorage{margin:10px 0 6px;border-top:1px solid var(--rim);padding-top:12px}
#soundStorage button,#soundRestore button{white-space:nowrap;font-size:14px;min-height:38px;color:var(--glow)}
#mp3Row{margin-bottom:6px;flex-wrap:wrap;gap:6px}
#mp3Row label{margin:0 auto 0 0;color:inherit;font-size:15px}
#mp3Mode{min-width:0;width:auto;min-height:38px;font-size:16px;margin:0}
#soundRestore summary{padding:10px 0;cursor:pointer;color:var(--glow)}
#soundRestore button{margin:4px 5px 0 0}
#uploadState{margin-top:4px;color:#ffda99;overflow-wrap:anywhere}
"""
    # 从共用模板中抽出唯一一份控件。切换玩法只重绘选择，不重绑事件或复制编辑器。
    def take(start, end):
        value = between(html, start, end)
        change(value, '')
        return value

    display = take('<div id="displayBox">', '<div id="alarmBox"' if speaker else '<div id="decor">')
    change('<div id="screenBox">', display + '<div id="screenBox">')
    upload = ''
    if speaker:
        alarm = take('<div id="alarmBox"', '<div id="decor">')
        # 闹钟置于日期时间服务内部，服务不运行时整块隐藏。
        upload = take('<div class="row" id="soundStorage">', '<div id="soundPlayer"')
        upload += '<div id="clipInventory"></div>' + take('<details id="soundRestore"', '</div></div></section>')
    add_note = take('<button id="noteAdd">', '</div>')
    use = take('<div id="decor">', '</section>')
    end = '</section>\n<section id="settings" hidden>'
    change(end, use + end)
    sound = ("""<div id="clipLibrary" hidden><div class="row"><h2>语音声效</h2>
<small id="clipTotal"></small></div>""" + upload + '</div>') if speaker else ''
    last_global = html.index('</section>', html.index('<section id="global" hidden>'))
    html = html[:last_global] + """<div id="defaultsBox"><div class="row"><h2>恢复默认配置</h2></div>
<small>重置所有玩法的布置、互动和轮播，以及自动播放、屏幕信息与亮度""" + ("、音量" if speaker else "") + """。保留存档、资源、闹钟、免打扰和设备校正。</small>
<button type="button" id="restoreDefaults" disabled>恢复默认配置</button></div>""" + html[last_global:]
    change('<section id="components" hidden>', """<section id="components" hidden>
<div class="shared">所有玩法共用，选择素材和播放方式请到「互动」</div>
<div id="propLibrary"><div class="row"><h2>场景点缀</h2><small id="propTotal"></small></div>
<div id="propInventory"></div></div>
<div id="noteLibrary"><div class="row"><h2>温馨提示</h2><small id="noteTotal"></small></div>
<div class="row libraryTools"><small>点类型编辑内容或批量导入</small>""" + add_note + """</div>
<div id="noteInventory"></div></div>""" + sound)
    css = '\n'.join(row for row in css.splitlines() if not row.startswith((
        '#noteList', '#status:before', '#categories button', '#settings .address', '#helpBox #profileHint')))
    css += '\n'+(here/'classify.css').read_text('utf8')
    change('</style>', css + '\n' + (here/'box.css').read_text('utf8') + '\n' + (here/'bundle.css').read_text('utf8') + '\n</style>')
    tabs = ['layout','interact','components','global','settings']
    if speaker:
        tabs.insert(2,'plugins')
        plugins = (here/'plugins.html').read_text('utf8').replace('<!-- ASR -->', (here/'asr.html').read_text('utf8'))
        calendar = (here/'calendar.html').read_text('utf8').replace('<!--ALARMS-->',alarm)
        plugins = plugins.replace('<!-- SERVICES -->',calendar)
        change('<section id="components" hidden>', plugins+'<section id="components" hidden>')
        change('  if(!r.ok)throw r.status;', """  if(!r.ok){
   if((url==='/addons'||url.startsWith('/addons?')||url==='/plugins'||url.startsWith('/plugins?')||url==='/radio'||url==='/tts'||url==='/calendar'||url==='/asr-model'||url==='/asr')&&r.status!==401&&r.headers.get('content-type')?.startsWith('text/plain'))
    throw {status:r.status,detail:(await r.text()).slice(0,192)};
   throw r.status
  }""")
    change("['pets','layout','components','interact','settings']", repr(tabs).replace(' ',''))
    if (here.parent / '.cyber-fish-work').read_text().strip().endswith('-xiaozhi-154'):
        change('<h3>左右镜像</h3>', '<h3>仅翻转场景</h3>')
        change('aria-label="左右镜像"', 'aria-label="仅翻转场景"')
        change("['mirror',s.mirror]", "['mirror',s.mirror],['reflect',s.reflect]")
        change('<small id="screenHint" role="status"></small></div>', """<small id="screenHint" role="status"></small></div>
<div class="row div"><h3>分光镜整屏校正</h3><button class="wSwitch" id="reflect" role="switch" aria-label="分光镜整屏校正" aria-checked="false" data-flip="reflect"></button></div>
<small>看镜中反射时开启，直视屏幕时关闭。画面和文字一起校正，网页预览保持原方向。</small>
<h3 class="div">分光镜增亮</h3>
<div class="grid four" id="prism" role="group" aria-label="分光镜增亮" style="margin:10px 0">
</div><small>只提亮实屏的暗部和中间色，预览与截图保留原色。</small>""")
        change("for(let i=0;i<4;i++)makeButton('angles',",
               "['关闭','柔和','明亮','强效'].forEach((label,i)=>makeButton('prism',label,()=>command('prism',i)));\n"
               "for(let i=0;i<4;i++)makeButton('angles',")
        change(" if(!dragging){const level=s.screenMode===2?0:",
               " all('#prism button').forEach((b,i)=>choose(b,i===s.prism));\n"
               " if(!dragging){const level=s.screenMode===2?0:")
    change("S&&S.activity?760:1650", "S&&!S.paused&&(S.activity||tab==='interact')?760:1650")
    change("const command=(...parts)=>refresh(parts.join('\\n'));", "const command=(...parts)=>box.control(parts);")
    change("reason[r.reply]||'请稍后重试'", "r.reply===1?box.conflict(body,r):reason[r.reply]||'请稍后重试'")
    change('请等当前互动结束','设备忙，请重试')
    change("function watchPreview(kick=false){", """function watchPreview(kick=false){
 if(S&&online&&!awaiting&&!S.paused&&!nativeViews.ready(S.game.mode)){
  stopPreview();$('shot').textContent=nativeViews.status();return
 }
 if(S?.paused&&online&&!awaiting){
  stopPreview();ctx.clearRect(0,0,frame.width,frame.height);
  $('rates').textContent='';$('shot').textContent='黑屏休眠 · 可在「全局」恢复';
  $('capture').disabled=true;return
 }""")

    change("if(changed)all('#avatar,#tank i,#box i')", "if(changed&&!s.game.mode)all('#avatar,#tank i.icon')")
    change("let S,tab='components'", "let S,tab='layout'")
    change('End:4,ArrowLeft:(i+4)%5,ArrowRight:(i+1)%5',
           'End:tabs.length-1,ArrowLeft:(i+tabs.length-1)%tabs.length,ArrowRight:(i+1)%tabs.length')
    change('if(modelChanged)catalog();', 'box.enter(s,modelChanged);')
    change(" $('care').textContent=s.oxygen<35?'溶氧偏低，建议开启打氧。':'';", "")
    change("'等待投放'", "'未选元素'")
    change(between(html, " $('tcount').textContent='缸中宠物 ", " if($('sheet').open&&editing)"), ' if(!s.game.mode){\n')
    change(between(html, " $('save').disabled=!editing", " $('meet').disabled="), "")
    change(between(html, "function list(id,arr)", "function petInfo(p)"), """function dialog(id){
 const p=S.tank.find(a=>a[0]===id);
 if(!p)return;
 editing=id;
 $('name').value=p[7];$('title').textContent=showName(p);$('name').placeholder=kinds[p[1]];
 $('error').textContent='';icon($('avatar'),p[1]);petInfo(p);
 $('sheet').showModal();locks()
}
""")
    change("(storage?s.box:s.tank).find", "s.tank.find")
    change("editing=0,storage=false,", "editing=0,")
    change(between(html, " $('color').options[0].textContent=(s.style", "\n"), "")
    change(between(html," $('species').replaceChildren();", "\n}"), "")
    change(between(html,"colors.forEach((n,i)=>$('color')", "$('close').onclick"), "")
    change(between(html," if(editing){done(", "$('react').onclick"), " done('名称已更新','name',editing,n);\n};\n")
    change(between(html,"$('release').onclick=", "$('join').onsubmit="), "")
    html=html.replace('先放入', '先勾选').replace('请先投放宠物','请先在「布置」中勾选元素')
    change(" all('#angles button')", " }\n all('#angles button')")
    change(' watchPreview(changed);', ' box.paint(s);\n watchPreview(changed);')
    change(' noteLocks();\n if(!S||busy||!online)return;', ' noteLocks();\n if(!S||busy||!online){box.locks();return}')
    change(" $('disconnect').disabled=S.scan===1;", " $('disconnect').disabled=S.scan===1;\n box.locks();")
    change(" $('cinema').close();$('helpBox').close();", " box.hide();$('cinema').close();$('helpBox').close();")
    change("s.setup?'已连接 · 热点':'已连接 · 局域网'", "s.setup?'直连热点':'局域网'")
    # S3 两个播放面板使用同一套引用列表与控制条。编辑器和点阵编码仍与通用版共用。
    heading = '<div class="row"><h3>播放内容</h3>'
    change(heading + '</div>', between(page, '<div class="row" id="noteFollowRow">', heading))
    change('aria-label="自动温馨提示"', 'aria-label="自动轮播温馨提示"')
    change('<select id="noteMinutes" aria-label="定时间隔"></select>', '')
    change(between(html,selection,'<div id="noteGroups">'),'')
    change('<div id="noteGroups"></div>', '<div id="noteGroups" role="group" aria-label="提示类型"></div>')
    change('>循环播放</option>', '>顺序轮播</option>')
    change('>随机播放</option>', '>随机轮播</option>')
    change("['noteAuto','noteDir','noteMinutes','noteMode']", "['noteFollow','noteAuto','noteDir','noteMinutes','noteMode']")
    change(between(html," const selected=n.follow?n.effective:n.mask;", " $('notePlay').disabled="),"")
    change(" $('notePlay').disabled=off||(!n.count&&n.playing<0&&!n.running);"," $('notePlay').disabled=off||(!n.count&&n.playing<0&&!n.running&&!n.enabled);")
    change(" all('#noteGroups button,#noteGroups input')", " all('#noteInventory button,#noteGroups button')")
    change(" $('noteGroups').replaceChildren();", " $('noteInventory').replaceChildren();$('noteGroups').replaceChildren();")
    change(between(html,'function showGroups(){','async function loadLibrary(){'),'')
    change('library=data;showGroups();paintNotes(S);noteLocks();',
           'library=data;paintNotes(S);box.refreshRefs();locks();')
    change(between(html,"[1,5,10,15,30].forEach", "function noteFeedback(s)"),'')
    change(" $('noteDir').value=n.direction;$('noteMinutes').value=n.minutes;", " $('noteDir').value=n.direction;")
    change("const active=n.playing>=0,on=active||n.running,", "const active=n.playing>=0,on=active||n.running||n.enabled,")
    change('播完全部已选内容再重排','播完本轮再重排')
    change('连续播放已选内容','开始轮播')
    change(between(html," $('noteState').textContent=n.running?", " if(!library||library.rev!==n.rev)"),
           " $('noteState').textContent=active?'播放中':!n.count?'暂无内容':on?(n.wait?remaining+' 后播放':'轮播中'):'轮播关闭';\n")
    change(between(html, " const checks=all('#noteGroups input');", " const text=library.lists[f]?.[i];"),'')
    change("(checked?'请勾选有内容的类型':'未选内容，已暂停播放')", "''")
    change(between(html, 'async function selectNotes(', "$('noteAuto').onclick="), '')
    change("[['noteMinutes','noteminutes'],['noteMode','noteshuffle']", "[['noteMode','noteshuffle']")
    change("S.notes.playing>=0||S.notes.running?", "S.notes.playing>=0||S.notes.running||S.notes.enabled?")
    change("function openGroup(f){", "function openGroup(f,manage=true,owner=''){")
    change("noteDraft={f,rev:lib.rev,lib,lines,name,fresh};","noteDraft={f,rev:lib.rev,lib,lines,name,fresh,manage,owner};")
    change(" $('noteTitle').textContent=d.name;", " $('noteSecondary').parentNode.hidden=!d.manage;\n $('noteTitle').textContent=d.name;")
    change(" d.form=true;noteFeedback('');", " d.form=true;$('noteSecondary').parentNode.hidden=false;noteFeedback('');")
    change("  button(row,'试播',async()=>{if(await command('noteplay',f,i,d.rev))noteClose()}).dataset.preview='1';", """  if(!d.manage||d.owner){
   const play=button(row,'试播',async()=>{if(await command('noteplay',f,i,d.rev))noteClose()});
   play.dataset.preview='1';
   if(!d.manage){item.append(row);list.append(item);return}
  }""")
    change("存储区不可写，仍可查看和试播。","存储区不可写，仍可查看内容。")
    change('library.names.length>=12', 'library.names.length>=22')
    change('hidden=fresh||f<6', 'hidden=fresh||f<16')
    change("fresh?'添加类型'", "fresh?(d.owner?'本玩法专用提示':'添加类型')")
    change("if(await command('noteremove',d.f,d.rev))", "if(await resourceUI.removeNote(d.f,d.rev,d.owner))")
    change("const ok=await refresh(packet);", "const ok=await refresh(packet,false,d.owner);")
    # 专属上传保留打开编辑器时的玩法编号与目录版本，切换玩法后不误存到新主题。
    change("limit=5500,cache='no-store'){", "limit=5500,cache='no-store',owner=''){")
    change("  if(secret)headers['X-Pin']=secret;", "  if(owner)headers['X-Box-Owner']=owner;\n  if(secret)headers['X-Pin']=secret;")
    change("async function refresh(body,net=false){","async function refresh(body,net=false,owner=''){\n if(owner&&!resourceUI.scopeValid(owner))return;")
    change('body instanceof Uint8Array?25000:5500);', "body instanceof Uint8Array?25000:5500,'no-store',owner);")

    # 共享绘制器的玩法只同步动作，其余画面跟随实屏。全分辨率快照一直取自设备。
    change("  const r=await get(net", "  const r=await get(net==='bundle'?'/bundle':net")
    change("  if(t!==tick)return;\n  if(e===401){authFail();return}",
           "  if(t!==tick)return;\n  if(e===401){authFail();return}\n  if(net==='bundle')return;")
    change('  const p=v.rgba?v.rgba(now):v.draw(now);',
           '  if(v.decor)worldSync.fish(v,now);\n  const p=v.rgba?v.rgba(now):v.draw(now);')
    change(' s.timer=setTimeout(()=>pull(s),s.save?0:',
           ' if(s.world)delay=95;\n s.timer=setTimeout(()=>pull(s),s.save?0:')
    change(" const live=S.live===1&&typeof WebAssembly==='object';",
           " const live=!box.direct()&&S.live===1&&typeof WebAssembly==='object';")
    change('const key=JSON.stringify([S.build,!!S.locked,live,S.c3,S.esp8266]);',
           """const key=JSON.stringify([S.build,!!S.locked,S.c3,S.esp8266]);
 if(stream&&stream.live!==live)stopPreview();""")
    change("  $('shot').textContent='正在同步鱼群';", "  $('shot').textContent=live?'正在同步鱼群':'正在同步实屏';")
    change("  display(image);rates();s.ready=true;\n  $('shot').textContent='实屏同步 · 点画面喂食';",
           """  display(image);box.report(s);s.ready=true;
  $('shot').textContent='实屏同步 · '+frame.title;""")
    change('s.live?520:S.esp8266?480:240', 's.live?520:box.direct()?27:240')
    change('Math.max(10,delay-(performance.now()-start))',
           'Math.max(!s.live&&box.direct()?0:10,delay-(performance.now()-start))')
    change("$('frame').onclick=e=>{",
           "$('frame').onclick=e=>{\n if(box.tap(e))return;")
    change("a.download='cyber-fish-'", "a.download='赛博盒子-'")
    change(between(html, " const data=await binary(s,'/screen'", " if(save){"),
           """ if(!save&&await worldSync.paint(s))return;
 const data=!save&&box.direct()&&typeof boxFrame==='function'?await boxFrame(s):
   new Uint16Array((await binary(s,'/screen',5500)).buffer);
 const image=convert(data,240,s);
""")

    source = (proto / 'controls.js').read_text('utf8')
    data = between(source, 'function collectionHeading(', 'const fireCue=')
    # 仅保留通用控件。专属标题、图标、星表与背景缩略图随对应的 view.bin 下发。
    if modules:
        from viewer import fishui
        catalog = fishui.short_catalog()
        catalog += "\n" + (here/'scenepatch.js').read_text('utf8')
        view = (here/'view.js').read_text('utf8').replace('/* VIEW_CATALOG */', catalog)
    else:
        view = legacy_catalog(source)
    data=data.replace("  buttons[(buttons.indexOf", "  if(!buttons.length)return;\n  buttons[(buttons.indexOf")
    data=data.replace("panel.querySelectorAll('button')", "panel.querySelectorAll('button:not([hidden]):not(:disabled)')")
    data=data.replace(between(data, '  if(!a&&total===counts[group])','  change(group,a)'), '')
    data=data.replace(between(data, " const every=button(tools", " const locate=button(tools"), '')
    data=data.replace(between(data, "  if(every.getAttribute(", "  rows.forEach(({check},j)=>check.checked"), '')
    data=data.replace("'星座图鉴　'+total", "'已选 '+total")
    data=data.replace("if(here<0)return notify(", "if(here===-2)return notify('请先勾选星座');if(here<0)return notify(")
    data=data.replace("locate.textContent=id<0?", "locate.textContent=id===-2?'未选星座':id<0?")
    # 星座卡片整块切换轮播，独立的定位按钮保留立即查看能力。
    data=data.replace("const b=button(row,'','skyPick',()=>pick(i));",
                      "const b=button(row,'','skyPick',()=>request(()=>bits^(1<<(i-start))));")
    data=data.replace("()=>request(bits===full?0:full)", "()=>request(()=>bits===full?0:full)")
    data=data.replace(between(data, "  const check=document.createElement('input');check.type='checkbox';check.setAttribute('aria-label','轮播'", "  row.append(check);tank.append(row);rows.push({b,check})"),
                      "  const locateStar=button(row,'⌖','starVisit',()=>pick(i));locateStar.setAttribute('aria-label','查看'+name);\n")
    data=data.replace("row.append(check);tank.append(row);rows.push({b,check})", "tank.append(row);rows.push({b})")
    data=data.replace("rows.forEach(({check},j)=>check.checked=!!(bits&(1<<j)))",
                      "rows.forEach(({b},j)=>{const on=!!(bits&(1<<j));if(b.getAttribute('aria-pressed')!==String(on))choose(b,on)})")
    script = '\n'.join([view, (here/'classify.js').read_text('utf8'), (here/'resources.js').read_text('utf8'), (here/'bundle.js').read_text('utf8'),
                        (here/'box.js').read_text('utf8').replace('/* PLAYLIST */', data)])
    if speaker:
        change(' box.paint(s);', ' box.paint(s);speaker.paint(s.sound);')
        change(' noteLocks();\n if(!S||busy||!online)', ' noteLocks();speaker.locks();pluginUI.locks();asrUI.locks();\n if(!S||busy||!online)')
        script += '\n' + (here / 'soundpicker.js').read_text('utf8')
        script += '\n' + (here / 'speaker.js').read_text('utf8')
    version = hashlib.sha256((here/('worldbase.js' if modules else 'worldlive.js')).read_bytes()).hexdigest()[:16]
    script += '\n' + (here/'fishlayer.js').read_text('utf8')
    script += '\n' + (here/'worldsync.js').read_text('utf8').replace('WORLDHASH',version)
    script += '\nwindow.setupFolds();resourceUI.bind();\n'
    if speaker:
        for service in ('calendarink','calendar'):
            script += (here/(service+'.js')).read_text('utf8')+'\n'
        script += (here/'radiofeed.js').read_text('utf8')+'\n'+(here/'plugins.js').read_text('utf8')+'\n'+(here/'asr.js').read_text('utf8')+'\n'
    script += (proto / 'quiet.js').read_text('utf8').split('// 仅试玩。',1)[0]
    script += "\nconst paintQuiet=window.createQuietPanel((...a)=>command('quiet',...a),message,mode=>command('screenMode',mode));\n"
    change(' box.paint(s);', " box.paint(s);paintQuiet(s.quiet,!!s.sound,'prism' in s,s.screenMode??0);")
    change("||r.scene===25||(r.cycle", "||r.quiet?.enabled||(!r.synced&&(r.game?.scene?.features&1))||r.scene===25||(r.cycle")
    icons = (proto / 'icons.js').read_text('utf8')
    if speaker:
        icons = icons.replace("const foldPaths={", """const foldPaths={
 addonBox:'M3 3h7v7H3zM14 3h7v7h-7zM3 14h7v7H3zM17.5 14v7M14 17.5h7',
 pluginBox:'M8 3v5m8-5v5M5 8h14v3a7 7 0 0 1-14 0zM12 18v4',
 calendarBox:'M4 5h16v16H4ZM4 10h16M8 3v4m8-4v4M8 14h2m4 0h2m-8 3h2',
 ttsBox:'M3 5h12M9 5v14m-4 0h8M16 10q3 2 0 5m3-8q6 5 0 11',
 radioBox:'M3 8l16-6M2 8h20v13H2zM6 12h5m-5 4h3M19 14a3 3 0 1 1-6 0 3 3 0 1 1 6 0',
 asrBox:'M9 5a3 3 0 0 1 6 0v7a3 3 0 0 1-6 0ZM5 10v2a7 7 0 0 0 14 0v-2M12 19v3m-4 0h8',""")
        icons = icons.replace("let closed=false;", "let closed=id==='asrBox';").replace(
            "closed=localStorage.getItem(storage)==='1'", "closed=(localStorage.getItem(storage)??(closed?'1':'0'))==='1'")
    if modules:
        icons = icons.replace(between(icons, 'const spark=', 'window.sceneAccents='), '')
        icons = icons.replace(between(icons, 'window.modeIcons=', '\n'), '')
    else:
        icons = icons.replace(between(icons, 'window.modeIcons=', '\n'), 'window.modeIcons=paths;')
    # 日期时间已有独立闹钟子页，不再套用闹钟折叠和旧的折叠偏好。
    icons = re.sub(r"^ alarmBox:[^\n]*\n", "", icons, flags=re.M)
    # 包装布局专属分组，保留共用的标题点击区域、图标及收起偏好。
    icons = icons.replace(between(icons, ' let bar,active=0;', 'const foldPaths='), """ return {names,bounds,icon,groups,custom,kind}
})();
""").replace(' window.sceneAccents.bind();', """
 Object.assign(foldPaths,{
  defaultsBox:'M3 4v6h6M3 10a9 9 0 1 1 .5 6M12 7v5l4 2',
  backdropBox:'M4 5h16v14H4ZM4 16l4-4 3 3 4-5 5 6M10 9a1 1 0 1 1-2 0 1 1 0 1 1 2 0',
  stylesBox:'M3 10V7q0-3 3-3h12v6H3ZM18 7h3v7h-9v3M10 17h4v5h-4Z',
  elementBox:'M12 3l9 5-9 5-9-5ZM3 12l9 5 9-5M3 16l9 5 9-5',
  actionsBox:'M8 11V5a2 2 0 1 1 4 0v5l5 1q4 1 3 5l-2 5H9L3 14q-1-3 2-2l3 2z',
  propLibrary:'M4 7h16v14H4ZM7 7V4h10v3M4 17l5-5 4 4 3-3 4 4',
  noteLibrary:'M7 4h13v15H7zM4 7v15h13M10 9h7m-7 4h5',
  clipLibrary:'M8 17V6l12-3v14M8 10l12-3M8 18a3 3 0 1 1-6 0 3 3 0 1 1 6 0M20 17a3 3 0 1 1-6 0 3 3 0 1 1 6 0'
 });
""")
    change('\nrefresh();\n</script>', '\n' + icons + '\n' + script + '\nrefresh();\n</script>')
    return fishui.detach(html) if modules else html
