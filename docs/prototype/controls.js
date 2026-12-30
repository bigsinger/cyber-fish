'use strict';
// 每个玩法仅声明可变内容和绘制接口。浏览器原型不向任何设备发送命令。
const $=id=>document.getElementById(id),all=q=>[...document.querySelectorAll(q)];
const F=shoal.fish,split=s=>s.split(' '),clamp=(x,lo,hi)=>Math.min(hi,Math.max(lo,x));
const modes={
 fish:{name:'赛博鱼缸',desc:'养鱼、喂食和钓鱼',noun:'宠物',section:'缸中宠物',bg:F.scenes,look:split('仿真 电子鱼 像素 Q版 字符 星露谷 生态草缸 深海探照 珊瑚表盘'),act:split('喂食 钓鱼 鱼群 相遇 惊鱼 爱心泡泡 鲸鱼 寻宝'),extra:'打氧',hint:'轻点水面投喂，或抛竿等鱼咬钩。',list:F.kinds,items:[18,1,4,15,0,8,2,7]},
 fireworks:{name:'赛博烟花',desc:'点亮夜空，自编烟花秀',noun:'烟花',section:'烟花编排',bg:split('霓虹江湾 雪山月湖 海上灯塔'),look:split('鎏金 霓彩 冰晶'),act:split('单发 三连发 齐射 爱心 星雨 双环 瀑布 压轴'),extra:'水面倒影',hint:'点夜空指定位置，勾选花型参与自动燃放。「压轴」可一次看完火树银花、多级礼花和锦冠。',list:split('金柳单发 牡丹三连 星环齐射 爱心 流星雨 彩蝶 火树银花 多级礼花 锦冠压轴 十字裂星 彩虹花球 螺旋星河 幻影双环 金色瀑布 萤火星瀑'),items:[0,1,2,3,6,7,8,9,10,11,12,13,14],style:1,glyph:'M12 1v7m0 8v7M1 12h7m8 0h7M4 4l5 5m6 6 5 5m0-16-5 5m-6 6-5 5',color:['#fca13e #fc6 #fff2a1','#907bff #ff75a6 #6bf0ff','#537ceb #6be6fa #ecffff']},
 farm:{name:'赛博农场',desc:'播种、浇水，收获一季',noun:'作物',section:'种子袋',bg:split('风车谷 落日牧场 月光农庄'),look:split('经典像素 粉彩 复古掌机'),act:split('播种 浇水 施肥 收获 唤鸡 晴雨 蝴蝶 丰收节'),extra:'自动浇水',hint:'点击地块收获、播种或浇水。种子袋只影响下一轮播种。',list:split('番茄 胡萝卜 玉米 草莓 南瓜 向日葵'),items:[0,1,2,3,4,5],glyph:'M12 22v-8Q2 14 2 5q10 0 10 9M12 11Q12 2 22 2q0 9-10 9M6 22h12',color:['#549e32 #ecc064 #cf6434','#94d7ad #ffd2b0 #ff93a9','#293e24 #90a34c #d3dd83']},
 pets:{name:'赛博萌宠',desc:'猫狗同住，还有鹦鹉和小伙伴',noun:'萌宠',section:'同住伙伴',bg:split('晨光书房 暮色花园 雨夜阁楼 阳光草坪 落日海滩 星夜营地'),tiles:[20,21,22,23,24,25],look:split('绘本 像素 粉彩'),act:split('喂食 抚摸 逗玩 抛球 打盹 翻滚 追光 合影'),extra:'风铃与蝴蝶',hint:'最多 14 只。轻点伙伴摸摸头，点空地召集。',list:split('橘猫 奶牛猫 三花猫 蓝猫 布偶猫 黑猫 柴犬 金毛 边牧 柯基 哈士奇 贵宾犬 斑点狗 萨摩耶 鹦鹉 垂耳兔 玉米蛇 仓鼠'),items:[0,1,6,7],symbols:'🦜 🐇 🐍 🐹'.split(' '),glyph:'M3 12V3l6 4q3-1 6 0l6-4v10a9 7 0 1 1-18 0zM8 12v1m8-1v1m-5 3h2',color:['#ffae69 #ffe2a1 #9ac4ae','#c49250 #da7960 #80bdaa','#e4a6bb #e8dfda #aacadf']},
 grass:{name:'赛博草原',desc:'从高原到风车村，牧野追风',noun:'动物',section:'草原居民',bg:split('雪岭高原 呼伦草甸 荷兰风车'),tiles:[0,1,2],look:split('自然 像素 霓彩'),act:split('放牧 羊群 奔马 鹰翔 群鸟 细雨 落花 召集'),extra:'风吹草浪',hint:'勾选草原居民，再让牛羊漫步、马群奔过山麓。',list:split('牛 羊 马 鹰 小鸟 鹿'),symbols:split('🐄 🐑 🐎 🦅 🐦 🦌'),items:[0,1,2,3,4,5],glyph:'M2 20L10 4l5 10 3-5 4 11H2M7 10l3 2 2-3',color:['#537944 #f4d595 #8ccdfc','#a46f38 #f8e082 #6ab88b','#6629a1 #ff86bc #6efdfa']},
 space:{name:'赛博星海',desc:'学认星座，看流星划过黑夜',noun:'星座',section:'星座图鉴',bg:['黑色星空'],look:split('银蓝 琥珀 薄荷'),act:split('上一座 下一座 随机 流星雨 火流星 双流星 描星 认星'),extra:'星座讲解',hint:'轻点星座描线，点别处划过流星。认星时，轻点画面揭晓答案。',list:shoal.space.names,items:shoal.space.names.map((_,i)=>i),glyph:'M5 7l4 9 7-5 4 7M5 5a2 2 0 1 0 .1 0M9 15a2 2 0 1 0 .1 0M16 9a2 2 0 1 0 .1 0M20 17a2 2 0 1 0 .1 0',color:['#5676d4 #abd6ff #fff','#995925 #ffca67 #fff5c0','#147d82 #66f6d8 #e0ffec']},
 market:{name:'赛博夜市',desc:'摆摊、招徕食客，看灯火渐亮',noun:'夜市',section:'开市清单',bg:split('灯笼老街 江畔灯会 花伞小巷'),tiles:[3,4,5],look:split('暖灯 像素 霓彩'),act:split('迎客 逛摊 出餐 打包 灯会 飘香 客潮 打烊'),extra:'街头灯串',hint:'选 1 到 3 个摊位，可任意投放或撤回游客。先取消一摊即可换商品。',list:split('烧烤 面摊 奶茶 花店 水果 玩具 背包客 情侣 学生 亲子 老人 外卖员'),groups:{0:'摊位 · 任选 1 至 3 种',6:'游客 · 可多选或清空'},symbols:split('🍢 🍜 🧋 💐 🍊 🧸 🎒 👫 👩‍🎓 👨‍👧 👴 🛵'),items:[0,1,2,6,7,8,10],glyph:'M3 10l2-6h14l2 6q-2 4-6 0-3 4-6 0-4 4-6 0M5 12v8h14v-8m-9 8v-5h4v5',color:['#793545 #ffb457 #fff2bf','#b0564b #f1cf90 #5282a6','#922bca #fd76cd #52f9f2']},
 city:{name:'赛博之城',desc:'调度航班、车流、列车和船舶',noun:'交通',section:'调度中心',bg:split('机场 停车场 高铁站 外滩港湾'),tiles:[6,7,8,9],look:split('未来 像素 霓彩'),act:split('起飞 降落 驶入 驶出 进站 发车 靠港 出航'),extra:'空中飞行器',hint:'在互动中调度，自动前往相应站点。该站没有载具时会调入一辆。',list:split('客机 货机 轿车 巴士 高铁 城际 客轮 货轮'),symbols:split('✈️ 🛩️ 🚗 🚌 🚄 🚆 🛳️ 🚢'),items:[0,1,2,3,4,5,6,7],glyph:'M2 21h20M4 21V9h6v12m0-16h7v16m0-11h4v11M13 2v3m0 4h1m-1 4h1m-1 4h1',color:['#3550aa #47bce6 #c1faff','#5a4d79 #ffae6c #aeecff','#5d3bcd #f25ca5 #55fff8']},
 faith:{name:'信仰之光',desc:'纪念地、莲台与静谧教堂',noun:'光影',section:'静景光影',bg:split('天安门 井冈山 万里长城 阿弥陀佛 观音菩萨 如来佛祖 弥勒佛 十字架 彩窗圣堂 暮光教堂'),tiles:[10,11,18,12,13,14,15,16,17,19],look:split('柔光 琥珀 星辉'),act:split('祈愿 点灯 飞鸽 花雨 光晕 飘云 星光 静观'),extra:'光影与生息',hint:'广场漫步、长城远足、莲灯漂流、教堂彩光随景变化。点静观，享受片刻安静。',list:split('光尘 祥云 白鸽 烛火 花瓣 星芒'),symbols:split('✨ ☁️ 🕊️ 🕯️ 🌸 🌟'),items:[0,3],glyph:'M12 2v5m-7-2 3 4m11-4-3 4M2 12h4m12 0h4M3 16q4 7 9 5 5 2 9-5-5 0-9 4-4-4-9-4M12 11q-5 5 0 9 5-4 0-9Z',color:['#906136 #f6ce77 #fffae5','#b6613d #ffb42f #ffda9c','#675c94 #aeaff7 #e5f4ff']}
};
const plainModes=['fireworks','farm','pets','grass','market','city','faith'];
for(const id of plainModes)modes[id].bg.push('空白','纯白','纯黑');
function pickLimit(m,n,shops){
 if(m===modes.market&&(shops<1||shops>3))return '请选择 1 至 3 个摊位，换商品前先取消一个';
 if(m===modes.pets&&n>14)return '最多同时放入 14 只伙伴';
 if(!n)return '至少保留一种'+m.noun
}
function collectionHeading(m,tank,i){
 if(m.groups?.[i]){
  const title=document.createElement('h3');title.style.cssText='grid-column:1/-1;margin:6px 0 0;font-size:13px';title.textContent=m.groups[i];tank.append(title)
 }
}
function faithTabs(m,scene){
 $('faithGroups')?.remove();
 if(m!==modes.faith)return;
 const tabs=document.createElement('div');tabs.id='faithGroups';
 tabs.style.cssText='display:grid;gap:4px;grid-template-columns:repeat(4,1fr);margin:0 0 12px';
 $('themes').before(tabs);
 const group=i=>i<3?0:i<7?1:i<10?2:3;
 const scenes=[...$('themes').children],groups=scenes.map((el,i)=>group(+(el.dataset.bg??i)));
 function show(k){
  [...tabs.children].forEach((el,i)=>{el.classList.toggle('sel',k===i);el.setAttribute('aria-pressed',k===i)});
  scenes.forEach((el,i)=>el.hidden=groups[i]!==k)
 }
 for(const [i,label] of split('红色纪念 佛教 基督教 素色').entries()){
  const el=document.createElement('button');el.hidden=!groups.includes(i);el.className='choice';el.style.cssText='padding:7px 0;font-size:13px';el.textContent=label;el.onclick=()=>show(i);tabs.append(el)
 }
 tabs.style.gridTemplateColumns='repeat('+new Set(groups).size+',1fr)';
 show(groups.includes(group(scene))?group(scene):groups[0])
}
// 实机和试玩共用。iPad 上点按钮时 WebKit 可先失焦到空目标，再派发 click。
// 只在按下或焦点明确移到菜单外时关闭，保留菜单项的原生点击与键盘操作。
function bindModeMenu(open){
 const trigger=$('play'),panel=$('modes'),root=$('switcher');
 trigger.onclick=()=>open(panel.hidden);
 function outside(e){if(!panel.hidden&&!root.contains(e.target))open(false)}
 document.addEventListener('pointerdown',outside);
 document.addEventListener('focusin',outside);
 root.onkeydown=e=>{
  if(e.key==='Escape'){open(false);trigger.focus();return}
  if(e.key!=='ArrowDown'&&e.key!=='ArrowUp')return;
  e.preventDefault();
  if(panel.hidden)return open(true);
  const buttons=[...panel.querySelectorAll('button')];
  buttons[(buttons.indexOf(document.activeElement)+(e.key==='ArrowUp'?-1:1)+buttons.length)%buttons.length].focus()
 }
}
// 两端共用图鉴，翻页不改变轮播列表。每次只传本组 12 或 16 位，允许单组清空。
const skyGroups=split('黄道十二 常见星座 北天巡游 赤道内外 南天漫步 深南星空'),skyCuts=[0,12,24,40,56,72,88];
function skyGroup(id){return id<12?0:id<24?1:2+((id-24)>>4)}
function skyGrid(group,cards,iconAt,jump,pick,change,notify){
 const tools=document.createElement('div'),tank=$('tank'),start=skyCuts[group],end=skyCuts[group+1],full=(1<<(end-start))-1;
 tools.id='skyTools';tank.before(tools);
 $('tip').textContent='点星图查看并加入轮播，勾选可单独调整。';
 function button(parent,text,cls,fn){
  const b=document.createElement('button');
  b.type='button';b.className=cls;b.textContent=text;b.onclick=fn;parent.append(b);return b
 }
 const groups=skyGroups.map((name,g)=>{
  const b=button(tools,name,'choice',()=>jump(g));
  b.classList.toggle('sel',group===g);b.setAttribute('aria-pressed',group===g);
  const count=document.createElement('span');b.append(count);return count
 });
 let bits=0,total=0,here;
 function request(a){
  if(!a&&total===counts[group]){rows.forEach(({check},j)=>check.checked=!!(bits&(1<<j)));return notify('至少保留一个星座')}
  change(group,a)
 }
 const counts=[],rows=[];
 const bulk=button(tools,'','groupLink',()=>request(bits===full?0:full));
 const every=button(tools,'全选 88 座','skyAll',()=>{if(total<88)change(6,1)});
 const locate=button(tools,'定位当前','skyLocate',()=>{
  if(here<0)return notify('认星时隐藏答案，轻点预览揭晓');
  if(group!==skyGroup(here))jump(skyGroup(here));
  const active=tank.querySelector('.current');
  active?.focus({preventScroll:true});active?.scrollIntoView({block:'nearest'})
 });
 for(let i=start;i<end;i++){
  const [name,en]=cards[i],row=document.createElement('div');row.className='skyItem';
  const b=button(row,'','skyPick',()=>pick(i));b.dataset.star=i;b.title=name+' · '+en;
  const cv=document.createElement('canvas');cv.width=cv.height=80;cv.className='cellArt';cv.setAttribute('aria-hidden','true');
  iconAt(cv.getContext('2d'),i);
  const label=document.createElement('span'),title=document.createElement('b'),sub=document.createElement('small');
  title.textContent=name;sub.textContent=en;label.append(title,sub);b.append(cv,label);
  const check=document.createElement('input');check.type='checkbox';check.setAttribute('aria-label','轮播'+name);
  check.onchange=()=>request(bits^(1<<(i-start)));
  row.append(check);tank.append(row);rows.push({b,check})
 }
 function current(id){
  if(here===id)return;
  here=id;locate.textContent=id<0?'认星中':'定位当前';
  rows.forEach(({b},j)=>{
   const on=here===start+j;b.classList.toggle('current',on);b.setAttribute('aria-current',on)
  })
 }
 // 状态轮询和轮播时只更新有变化的文字，避免整组按钮重新排版。
 function label(el,text){if(el.textContent!==text)el.textContent=text}
 function paint(selected){
  total=bits=0;
  groups.forEach((span,g)=>{
   let count=0;
   for(let i=skyCuts[g];i<skyCuts[g+1];i++)if(selected(i)){
    count++;if(g===group)bits|=1<<(i-start)
   }
   counts[g]=count;total+=count;label(span,count+'/'+(skyCuts[g+1]-skyCuts[g]))
  });
  label($('tcount'),'星座图鉴　'+total+' / 88');
  label(bulk,bits===full?'取消本组':'选中本组');
  if(every.getAttribute('aria-disabled')!==String(total===88))every.setAttribute('aria-disabled',total===88);
  label(every,total===88?'已全选':'全选 88 座');
  rows.forEach(({check},j)=>check.checked=!!(bits&(1<<j)))
 }
 return {paint,current}
}
// 同一份花型目录，两套勾选互不影响。实机以 /control 回传的掩码为准。
function fxPanel(art,sendMask){
 let mask=0;
 const cards=modes.fireworks.list.map((name,i)=>{
  const b=document.createElement('button');
  b.type='button';b.className='scene';b.onclick=()=>sendMask(mask^(1<<i));
  b.append(art(i),name);$('fxList').append(b);return b
 });
 return g=>{
  mask=g.fxMask;
  let count=0;
  cards.forEach((b,i)=>{
   const on=!!(mask&(1<<i));
   b.classList.toggle('sel',on);b.setAttribute('aria-pressed',String(on));
   count+=+on
  });
  $('fxCount').textContent='已选 '+count+' / '+cards.length;
  $('fxPlay').disabled=$('clearFx').disabled=!mask
 }
}
// 原型和 S3 控制台共享互动反馈。倒计时只更新当前按钮，不额外请求设备。
const fireCue=(()=>{
 const tip=$('care'),buttons=all('.actions button'),label=document.createElement('span');
 const tips=['点亮选中的花型','两翼依次升空，中央接力','五发同时绽放','三颗爱心一起跳动','彩色流星划过夜空','蓝粉双环环绕金色花心','金色星光倾泻而下','火树银花、彩虹与锦冠'];
 const times=[3100,3800,3300,3750,3850,3650,4350,6100];
 let active=-1,end=0,timer,total;
 function hint(text){
  if(active<0)tip.textContent=text;
  else tip.dataset.idle=text
 }
 function stop(){
  if(active<0)return;
  clearTimeout(timer);
  const b=buttons[active];
  b.removeAttribute('aria-current');b.style.removeProperty('--left');
  tip.textContent=tip.dataset.idle;delete tip.dataset.idle;
  active=-1
 }
 function progress(){
  const left=end-performance.now();
  if(left<=0)return stop();
  buttons[active].style.setProperty('--left',Math.min(1,left/total).toFixed(3));
  timer=setTimeout(progress,Math.min(140,Math.ceil(left)))
 }
 function play(i,remain,duration=times[i]){
  if(!duration||!(remain>0))return stop();
  clearTimeout(timer);
  if(active!==i){
   stop();active=i;tip.dataset.idle=tip.textContent;
   buttons[i].setAttribute('aria-current','true');
   label.textContent='正在播放'+modes.fireworks.act[i]+' · '+tips[i];
   tip.replaceChildren(label)
  }
  total=duration;end=performance.now()+remain;progress()
 }
 return {hint,play,stop}
})();
const holidays=split('原景 春节 圣诞 中秋 生日 国庆'),tabs=split('pets layout interact components global settings');
let profile='s3',key='fish',V,M,P,tab='pets',toastId,storeKey='cyberbox.prototype.2.',model,category=0;
const hasMode=id=>Object.prototype.hasOwnProperty.call(modes,id);
function builtInNotes(){return 6+(profile==='s3'?noteThemes.length:0)}
function expandNotes(notes){
 if(profile!=='s3'||notes.themes===4)return;
 const groups=notes.groups,legacy=notes.themes&&groups.length>=12;
 function fresh(i){
  const label=noteThemes[i];let name=label,k=1;
  while(groups.some(g=>g.name===name))name=label+' '+k++;
  return {name,yes:false,lines:[...presets[5+i]]}
 }
 if(legacy){
  // 原版猫屋和汪队合并，保留用户改写的内容、勾选和自编组。
  const cats=groups[9],dogs=groups[10],pets=fresh(3);
  if(cats.name!=='猫屋来信')pets.name=cats.name;
  else if(dogs.name!=='汪队出动')pets.name=dogs.name;
  pets.yes=cats.yes||dogs.yes;pets.lines=cats.lines.concat(dogs.lines);
  groups.splice(9,2,pets,fresh(4))
 }
 noteThemes.forEach((label,i)=>{if(!legacy||i>=6)groups.splice(6+i,0,fresh(i))});
 notes.themes=4
}
function init(){
 const games={};
 for(const [id,m] of Object.entries(modes)){
  games[id]={bg:id==='fish'?1:0,style:m.style||0,items:[...m.items],extra:id!=='fish',t:0,dt:0,state:{}};
 }
 const pet=(k,i)=>({id:i+1,k,xp:2*i,hue:0,name:''});
 games.fish.state={tank:modes.fish.items.map(pet),box:[pet(6,8),pet(12,9)],id:11};
 return {games,key:'fish',auto:true,tour:profile==='s3',cycles:[false,false],mins:[60,30],fest:0,props:[],bright:100,screenMode:0,angle:0,mirror:false,lock:false,city:0,slots:[0,1,2],open:[false,false,false],
 notes:{enabled:false,follow:false,minutes:5,dir:4,random:false,groups:['我的留言','爱人表白','为自己加油','英语单词','生活关怀','晚安好梦'].map((name,i)=>({name,yes:i>0&&i<3,lines:i?[...presets[i-1]]:[]}))}}
}
// 玩法只消费全局自动化设定。运行时属性不写入各玩法的存档。
let lastChange=[0,0];
function restore(id){
 profile=id;model=init();
 try{
  const saved=JSON.parse(localStorage.getItem(storeKey+id));
  if(saved?.games?.pets)model=saved;
  else if(saved?.games?.dogs){
   const {cats,dogs,...games}=saved.games,wasDog=saved.key==='dogs',pets=wasDog?dogs:cats;
   const items=[...cats.items,...dogs.items.map(i=>i+6)];
   const bg=pets.bg+(wasDog||pets.bg>=3?3:0);
   const pats=(cats.state.pats||0)+(dogs.state.pats||0);
   Object.assign(model.games,games,{pets:{...pets,items,bg,state:{pats}}});
   model={...saved,games:model.games,key:['dogs','cats'].includes(saved.key)?'pets':saved.key};
   delete model.route
  }
  else{
   const old=JSON.parse(localStorage.getItem('shoal.prototype.1'+id));
   if(old?.games?.fish){
    const current=old.games[old.key]||old.games.fish;
    const {games,...shared}=old;
    Object.assign(model,shared,{auto:current.auto,cycles:current.cycles,mins:current.mins});
    if(model.key==='cats')model.key='pets';
    for(const k of ['fish','cats','farm','fireworks']){
     const {auto,cycles,mins,start,fest,...data}=games[k];
     Object.assign(model.games[k==='cats'?'pets':k],data)
    }
   }
  }
 }catch{}
 expandNotes(model.notes);
 if(!Number.isInteger(model.volume)||model.volume<0||model.volume>100)model.volume=25;
 if(!hasMode(model.key))model.key='fish';
 // 兼容旧存档。当前玩法的点缀优先，按种类去重，保留原坐标。
 if(!model.props){
  model.props=[];
  for(const g of [model.games[model.key],...Object.values(model.games)])
   for(const p of g.props||[])if(model.props.length<9&&!model.props.some(item=>item.k===p.k))model.props.push(p)
 }
 model.tour=id==='s3'&&(model.tour??true);
 model.fxMask=id==='s3'&&model.fx!==false?model.fxMask&0x7fff:0;
 delete model.fx;
 if(model.tour)model.cycles=[true,true];
 if(id!=='s3'){model.fest=0;model.props=[]}
 // 试玩沿用旧存档中的点缀 ID 和坐标。30、31 号图像只保存在真实设备上。
 model.props=(Array.isArray(model.props)?model.props:[]).filter(p=>Number.isInteger(p?.k)&&
  p.k>=0&&p.k<propBounds.length&&!window.sceneAccents.custom(p.k)&&Number.isFinite(p.x)&&Number.isFinite(p.y)).slice(0,9);
 // 旧版小火焰沿用相同编号，加载即将木柴和火苗收进画面。
 for(const p of model.props)if(p.k>=21&&p.k<propBounds.length)placeProp(p);
 for(const v of Object.values(model.games)){
  delete v.props;
  Object.defineProperties(v,{auto:{get:()=>model.auto},fest:{get:()=>model.fest},
   lower:{get:()=>model.slots.some((x,i)=>x>=3&&model.open[i])},mirror:{get:()=>model.mirror}})
 }
 const sky=model.games.space;
 // 旧存档的全选随图鉴扩充，手动勾选过的保留原列表。
 if(!sky.atlas88&&sky.items.length===24)sky.items=[...modes.space.items];
 sky.atlas88=true;sky.bg=0;lastChange=[now,now];
 if(id!=='s3'){model.key='fish';const f=model.games.fish;f.bg=f.bg>=4&&f.bg<=12||f.bg>=19&&f.bg<=23?f.bg:4;f.style=[2,4,5].includes(f.style)?f.style:2;
  if(!f.state.lite){f.state.lite=1;f.state.tank=f.state.tank.filter(x=>x.k<14)}}
 if(id!=='s3')model.open[1]=false;
 if(id==='s3'&&!allowed().includes(model.games.fish.bg))model.games.fish.bg=25;
 if(model.fishCatalog!==2){model.fishCatalog=2;if(model.key==='fish')delete model.route}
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
bindModeMenu(showMenu);
const dockIcon=document.querySelector('.dock>svg path').getAttribute('d');
const fishIcon=$('tab-pets').querySelector('svg').outerHTML,fishActions=all('.actions button').map(b=>b.querySelector('svg').outerHTML);
function switchMode(id){
 fireCue.stop();
 const changed=model.key!==id;$('faithGroups')?.remove();
 model.key=key=id;M=modes[id];V=model.games[id];P=shoal[id];
 resetTour(!changed);resetFx();
 if(changed&&model.notes.follow)refreshPlaylist();
 if(id==='space')skyPage=skyGroup(V.state.current??12);
 $('play').disabled=profile!=='s3';$('play').querySelector('b').textContent=M.name;
 document.body.dataset.mode=id;
 document.querySelector('.dock>svg path').setAttribute('d',M.glyph||dockIcon);
 $('status').textContent=profile==='s3'?'本地原型':profile==='c3'?'C3 原型':'8266 原型';
 $('tab-pets').innerHTML=(M.glyph?svg(M.glyph):fishIcon)+M.noun;
 $('frame').setAttribute('aria-label',M.name+'预览，'+M.hint);
 $('frame').title=M.hint;$('board').textContent=$('brand').textContent+' · '+M.name;
 $('helpInfo').innerHTML='<p>'+M.hint+'</p>';
 const top=$('pane').scrollTop;
 category=family(V.bg);$('toast').hidden=true;caption();page(tab);persist();
 if(['components','global','settings'].includes(tab))$('pane').scrollTop=top
}
function caption(){
 $('caption').innerHTML=(V.fest?holidays[V.fest]+' · ':'')+M.bg[V.bg]+'<span>'+M.look[V.style]+'</span>';
 $('home').classList.toggle('bottomWidgets',V.lower)
}
function page(n){
 tab=n;for(const t of tabs){$(t).hidden=t!==n;const b=$('tab-'+t);b.classList.toggle('sel',t===n);b.setAttribute('aria-selected',t===n)}
 $('pane').scrollTop=0;
 ({pets,layout,interact,global:globalPanel,components,settings})[n]()
}
tabs.forEach(t=>listen('tab-'+t,()=>page(t)));
function icon(b,i){
 const a=document.createElement('canvas');a.width=a.height=80;a.className='cellArt';b.prepend(a);
 const c=a.getContext('2d');if(key==='fish')F.icon(c,i.k,V.style,80,i.hue);else P.icon(c,i)
}
function stats(){
 if(key==='fish')return;const s=V.state;
 const value=key==='farm'?'成熟 '+(s.ripe||0)+' / 12　·　已收获 '+(s.harvest||0)+' 份':key==='pets'?'已抚摸 '+(s.pats||0)+' 次':key==='space'?(s.quiz?'猜猜这是哪个星座？':M.list[s.current]||''):'已选 '+V.items.length+' 种'+M.noun;
 if(key==='space'&&tab==='pets')skyActive();
 if($('progress'))$('progress').textContent=value;
 if(tab==='interact')fireCue.hint(M.hint+'　'+value+(key==='fireworks'&&V.bg>=3?'。素色背景不显示水面倒影。':''))
}
function pets(){
 const fish=key==='fish',s=V.state;
 $('add').hidden=$('bcount').hidden=$('box').hidden=!fish;$('bcount').nextElementSibling.hidden=!fish;
 $('tank').classList.toggle('collection',!fish);
 atlas=null;$('skyTools')?.remove();$('tank').classList.toggle('skyList',key==='space');$('tank').classList.toggle('pack',key==='pets');
 $('tank').replaceChildren();$('box').replaceChildren();$('progress')?.remove();$('quick')?.remove();
 $('tcount').textContent=M.section+'　'+(fish?s.tank.length+' / 9':V.items.length+' / '+M.list.length);
 $('tip').textContent=fish?'点击宠物可改名、互动或移入仓库。':M.hint;
 if(key==='space')return skyCards();
 if(fish){
  $('bcount').textContent='仓库　'+s.box.length+' / 20';
  for(const id of ['tank','box'])for(const f of s[id]){
   const b=btn($(id),'<b>'+html(f.name||F.kinds[f.k])+'</b><small>Lv. '+(1+Math.floor(f.xp/6))+'</small>',()=>editFish(f,id),'pet');icon(b,f)
  }
 }else{
  M.list.forEach((n,i)=>{
   collectionHeading(M,$('tank'),i);
   let b=btn($('tank'),'<b>'+n+'</b>',()=>{
    const next=V.items.includes(i)?V.items.filter(k=>k!==i):[...V.items,i];
    const problem=pickLimit(M,next.length,next.filter(x=>x<6).length);
    if(problem)return toast(problem);
    V.items=next;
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
 options($('species'),F.kinds.slice(0,profile==='s3'?F.kinds.length:14),f?.k||0);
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
const fishGroups=[[19,20,21,22,23],[4,5,6,7,8,9,10,11,12,3,26,27],[0,1,2,13,14,15,16,17,18],[25]];
const family=i=>key==='fish'?fishGroups.findIndex(row=>row.includes(i)):0;
const allowed=()=>profile==='s3'?fishGroups.flat():[...fishGroups[1].slice(0,9),...fishGroups[0]];
const looks=()=>profile!=='s3'?[2,5,4]:key==='fish'?[0,1,2,5,3,4,6,7,8]:M.look.map((_,i)=>i);
function apply(n,i){
 V[n?'style':'bg']=i;lastChange[n]=now;resetTour();refreshLook()
}
function refreshLook(){
 category=family(V.bg);persist();caption();
 if(tab==='layout')layout();
 else if(tab==='global')tourStatus();
 else if(tab==='components')festivals();
 else if(tab==='interact')interact();
 else if(tab==='pets'&&key==='fish')pets()
}
function layout(){
 const fish=key==='fish',sky=key==='space';$('workshop').hidden=!fish||V.style!==4;
 $('layout').querySelector('h2').textContent=fish?'鱼缸背景':'场景背景';
 $('where').textContent=M.bg[V.bg];
 $('skyHint').hidden=!sky;
 $('themes').classList.toggle('sky',sky);
 $('layout').querySelector('.right h2').textContent=(key==='fireworks'?'烟花色彩':M.noun+'画风');
 $('categories').replaceChildren();$('categories').hidden=!fish;
 if(fish)split('字符背景 像素背景 仿真背景 生态鱼缸').forEach((name,i)=>{
  if(profile!=='s3'&&i>1)return;
  btn($('categories'),name,()=>{category=i;layout();if(fishGroups[i].length===1)apply(0,fishGroups[i][0])},'',i===category)
 });
 $('themes').replaceChildren();
 for(const i of fish?fishGroups[category]:M.bg.keys()){
  if(fish&&profile!=='s3'&&!allowed().includes(i))continue;
  let b=btn($('themes'),M.bg[i],()=>apply(0,i),'scene',i===V.bg);b.prepend(thumb(key,i));
  if(!fish&&!sky&&i>=M.bg.length-3){let c=b.firstChild.getContext('2d');c.fillStyle=plainColors[i-M.bg.length+3];c.fillRect(0,0,192,192)}
  if(sky){b.disabled=true;b.style.opacity=1}
 }
 faithTabs(M,V.bg);$('styles').replaceChildren();
 for(const i of looks()){
  const b=btn($('styles'),M.look[i],()=>apply(1,i),'choice',V.style===i);
  if(fish){let a=document.createElement('canvas');a.width=a.height=80;b.prepend(a);F.icon(a.getContext('2d'),i>=5?18:0,i)}
  else b.insertAdjacentHTML('afterbegin','<i class="swatch" style="background:linear-gradient(105deg,'+M.color[i].split(' ').join(',')+')"></i>')
 }
}
function festivals(){
 if(profile!=='s3')return;
 $('fests').replaceChildren();
 holidays.forEach((name,i)=>{
  const b=btn($('fests'),name,()=>{model.fest=i;caption();festivals();persist()},'scene',model.fest===i);
  const a=document.createElement('canvas');a.width=120;a.height=72;b.prepend(a);
  if(i===0)a.getContext('2d').drawImage(thumb(key,V.bg),0,-24,120,120);else festThumb(a.getContext('2d'),i)
 });
}
function tourStatus(){
 $('tourBox').hidden=profile!=='s3';
 check($('tour'),model.tour);
 $('tourStep').textContent=model.tour?visited.size+' / '+(key==='fish'?allowed().length:M.bg.length)*M.look.length+' 组':'';
 $('clockHint').textContent=(model.tour?'两项已联动，间隔可调。关闭自动切换主题后可分别开关。':'仅在当前玩法内轮换。')+(key==='space'?'星海只按画风间隔轮换。':'')
}
listen('tour',()=>{
 if(profile!=='s3')return;
 model.tour=!model.tour;
 if(model.tour)model.cycles=[true,true];
 resetTour();globalPanel();persist()
});
function globalPanel(){
 const tips={fish:'随机喂食、钓鱼和鱼群来访',farm:'随机触发晴雨、蝴蝶和小鸡来访',pets:'伙伴自主玩耍',grass:'牧群漫步与风雨变化',market:'夜市开张与游客走动',city:'当前站点载具进出',faith:'花雨与光影交替',fireworks:'按选中的花型自动燃放烟花',space:'随机轮播选中的星座，流星不时划过'};
 $('autoHelp').textContent=M.name+' · '+tips[key];
 tourStatus();
 check($('auto'),model.auto);
 for(const [n,id] of ['scene','style'].entries()){
  const input=$(id+'Minutes'),b=$(n?'styleCycle':'cycle');
  input.value=model.mins[n];input.onchange=()=>{input.value=model.mins[n]=clamp(Math.round(+input.value)||1,1,32767);lastChange[n]=now;persist()};
  b.disabled=model.tour;check(b,model.cycles[n]);b.onclick=()=>{lastChange[n]=now;check(b,model.cycles[n]=!model.cycles[n]);persist()}
 }
 const display=$('bright'),box=profile==='s3';
 $('volumeBox').hidden=!box;
 showVolume(model.volume);
 display.min=box?0:20;display.step=box?1:5;
 display.value=box&&model.screenMode===2?0:box&&model.screenMode===1?10:model.bright;
 $('percent').textContent=display.value+'%';
 $('angles').replaceChildren();[0,90,180,270].forEach(n=>btn($('angles'),n+'°',()=>{model.angle=n;globalPanel();persist()},'',model.angle===n));
 check($('mirror'),model.mirror)
}
listen('auto',()=>{check($('auto'),model.auto=!model.auto);persist()});
function showVolume(value){
 const text=value?value+'%':'0% · 静音';
 $('soundVolume').value=value;
 $('soundVolume').setAttribute('aria-valuetext',text);
 $('soundPercent').textContent=text
}
$('soundVolume').oninput=e=>{showVolume(model.volume=+e.target.value);persist()};
$('bright').oninput=e=>{
 const level=+e.target.value;
 if(level)model.bright=level;
 if(profile==='s3'){model.screenMode=level?0:2;refreshQuiet()}
 $('percent').textContent=level+'%';persist()
};
listen('mirror',()=>{check($('mirror'),model.mirror=!model.mirror);persist()});
const parts=['tail','spine','eye','size'];
function shape(){return parts.map(id=>$(id).selectedOptions[0].textContent).join('')}
parts.forEach((id,i)=>{options($(id),[['><','}>','~<','}<'],['((','[[','==','~~'],['o','O','@','*'],['>','>>','>>>','▷']][i],0);$(id).onchange=()=>$('specimen').textContent=shape()});
$('specimen').textContent=shape();
listen('random',()=>{parts.forEach(id=>$(id).selectedIndex=Math.floor(Math.random()*4));$('specimen').textContent=shape()});
listen('apply',()=>{V.state.shape=shape();persist();toast('已应用造型')});
document.querySelector('[data-op="classic"]').onclick=()=>{V.state.shape='';apply(0,19)};
function previewCue(i){
 if(key!=='fireworks')return;
 const ms=[3080,3860,3240,3550,4550,3160,5850,6350][i];
 fireCue.play(i,ms,ms)
}
function interact(){
 all('.actions button').forEach((b,i)=>{
  b.innerHTML=(key==='fish'?fishActions[i]:modeIcons[key][i])+M.act[i];b.title=M.act[i];
  b.onclick=()=>{b.classList.add('fired');setTimeout(()=>b.classList.remove('fired'),480);toast(P.action(i,V));previewCue(i);stats();persist()}
 });
 const b=$('air'),h=b.previousElementSibling;
 if(!h.dataset.icon)h.dataset.icon=h.querySelector('svg').outerHTML;
 h.innerHTML=(M.glyph?svg(M.glyph):h.dataset.icon)+M.extra;
 b.setAttribute('aria-label',M.extra);check(b,V.extra);
 b.disabled=key==='fireworks'&&V.bg>=3;
 b.onclick=()=>{check(b,V.extra=!V.extra);persist()};
 fireCue.hint(M.hint);stats()
}
let skyPage=1,atlas;
function skyActive(){atlas?.current(V.state.quiz?-1:V.state.current??12)}
function skyCards(){
 function sync(){
  atlas.paint(i=>V.items.includes(i));skyActive();persist()
 }
 function pick(i){
  if(!V.items.includes(i)){V.items.push(i);V.items.sort((a,b)=>a-b)}
  P.select(i,V);sync()
 }
 function change(g,bits){
  V.items=M.items.filter(i=>g===6||(skyGroup(i)===g?bits&(1<<(i-skyCuts[g])):V.items.includes(i)));
  if(!V.items.includes(V.state.current))P.select(V.items[0],V);
  sync()
 }
 atlas=skyGrid(skyPage,P.cards.map(a=>[a.name,a.en]),P.icon,g=>{skyPage=g;pets()},pick,change,toast);
 atlas.paint(i=>V.items.includes(i));skyActive()
}
