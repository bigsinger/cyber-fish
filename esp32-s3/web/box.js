// S3 专用。所有动作都等待 /control 的真实应答，以板端返回的状态刷新界面。
const box=(()=>{
 const split=s=>s.split(' ');
 /* PLAYLIST */
 const ids=Object.keys(modes),games=Object.values(modes);
 const holidays=split('原景 春节 圣诞 中秋 生日 国庆'),props=split('圣诞树 雪人 小企鹅 垂耳兔 小狐狸 水豚');
 const effects=['随机喂食、钓鱼和鱼群来访','按选中的花型自动燃放烟花','随机晴雨和小动物来访','猫咪自由活动','狗狗自主玩耍','随机轮播选中的星座，流星不时划过'];
 const firstIcon=[0,1,16,22,28,36],firstScene=[0,66,69,72,75,78];
 const fishTab=$('tab-pets').innerHTML,fishDock=document.querySelector('.dock>svg path').getAttribute('d');
 const actions=[...all('.actions button')],fishActions=actions.map(b=>b.innerHTML);
 const extra=$('air').previousElementSibling,fishExtra=extra.innerHTML;
 const send=(op,a=0,b=0)=>command('box',op,a,b);
 const info=()=>S?.game;
 const direct=()=>{const g=info();return !!g&&!!(g.mode||g.fest||g.props.length||g.fx||g.burst)};
 const svg=d=>'<svg aria-hidden="true" viewBox="0 0 24 24"><path d="'+d+'"/></svg>';
 let n=-1,m,group=1,drag=null,skipTap=false;
 function tile(i,cls=''){
  const el=document.createElement('i');el.className='tile '+cls;el.setAttribute('aria-hidden','true');
  el.style.setProperty('--tile',(i%10)*100/9+'% '+Math.floor(i/10)*100/9+'%');return el
 }
 function add(parent,text,fn,cls='',art=-1){
  const b=document.createElement('button');b.type='button';b.className=cls;b.innerHTML=text;b.onclick=fn;
  if(art>=0)b.prepend(tile(art,cls==='pet'||cls==='skyPick'?'cellArt':''));
  parent.append(b);return b
 }
 function menu(open){
  $('modes').hidden=!open;$('play').setAttribute('aria-expanded',open);
  if(open)$('modes').querySelector('[aria-selected=true]')?.focus({preventScroll:true})
 }
 function hide(){fireCue.stop();menu(false);$('play').disabled=true}
 games.forEach((d,i)=>{
  const b=add($('modes'),'<div>'+d.name+'<small>'+d.desc+'</small></div>',()=>{
   menu(false);$('play').focus();if(n!==i)send(0,i)
  },'',firstScene[i]);b.setAttribute('role','option')
 });
 $('play').onclick=()=>menu($('modes').hidden);
 document.addEventListener('pointerdown',e=>{if(!e.target.closest('#switcher'))menu(false)});
 $('switcher').onfocusout=e=>{if(!$('switcher').contains(e.relatedTarget))menu(false)};
 $('switcher').onkeydown=e=>{
  if(e.key==='Escape'){menu(false);$('play').focus()}
  if(!['ArrowDown','ArrowUp'].includes(e.key))return;e.preventDefault();
  if($('modes').hidden)return menu(true);
  const a=[...all('#modes button')];a[(a.indexOf(document.activeElement)+(e.key==='ArrowUp'?-1:1)+a.length)%a.length].focus()
 };
 // 仅锁住玩法类型的复选框。保留手动选择位，关闭跟随后恢复。
 const themeBits=((1<<games.length)-1)<<6;
 const lockedTheme=el=>!!S.notes.follow&&el.type==='checkbox'&&!!(themeBits&(1<<el.value));
 function followNotes(z){
  $('noteFollow').setAttribute('aria-checked',String(!!z.follow));
  $('notes').classList.toggle('follow',!!z.follow);
  $('noteFollowHint').textContent=z.follow?m.name+'提示语与已选通用类型一起播放。'+(z.enabled?'':'定时请打开上方开关。'):'切换玩法时更换提示语，保留已选通用类型。'
 }
 function manualBits(){
  return ((1<<library.names.length)-1)&(S.notes.follow?~themeBits:-1)
 }
 function allNotesLabel(){
  const bits=manualBits(),z=S.notes;
  $('noteAll').textContent=((z.mask&bits)===bits?'取消全选':'全选')+(z.follow?'通用':'')
 }
 $('noteFollow').onclick=()=>command('notefollow',+!S.notes.follow);
 $('noteAll').onclick=()=>{
  const bits=manualBits(),mask=S.notes.mask;
  selectNotes((mask&bits)===bits?mask&~bits:mask|bits)
 };
 function markNotes(){all('#noteGroups .noteGroup').forEach((row,k)=>row.classList.toggle('match',k===6+n))}
 function select(mask){
  if(mask)return send(3,mask);
  message('至少保留一种'+m.noun);selection()
 }
 function items(){
  const tank=$('tank');
  $('skyTools')?.remove();$('progress')?.remove();$('quick')?.remove();
  tank.replaceChildren();delete tank.dataset.version;
  tank.classList.toggle('collection',!!n);tank.classList.toggle('pack',n===4);tank.classList.toggle('skyList',n===5);
  if(!n)return;
  if(n===5){
   const tools=document.createElement('div');tools.id='skyTools';tank.before(tools);
   ['黄道十二','常见星座'].forEach((name,i)=>choose(add(tools,name,()=>{group=i;items();selection()},'choice'),group===i));
   const bits=4095<<(group*12);
   add(tools,'',()=>{const a=info().mask;select((a&bits)===bits?a&~bits:a|bits)},'groupLink');
   for(let i=group*12;i<group*12+12;i++){
    const [name,en]=stars[i],row=document.createElement('div');row.className='skyItem';
    const btn=add(row,'<span><b>'+name+'</b><small>'+en+'</small></span>',()=>send(10,i),'skyPick',firstIcon[n]+i);
    btn.dataset.star=i;
    const check=document.createElement('input');check.type='checkbox';check.setAttribute('aria-label','轮播'+name);
    check.onchange=()=>select(info().mask^(1<<i));row.append(check);tank.append(row)
   }
  }else{
   m.list.forEach((name,i)=>add(tank,'<b>'+name+'</b>',()=>select(info().mask^(1<<i)),'pet',firstIcon[n]+i));
   tank.insertAdjacentHTML('afterend','<div class="row div" id="progress"></div>');
   add($('pets'),'去互动　→',()=>page('interact'),'primary full').id='quick'
  }
 }
 function selection(){
  if(!n)return;
  const g=info(),a=g.mask;
  const count=m.list.filter((_,i)=>a&(1<<i)).length;
  $('tcount').textContent=m.section+'　'+count+' / '+m.list.length;
  $('tip').textContent=n===5?'点星图查看，勾选后轮播。可在「全局」暂停。':m.hint;
  if(n===5){
   const bits=4095<<(group*12);
   $('skyTools').lastElementChild.textContent=(a&bits)===bits?'取消本组':'选中本组';
   all('#tank .skyPick').forEach(b=>{
    const i=+b.dataset.star,on=!g.quiz&&i===g.star;
    b.classList.toggle('current',on);b.setAttribute('aria-current',String(on));
    b.nextElementSibling.checked=!!(a&(1<<i))
   })
  }else{
   all('#tank button').forEach((b,i)=>choose(b,a&(1<<i)));
   $('progress').textContent=n===1?'已选 '+count+' 种花型':n===2?'成熟 '+g.ripe+' / 12　·　已收获 '+g.harvest+' 份':'已抚摸 '+g.pats+' 次'
  }
 }
 function layout(){
  if(!n)return;
  $('categories').hidden=true;$('themes').replaceChildren();$('themes').classList.remove('one');
  m.bg.forEach((label,i)=>{
   const b=add($('themes'),label,()=>send(1,i),'scene');
   const pic=tile(i<3?firstScene[n]+i:0);
   if(i>=3){pic.classList.add('solid');pic.style.setProperty('--base',['#092334','#fff','#000'][i-3])}
   b.prepend(pic)
  });
  $('styles').replaceChildren();
  m.look.forEach((label,i)=>add($('styles'),'<i class="swatch" style="background:linear-gradient(105deg,'+m.color[i].split(' ').join(',')+')"></i>'+label,()=>send(2,i),'choice'))
 }
 holidays.forEach((name,i)=>add($('fests'),name,()=>send(5,i),'scene',79+i));
 props.forEach((name,i)=>add($('props'),name,()=>{
  const a=info().props,has=a.some(p=>p[0]===i);
  if(!has&&a.length>=3)return message('最多摆放三种，点已选的可以移除');
  send(8,i,has?0:1)
 },'scene',60+i));
 $('clearProps').onclick=()=>send(8,0,2);
 $('tour').onclick=()=>send(11,+!info().tour);
 const paintFx=fxPanel(i=>tile(firstIcon[1]+i),mask=>send(13,mask));
 $('clearFx').onclick=()=>send(13,0);
 $('fxPlay').onclick=()=>send(14);
 function enter(s,reset){
  const g=s.game;
  if(!reset&&n===g.mode)return;
  fireCue.stop();
  n=g.mode;m=games[n];group=g.quiz?1:g.star>=12?1:0;
  if(reset||!n)catalog(); // 直接启动在其他玩法时也需初始化设备地址和鱼缸目录。
  menu(false);stopPreview();cancelDrag();if(['pets','layout','interact'].includes(tab))$('pane').scrollTop=0;$('sheet').close();
  document.body.dataset.mode=ids[n];document.title='赛博盒子 · '+m.name;
  $('play').querySelector('b').textContent=m.name;
  all('#modes button').forEach((b,i)=>b.setAttribute('aria-selected',String(n===i)));
  $('tab-pets').innerHTML=n?svg(m.glyph)+m.noun:fishTab;
  document.querySelector('.dock>svg path').setAttribute('d',m.glyph||fishDock);
  frame.title=m.hint;frame.setAttribute('aria-label',m.name+'预览，'+m.hint);
  $('gameHint').textContent=m.hint;
  $('add').hidden=$('box').hidden=$('bcount').hidden=$('bcount').nextElementSibling.hidden=!!n;
  $('categories').hidden=!!n;$('skyHint').hidden=n!==5;
  $('themes').classList.toggle('sky',n===5);
  $('layout').querySelector('h2').textContent=n?'场景背景':'鱼缸背景';
  $('stylesBox').querySelector('h2').textContent=n===1?'烟花色彩':m.noun+'画风';
  $('autoHelp').textContent=m.name+' · '+effects[n];
  actions.forEach((b,i)=>{
   b.innerHTML=n?modeIcons[ids[n]][i]+m.act[i]:fishActions[i];b.title=m.act[i];
   b.onclick=()=>{
    b.classList.add('fired');setTimeout(()=>b.classList.remove('fired'),400);
    if(n)send(6,i);else command(b.dataset.op)
   }
  });
  extra.innerHTML=n?svg(m.glyph)+m.extra:fishExtra;$('air').setAttribute('aria-label',m.extra);
  $('air').onclick=()=>n?send(4,+!info().extra):command('air',+!S.air);
  items();layout();markNotes()
 }
 function paint(s){
  const g=s.game,r=s.resources;
  if(r&&r.app&&r.slot>=r.app){
   $('memory').hidden=false;
   const kib=b=>(b/1024).toFixed(1)+' KiB',mib=b=>(b/1048576).toFixed(2)+' MiB';
   const free=(h,fmt)=>fmt(h.free)+' · 最低 '+fmt(h.min);
   const left=r.slot-r.app;
   $('slotLeft').textContent=(100*r.app/r.slot).toFixed(1)+'% 已用 · 余 '+(left>=1048576?mib(left):kib(left));
   $('sramLeft').textContent=free(r.sram,kib);
   $('psramLeft').textContent=free(r.psram,mib)
  }
  if(!g.ready){$('issues').hidden=false;$('issues').textContent='未检测到赛博盒子美术包，仅开放赛博鱼缸。'}
  $('decor').hidden=$('tourBox').hidden=!g.ready;
  $('tour').setAttribute('aria-checked',String(!!g.tour));
  $('tourStep').textContent=g.tour&&g.total?g.step+' / '+g.total+' 组':'';
  $('clockHint').textContent=(g.tour?'两项已联动，间隔可调。关闭自动切换主题后可分别开关。':'仅在当前玩法内轮换。')+(n===5?'星海只按画风间隔轮换。':'');
  if(g.tour)for(const id of ['cycle','styleCycle'])$(id).setAttribute('aria-checked','true');
  $('workshop').hidden=!!n||s.style!==4;
  if(g.ready)paintFx(g);
  all('#fests button').forEach((b,i)=>choose(b,g.fest===i));
  all('#props button').forEach((b,i)=>choose(b,g.props.some(p=>p[0]===i)));
  if(n){
   $('where').textContent=m.bg[g.bg];
   $('caption').textContent=m.bg[g.bg]+' · '+m.look[g.style];
   all('#themes button').forEach((b,i)=>choose(b,g.bg===i));
   all('#styles button').forEach((b,i)=>choose(b,g.style===i));
   $('air').setAttribute('aria-checked',String(!!g.extra));
   fireCue.hint(m.hint+(n===1&&g.bg>=3?' 素色背景不显示水面倒影。':''));
   if(n===1)fireCue.play(g.show,g.remain);
   $('activity').textContent=m.name;
   selection()
  }
  if(g.fest)$('caption').textContent=holidays[g.fest]+' · '+$('caption').textContent
 }
 function locks(){
  const g=info(),off=busy||!online||!g;
  $('play').disabled=off||!g.ready;
  if(!g)return;
  if(off||!g.ready)menu(false);
  all('#tank input').forEach(c=>c.disabled=off);
  $('fxPlay').disabled=$('clearFx').disabled=off||!g.fxMask;
  $('clearProps').disabled=off||!g.props.length;
  $('cycle').disabled=$('styleCycle').disabled=off||!!g.tour;
  if(!n)return;
  actions.forEach(b=>b.disabled=off);
  $('air').disabled=off||(n===1&&g.bg>=3);
  if(n===5)$('themes').firstChild.disabled=true
 }
 function report(s){
  const now=performance.now();
  if(!s.ready){s.measured=now;s.frames=0;rates()}
  else if(now-s.measured>=1000){rates(Math.round((s.frames+1)*1000/(now-s.measured)));s.frames=0;s.measured=now}
  else s.frames++
 }
 function point(e){
  const r=frame.getBoundingClientRect(),pos=x=>Math.min(239,Math.max(0,Math.floor(x*240)));
  const x=pos((e.clientX-r.left)/r.width);
  return [S.mirror?239-x:x,pos((e.clientY-r.top)/r.height)]
 }
 function cancelDrag(){drag?.el.remove();drag=null}
 function propAt(x,y){
  return info().props.slice().reverse().find(([k,px,py])=>Math.hypot(px-x,py-y)<(k?22:36))
 }
 function tap(e){
  if(skipTap){skipTap=false;return true}
  if(!online||busy||!stream?.ready)return true;
  const xy=point(e);
  if(!n&&!propAt(...xy))return false; // 鱼缸空处保留原有投喂坐标
  send(7,...xy);return true
 }
 frame.onpointerdown=e=>{
  skipTap=false;
  if(!online||busy||!stream?.ready||!e.isPrimary)return;
  const [x,y]=point(e);
  const p=propAt(x,y);
  if(!p)return;
  const el=tile(60+p[0]);el.id='propDrag';el.hidden=true;
  frame.parentNode.append(el);
  drag={p,el,id:e.pointerId,x,y};frame.setPointerCapture(e.pointerId)
 };
 frame.onpointermove=e=>{
  if(!drag||drag.id!==e.pointerId)return;
  const {p,el,x,y}=drag,[a,b]=point(e),r=frame.getBoundingClientRect();
  if(Math.hypot(a-x,b-y)<3&&!skipTap)return;
  skipTap=true;
  const r0=p[0]?21:35;
  const clamp=v=>Math.max(r0,Math.min(239-r0,v));
  drag.left=clamp(p[1]+a-x);drag.top=clamp(p[2]+b-y);
  el.hidden=false;el.style.width=Math.round(r.width*(p[0] ? .18 : .3))+'px';
  el.style.left=frame.offsetLeft+(S.mirror?239-drag.left:drag.left)*r.width/240+'px';
  el.style.top=frame.offsetTop+drag.top*r.height/240+'px'
 };
 frame.onpointerup=e=>{
  if(!drag||drag.id!==e.pointerId)return;
  if(skipTap)send(9,drag.p[0],drag.left+256*drag.top);
  cancelDrag()
 };
 frame.onlostpointercapture=frame.onpointercancel=cancelDrag;
 hide();
 return {direct,enter,paint,markNotes,lockedTheme,followNotes,allNotesLabel,locks,hide,tap,report}
})();
