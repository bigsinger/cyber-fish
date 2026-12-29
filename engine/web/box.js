// S3 专用。所有动作都等待 /control 的真实应答，以板端返回的状态刷新界面。
const box=(()=>{
 const split=s=>s.split(' ');
 const modes=viewCatalog.menu;
 modes.fish.list=kinds;
 let stars=[],charts=[],waiting=false;
 /* PLAYLIST */
 const ids=Object.keys(modes),games=Object.values(modes);
 const holidays=split('原景 春节 圣诞 中秋 生日 国庆'),props=split('圣诞树 雪人 小企鹅 垂耳兔 小狐狸 水豚 小号蛋糕 中号蛋糕 大号蛋糕').concat(window.sceneAccents.names);
 // 原点缀的图块和编号保持不变，蛋糕追加在节日预览之后。
 const propIcon=k=>window.sceneAccents.custom(k)?resourceUI.thumb(k):k<9?tile(k<6?60+k:85+k-6):window.sceneAccents.icon(k);
 // 以 240 点屏幕为准，和固件共用可见边界与树冠、蜡烛上方的命中规则。
 const propBounds=[[72,81],[21,21],[21,21],[21,21],[21,21],[21,21],[40,52],[60,61],[80,82]].concat(window.sceneAccents.bounds);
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
 function picture(url){
  const a=document.createElement('i');a.className='tile worldThumb';
  a.style.backgroundImage='url('+url+')';a.setAttribute('aria-hidden','true');return a
 }
 const fishDock=document.querySelector('.dock>svg path').getAttribute('d');
 const actions=[...all('.actions button')],fishIcons=actions.map(b=>b.firstElementChild);
 const extra=$('air').previousElementSibling,fishExtra=extra.firstElementChild;
 const send=(op,a=0,b=0)=>command('box',op,a,b);
 const info=()=>S?.game;
 // 玩法包只提供有限个标题，绝不作为 HTML、图标路径或样式使用。
 const titleText=v=>typeof v==='string'&&v.length>0;
 const titles=(a,max,min=1)=>Array.isArray(a)&&a.length>=min&&a.length<=max&&a.every(titleText);
 function sceneData(d){
  const valid=titles(d?.bg,6)&&titles(d.style,3)&&titles(d.elements,16)&&titles(d.actions,8,8)&&titles(d.labels,3,3);
  return {name:'自定义玩法',glyph:sceneGlyph,extra:'自动互动',hint:'轻点预览画面或选择动作与场景互动。',
   bg:valid?d.bg:[],look:valid?d.style:[],list:valid?d.elements:[],labels:valid?d.labels:[],
   act:valid?d.actions:actions.map((_,i)=>'动作 '+(i+1)),missing:!valid}
 }
 const failed=()=>n===sceneMode&&(m.missing||info().scene?.fault===2);
 function meters(){
  const root=$('sceneMeters');
  root.replaceChildren();root.hidden=n!==sceneMode||m.missing;
  if(root.hidden)return;
  for(const name of m.labels){
   const item=document.createElement('div'),label=document.createElement('span');
   const value=document.createElement('b'),meter=document.createElement('meter');
   label.textContent=name;meter.max=255;meter.setAttribute('aria-label',name);
   item.append(label,value,meter);root.append(item)
  }
 }
 function paintScene(g){
  const d=g.scene,warning=$('sceneWarning');
  const msg=failed()?'场景资源加载失败，请在「全局 → 玩法主题」更新或回滚。':
   d.fault===1?'场景脚本已暂停，仍可手动互动。':'';
  if(warning.textContent!==msg)warning.textContent=msg;
  warning.hidden=!msg;
  const root=$('sceneMeters');
  root.hidden=failed();
  if(root.hidden)return;
  Array.from(root.children).forEach((item,i)=>{
   const value=d.values?.[i],waiting=(d.features&1)&&d.values?.every(v=>v===255);
   const text=waiting?'--':Number.isInteger(value)&&value>=0&&value<=255?String(value):'—';
   const number=item.children[1],meter=item.lastElementChild;
   if(number.textContent===text)return;
   number.textContent=text;meter.hidden=waiting||text==='—';if(!meter.hidden)meter.value=value
  })
 }
 // 只串行化网络往返，不等待动画结束。按键/自动互动继续由板端处理。
 // 布置可紧随互动提交；勾选相对操作在发送时重算，避免连续点选丢失上一项。
 let pending;
 function control(parts){
  const [op,code]=parts,g=info(),revision=S?.bundles?.revision;
  const action=['feed','cast','visit','meet','scare','hearts','whale','treasure','tap'].includes(op)||op==='box'&&[6,7,14].includes(code);
  const layout=['style','scene','classic','design'].includes(op)||op==='box'&&[1,2,3,10,15].includes(code);
  const scoped=action||layout||['name','react','air'].includes(op)||op==='box'&&code!==0&&code!==11||
   op.startsWith('note')||op==='sound'&&![3,9,10,11].includes(code);
  if(scoped&&S?.bundles?.scope&&g.bundle<16)parts.unshift('@'+g.bundle+(S.bundles.scope>=2?':'+revision:''));
  if(!layout&&!action)return refresh(parts.join('\n'));
  if(pending&&!layout)return;
  const request=(pending||Promise.resolve()).then(()=>{
   const current=info();
   if(!online||!current||current.mode!==g.mode||current.bundle!==g.bundle)return false;
   if(revision!==S.bundles?.revision||failed())return false;
   return refresh(parts.map(v=>typeof v==='function'?v():v).join('\n'))
  });
  pending=request;
  return request.finally(()=>{if(request===pending)pending=null})
 }
 function conflict(body,state){
  if(typeof body!=='string'||body.includes('note'))return reason[1];
  if(state.paused)return '黑屏期间暂停互动，仍可修改布置。';
  return '当前动作未触发，布置可随时调整。'
 }
 const unavailable=()=>S&&nativeViews.unavailable?.(S);
 const gameName=()=>unavailable()||S?.bundles?.items?.find(x=>x.slot===info()?.bundle)?.name||(info()?.bundle===255?'基础鱼缸':m.name);
 const direct=()=>{const g=info();return !!g&&!!(g.mode||g.localActive||g.fest||(g.props.length&&(!S.dynamic||g.props.some(p=>p[0]<9||window.sceneAccents.custom(p[0]))))||g.fx||g.burst||S?.sound?.power?.enabled)};
 function svg(d){
  const node=document.createElementNS('http://www.w3.org/2000/svg','svg'),path=document.createElementNS(node.namespaceURI,'path');
  node.setAttribute('viewBox','0 0 24 24');node.setAttribute('aria-hidden','true');node.setAttribute('stroke-linejoin','round');
  path.setAttribute('d',d);node.append(path);return node
 }
 let n=-1,m,slot,bundleTitle,actionNames,extraName,hint,group=1,atlas,drag=null,skipTap=false;
 function tile(i,cls=''){
  const el=document.createElement('i');el.className='tile '+cls;el.setAttribute('aria-hidden','true');
  el.style.setProperty('--tile',(i%10)*100/9+'% '+Math.floor(i/10)*100/9+'%');return el
 }
 function add(parent,text,fn,cls='',art=-1){
  const b=document.createElement('button');b.type='button';b.className=cls;b.textContent=text;b.onclick=fn;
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
 function hide(){nativeViews.cancel();fireCue.stop();menu(false);$('play').disabled=true}
 games.forEach((d,i)=>{
  const b=add($('modes'),'',()=>{
   menu(false);$('play').focus();if(n!==i)send(0,i)
  },'',d.cover?-1:firstScene[i]);
  const label=document.createElement('div'),sub=document.createElement('small');
  sub.textContent=d.desc;label.append(d.name,sub);b.append(label);
  if(d.cover)b.prepend(picture(d.cover));b.setAttribute('role','option')
 });
 bindModeMenu(menu);
 // 通用类型可与当前玩法共同轮播。手动选取玩法类型时，以屏幕上的勾选为准。
 const themeBits=((1<<games.length)-1)<<6;
 function followNotes(z){
  const on=n!==sceneMode&&!!z.follow;
  $('noteFollow').setAttribute('aria-checked',String(on));
  $('notes').classList.toggle('follow',on);
  if(n===sceneMode)return;
  $('noteFollowHint').textContent=z.follow?gameName()+'提示语与已选通用类型一起播放。全选、全不选或手动更改玩法类型会关闭跟随。':'切换玩法时更换提示语，保留已选通用类型。'
 }
 function chooseNote(f){
  const z=S.notes,bit=1<<f,manual=!!(themeBits&bit);
  selectNotes((manual?z.effective:z.mask)^bit,manual)
 }
 $('noteFollow').onclick=()=>n!==sceneMode&&command('notefollow',+!S.notes.follow);
 function markNotes(){all('#noteGroups .noteGroup').forEach((row,k)=>row.classList.toggle('match',n!==sceneMode&&k===6+n))}
 function bulk(all){
  return n===5?send(15,6,+all):send(3,all?(1<<m.list.length)-1:0)
 }
 $('elementsAll').onclick=()=>bulk(true);
 $('elementsNone').onclick=()=>bulk(false);
 const selectedCount=()=>waiting?0:n===5?stars.reduce((sum,_,i)=>sum+!!(info().skyMasks[i>>>5]&(1<<(i&31))),0):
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
    check.onchange=async()=>{if(!await send(3,()=>info().mask^(1<<i))&&S)selection()};
    title.textContent=name;label.append(check);
    if(!n){
     const img=document.createElement('i');img.className='icon';icon(img,i);label.append(img)
    }else if(sym){
     const text=document.createElement('span');text.setAttribute('aria-hidden','true');text.className='symbol';text.textContent=sym;label.append(text)
    }else if(n!==sceneMode)label.append(tile(n===3&&i>=14?88+i-14:firstIcon[n]+i,'cellArt'));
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
 function layout(artMask){
  $('faithGroups')?.remove();
  if(!n)return;
  $('categories').hidden=true;$('themes').replaceChildren();$('themes').classList.remove('one');
  // 按原始编号过滤图片。素色背景不占位图，命令、缩略图和选中态始终使用包内编号。
  const full=n===5?1:m.bg.length-3;
  m.bg.forEach((label,i)=>{
   if(artMask&&i<full&&!(artMask&(1<<i)))return;
   const b=add($('themes'),label,()=>send(1,i),'scene');
   b.dataset.bg=i;
   if(n===sceneMode){
    // 仅可见图块通过已有的 /bundle 通道加载，不请求包内路径。
    const pic=document.createElement('i');pic.className='tile worldThumb';pic.setAttribute('aria-hidden','true');
    b.prepend(pic);return
   }
   const pic=i<full&&m.cover?picture(i?m.thumbs[i-1]:m.cover):tile(i<full?firstScene[n]+i:0);
   if(i>=full){pic.classList.add('solid');pic.style.setProperty('--base',['#092334','#fff','#000'][i-full])}
   b.prepend(pic)
  });
  faithTabs(m,info()?.bg??0);
  $('styles').replaceChildren();
  m.look.forEach((label,i)=>{
   const b=add($('styles'),label,()=>send(2,i),'choice');
   if(!m.color)return;
   const swatch=document.createElement('i');swatch.className='swatch';
   swatch.style.background='linear-gradient(105deg,'+m.color[i].split(' ').join(',')+')';b.prepend(swatch)
  })
 }
 holidays.forEach((name,i)=>add($('fests'),name,()=>send(5,i),'scene',79+i));
 resourceUI.catalog({props,propIcon,place(i){
  const a=info().props,has=a.some(p=>p[0]===i);
  if(!has&&a.length>=9)return message('最多摆放九种，点已选的可以移除');
  send(8,i,has?0:1)
 }});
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
    status.textContent='正在播放'+actionNames[i]+(n===1?' · '+m.tips[i]:'');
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
 function refreshRefs(){resourceUI.paint(gameName())}
 function enter(s,reset){
  const g=s.game,d=g.scene,custom=g.mode===sceneMode,policy=custom?null:g.policy;
  // 同槽、同名更新和回滚也必须重建控件。状态数值变化不重建，保留焦点和滚动位置。
  const ready=nativeViews.select(s);
  const artMask=!custom&&g.mode?s.bundles?.items?.find(i=>i.slot===g.bundle)?.artMask||0:0;
  const token=!ready?'waiting:'+g.bundle+':'+(unavailable()||''):JSON.stringify([g.bundle,s.bundles?.revision,artMask,d?.bg,d?.style,d?.elements,d?.actions,d?.labels,policy]);
  if(!reset&&n===g.mode&&slot===token&&bundleTitle===gameName())return;
  slot=token;waiting=!ready;
  fireCue.stop();
  if(custom||n===sceneMode||waiting){
   ctx.clearRect(0,0,frame.width,frame.height);
   // 切走期间可能只用实屏或鱼缸高清预览，下次仍须按当前包重新取场景。
   if(assets?.world)assets.world.pack=undefined
  }
  n=g.mode;
  m=waiting?{name:games[n].name,glyph:sceneGlyph,bg:[],look:[],list:[],act:Array.from({length:8},(_,i)=>'动作 '+(i+1)),extra:'互动',hint:nativeViews.status()}:
   custom?sceneData(d):games[n];
  if(n===5&&ready){stars=m.stars;charts=m.charts}
  group=g.quiz?1:g.star>=0&&g.star<88?skyGroup(g.star):0;
  // 保留原生玩法对象及其身份判断（如信仰分组），文案只对当前槽位生效。
  actionNames=titles(policy?.actions,8,8)?policy.actions:m.act;
  hint=titleText(policy?.hint)?policy.hint:m.hint;
  extraName=titleText(policy?.extra)?policy.extra:m.extra;
  if(reset||!n)catalog();
  const needed=unavailable();
  let notice=$('installHint');
  if(needed&&!notice){
   notice=document.createElement('div');notice.className='panel';notice.id='installHint';
   const lead=document.createElement('h2');notice.append(lead);
   add(notice,'打开玩法主题',()=>{
    page('global');
    const details=$('bundleBox').querySelector('details');
    if(details){details.open=true;details.scrollIntoView({block:'nearest'})}
   },'primary');
   $('layout').prepend(notice)
  }
  if(notice){notice.hidden=!needed;notice.firstElementChild.textContent=needed||''}
  for(const id of ['backdropBox','stylesBox','elementBox','actionsBox'])$(id).hidden=!!needed;
  menu(false);stopPreview();cancelDrag();if(['layout','interact'].includes(tab))$('pane').scrollTop=0;$('sheet').close();
  const title=gameName();bundleTitle=title;
  document.body.dataset.mode=custom?'scene':ids[n];document.title='赛博盒子 · '+title;
  document.body.toggleAttribute('data-policy',!!policy);
  $('play').querySelector('b').textContent=title;
  if(!s.bundles)all('#modes button').forEach((b,i)=>b.setAttribute('aria-selected',String(n===i)));
  document.querySelector('.dock>svg path').setAttribute('d',m.glyph||fishDock);
  frame.title=hint;frame.setAttribute('aria-label',title+'预览，'+hint);
  $('gameHint').textContent=hint;
  $('categories').hidden=!!n||waiting;$('skyHint').hidden=n!==5;
  $('themes').classList.toggle('sky',n===5);
  $('noteFollowRow').hidden=custom;
  $('sceneWarning').hidden=true;$('sceneWarning').textContent='';meters();
  $('autoHelp').textContent=title+' · '+(custom?'同时开启「互动 → 自动互动」后，按玩法设定自动触发动作。':m.automatic||effects[n]);
  actions.forEach((b,i)=>{
   b.classList.remove('fired');
   if(custom||waiting){
    const index=document.createElement('i');index.setAttribute('aria-hidden','true');index.dataset.number=i+1;
    b.replaceChildren(index)
   }else if(n)b.replaceChildren(svg(m.icons[i]));
   else b.replaceChildren(m.icons?.[i]?.nodeType?m.icons[i]:fishIcons[i]);
   b.append(actionNames[i]);b.title=actionNames[i];
   b.onclick=()=>{
    b.classList.add('fired');setTimeout(()=>b.classList.remove('fired'),400);
    if(n)send(6,i);else command(b.dataset.op)
   }
  });
  if(n||waiting)extra.replaceChildren(svg(m.glyph));else extra.replaceChildren(m.icons?.[8]||fishExtra);
  extra.append(extraName);$('air').setAttribute('aria-label',extraName);
  $('air').onclick=()=>n?send(4,+!info().extra):command('air',+!S.air);
  if(waiting){
   $('skyTools')?.remove();$('faithGroups')?.remove();
   for(const id of ['themes','styles','tank','progress','tcount','tip'])$(id).replaceChildren();
  }else{items();layout(artMask)}
  markNotes()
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
  if(unavailable()){$('issues').hidden=false;$('issues').textContent=unavailable()+'，请打开「全局 → 玩法主题」。'}
  else if(!g.ready){$('issues').hidden=false;$('issues').textContent='未检测到赛博盒子美术包，请检查资源。'}
  $('decor').hidden=$('tourBox').hidden=!g.ready;
  $('tour').setAttribute('aria-checked',String(!!g.tour));
  $('tourStep').textContent=g.tour&&g.total?g.step+' / '+g.total+' 组':'';
  $('clockHint').textContent=(g.tour?'两项已联动，间隔可调。关闭自动切换主题后可分别开关。':'仅在当前玩法内轮换。')+(n===5?'星海只按画风间隔轮换。':'');
  if(g.tour)for(const id of ['cycle','styleCycle'])$(id).setAttribute('aria-checked','true');
  $('workshop').hidden=waiting||!!n||s.style!==4;
  if(g.ready)paintFx(g);
  all('#fests button').forEach((b,i)=>choose(b,g.fest===i));
  if(n===sceneMode)paintScene(g);
  $('currentStyle').textContent=waiting?'':n?m.look[g.style]||'':looks[s.style];
  if(!n&&waiting){
   $('where').textContent=$('activity').textContent='';
   $('caption').textContent=nativeViews.status();
  }
  $('actStatus').textContent=s.paused?'黑屏休眠中':failed()?'加载失败':n===sceneMode&&g.scene.fault===1?'脚本已暂停':'';
  frame.setAttribute('aria-disabled',String(!!s.paused||failed()));
  if(n){
   if(!waiting&&n===8&&$('themes').dataset.faith!==String(g.bg)){
    $('themes').dataset.faith=String(g.bg);faithTabs(m,g.bg)
   }
   $('where').textContent=m.bg[g.bg]||'';
   $('caption').textContent=waiting?nativeViews.status():failed()?'场景加载失败':m.bg[g.bg]+' · '+m.look[g.style];
   all('#themes button').forEach(b=>choose(b,g.bg===+b.dataset.bg));
   all('#styles button').forEach((b,i)=>choose(b,g.style===i));
   $('air').setAttribute('aria-checked',String(!!g.extra));
   $('activity').textContent=gameName();
  }
  if(!waiting)selection();
  if(waiting||s.paused||failed()){fireCue.stop();$('care').textContent=s.paused?'黑屏期间暂停场景互动。请在「全局」调整屏幕显示或免打扰时段。':''}
  else fireCue.paint(g,!n&&s.oxygen<35?'溶氧偏低，建议开启'+extraName+'。':hint+(n===1&&g.bg>=3?' 素色背景不显示水面倒影。':
   n===sceneMode&&g.extra&&!s.automatic?' 自动互动需在「全局」开启自动事件。':''));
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
  const editing=busy&&online&&!!pending;
  if(editing)all('#categories button,#themes button,#styles button,#tank .skyPick').forEach(b=>b.disabled=false);
  all('#tank input').forEach(c=>c.disabled=off&&!editing);
  resourceUI.locks(off);
  const count=selectedCount();
  $('elementsAll').disabled=!editing&&(off||count===m.list.length);
  $('elementsNone').disabled=!editing&&(off||!count);
  $('clearFx').disabled=off||!g.fxMask;
  $('fxPlay').disabled=off||!!S.paused||!g.fxMask;
  $('clearProps').disabled=off||!g.props.length;
  $('cycle').disabled=$('styleCycle').disabled=off||!!g.tour;
  if(S.paused){
   actions.forEach(b=>b.disabled=true);$('react').disabled=true
  }
  if(waiting||failed()){
   all('#themes button,#styles button,#tank input,#elementsAll,#elementsNone,.actions button,#air,#fxPlay').forEach(b=>b.disabled=true);
   return
  }
  if(!n)return;
  actions.forEach(b=>b.disabled=off||!!S.paused);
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
  if(!online||busy||S.paused||!stream?.ready||failed())return true;
  const xy=point(e);
  if(!n&&!propAt(...xy))return false; // 鱼缸空处保留原有投喂坐标
  send(7,...xy);return true
 }
 frame.onpointerdown=e=>{
  skipTap=false;
  if(!online||busy||!stream?.ready||!e.isPrimary||failed())return;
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
 return {chartAt:i=>charts[i],control,conflict,direct,enter,paint,refreshRefs,markNotes,chooseNote,followNotes,locks,hide,tap,report}
})();
