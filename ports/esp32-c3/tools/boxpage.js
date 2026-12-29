// C3 六玩法。只使用设备确认的状态，模式编号与 S3 相同。
const compact=(()=>{
 const split=s=>s.split(' '),skyNames=/* stars */;
 const modes={/* catalog */};
 const ids=/* ids */;
 const select=$('play'),send=(op,a=0,b=0)=>command('box',op,a,b);
 const paintQuiet=createQuietPanel((...args)=>command('quiet',...args),message,v=>command('screenMode',v));
 let mode=-1;
 ids.forEach((key,i)=>{
  if(!key)return;
  const game=modes[key];
  if(game&&key!=='space')game.bg.push('空白','纯白','纯黑');
  select.add(new Option(game?.name||'赛博鱼缸',i))
 });
 select.onchange=async()=>{const id=Number(select.value);select.value=mode;if(id!==mode)await send(0,id)};
 $('tour').onclick=()=>send(7,+!S.game.tour);
 const sections=['pets','layout','interact'].map(id=>{
  const root=$(id),base=document.createElement('div'),panel=document.createElement('div');
  base.append(...root.childNodes);panel.className='modePanel';
  root.append(base,panel);return {base,panel}
 });
 const labels=$('tab-pets'),fishTab=labels.innerHTML;
 const controls={};
 function grid(element,id,values,click,icons){
  const group=document.createElement('div');
  group.id=id;group.className=id==='boxActions'?'grid four actions':'grid boxGrid';
  controls[id]=values.map((text,i)=>{
   const button=document.createElement('button');
   button.type='button';button.className='choice';
   button.innerHTML=(icons?.[i]||'');
   button.append(text);
   button.onclick=()=>click(i);
   group.append(button);return button
  });
  element.append(group)
 }
 function title(root,text,tag='h2'){
  const el=document.createElement(tag);el.textContent=text;root.append(el)
 }
 function toggle(i){
  const mask=S.game.mask^(1<<i);
  if(mode===6){
   const shops=(mask&63).toString(2).split('1').length-1;
   if(!shops||shops>3)return message('保留 1 至 3 个摊位，换商品前先取消一个')
  }
  if(mode===3&&mask.toString(2).split('1').length>15)return message('最多同时放入 14 只伙伴');
  if(!mask&&mode===5)return message('请至少保留一个星座');
  send(3,mask)
 }
 function enter(g,game){
  mode=g.mode;
  const key=ids[mode];
  for(const {base,panel} of sections){
   base.hidden=!!mode;panel.hidden=!mode;panel.replaceChildren()
  }
  $('pane').scrollTop=0;
  labels.innerHTML=fishTab;
  if(!mode)return;
  const [things,layout,actions]=sections.map(s=>s.panel);
  labels.innerHTML='<svg viewBox="0 0 24 24" aria-hidden="true"><path d="'+game.glyph+'"/></svg>'+game.noun;
  title(things,game.section);title(things,game.hint,'small');
  grid(things,'boxThings',game.list,toggle);
  if(game.groups)for(const [i,label] of Object.entries(game.groups)){
   const head=document.createElement('h3');head.textContent=label;
   controls.boxThings[i].before(head)
  }
  title(layout,'场景背景');grid(layout,'boxScenes',game.bg,i=>send(1,i));
  if(key==='faith'){
   for(const [i,label] of [[0,'纪念地'],[3,'佛教'],[7,'基督教'],[10,'素色']]){
    const head=document.createElement('h3');head.textContent=label;
    controls.boxScenes[i].before(head)
   }
  }
  title(layout,'画风');grid(layout,'boxStyles',game.look,i=>send(2,i));
  grid(actions,'boxActions',game.act,i=>send(5,i),window.modeIcons[key]);
  const row=document.createElement('div');row.className='row separate';
  title(row,game.extra,'h3');
  const extra=document.createElement('button');
  extra.id='boxExtra';extra.className='wSwitch';extra.setAttribute('role','switch');
  extra.setAttribute('aria-label',game.extra);extra.onclick=()=>send(4,+!S.game.extra);
  row.append(extra);actions.append(row);
  title(actions,game.hint,'small')
 }
 function lock(){
  select.disabled=busy||!online;
  for(const id of ['styleCycle','cycle'])$(id).disabled=busy||!online||!!S?.game?.tour
 }
 function paint(s){
  const g=s.game,game=modes[ids[g.mode]];
  if(g.mode!==mode)enter(g,game);
  select.value=mode;
  paintQuiet(s.quiet,false,false,s.screenMode);
  $('tour').setAttribute('aria-checked',String(!!g.tour));
  $('tourStep').textContent=g.tour?g.step+' / '+g.total:'';
  $('autoHelp').textContent=game?.desc||'随机喂食、钓鱼和鱼群来访';
  $('frame').setAttribute('aria-label',select.selectedOptions[0].text+'预览，轻点互动');
  if(!mode)return;
  $('caption').textContent=game.bg[g.bg]+' · '+game.look[g.style];
  $('activity').textContent='';
  $('boxExtra').setAttribute('aria-checked',String(!!g.extra));
  controls.boxThings.forEach((b,i)=>choose(b,!!(g.mask&(1<<i))));
  controls.boxScenes.forEach((b,i)=>choose(b,i===g.bg));
  controls.boxStyles.forEach((b,i)=>choose(b,i===g.style))
 }
 setupFolds();
 return {send,paint,lock}
})();
