"""为 4 MiB 无声版控制台增加单玩法管理。配置与动作名由设备返回。"""

CSS = """
#portablePanel summary{display:flex;align-items:center;gap:8px;cursor:pointer;font-weight:700}
#portablePanel summary::-webkit-details-marker{display:none}
#portablePanel summary::after{content:'⌄';color:var(--quiet)}
#portablePanel[open] summary::after{transform:rotate(180deg)}
#portablePanel summary small{margin-left:auto;color:var(--glow)}
#portablePanel .row>*{flex:1}
#portablePanel p{overflow-wrap:anywhere}
#portableInfo{margin:12px 0 0}
#portableState{color:var(--glow);margin-bottom:0}
#portableState:empty{display:none}
#portableName{max-width:9em;white-space:nowrap;text-overflow:ellipsis;overflow:hidden}
"""

PANEL = """
<details class="panel" id="portablePanel" open hidden>
<summary><svg viewBox="0 0 24 24" width="20" height="20" aria-hidden="true"><path d="M3 7l9-5 9 5v10l-9 5-9-5zm0 0 9 5 9-5m-9 5v10"/></svg>玩法主题<small id="portableStatus"></small></summary>
<p id="portableInfo"></p>
<small id="portableSize"></small>
<p class="note">4 MiB 无声版只支持一个鱼缸。请直接上传 aquarium.zip，无需解压。设备读取玩法配置，由本机引擎绘制画面。更新后保留上一版。</p>
<input id="portableFile" type="file" accept=".zip,application/zip" hidden>
<div class="row"><button id="portableUpload" class="primary">上传主题包</button><button id="portableUndo">回滚上一版</button></div>
<p id="portableState" class="note" role="status"></p>
</details>
"""

SCRIPT = r"""
function portableLocks(){
 const p=S&&S.portable;
 $('portableUpload').disabled=!online||busy||!p;
 $('portableUndo').disabled=!online||busy||!p||!p.undo;
}
function portablePaint(p){
 const panel=$('portablePanel');
 panel.hidden=!p;
 if(!p||panel.dataset.rev===String(p.revision))return;
 panel.dataset.rev=p.revision;
 $('portableStatus').textContent=p.ready?'已安装':'待安装';
 $('portableName').textContent=p.ready?p.name:'赛博鱼缸';
 $('portableInfo').textContent=p.ready?p.name+' · '+p.version+' · '+p.id:'未读取到有效主题包';
 $('portableSize').textContent='当前 '+(p.bytes/1024).toFixed(1)+' KiB · 单包上限 '+(p.limit/1024)+' KiB';
 if(p.ready)['feed','cast','visit','meet','scare','hearts','whale','treasure'].forEach((id,i)=>{
  const button=$(id);
  button.lastChild.nodeValue=p.actions[i];
  button.title=p.actions[i]+' · '+(p.durations[i]/1000)+' 秒';
 });
}
async function portableInstall(file){
 const p=S&&S.portable,status=$('portableState');
 if(!p||!online||busy)return;
 if(file&&file.size>p.limit){status.textContent='主题包超过 '+(p.limit/1024)+' KiB 上限';return}
 if(file&&(!/\.zip$/i.test(file.name)||file.size<100)){status.textContent='请选择完整的 aquarium.zip';return}
 if(!file&&(!p.undo||!confirm('回滚到上一版赛博鱼缸？')))return;
 clearTimeout(timer);const t=++tick;busy=true;locks();
 status.textContent=file?'正在上传并校验，请保持供电…':'正在回滚…';
 try{
  const body=new Uint8Array(8+(file?file.size:0));
  new DataView(body.buffer).setUint32(4,p.revision,true);
  if(file)body.set(new Uint8Array(await file.arrayBuffer()),8);
  const r=await get(file?'/bundle':'/bundle/rollback',body,undefined,60000);
  if(t!==tick)return;
  paint(r);
  status.textContent=(file?'已安装 ':'已回滚至 ')+r.portable.name+' · '+r.portable.version;
 }catch(e){
  if(t!==tick)return;
  if(e===401){authFail();return}
  status.textContent=({400:'上传内容不完整，请重新选择文件',403:'请从设备控制台操作',409:'主题包已变化，请确认当前版本后重试',413:'主题包过大',422:'校验或写入失败，请使用 PLY3 格式的 aquarium.zip',503:'存储区暂不可用'})[e]||'未收到确认，请查看设备当前版本后再试';
 }finally{
  if(t===tick){busy=false;locks();if(!awaiting)timer=setTimeout(()=>refresh(),500)}
 }
}
$('portableUpload').onclick=()=>$('portableFile').click();
$('portableFile').onchange=e=>{const f=e.target.files[0];e.target.value='';if(f)portableInstall(f)};
$('portableUndo').onclick=()=>portableInstall(null);
"""


def enhance(html):
    for key, value in (
        ('</style>', CSS + '</style>'),
        ('<section id="settings" hidden>', '<section id="settings" hidden>' + PANEL),
        ('浅湾<span>赛博鱼缸</span>', '赛博盒子<span id="portableName">赛博鱼缸</span>'),
        ('function locks(){', SCRIPT + 'function locks(){'),
        ('noteLocks();\n if(!S||busy||!online)return;', 'noteLocks();portableLocks();\n if(!S||busy||!online)return;'),
        ('if(modelChanged)catalog();', 'if(modelChanged)catalog();portablePaint(s.portable);'),
    ):
        if key not in html:
            raise ValueError('控制台模板缺少 ' + key)
        html = html.replace(key, value, 1)
    return html.replace('浅湾', '赛博盒子').replace("+(c3?(base?' 基础版':' 扩展版'):'')", "+' · 无声版'")
