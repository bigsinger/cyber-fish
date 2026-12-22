'use strict';
// 每个玩法仅声明可变内容和绘制接口。浏览器原型不向任何设备发送命令。
const $=id=>document.getElementById(id),all=q=>[...document.querySelectorAll(q)];
const F=shoal.fish,split=s=>s.split(' '),clamp=(x,lo,hi)=>Math.min(hi,Math.max(lo,x));
const modes={
 fish:{name:'赛博鱼缸',desc:'养鱼、喂食和钓鱼',noun:'宠物',section:'缸中宠物',bg:F.scenes,look:split('仿真 电子鱼 像素 Q版 字符 星露谷 生态草缸 深海探照 珊瑚表盘'),act:split('喂食 钓鱼 鱼群 相遇 惊鱼 爱心泡泡 鲸鱼 寻宝'),extra:'打氧',auto:'自动事件',hint:'轻点水面投喂，或抛竿等鱼咬钩。',list:F.kinds,items:[18,1,4,15,0,8,2,7]},
 fireworks:{name:'赛博烟花',desc:'点亮夜空，自编烟花秀',noun:'烟花',section:'烟花编排',bg:split('霓虹江湾 雪山月湖 海上灯塔'),look:split('鎏金 霓彩 冰晶'),act:split('单发 三连发 齐射 爱心 星雨 双环 瀑布 压轴'),extra:'水面倒影',auto:'自动燃放',hint:'点击夜空指定绽放位置。选中的花型会参加自动燃放。',list:split('金柳 牡丹 星环 爱心 流星 彩蝶'),items:[0,1,2,3],style:1,glyph:'M12 1v7m0 8v7M1 12h7m8 0h7M4 4l5 5m6 6 5 5m0-16-5 5m-6 6-5 5',color:['#fca13e #fc6 #fff2a1','#907bff #ff75a6 #6bf0ff','#537ceb #6be6fa #ecffff']},
 farm:{name:'赛博农场',desc:'播种、浇水，收获一季',noun:'作物',section:'种子袋',bg:split('风车谷 落日牧场 月光农庄'),look:split('经典像素 粉彩 复古掌机'),act:split('播种 浇水 施肥 收获 唤鸡 晴雨 蝴蝶 丰收节'),extra:'自动浇水',auto:'随机事件',hint:'点击地块收获、播种或浇水。种子袋只影响下一轮播种。',list:split('番茄 胡萝卜 玉米 草莓 南瓜 向日葵'),items:[0,1,2,3,4,5],glyph:'M12 22v-8Q2 14 2 5q10 0 10 9M12 11Q12 2 22 2q0 9-10 9M6 22h12',color:['#549e32 #ecc064 #cf6434','#94d7ad #ffd2b0 #ff93a9','#293e24 #90a34c #d3dd83']},
 cats:{name:'赛博猫屋',desc:'陪玩、撸猫和午后小憩',noun:'猫咪',section:'在家猫咪',bg:split('晨光书房 暮色花园 雨夜阁楼'),look:split('绘本 像素 粉彩'),act:split('喂食 抚摸 逗猫 毛线球 打盹 伸懒腰 追光 合影'),extra:'窗边风铃',auto:'自由活动',hint:'轻点猫咪摸摸头，点空地把猫唤到身边。',list:split('橘猫 奶牛猫 三花猫 蓝猫 布偶猫 黑猫'),items:[0,1,2],glyph:'M3 12V3l6 4q3-1 6 0l6-4v10a9 7 0 1 1-18 0zM8 12v1m8-1v1m-5 3h2',color:['#ffae69 #ffe2a1 #9ac4ae','#c49250 #da7960 #80bdaa','#e4a6bb #e8dfda #aacadf']},
 space:{name:'赛博星海',desc:'观星、追逐流星和收集星尘',noun:'星体',section:'行星图鉴',bg:split('暮星山脉 极光雪原 赤霞峡谷'),look:split('星云 线框 琥珀'),act:split('流星 流星雨 极光 跃迁 连星 卫星 星爆 集星尘'),extra:'星轨连线',auto:'随机天象',hint:'点击夜空召唤流星。开启星轨连线，连接选中的行星。',list:split('蓝湾星 金环星 赤岩星 翡翠星 紫晶星 月球'),items:[0,1,2,3,4],glyph:'M5 11a7 7 0 1 1 14 2M6 16a7 7 0 0 0 12 0M5 11C-9 26 31 9 19 7',color:['#5376ff #b5a2f7 #feb47c','#59f #73f8ee #fff','#84563b #ecc984 #eceacc']}
};
const holidays=split('原景 春节 圣诞 中秋 生日 国庆'),tabs=split('pets layout interact components settings');
let profile='s3',key='fish',V,M,P,tab='pets',toastId,storeKey='shoal.prototype.1',model,category=0;
function init(){
 const games={};
 for(const [id,m] of Object.entries(modes)){
  games[id]={bg:id==='fish'?1:0,style:m.style||0,items:[...m.items],auto:true,extra:id!=='space',t:0,dt:0,fest:0,state:{},cycles:[false,false],mins:[60,30],start:[0,0]};
 }
 const pet=(k,i)=>({id:i+1,k,xp:2*i,hue:0,name:''});
 games.fish.state={tank:modes.fish.items.map(pet),box:[pet(6,8),pet(12,9)],id:11};
 return {games,key:'fish',fest:0,bright:100,angle:0,mirror:false,lock:false,city:0,slots:[0,1,2],open:[false,false,false],
 notes:{enabled:false,minutes:5,dir:4,random:false,groups:['我的留言','爱人表白','为自己加油','英语单词','生活关怀','晚安好梦'].map((name,i)=>({name,yes:i>0&&i<3,lines:i?[...presets[i-1]]:[]}))}}
}
function restore(id){
 profile=id;model=init();
 try{const s=JSON.parse(localStorage.getItem(storeKey+id));if(s?.games?.space)model=s}catch{}
 if(id!=='s3'){model.key='fish';const f=model.games.fish;f.bg=f.bg>=4&&f.bg<=12||f.bg>=19&&f.bg<=23?f.bg:4;f.style=[2,4,5].includes(f.style)?f.style:2;
  if(!f.state.lite){f.state.lite=1;f.state.tank=f.state.tank.filter(x=>x.k<14)}}
 if(id==='8266')model.open[1]=false;
}
function persist(){try{localStorage.setItem(storeKey+profile,JSON.stringify(model))}catch{}}
function toast(s){if(!s)return;clearTimeout(toastId);$('toast').textContent=s;$('toast').hidden=false;toastId=setTimeout(()=>$('toast').hidden=true,1780)}
function html(s){let e=document.createElement('span');e.textContent=s;return e.innerHTML}
function svg(path){return '<svg aria-hidden="true" viewBox="0 0 24 24"><path d="'+path+'"/></svg>'}
function listen(id,fn){$(id).onclick=fn}
function check(b,v){b.setAttribute('aria-checked',!!v)}
function chosen(b,v){b.classList.toggle('sel',!!v);b.setAttribute('aria-pressed',!!v)}
function btn(root,text,fn,cls='',active){
 let b=document.createElement('button');b.type='button';b.className=cls;b.innerHTML=text;b.onclick=fn;if(active!==undefined)chosen(b,active);root.append(b);return b
}
function options(e,list,i){e.replaceChildren(...list.map((n,j)=>new Option(n,j)));e.value=i}
const sceneArt=new Map();
function thumb(mode,bg){
 const tag=mode+':'+bg;
 let a=sceneArt.get(tag);if(!a){
  a=document.createElement('canvas');a.width=a.height=192;const c=a.getContext('2d');c.scale(.4,.4);
  const m=modes[mode];if(mode==='fish')F.ground(c,bg);
  else shoal[mode].draw(c,{bg,t:0,dt:0,auto:true,extra:true,items:[...m.items],style:m.style||0,state:{},fest:0});
  sceneArt.set(tag,a)
 }
 const out=a.cloneNode();out.getContext('2d').drawImage(a,0,0);return out
}
function showMenu(open){
 if(open&&profile!=='s3')return;
 $('modes').hidden=!open;$('play').setAttribute('aria-expanded',open);
 if(!open)return;
 $('modes').replaceChildren();
 for(const [id,m] of Object.entries(modes)){
  const b=btn($('modes'),'<div>'+m.name+'<small>'+m.desc+'</small></div>',()=>{showMenu(false);switchMode(id);$('play').focus()});
  const scene=thumb(id,model.games[id].bg);
  if(id==='fish'){
   const g=scene.getContext('2d');g.translate(21,18);F.icon(g,18,0,148)
  }
  b.prepend(scene);b.setAttribute('role','option');b.setAttribute('aria-selected',key===id)
 }
 $('modes').querySelector('[aria-selected="true"]').focus({preventScroll:true})
}
listen('play',()=>showMenu($('modes').hidden));
document.addEventListener('pointerdown',e=>{if(!e.target.closest('#switcher'))showMenu(false)});
$('switcher').onfocusout=e=>{if(!$('switcher').contains(e.relatedTarget))showMenu(false)};
$('switcher').onkeydown=e=>{
 if(e.key==='Escape'){showMenu(false);$('play').focus()}
 if(!['ArrowDown','ArrowUp'].includes(e.key)||profile!=='s3')return;e.preventDefault();
 if($('modes').hidden)return showMenu(true);
 const a=all('#modes button');a[(a.indexOf(document.activeElement)+(e.key==='ArrowUp'?-1:1)+a.length)%a.length].focus()
};
const fishIcon=$('tab-pets').querySelector('svg').outerHTML,fishActions=all('.actions button').map(b=>b.querySelector('svg').outerHTML);
function switchMode(id){
 model.key=key=id;M=modes[id];V=model.games[id];P=shoal[id];V.fest=model.fest;
 $('play').disabled=profile!=='s3';$('play').querySelector('b').textContent=M.name;
 $('status').textContent=profile==='s3'?'本地原型':profile==='c3'?'C3 原型':'8266 原型';
 $('tab-pets').innerHTML=(M.glyph?svg(M.glyph):fishIcon)+M.noun;
 $('frame').setAttribute('aria-label',M.name+'预览，'+M.hint);
 $('frame').title=M.hint;$('board').textContent='浅湾 · '+M.name;
 $('helpInfo').innerHTML='<p>'+M.hint+'</p>';
 category=family(V.bg);$('toast').hidden=true;caption();page(tab);persist()
}
function caption(){
 $('caption').innerHTML=(model.fest?holidays[model.fest]+' · ':'')+M.bg[V.bg]+'<span>'+M.look[V.style]+'</span>';
 $('home').classList.toggle('bottomWidgets',model.slots.some((x,i)=>x>=3&&model.open[i]))
}
function page(n){
 tab=n;for(const t of tabs){$(t).hidden=t!==n;const b=$('tab-'+t);b.classList.toggle('sel',t===n);b.setAttribute('aria-selected',t===n)}
 $('pane').scrollTop=0;$('player').hidden=tab!=='components';
 ({pets,layout,interact,components,settings})[n]()
}
tabs.forEach(t=>listen('tab-'+t,()=>page(t)));
function icon(b,i){
 const a=document.createElement('canvas');a.width=a.height=80;a.className='cellArt';b.prepend(a);
 const c=a.getContext('2d');if(key==='fish')F.icon(c,i.k,V.style,80,i.hue);else P.icon(c,i)
}
function stats(){
 if(key==='fish')return;const s=V.state;
 const value=key==='farm'?'成熟 '+(s.ripe||0)+' / 12　·　已收获 '+(s.harvest||0)+' 份':key==='cats'?'已抚摸 '+(s.pats||0)+' 次':key==='space'?'收集星尘 '+(s.found||0)+' 粒':'已选 '+V.items.length+' 种花型';
 if($('progress'))$('progress').textContent=value;
 if(tab==='interact')$('care').textContent=M.hint+'　'+value
}
function pets(){
 const fish=key==='fish',s=V.state;
 $('add').hidden=$('bcount').hidden=$('box').hidden=!fish;$('bcount').nextElementSibling.hidden=!fish;
 $('tank').classList.toggle('collection',!fish);
 $('tank').replaceChildren();$('box').replaceChildren();$('progress')?.remove();$('quick')?.remove();
 $('tcount').textContent=M.section+'　'+(fish?s.tank.length+' / 9':V.items.length+' / 6');
 $('tip').textContent=fish?'点击宠物可改名、互动或移入仓库。':M.hint;
 if(fish){
  $('bcount').textContent='仓库　'+s.box.length+' / 20';
  for(const id of ['tank','box'])for(const f of s[id]){
   const b=btn($(id),'<b>'+html(f.name||F.kinds[f.k])+'</b><small>Lv. '+(1+Math.floor(f.xp/6))+'</small>',()=>editFish(f,id),'pet');icon(b,f)
  }
 }else{
  M.list.forEach((n,i)=>{
   let b=btn($('tank'),'<b>'+n+'</b>',()=>{
    if(V.items.includes(i)){if(V.items.length===1)return toast('至少保留一种'+M.noun);V.items=V.items.filter(k=>k!==i)}
    else V.items.push(i);
    V.items.sort((a,b)=>a-b);persist();pets()
   },'pet',V.items.includes(i));icon(b,i)
  });
  $('tank').insertAdjacentHTML('afterend','<div class="row div" id="progress"></div>');
  btn($('pets'),'去互动　→',()=>page('interact'),'primary full').id='quick';stats()
 }
}
function editFish(f,from){
 const s=V.state,isBox=from==='box',full=s.tank.length>=9,exchange=full&&(!f||isBox);
 $('title').textContent=f?(f.name||F.kinds[f.k]):'投放生物';
 $('name').value=f?.name||'';$('speciesFields').hidden=$('species').disabled=!!f;
 $('manage').hidden=$('details').hidden=!f;$('error').textContent='';
 $('replaceFields').hidden=!exchange;
 options($('replace'),s.tank.map(f=>f.name||F.kinds[f.k]),0);
 options($('species'),F.kinds.slice(0,profile==='s3'?20:14),f?.k||0);
 options($('color'),split('自然色 玫红 海蓝 薄荷绿 淡紫 珊瑚橙 柠檬黄 冰白 靛蓝 墨绿'),f?.hue||0);
 const update=()=>{let c=$('avatar').getContext('2d');c.clearRect(0,0,80,80);F.icon(c,f?.k??+$('species').value,V.style,80,+$('color').value)};
 $('species').onchange=$('color').onchange=update;update();
 $('save').textContent=f?'保存名称':exchange?'交换并投放':'放入鱼缸';
 $('move').textContent=isBox?(full?'交换回缸':'放回鱼缸'):'移入仓库';$('react').hidden=isBox;
 if(f){$('meter').textContent='Lv. '+(1+Math.floor(f.xp/6))+'　成长 '+f.xp%6+' / 6';$('xp').style.width=f.xp%6/6*100+'%'}
 const done=()=>{$('sheet').close();pets();persist()};
 function put(p){
  if(full){if(s.box.length>=20){$('error').textContent='仓库已满';return false}
   const k=+$('replace').value;s.box.push(s.tank[k]);s.tank[k]=p
  }else s.tank.push(p);
  return true
 }
 $('editFish').onsubmit=e=>{e.preventDefault();const name=Array.from($('name').value.trim()).slice(0,8).join('');
  if(f)f.name=name;else if(!put({name,id:s.id++,k:+$('species').value,hue:+$('color').value,xp:0}))return;done()};
 listen('move',()=>{
  if(!isBox&&s.box.length>=20){$('error').textContent='仓库已满';return}
  s[from].splice(s[from].indexOf(f),1);if(isBox)put(f);else s.box.push(f);done()
 });
 listen('release',()=>{if(confirm('放生这只宠物？')){s[from].splice(s[from].indexOf(f),1);done()}});
 listen('react',()=>{P.action(0,V);done()});$('sheet').showModal()
}
listen('add',()=>editFish());listen('close',()=>$('sheet').close());
const fishGroups=[[0,1,2,13,14,15,16,17,18],[3],[4,5,6,7,8,9,10,11,12],[24],[25],[26],[27],[19,20,21,22,23]];
const family=i=>key==='fish'?fishGroups.findIndex(row=>row.includes(i)):0;
const allowed=()=>profile==='s3'?fishGroups.flat():[...fishGroups[2],...fishGroups[7]];
const looks=()=>profile==='s3'?M.look.map((_,i)=>i):[2,5,4];
function apply(n,i){
 V[n?'style':'bg']=i;V.start[n]=V.t;category=family(V.bg);persist();caption();if(tab==='layout')layout()
}
function layout(){
 const fish=key==='fish';$('workshop').hidden=!fish||V.style!==4;
 $('layout').querySelector('h2').textContent=fish?'鱼缸背景':'场景背景';
 $('where').textContent=M.bg[V.bg];
 $('layout').querySelector('.right h2').textContent=(key==='fireworks'?'烟花色彩':M.noun+'画风');
 $('categories').replaceChildren();$('categories').hidden=!fish;
 if(fish)split('仿真 赛博 像素 星露谷 生态草缸 深海探照 珊瑚表盘 字符').forEach((name,i)=>{
  if(profile!=='s3'&&![2,7].includes(i))return;
  btn($('categories'),name,()=>{category=i;layout();if(fishGroups[i].length===1)apply(0,fishGroups[i][0])},'',i===category)
 });
 $('themes').replaceChildren();
 for(const i of fish?fishGroups[category]:[0,1,2]){
  let b=btn($('themes'),M.bg[i],()=>apply(0,i),'scene',i===V.bg);b.prepend(thumb(key,i))
 }
 $('fests').replaceChildren();
 holidays.forEach((name,i)=>{
  const b=btn($('fests'),name,()=>{model.fest=V.fest=i;caption();layout();persist()},'scene',model.fest===i);
  const a=document.createElement('canvas');a.width=120;a.height=72;b.prepend(a);
  if(i===0)a.getContext('2d').drawImage(thumb(key,V.bg),0,-24,120,120);else festThumb(a.getContext('2d'),i)
 });
 $('styles').replaceChildren();
 for(const i of looks()){
  const b=btn($('styles'),M.look[i],()=>apply(1,i),'choice',V.style===i);
  if(fish){let a=document.createElement('canvas');a.width=a.height=80;b.prepend(a);F.icon(a.getContext('2d'),i>=5?18:0,i)}
  else b.insertAdjacentHTML('afterbegin','<i class="swatch" style="background:linear-gradient(105deg,'+M.color[i].split(' ').join(',')+')"></i>')
 }
 for(const [n,id] of ['scene','style'].entries()){
  const input=$(id+'Minutes'),b=$(n?'styleCycle':'cycle');
  input.value=V.mins[n];input.onchange=()=>{input.value=V.mins[n]=clamp(Math.round(+input.value)||1,1,32767);V.start[n]=V.t;persist()};
  check(b,V.cycles[n]);b.onclick=()=>{V.start[n]=V.t;check(b,V.cycles[n]=!V.cycles[n]);persist()}
 }
 $('percent').textContent=model.bright+'%';$('bright').value=model.bright;
 $('angles').replaceChildren();[0,90,180,270].forEach(n=>btn($('angles'),n+'°',()=>{model.angle=n;layout();persist()},'',model.angle===n));
 check($('mirror'),model.mirror)
}
$('bright').oninput=e=>{$('percent').textContent=(model.bright=+e.target.value)+'%';persist()};
listen('mirror',()=>{check($('mirror'),model.mirror=!model.mirror);persist()});
const parts=['tail','spine','eye','size'];
function shape(){return parts.map(id=>$(id).selectedOptions[0].textContent).join('')}
parts.forEach((id,i)=>{options($(id),[['><','}>','~<','}<'],['((','[[','==','~~'],['o','O','@','*'],['>','>>','>>>','▷']][i],0);$(id).onchange=()=>$('specimen').textContent=shape()});
$('specimen').textContent=shape();
listen('random',()=>{parts.forEach(id=>$(id).selectedIndex=Math.floor(Math.random()*4));$('specimen').textContent=shape()});
listen('apply',()=>{V.state.shape=shape();persist();toast('已应用造型')});
document.querySelector('[data-op="classic"]').onclick=()=>{V.state.shape='';apply(0,19)};
function interact(){
 all('.actions button').forEach((b,i)=>{
  b.innerHTML=(key==='fish'?fishActions[i]:modeIcons[key][i])+M.act[i];b.title=M.act[i];
  b.onclick=()=>{b.classList.add('fired');setTimeout(()=>b.classList.remove('fired'),480);toast(P.action(i,V));stats();persist()}
 });
 [['air','extra'],['auto','auto']].forEach(([id,k])=>{
  let b=$(id),h=b.previousElementSibling;
  if(!h.dataset.icon)h.dataset.icon=h.querySelector('svg').outerHTML;
  h.innerHTML=(k==='extra'&&M.glyph?svg(M.glyph):h.dataset.icon)+M[k];
  b.setAttribute('aria-label',M[k]);check(b,V[k]);b.onclick=()=>{check(b,V[k]=!V[k]);persist()}
 });
 $('care').textContent=M.hint;stats()
}
