"""从共享控制台、全局设置和玩法目录生成 C3 多玩法页面。"""
import re
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
PROTO = HERE.parents[1]/"esp32-s3/docs/prototype"


def piece(s, begin, end):
    a=s.index(begin)
    return s[a:s.index(end,a)]


def enhance(html,expanded=False):
    def change(a,b):
        nonlocal html
        if not a or html.count(a)!=1:
            raise ValueError("共享控制台模板变化 "+a[:60])
        html=html.replace(a,b)
    template=(PROTO/"index.html").read_text("utf8")
    for a,b in [('<nav id="nav"', '</nav>'),('<section id="layout"', '<section id="components"'),
                ('<button id="expand"', '</div>')]:
        change(piece(html,a,b),piece(template,a,b))
    change('<title>浅湾 · 赛博鱼缸</title>','<title>赛博盒子 · C3 '+('九' if expanded else '六')+'玩法</title>')
    change('浅湾<span>赛博鱼缸</span>', '赛博盒子<select id="play" aria-label="切换玩法" disabled></select>')
    change(piece(html,'<div class="separate"><div class="row"><h3>', '</section>').split('\n')[-1],
           '<small id="care"></small></div>')
    change(piece(html, '<p>轻点鱼缸喂食','</dialog>'),
           '<p>在顶部选择玩法，轻点画面互动。鱼缸采用动画预览，其他玩法按实屏取帧。</p>'
           '<p>在“全局”修改自动播放、免打扰和屏幕模式。设置自动保存，请等 3 秒再断电。</p>')
    change("['pets','layout','components','interact','settings']", "['pets','layout','interact','components','global','settings']")
    change('End:4,ArrowLeft:(i+4)%5,ArrowRight:(i+1)%5','End:tabs.length-1,ArrowLeft:(i+tabs.length-1)%tabs.length,ArrowRight:(i+1)%tabs.length')
    change("let S,tab='components'", "let S,tab='pets'")
    change(" watchPreview(changed);"," compact.paint(s);\n watchPreview(changed);")
    change(" $('bright').disabled=!online||busy;", " $('bright').disabled=!online||busy;\n compact.lock();")
    change("||r.scene===25||(r.cycle","||r.quiet?.enabled||r.scene===25||(r.cycle")
    change("const key=JSON.stringify([S.build,", "const key=JSON.stringify([S.game?.mode,S.build,")
    change(" command('tap',Math.min(239,", """ if(S.game?.mode){
  const point=t=>Math.max(0,Math.min(239,Math.floor(240*t)));
  return compact.send(6,point((e.clientX-rect.left)/rect.width),point((e.clientY-rect.top)/rect.height))
 }
 command('tap',Math.min(239,""")
    html=html.replace("浅湾","赛博盒子").replace("正在同步鱼群","正在同步画面").replace("鱼缸预览，点画面喂食","实时预览，轻点互动")
    css=(PROTO/"prototype.css").read_text("utf8")
    css=css[css.index('#global,#components{'):]
    change('</style>',css+'\n'+(HERE/'boxpage.css').read_text('utf8')+'\n</style>')
    # 使用相同的图标和折叠逻辑，不向 C3 发送扩展主题与点缀的资源。
    icons=(PROTO/"icons.js").read_text("utf8")
    removed=[('window.sceneAccents=', 'const foldPaths=')] if expanded else [
        (' cats:[',' space:['),('paths.dogs=','const wing='),('const plane=','const foldPaths=')]
    for a,b in removed:
        icons=icons.replace(piece(icons,a,b),'')
    icons=icons.replace(' window.sceneAccents.bind();','')
    source=(PROTO/"controls.js").read_text("utf8")
    catalog=[]
    ids=['fish','fireworks','farm',None,'grass','space','market']
    if expanded:
        ids[3]='pets'
        ids.extend(['city','faith'])
    for key in filter(None,ids[1:]):
        row=next(line.strip() for line in source.splitlines() if line.startswith(' '+key+':{'))
        catalog.append(row.rstrip(','))
    stars=re.findall(r"\['([^']+座)','[^']+',",(PROTO/"space.js").read_text("utf8"))[:24]
    assert len(stars)==24
    data=',\n'.join(catalog).replace('shoal.space.names', 'skyNames')
    js=(HERE/"boxpage.js").read_text("utf8").replace('/* catalog */', data).replace('/* stars */',json.dumps(stars,ensure_ascii=False))
    js=js.replace('/* ids */',json.dumps(ids))
    html=html.replace("+(c3?(base?' 基础版':' 扩展版'):'')", "+' 盒子"+('扩展版' if expanded else '基础版')+"'")
    html=html.replace('实屏同步 · 点画面喂食','实屏同步 · 轻点互动')
    quiet=(PROTO/"quiet.js").read_text("utf8").split('// 仅试玩。',1)[0]
    change('\nrefresh();\n</script>', '\n'+icons+'\n'+quiet+'\n'+js+'\nrefresh();\n</script>')
    return html
