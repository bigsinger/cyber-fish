// S3 专用。所有动作都等待 /control 的真实应答，以板端返回的状态刷新界面。
const box=(()=>{
 const split=s=>s.split(' ');
 /* PLAYLIST */
 const ids=Object.keys(modes),games=Object.values(modes);
 const holidays=split('原景 春节 圣诞 中秋 生日 国庆'),props=split('圣诞树 雪人 小企鹅 垂耳兔 小狐狸 水豚 小号蛋糕 中号蛋糕 大号蛋糕').concat(window.sceneAccents.names);
 // 原点缀的图块和编号保持不变，蛋糕追加在节日预览之后。
 const propIcon=k=>k<9?tile(k<6?60+k:85+k-6):window.sceneAccents.icon(k);
 // 以 240 点屏幕为准，和固件共用可见边界与树冠、蜡烛上方的命中规则。
 const propBounds=[[72,81],[21,21],[21,21],[21,21],[21,21],[21,21],[40,52],[60,61],[80,82]].concat(window.sceneAccents?.bounds||[]);
 function propHit(k,dx,dy){
  const [w,h]=propBounds[k];
  dx=Math.abs(dx);
  if(k>0&&k<6)return dx*dx+dy*dy<22*22;
  if(dx>w||Math.abs(dy)>h)return false;
  if(k>=9)return true;
  if(!k)return dx<=Math.min(72,16+Math.floor(Math.max(0,dy+65)*.46));
  if(dy<-Math.floor(h/3))return dx<=[11,30,40][k-6];
  return k!==8||dy>=6||dx<=50
 }
 const effects=['随机喂食、钓鱼和鱼群来访','按选中的花型自动燃放烟花','随机晴雨和小动物来访','伙伴自主玩耍','牧群漫步与风雨变化','随机轮播选中的星座，流星不时划过','夜市开张与游客走动','当前站点载具进出','光影和花雨交替'];
 const firstIcon=[0,1,16,22,0,36],firstScene=[0,66,69,72,0,78];
 function picture(k){
  const a=document.createElement('i');a.className='tile worldThumb';
  a.style.backgroundImage='url('+worldTiles[k]+')';a.setAttribute('aria-hidden','true');return a
 }
 const fishDock=document.querySelector('.dock>svg path').getAttribute('d');
 const actions=[...all('.actions button')],fishActions=actions.map(b=>b.innerHTML);
 const extra=$('air').previousElementSibling,fishExtra=extra.innerHTML;
 const send=(op,a=0,b=0)=>command('box',op,a,b);
 const info=()=>S?.game;
 const gameName=()=>S?.bundles?.items?.find(x=>x.slot===info()?.bundle)?.name||(info()?.bundle===255?'基础鱼缸':m.name);
 const direct=()=>{const g=info();return !!g&&!!(g.mode||g.localActive||g.fest||(g.props.length&&!S.dynamic)||g.fx||g.burst||S?.sound?.power?.enabled)};
 const svg=d=>'<svg aria-hidden="true" viewBox="0 0 24 24"><path d="'+d+'"/></svg>';
 let n=-1,m,slot,bundleTitle,group=1,atlas,drag=null,skipTap=false;
 function tile(i,cls=''){
  const el=document.createElement('i');el.className='tile '+cls;el.setAttribute('aria-hidden','true');
  el.style.setProperty('--tile',(i%10)*100/9+'% '+Math.floor(i/10)*100/9+'%');return el
 }
 function add(parent,text,fn,cls='',art=-1){
  const b=document.createElement('button');b.type='button';b.className=cls;b.innerHTML=text;b.onclick=fn;
  if(art>=0)b.prepend(tile(art));
  parent.append(b);return b
 }
 function menu(open){
  $('modes').hidden=!open;$('play').setAttribute('aria-expanded',open);
  if(open){
   const panel=$('modes');
   const current=panel.querySelector('[aria-selected=true]:not([hidden]):not(:disabled)')||panel.querySelector('button:not([hidden]):not(:disabled)');
   current?.focus({preventScroll:true})
  }
 }
 function hide(){fireCue.stop();menu(false);$('play').disabled=true}
 games.forEach((d,i)=>{
  const b=add($('modes'),'<div>'+d.name+'<small>'+d.desc+'</small></div>',()=>{
   menu(false);$('play').focus();if(n!==i)send(0,i)
  },'',d.tiles?-1:firstScene[i]);if(d.tiles)b.prepend(picture(d.tiles[0]));b.setAttribute('role','option')
 });
 bindModeMenu(menu);
 // 通用类型可与当前玩法共同轮播。手动选取玩法类型时，以屏幕上的勾选为准。
 const themeBits=((1<<games.length)-1)<<6;
 function followNotes(z){
  $('noteFollow').setAttribute('aria-checked',String(!!z.follow));
  $('notes').classList.toggle('follow',!!z.follow);
  $('noteFollowHint').textContent=z.follow?gameName()+'提示语与已选通用类型一起播放。全选、全不选或手动更改玩法类型会关闭跟随。':'切换玩法时更换提示语，保留已选通用类型。'
 }
 function chooseNote(f){
  const z=S.notes,bit=1<<f,manual=!!(themeBits&bit);
  selectNotes((manual?z.effective:z.mask)^bit,manual)
 }
 $('noteFollow').onclick=()=>command('notefollow',+!S.notes.follow);
 function markNotes(){all('#noteGroups .noteGroup').forEach((row,k)=>row.classList.toggle('match',k===6+n))}
 function bulk(all){
  return n===5?send(15,6,+all):send(3,all?(1<<m.list.length)-1:0)
 }
 $('elementsAll').onclick=()=>bulk(true);
 $('elementsNone').onclick=()=>bulk(false);
 const selectedCount=()=>n===5?stars.reduce((sum,_,i)=>sum+!!(info().skyMasks[i>>>5]&(1<<(i&31))),0):
   m.list.reduce((sum,_,i)=>sum+!!(info().mask&(1<<i)),0);
 // 仅绘制当前页的缩略图。沿用 S3 的星点与连线，不再扩展静态图集。
 function starIcon(ctx,i){
  const [dots,paths]=charts[i],w=Math.max(...dots.map(d=>d[0])),h=Math.max(...dots.map(d=>d[1]));
  const k=Math.min(64/w,58/h),pts=dots.map(([x,y])=>[40+(x-w/2)*k,40+(y-h/2)*k]);
  const col=['#91cbff','#ffc269','#74efcb'][i%3];
  ctx.beginPath();ctx.lineWidth=2;ctx.strokeStyle=col;
  for(const path of paths.split(' '))for(let j=0;j<path.length;j++){
   const p=pts[path.charCodeAt(j)-97];if(j)ctx.lineTo(...p);else ctx.moveTo(...p)
  }
  ctx.stroke();ctx.fillStyle='#fff';ctx.shadowColor=col;ctx.shadowBlur=5;
  pts.forEach(([x,y],j)=>{ctx.beginPath();ctx.arc(x,y,1.4+dots[j][2]*.32,0,Math.PI*2);ctx.fill()})
 }
 function items(){
  const tank=$('tank');
  atlas=null;$('skyTools')?.remove();tank.replaceChildren();
  tank.classList.toggle('collection',!!n);tank.classList.toggle('pack',n===3);tank.classList.toggle('skyList',n===5);
  $('tip').textContent=n===6?'摊位和游客可以分别勾选。':n===7?'每种载具在对应的站点出现。':
   n===1?'勾选花型参与自动燃放。':n===2?'勾选要种植的作物。':n?'勾选要显示的元素。':'点卡片选择鱼种，点等级可查看详情、改名和互动。';
  if(n===5){
   atlas=skyGrid(group,stars,starIcon,i=>{group=i;items();selection();locks()},i=>send(10,i),(i,bits)=>send(15,i,bits),message)
  }else{
   m.list.forEach((name,i)=>{
    collectionHeading(m,tank,i);
    const card=document.createElement('div'),label=document.createElement('label'),check=document.createElement('input');
    const title=document.createElement('b'),sym=n===3?null:m.symbols?.[i];
    card.className='elementCard';
    label.className='pet';check.type='checkbox';check.setAttribute('aria-label',name);
    check.onchange=async()=>{if(!await send(3,info().mask^(1<<i))&&S)selection()};
    title.textContent=name;label.append(check);
    if(!n){
     const img=document.createElement('i');img.className='icon';icon(img,i);label.append(img)
    }else if(sym){
     const text=document.createElement('span');text.setAttribute('aria-hidden','true');text.className='symbol';text.textContent=sym;label.append(text)
    }else label.append(tile(n===3&&i>=14?88+i-14:firstIcon[n]+i,'cellArt'));
    label.append(title);card.append(label);tank.append(card);
    if(!n){
     const edit=add(card,'',()=>{const p=S.tank.find(a=>a[1]===i);if(p)dialog(p[0])},'fishInfo');
     edit.hidden=true
    }
   })
  }
 }
 function selection(){
  const g=info(),a=g.mask;
  if(n===5){
   atlas.paint(i=>g.skyMasks[i>>>5]&(1<<(i&31)));
   atlas.current(!selectedCount()?-2:g.quiz?-1:g.star)
  }else{
   $('tcount').textContent='已选 '+selectedCount()+' / '+m.list.length;
   all('#tank .elementCard').forEach((card,i)=>{
    const on=!!(a&(1<<i)),check=card.querySelector('input');
    card.classList.toggle('sel',on);check.checked=on;
    if(!n){
     const p=on&&S.tank.find(a=>a[1]===i),edit=card.querySelector('.fishInfo');
     edit.hidden=!p;
     if(p){
      const title=(p[7]?p[7]+' · ':'')+'Lv. '+p[3];
      if(edit.textContent!==title){edit.textContent=title;edit.setAttribute('aria-label',m.list[i]+' · '+title+' · 详情')}
     }
    }
   })
  }
  $('progress').textContent=n===2?'成熟 '+g.ripe+' / 12　·　已收获 '+g.harvest+' 份':n===3?'已抚摸 '+g.pats+' 次':'';
 }
 function layout(){
  $('faithGroups')?.remove();
  if(!n)return;
  $('categories').hidden=true;$('themes').replaceChildren();$('themes').classList.remove('one');
  m.bg.forEach((label,i)=>{
   const b=add($('themes'),label,()=>send(1,i),'scene');
   const full=n===5?1:m.bg.length-3;
   const pic=i<full&&m.tiles?picture(m.tiles[i]):tile(i<full?firstScene[n]+i:0);
   if(i>=full){pic.classList.add('solid');pic.style.setProperty('--base',['#092334','#fff','#000'][i-full])}
   b.prepend(pic)
  });
  faithTabs(m,info()?.bg??0);
  $('styles').replaceChildren();
  m.look.forEach((label,i)=>add($('styles'),'<i class="swatch" style="background:linear-gradient(105deg,'+m.color[i].split(' ').join(',')+')"></i>'+label,()=>send(2,i),'choice'))
 }
 holidays.forEach((name,i)=>add($('fests'),name,()=>send(5,i),'scene',79+i));
 props.forEach((name,i)=>add($('props'),name,()=>{
  const a=info().props,has=a.some(p=>p[0]===i);
  if(!has&&a.length>=3)return message('最多摆放三种，点已选的可以移除');
  send(8,i,has?0:1)
 },'scene').prepend(propIcon(i)));
 $('clearProps').onclick=()=>send(8,0,2);
 $('tour').onclick=()=>send(11,+!info().tour);
 const paintFx=fxPanel(i=>tile(firstIcon[1]+i),mask=>send(13,mask));
 $('clearFx').onclick=()=>send(13,0);
 $('fxPlay').onclick=()=>send(14);
 // 所有玩法共用同一套进度反馈。以设备事件序号和剩余毫秒校时，
 // 重复收到同一次事件时不重置动画，也不为倒计时额外轮询。
 const fireCue=(()=>{
  let active=-1,stamp,until=0,total=1,timer=0,idle='';
  const tip=$('care');
  const tips=['点亮选中的花型','两翼依次升空，中央接力','五发同时绽放','三颗爱心一起跳动','彩色流星划过夜空','蓝粉双环环绕金色花心','金色星光倾泻而下','火树银花、彩虹与锦冠'];
  function stop(){
   clearTimeout(timer);
   if(active>=0){
    const b=actions[active];
    b.removeAttribute('aria-current');b.style.removeProperty('--left');
    active=-1;delete tip.dataset.idle
   }
   if(tip.textContent!==idle)tip.textContent=idle
  }
  function progress(){
   const left=until-performance.now();
   if(left<=0)return stop();
   actions[active].style.setProperty('--left',Math.min(1,left/total).toFixed(4));
   timer=setTimeout(progress,Math.min(120,Math.ceil(left)))
  }
  function paint(g,text){
   idle=text;
   const i=g.show;
   if(!Number.isInteger(i)||!actions[i]||!(g.remain>0))return stop();
   const now=performance.now(),end=now+g.remain;
   const fresh=i!==active||stamp!==g.pulse;
   if(fresh){
    stop();active=i;stamp=g.pulse;
    tip.dataset.idle=idle;
    const status=document.createElement('span');
    status.textContent='正在播放'+m.act[i]+(n===1?' · '+tips[i]:'');
    tip.replaceChildren(status);
    actions[i].setAttribute('aria-current','true');
    total=g.duration>0?g.duration:g.remain
   }
   if(fresh||Math.abs(end-until)>180){
    until=end;clearTimeout(timer);progress()
   }
  }
  return {paint,stop}
 })();
 // 每个玩法仅保存引用。显示名称由组件目录或当前包解析，更新引用时不改组件。
 let refKey='',refGroups=[];
 function refSection(type,label,local,global){
  const group=document.createElement('details'),title=document.createElement('summary'),count=document.createElement('small');
  group.className='refGroup';group.id='refGroup'+type;title.append(label,count);group.append(title);
  const rows=[];
  function block(name,values){
   if(!values.length)return;
   const head=document.createElement('h3');head.textContent=name;group.append(head);
   const grid=document.createElement('div');grid.className='refGrid';group.append(grid);
   for(const [id,index,name,suffix] of values){
    const row=document.createElement('label'),check=document.createElement('input'),text=document.createElement('span');
    check.type='checkbox';check.dataset.type=id;check.value=index;
    check.disabled=busy||!online;
    check.onchange=async()=>{
     const g=info();
     if(!online||busy||!g?.refs||!row.isConnected)return refreshRefs();
     const next=(g.refs[id]^(1<<index))>>>0;
     if(!await command('refs',g.bundle??g.mode,id,next))refreshRefs()
    };
    text.textContent=name;
    if(suffix){const sub=document.createElement('small');sub.textContent=suffix;text.append(sub)}
    row.append(check,text);grid.append(row);rows.push({id,index,check})
   }
  }
  block('当前玩法',local);block('全局组件',global);
  const hint=document.createElement('small');hint.className='refHint';
  group.append(hint);$('refLists').append(group);
  refGroups.push({type,rows,count,hint})
 }
 function refreshRefs(){
  const g=info(),r=g?.refs;
  const show=!!r&&(!S.bundles||S.bundles.items.some(x=>x.slot===g.bundle));
  $('references').hidden=!show;
  if(!show)return;
  const sound=S.sound,lib=library?.rev===S.notes?.rev?library:null;
  const title=gameName();
  if($('refScope').textContent!==title)$('refScope').textContent=title;
  const key=JSON.stringify([slot,n,lib?.rev,sound?.names,sound?.hidden,g.localAudio,g.localProp]);
  if(key!==refKey){
   const opened=Array.from(all('#refLists details'),el=>el.open);
   refKey=key;refGroups=[];$('refLists').replaceChildren();
   const local=[],notes=[];
   lib?.names.forEach((name,i)=>{
    if(name)(i===n+6?local:notes).push([0,i,name,lib.lists[i].length+' 条'])
   });
   refSection(0,'温馨提示',local,notes);
   if(sound){
    const clips=[];
    sound.names.forEach((name,i)=>{if(name&&!(sound.hidden&(1<<i)))clips.push([1,i,name])});
    refSection(1,'语音声效',g.localAudio?[[3,0,g.localAudio]]:[],clips)
   }
   refSection(2,'场景点缀',g.localProp?[[4,0,g.localProp]]:[],props.map((name,i)=>[2,i,name]));
   all('#refLists details').forEach((el,i)=>el.open=!!opened[i])
  }
  for(const {type,rows,count,hint} of refGroups){
   let selected=0;
   for(const {id,index,check} of rows){
    const on=!!(r[id]&(1<<index));selected+=+on;
    if(check.checked!==on)check.checked=on
   }
   const status=selected?'已选 '+selected+' 项':'未选择';
   if(count.textContent!==status)count.textContent=status;
   const note=type===0?(lib?'引用类型中的文案，不用开启定时播放。':'正在读取提示语…'):
    type===1?(!sound.enabled?'请先在「组件」打开语音声效。':S.quiet?.mute?'当前免打扰时段已静音。':'不选时沿用「跟随互动」的设置。'):
    '互动期间临时显示，不改变已摆放的点缀。';
   if(hint.textContent!==note)hint.textContent=note
  }
 }
 function enter(s,reset){
  const g=s.game;
  const token=g.bundle??g.mode;
  if(!reset&&n===g.mode&&slot===token&&bundleTitle===gameName())return;
  slot=token;
  fireCue.stop();
  n=g.mode;m=games[n];group=g.quiz?1:g.star>=0&&g.star<88?skyGroup(g.star):0;
  if(reset||!n)catalog(); // 直接启动在其他玩法时也需初始化设备地址和鱼缸目录。
  menu(false);stopPreview();cancelDrag();if(['layout','interact'].includes(tab))$('pane').scrollTop=0;$('sheet').close();
  const title=gameName();bundleTitle=title;
  document.body.dataset.mode=ids[n];document.title='赛博盒子 · '+title;
  $('play').querySelector('b').textContent=title;
  if(!s.bundles)all('#modes button').forEach((b,i)=>b.setAttribute('aria-selected',String(n===i)));
  document.querySelector('.dock>svg path').setAttribute('d',m.glyph||fishDock);
  frame.title=m.hint;frame.setAttribute('aria-label',title+'预览，'+m.hint);
  $('gameHint').textContent=m.hint;
  $('categories').hidden=!!n;$('skyHint').hidden=n!==5;
  $('themes').classList.toggle('sky',n===5);
  $('autoHelp').textContent=title+' · '+effects[n];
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
  window.sceneAccents.apply();
  if(n){
   if(n===8&&$('themes').dataset.faith!==String(g.bg)){
    $('themes').dataset.faith=String(g.bg);faithTabs(m,g.bg)
   }
   $('where').textContent=m.bg[g.bg];
   $('caption').textContent=m.bg[g.bg]+' · '+m.look[g.style];
   all('#themes button').forEach((b,i)=>choose(b,g.bg===i));
   all('#styles button').forEach((b,i)=>choose(b,g.style===i));
   $('air').setAttribute('aria-checked',String(!!g.extra));
   $('activity').textContent=gameName();
  }
  selection();
  fireCue.paint(g,!n&&s.oxygen<35?'溶氧偏低，建议开启打氧。':m.hint+(n===1&&g.bg>=3?' 素色背景不显示水面倒影。':''));
  refreshRefs();
  window.bundles?.paint(s,games,menu);
  if(g.fest)$('caption').textContent=holidays[g.fest]+' · '+$('caption').textContent
 }
 function locks(){
  const g=info(),off=busy||!online||!g;
  $('play').disabled=off||!g.ready;
  window.bundles?.locks();
  if(!g)return;
  if(off||!g.ready)menu(false);
  all('#tank input,#refLists input').forEach(c=>c.disabled=off);
  const count=selectedCount();
  $('elementsAll').disabled=off||count===m.list.length;
  $('elementsNone').disabled=off||!count;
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
  return info().props.slice().reverse().find(([k,px,py])=>propHit(k,x-px,y-py))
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
  const el=propIcon(p[0]);el.id='propDrag';el.hidden=true;
  frame.parentNode.append(el);
  drag={p,el,id:e.pointerId,x,y};frame.setPointerCapture(e.pointerId)
 };
 frame.onpointermove=e=>{
  if(!drag||drag.id!==e.pointerId)return;
  const {p,el,x,y}=drag,[a,b]=point(e),r=frame.getBoundingClientRect();
  if(Math.hypot(a-x,b-y)<3&&!skipTap)return;
  skipTap=true;
  const [rx,ry]=propBounds[p[0]];
  const clamp=(v,d)=>Math.max(d,Math.min(240-d,v));
  drag.left=clamp(p[1]+a-x,rx);drag.top=clamp(p[2]+b-y,ry);
  el.hidden=false;
  // 缩略图包含留白，以可见图案的外框表示落点，保持蜡烛和树顶在框内。
  el.style.width=Math.round(r.width*rx/120)+'px';
  el.style.height=Math.round(r.height*ry/120)+'px';
  if(!p[0]||p[0]>=6)el.style.borderRadius='10px';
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
 return {direct,enter,paint,refreshRefs,markNotes,chooseNote,followNotes,locks,hide,tap,report}
})();
