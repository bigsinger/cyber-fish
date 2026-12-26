'use strict';
// 整个控制台仅此一份设备设置、组件、留言播放器和动画循环。
const positions=split('左上 上中 右上 左下 下中 右下'),widgetIds=split('clock weather calendar');
const sw=$('hardware'),cv=$('frame'),ctx=cv.getContext('2d',{alpha:false});
const dirs=split('从左到右 从右到左 从上到下 从下到上 随机方向');
let playing=null,continuous=false,queue=[],deadline=0,now=0;
function settings(){
 $('mode').textContent='示例 · 已连接';$('net').textContent='连接同一家庭网络后访问';
 $('address').textContent='http://192.168.1.88/';$('alias').hidden=false;
 $('alias').textContent='http://lagoon'+(profile==='s3'?'':'-'+profile)+'.local/';
 $('guide').textContent='这里仅演示地址样式，原型不会连接设备。';
 check($('lock'),model.lock);listen('lock',()=>{check($('lock'),model.lock=!model.lock);persist();toast('仅更改本地演示状态')})
}
const labels=split('赛博盒子 方寸乐园 像素星球 小小万象 掌心世界 一方小宇宙');
options($('nameDemo'),labels,0);
$('nameDemo').onchange=e=>{
 const label=labels[+e.target.value];$('brand').textContent=label;$('board').textContent=label+' · '+M.name;
 document.title=label+' · 多玩法控制台原型'
};
function hardwareInfo(){
 sw.value=profile;$('profileHint').textContent=profile==='s3'?'S3 提供六种玩法。各机型的演示进度分别保存。':profile==='c3'?'C3 仅提供赛博鱼缸，保留天气组件。':'8266 仅提供赛博鱼缸，天气组件暂不可用。'
}
listen('help',()=>{hardwareInfo();$('helpBox').showModal()});listen('closeHelp',()=>$('helpBox').close());
sw.onchange=()=>{persist();restore(sw.value);resetQueue();hardwareInfo();switchMode(model.key);$('helpBox').close()};
// 组件独立计时，不改动烟花玩法的编排。切换玩法时从当前勾选中放一朵。
let lastFx=-1,nextFx=0;
function fireFx(){
 if(!model.fxMask)return;
 const choices=modes.fireworks.list.map((_,i)=>i).filter(i=>model.fxMask&(1<<i));
 if(choices.length>1&&choices.includes(lastFx))choices.splice(choices.indexOf(lastFx),1);
 lastFx=choices[Math.floor(Math.random()*choices.length)];
 const x=128+Math.random()*224,y=130+Math.random()*68;
 nextFx=now+shoal.fireworks.globalFire(lastFx,x,y,model.games.fireworks.style)
}
function resetFx(){
 shoal.fireworks.clearGlobalFire();
 if(model.fxMask)fireFx()
}
const paintFx=fxPanel(i=>{
 const a=document.createElement('canvas');a.width=a.height=80;
 shoal.fireworks.icon(a.getContext('2d'),i);return a
},selectFx);
function selectFx(mask){
 const startOrStop=!model.fxMask||!mask;
 model.fxMask=mask;
 if(startOrStop)resetFx();
 paintFx(model);persist()
}
listen('clearFx',()=>selectFx(0));
listen('fxPlay',fireFx);
// 只在初始化时装配一次。标题负责折叠，切换玩法和勾选选项均不会重置折叠状态。
for(const id of ['displayBox','friends','fxBox','festBox','notes']){
 const group=$(id),head=group.firstElementChild,title=head.firstElementChild;
 const toggle=document.createElement('button'),body=document.createElement('div');
 head.classList.add('foldHead');
 body.className='foldBody';body.id=id+'Content';
 while(head.nextSibling)body.append(head.nextSibling);
 group.append(body);
 toggle.type='button';toggle.className='panelFold';
 toggle.setAttribute('aria-controls',body.id);
 toggle.innerHTML=window.foldIcons[id];
 toggle.append(title.textContent);
 title.replaceChildren(toggle);
 const storage='cyberbox.fold.'+id;
 function fold(closed){
  body.hidden=closed;
  group.classList.toggle('folded',closed);
  toggle.setAttribute('aria-expanded',String(!closed))
 }
 let closed=false;
 try{closed=localStorage.getItem(storage)==='1'}catch{}
 fold(closed);
 toggle.onclick=()=>{
  fold(!body.hidden);
  try{localStorage.setItem(storage,body.hidden?'1':'0')}catch{}
 }
}
function components(){
 $('decor').hidden=profile!=='s3';
 if(profile==='s3'){decorMenu();paintFx(model);festivals()}
 widgetIds.forEach((id,i)=>{
  const b=$(id),sel=b.parentElement.querySelector('select'),off=i===1&&profile==='8266';
  b.disabled=off;check(b,model.open[i]);options(sel,positions,model.slots[i]);sel.disabled=!model.open[i];sel.hidden=off;
  b.parentElement.classList.toggle('unavailable',off);
  sel.onchange=()=>{
   const pos=+sel.value,j=model.slots.findIndex((p,k)=>p===pos&&k!==i&&model.open[k]);
   if(j>=0)model.slots[j]=model.slots[i];model.slots[i]=pos;components();caption();persist()
  };
  b.onclick=()=>{const used=model.slots.filter((p,k)=>model.open[k]);
   if(!model.open[i]&&used.includes(model.slots[i]))model.slots[i]=positions.findIndex((_,k)=>!used.includes(k));
   model.open[i]=!model.open[i];components();caption();persist()
  }
 });
 $('weatherUnavailable').hidden=profile!=='8266';$('weatherOptions').hidden=!model.open[1];
 $('city').selectedIndex=model.city;$('city').onchange=()=>{model.city=$('city').selectedIndex;persist()};
 const n=model.notes;
 check($('noteAuto'),n.enabled);$('noteMinutes').value=n.minutes;$('noteDir').value=n.dir;
 $('noteFollowRow').hidden=profile!=='s3';
 check($('noteFollow'),n.follow);$('notes').classList.toggle('follow',!!n.follow);
 $('noteFollowHint').textContent=n.follow?M.name+'提示语与已选通用类型一起播放。全选、全不选或手动更改玩法类型会关闭跟随。':'切换玩法时更换提示语，保留已选通用类型。';
 $('noteGroups').replaceChildren();n.groups.forEach((g,i)=>{
  let row=document.createElement('div');row.className='noteGroup';
  row.innerHTML='<label><input type="checkbox"></label><button><span>'+html(g.name)+'</span><small>'+g.lines.length+' 条</small></button>';
  const cb=row.querySelector('input');row.classList.toggle('match',profile==='s3'&&i===currentNoteGroup());
  cb.checked=selectedNote(g,i);cb.setAttribute('aria-label',g.name);
  cb.onchange=()=>{
   // 手动改动玩法勾选时，接续可见的选择，不把之前隐藏的其他玩法带回来。
   if(followedTheme(i)){n.groups.forEach((item,k)=>item.yes=selectedNote(item,k));n.follow=false}
   g.yes=cb.checked;resetQueue();components();persist()
  };
  row.querySelector('button').onclick=()=>editNotes(i);$('noteGroups').append(row)
 });
 const checked=n.groups.filter(selectedNote).length;
 $('noteAll').disabled=checked===n.groups.length;$('noteNone').disabled=!checked;
 $('noteCount').textContent='已选 '+checked+' 类 · '+playlist().length+' 条';
 $('noteMode').value=+n.random;noteStatus()
}
options($('noteDir'),dirs,4);
for(const m of [1,5,10,15,30])$('noteMinutes').add(new Option('每 '+m+' 分钟',m));
$('player').innerHTML='<label><span id="noteOrder"></span><select id="noteMode" aria-label="播放模式"><option value="0">循环播放</option><option value="1">随机播放</option></select></label><div><button id="notePrev" aria-label="上一条">'+svg('M5 5v14m14-14v14L8 12z')+'</button><button id="notePlay" class="playerMain"></button><button id="noteNext" aria-label="下一条">'+svg('M19 5v14M5 5v14l11-7z')+'</button></div>';
function currentNoteGroup(){return 6+Object.keys(modes).indexOf(key)}
function followedTheme(i){return !!model.notes.follow&&i>=6&&i<builtInNotes()}
function selectedNote(g,i){return followedTheme(i)?i===currentNoteGroup():g.yes}
function manualNotes(){return model.notes.groups.filter((g,i)=>!followedTheme(i))}
function playlist(){
 const n=model.notes,lines=manualNotes().filter(g=>g.yes).flatMap(g=>g.lines);
 return n.follow?n.groups[currentNoteGroup()].lines.concat(lines):lines
}
function refreshPlaylist(){
 pointer=-1;queue=[];playing=null;
 if(continuous&&playlist().length)playNext(1);else continuous=false;
}
let pointer=-1;
function resetQueue(){pointer=-1;queue=[];continuous=false;playing=null;deadline=now+model.notes.minutes*60}
function playNext(step){
 const n=model.notes;
 if(!queue.length||step>0&&pointer===queue.length-1){
  queue=playlist();pointer=-1;
  if(!queue.length){continuous=false;deadline=now+60;return toast('请先选择有内容的类型')}
  if(n.random)for(let i=queue.length-1;i>0;i--){let j=Math.floor(Math.random()*(i+1));[queue[i],queue[j]]=[queue[j],queue[i]]}
 }
 pointer=pointer<0&&step<0?queue.length-1:(pointer+step+queue.length)%queue.length;
 playing={line:queue[pointer],start:now,dir:n.dir===4?Math.floor(Math.random()*4):n.dir};deadline=now+60*n.minutes;
 noteStatus()
}
function noteStatus(){
 if(tab!=='components')return;
 const n=model.notes,lines=playlist();
 $('notePrev').disabled=$('noteNext').disabled=!lines.length;
 $('notePlay').disabled=!playing&&!lines.length;
 $('notePlay').innerHTML=svg(playing?'M6 6h12v12H6z':'M6 4v16l14-8z');$('notePlay').setAttribute('aria-label',playing?'停止播放':'连续播放');
 $('noteState').textContent=playing?'播放中':!n.enabled?'定时已关':lines.length?'每 '+n.minutes+' 分钟':'暂无内容';
 const line=playing?playing.line:queue[(pointer+1)%queue.length]||lines[0];
 $('noteLine').textContent=line?noteDisplay(line):n.groups.some(selectedNote)?'请勾选有内容的类型':'未选内容，已暂停播放';
 $('noteOrder').innerHTML=svg(n.random?'M3 6h4l10 12h4m-4-4 4 4-4 4M3 18h4L17 6h4m-4-4 4 4-4 4':'M17 2l4 4-4 4M3 11V9q0-3 3-3h15M7 22l-4-4 4-4m14-1v2q0 3-3 3H3')
}
listen('notePrev',()=>playNext(-1));listen('noteNext',()=>playNext(1));listen('notePlay',()=>{if(playing){continuous=false;playing=null;noteStatus()}else{continuous=true;playNext(1)}});
listen('noteFollow',()=>{if(profile!=='s3')return;model.notes.follow=!model.notes.follow;refreshPlaylist();components();persist()});
function selectAllNotes(yes){
 model.notes.follow=false;model.notes.groups.forEach(g=>g.yes=yes);
 resetQueue();components();persist()
}
listen('noteAll',()=>selectAllNotes(true));listen('noteNone',()=>selectAllNotes(false));
listen('noteAuto',()=>{const n=model.notes;n.enabled=!n.enabled;deadline=now+60*n.minutes;components();persist()});
$('noteMode').onchange=e=>{model.notes.random=!!+e.target.value;resetQueue();noteStatus();persist()};
$('noteDir').onchange=e=>{model.notes.dir=+e.target.value;persist()};
$('noteMinutes').onchange=e=>{model.notes.minutes=+e.target.value;deadline=now+60*model.notes.minutes;noteStatus();persist()};
listen('noteAdd',()=>editNotes(-1));
function editNotes(i){
 const a=model.notes.groups,g=a[i],modal=$('noteEditor'),text=$('noteText'),name=$('noteName');
 $('noteTitle').textContent=g?'编辑类型':'添加类型';$('noteFeedback').textContent='';$('noteForm').hidden=false;
 name.value=g?.name||'';text.value=(g?.lines||[]).join('\n');name.maxLength=16;
 const lines=()=>text.value.split(/\r\n?|\n/).map(l=>l.trim()).filter(Boolean);
 function preview(){
  const at=text.selectionStart,value=text.value;
  const start=at?value.lastIndexOf('\n',at-1)+1:0,end=value.indexOf('\n',at);
  const line=value.slice(start,end<0?value.length:end).trim();
  $('noteReadout').textContent=line.includes('\\n')?noteDisplay(line):''
 }
 text.oninput=()=>{$('noteFeedback').textContent='';$('noteSize').textContent=lines().length+' 条';preview()};
 text.onkeyup=text.onclick=text.onselect=preview;text.oninput();
 $('noteSecondary').textContent='取消';$('notePrimary').textContent='保存';
 const fixed=builtInNotes();
 $('noteRemove').hidden=i<fixed;$('noteRestore').hidden=i<1||i>=fixed;
 const close=()=>modal.close();listen('noteSecondary',close);listen('noteClose',close);
 const done=()=>{resetQueue();persist();components();close()};
 listen('noteRemove',()=>{if(confirm('确定删除这个类型？')){a.splice(i,1);done()}});
 listen('noteRestore',()=>{text.value=presets[i-1].join('\n');text.oninput()});
 listen('noteImport',()=>$('noteFile').click());$('noteFile').onchange=async e=>{
  const file=e.target.files[0];e.target.value='';if(!file)return;
  try{
   const imported=await file.text();
   if(!modal.open||text.onclick!==preview)return;
   text.value=[text.value.trimEnd(),imported.trim()].filter(Boolean).join('\n');
   text.scrollTop=text.scrollHeight;text.oninput()
  }catch{if(modal.open&&text.onclick===preview)$('noteFeedback').textContent='读取失败，请选择 UTF-8 文本文件。'}
 };
 listen('notePrimary',()=>{
  const items=lines(),nm=name.value.trim(),err=t=>$('noteFeedback').textContent=t;
  if(!nm||a.some((p,j)=>j!==i&&p.name===nm))return err('请填写不重复的类型名称');
  for(const [k,line] of items.entries()){
   if(!noteDisplay(line))return err('第 '+(k+1)+' 条只有空白或换行，请补充内容');
   if([...line].length>64)return err('第 '+(k+1)+' 条超过 64 字，\\n 占两字')
  }
  if(!g&&a.length>=fixed+6)return err('已达 '+(fixed+6)+' 个类型上限');
  const next=[...a];next[g?i:a.length]={name:nm,lines:items,yes:g?g.yes:true};
  const custom=next.reduce((n,p,k)=>{
   const free=new Set(k<fixed?presets[k-1]:[]);
   return n+p.lines.filter(line=>!free.delete(line)).length
  },0);
  if(custom>32)return err('自定义留言最多 32 条');
  model.notes.groups=next;done()
 });modal.showModal()
}
// 旧版 WebKit 的 Path2D 和画布上下文都可能没有 roundRect。
// 试玩菜单需要先画猫屋和汪队的缩略图，使用相同半径的圆角路径兜底。
function roundedPath(p,x,y,w,h,r){
 if(!r)return p.rect(x,y,w,h);
 r=Math.min(r,w/2,h/2);
 p.moveTo(x+r,y);p.arcTo(x+w,y,x+w,y+h,r);p.arcTo(x+w,y+h,x,y+h,r);
 p.arcTo(x,y+h,x,y,r);p.arcTo(x,y,x+w,y,r);p.closePath()
}
// 编辑、导入和存档始终保留原始字符。仅在显示时解析 \n，不影响列表的真实分行。
function noteDisplay(line){return line.replace(/\\n/g,'\n').trim()}
function notePages(c,line){
 const rows=[];
 // 先保留作者指定的分行（含中间空行），再按当前浏览器字体的实际宽度软折行。
 for(const paragraph of noteDisplay(line).split('\n')){
  let row='';
  for(const ch of paragraph){
   if(row&&c.measureText(row+ch).width>408){rows.push(row);row=''}
   row+=ch
  }
  rows.push(row)
 }
 const pages=[];
 for(let i=0;i<rows.length;){
  while(i<rows.length&&!rows[i])i++;
  if(i===rows.length)break;
  const lines=rows.slice(i,i+7);i+=lines.length;
  const width=36+Math.max(94,...lines.map(s=>c.measureText(s).width));
  // 每页进出各 600ms，停留时间再按本页字数增加。
  const seconds=[...lines.join('')].reduce((n,ch)=>n+(ch.codePointAt(0)<0x3000?0.065:0.175),3.6);
  pages.push({lines,width,seconds})
 }
 return pages
}
function drawNotePages(c,item,elapsed){
 if(!item.pages)item.pages=notePages(c,item.line);
 for(const {lines,width,seconds} of item.pages){
  if(elapsed>=seconds){elapsed-=seconds;continue}
  const h=31*lines.length+20,sideways=item.dir<2;
  const u=Math.max(0,1-Math.min(elapsed,seconds-elapsed)/.6);
  const direction=item.dir&1?-1:1;
  const shift=direction*(elapsed<.6?-1:1)*u*u*(3-2*u);
  const x=240+(sideways?shift*(242+width/2):0),y=240+(sideways?0:shift*(184+h/2));
  c.save();
  // 预留顶部和底部信息栏，移动中的卡片也不能遮挡时间和天气。
  c.beginPath();c.rect(0,58,480,364);c.clip();
  c.beginPath();roundedPath(c,x-width/2,y-h/2,width,h,14);
  c.fillStyle='#041831cb';c.fill();c.strokeStyle='#71d6ce99';c.lineWidth=1.5;c.stroke();
  c.fillStyle='#fff6d8';
  lines.forEach((s,k)=>{if(s)c.fillText(s,x,y+(k-(lines.length-1)/2)*31,408)});
  c.restore();
  return true
 }
 return false
}
function overlay(c){
 const date=new Date(),num=i=>String(i).padStart(2,'0');
 const label=[num(date.getHours())+':'+num(date.getMinutes()),['多云 22°C','晴 24°C','晴 15°C','小雨 26°C'][model.city],
  num(date.getMonth()+1)+'/'+num(date.getDate())+' 周'+'日一二三四五六'[date.getDay()]];
 c.save();c.textAlign='center';c.textBaseline='middle';c.font='600 17px "Microsoft YaHei",sans-serif';
 model.slots.forEach((pos,i)=>{
  if(!model.open[i])return;
  const x=[73,240,407][pos%3],y=pos<3?31:449,w=c.measureText(label[i]).width+27;
  c.fillStyle='#021827aa';c.beginPath();if(c.roundRect)c.roundRect(x-w/2,y-17,w,34,10);else roundedPath(c,x-w/2,y-17,w,34,10);
  c.fill();c.fillStyle='white';c.fillText(label[i],x,y)
 });
 if(!playing&&model.notes.enabled&&now>deadline&&model.notes.groups.some((g,i)=>selectedNote(g,i)&&g.lines.length))playNext(1);
 if(playing){
  const {line,dir,start}=playing;
  c.font='bold 22px "Microsoft YaHei",sans-serif';
  const multiline=line.includes('\\n');
  const w=multiline?0:c.measureText(line).width;
  const p=(now-start)/(dir<2?5+w/95:6.5);
  const active=multiline?drawNotePages(c,playing,now-start):p<1;
  if(!active){playing=null;if(continuous)playNext(1);else noteStatus()}
  else if(!multiline){
   c.lineJoin='round';c.strokeStyle='#021423cc';c.lineWidth=5;c.fillStyle='#fff6d8';
   if(dir<2){const x=(dir===0?p:1-p)*(480+w)-w/2;c.strokeText(line,x,236);c.fillText(line,x,236)}
   else{
    const parts=Array.from(line).join('').match(/.{1,17}/gu)||[];
    const y=(dir===2?p:1-p)*(520+parts.length*31)-parts.length*31-20;
    parts.forEach((v,i)=>{c.strokeText(v,240,y+i*31);c.fillText(v,240,y+i*31)})
   }
  }
 }
 c.restore()
}
// 组合按背景和画风编号。只在启用或手动改主题、背景、画风时重新计一轮。
const visited=new Set();
function resetTour(resume=false){
 visited.clear();
 if(!model.tour){delete model.route;return}
 lastChange=[now,now];
 const current=V.bg*M.look.length+looks().indexOf(V.style),a=model.route;
 if(resume&&Array.isArray(a)&&a[a.length-1]===current&&a.every(i=>Number.isInteger(i)&&i>=0&&i<M.bg.length*M.look.length)){
  for(const i of a)visited.add(i)
 }else{
  visited.add(current);model.route=[current]
 }
}
function tickTour(){
 const rows=M.bg.length,cols=M.look.length;
 const bg=rows>1&&now>=lastChange[0]+60*model.mins[0],style=now>=lastChange[1]+60*model.mins[1];
 if(!bg&&!style)return;
 if(visited.size>=rows*cols){
  const ids=Object.keys(modes);
  return switchMode(ids[(ids.indexOf(key)+1)%ids.length])
 }
 if(bg)lastChange[0]+=60*model.mins[0];
 if(style)lastChange[1]+=60*model.mins[1];
 const order=looks(),r=(V.bg+bg)%rows,c=(order.indexOf(V.style)+style)%cols;
 // 与固件 boxtour::Round 一致。仅换景时先试同画风，其他情况先试同背景。
 for(let i=0;i<rows*cols;i++){
  const x=(r+(style?Math.floor(i/cols):i))%rows;
  const y=(c+(style?i:Math.floor(i/rows)))%cols;
  const next=x*cols+y;
  if(visited.has(next))continue;
  visited.add(next);model.route.push(next);V.bg=x;V.style=order[y];break
 }
 refreshLook()
}
function tickRotation(){
 if(model.tour)return tickTour();
 model.cycles.forEach((on,n)=>{
  if(!on||now-lastChange[n]<model.mins[n]*60)return;
  const a=n?looks():key==='fish'?allowed():M.bg.map((_,i)=>i);
  if(a.length<2){lastChange[n]=now;return}
  apply(n,a[(a.indexOf(n?V.style:V.bg)+1)%a.length])
 })
}
function animate(time){
 const dt=Math.min(.08,(time-(animate.last||time))/1000);
 if(time-animate.last<1000/50){requestAnimationFrame(animate);return}
 animate.last=time;now+=dt;V.t+=dt;V.dt=dt;
 tickRotation();
 if(model.fxMask&&now>=nextFx)fireFx();
 ctx.save();ctx.translate(240,240);ctx.rotate(model.angle*Math.PI/180);ctx.scale(model.mirror?-1:1,1);ctx.translate(-240,-240);
 ctx.save();P.draw(ctx,V);ctx.restore();
 if(profile==='s3')shoal.fireworks.paintGlobal(ctx,V);
 if(V.fest||model.props.length){
  ctx.save();
  if(key==='space')ctx.globalAlpha=.49;
  if(V.fest)drawFestival(ctx,V.fest,now);
  if(key==='space')ctx.globalAlpha=.68;
  if(model.props.length)drawProps(ctx,V);
  ctx.restore()
 }
 if(model.mirror){ctx.translate(480,0);ctx.scale(-1,1)}
 overlay(ctx);ctx.restore();
 if(model.bright<100){ctx.fillStyle='rgba(0,0,0,'+(1-model.bright/100)+')';ctx.fillRect(0,0,480,480)}
 requestAnimationFrame(animate)
}
function localPoint(e){
 const r=cv.getBoundingClientRect(),dx=(e.clientX-r.left)*480/r.width-240,dy=(e.clientY-r.top)*480/r.height-240,a=model.angle*Math.PI/180;
 return [240+(model.mirror?-1:1)*(Math.cos(a)*dx+Math.sin(a)*dy),240+Math.cos(a)*dy-Math.sin(a)*dx]
}
wireProps(cv);
cv.onclick=e=>{
 const [x,y]=localPoint(e);if(touchedProp(x,y))return;
 toast(P.hit(x,y,V));previewCue(0);
 if(tab==='pets'&&key==='fish')pets();stats();persist()
};
cv.tabIndex=0;cv.onkeydown=e=>{if(e.key==='Enter'){toast(P.hit(240,240,V));previewCue(0);persist()}};
listen('capture',()=>{const a=document.createElement('a');a.href=cv.toDataURL('image/webp',.92);a.download=M.name+'-'+M.bg[V.bg]+'.webp';a.click()});
listen('expand',()=>{$('cinema').append(cv);$('cinema').showModal();document.documentElement.classList.add('enlarged')});
listen('shrink',()=>$('cinema').close());$('cinema').onclose=()=>{$('stage').append(cv);document.documentElement.classList.remove('enlarged')};
document.addEventListener('visibilitychange',()=>{if(document.hidden)persist()});
window.addEventListener('pagehide',persist);
window.addEventListener('load',()=>{
 restore('s3');if(location.hash==='#c3')restore('c3');if(location.hash==='#8266')restore('8266');
 resetQueue();
 const show=location.hash.slice(1);
 // 评审直达链接仅指定打开的玩法，沿用该玩法已有存档。
 switchMode(profile==='s3'&&hasMode(show)?show:model.key);
 if(location.hash==='#choose')showMenu(true);requestAnimationFrame(animate);setInterval(stats,450);setInterval(persist,8000)
})
