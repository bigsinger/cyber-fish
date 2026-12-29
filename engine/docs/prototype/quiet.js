// 统一实机与试玩的面板。控制台编辑整条记录后一次提交，时间计算由设备自己执行。
window.createQuietPanel=function(send,notify,setDisplay){
 const el=id=>document.getElementById(id);
 const slots=6,master=el('quietMaster'),list=el('quietList'),edit=el('quietEditor'),add=el('quietAdd');
 const name=el('quietName'),title=el('quietEditTitle'),warn=el('quietWarn');
 const pad=n=>String(n).padStart(2,'0'),format=n=>pad(Math.floor(n/60))+':'+pad(n%60);
 const set=(button,on)=>button.setAttribute('aria-checked',String(!!on));
 const choices=[['睡眠',1380,420,15],['午休',750,810,15],['专注',540,660,13]];
 const hour=key=>el('quiet'+key+'H'),minute=key=>el('quiet'+key+'M');
 for(const key of ['Start','End']){
  for(const [element,total] of [[hour(key),24],[minute(key),60]]){
   for(let i=0;i<total;i++)element.add(new Option(pad(i),i))
  }
 }
 const pair=(key,value)=>{hour(key).value=Math.floor(value/60);minute(key).value=value%60};
 const read=key=>+hour(key).value*60+Number(minute(key).value);
 let value,signature='',audio=false,index=-1,orig='',waiting=false;
 function close(){
  index=-1;orig='';edit.hidden=true;warn.textContent='';list.hidden=false;
  add.hidden=!value.periods.includes(null)
 }
 function open(i){
  if(!value||waiting||i<0||i>=slots)return;
  index=i;
  const item=value.periods[i];
  const defaults=choices[i]||['时段 '+(i+1),540,600,13];
  const [start,end,flags,label]=item||[defaults[1],defaults[2],defaults[3],defaults[0]];
  orig=JSON.stringify(item);
  title.textContent=item?'编辑免打扰时段':'添加免打扰时段';
  list.hidden=add.hidden=true;edit.hidden=false;el('quietRemove').hidden=!item;
  name.value=label;pair('Start',start);pair('End',end);el('quietScreen').value=flags&2;
  for(const [key,n] of [['On',1],['Mute',4],['Alarm',8]])set(el('quiet'+key),flags&n);
  warn.textContent='';title.scrollIntoView({block:'nearest'})
 }
 for(const key of ['On','Mute','Alarm']){
  const b=el('quiet'+key);b.onclick=()=>set(b,b.getAttribute('aria-checked')!=='true')
 }
 async function write(...args){
  if(waiting||!value)return false;
  waiting=true;
  try{return await send(...args)}
  finally{waiting=false}
 }
 master.onclick=async()=>{
  if(!value)return;
  if(!value.enabled&&!value.periods.some(p=>p&&p[2]&1)){notify('请先添加并启用一个时段');return}
  await write(slots,+!value.enabled)
 };
 add.onclick=()=>open(value.periods.indexOf(null));
 el('quietCancel').onclick=close;
 el('quietRemove').onclick=async()=>{
  if(stale()||!confirm('删除这个免打扰时段？'))return;
  if(await write(index,0))close()
 };
 function stale(){
  if(index<0||orig!==JSON.stringify(value.periods[index])){
   warn.textContent='这个时段已在其他页面修改，请取消后重新编辑。';return true
  }
  return false
 }
 el('quietSave').onclick=async()=>{
  if(stale())return;
  const label=name.value.trim();
  if(!label||[...label].length>8){warn.textContent='名称请填写 1 到 8 个字。';return}
  const start=read('Start'),end=read('End');
  if(start===end){warn.textContent='开始时间和结束时间不能相同。';return}
  const flag=key=>el('quiet'+key).getAttribute('aria-checked')==='true';
  const flags=+flag('On')|+el('quietScreen').value|(flag('Mute')?4:0)|(flag('Alarm')?8:0);
  if(await write(index,start,end,flags,label)){
   close();notify(value.enabled?'时段已保存':'时段已保存，请开启免打扰模式')
  }
 };
 function render(){
  list.replaceChildren();
  value.periods.forEach((item,i)=>{
   if(!item)return;
   const [start,end,f,label]=item,active=value.active&(1<<i);
   const row=document.createElement('div'),body=document.createElement('button'),sw=document.createElement('button');
   const heading=document.createElement('b'),details=document.createElement('small'),hours=document.createElement('span');
   heading.textContent=label;
   hours.textContent=format(start)+' – '+(end<start?'次日 ':'')+format(end);
   details.textContent=(active?'生效中 · ':'')+(f&2?'黑屏':'背光')+(audio?
     ' · '+(f&4?'静音':'正常音量')+' · '+(f&8?'闹钟响铃':'闹钟不响'):'');
   row.className='row quietPeriod';row.classList.toggle('active',!!active);
   body.type=sw.type='button';body.append(heading,hours,details);
   body.setAttribute('aria-label','编辑'+label);body.onclick=()=>open(i);
   sw.className='wSwitch';sw.setAttribute('role','switch');set(sw,f&1);
   sw.setAttribute('aria-label','启用'+label);sw.onclick=()=>write(i,start,end,f^1,label);
   row.append(body,sw);list.append(row)
  });
  add.hidden=index>=0||!value.periods.includes(null)
 }
 const modes=Array.from(el('screenModes').children);
 modes.forEach((button,i)=>button.onclick=()=>setDisplay(i));
 function paint(next,speaker,backlight,manual){
  el('manualScreen').hidden=manual==null;
  if(manual!=null){
   modes.forEach((button,i)=>{
    button.classList.toggle('sel',i===manual);
    button.setAttribute('aria-pressed',String(i===manual))
   });
   const timed=next?.active?(next.dark?2:1):0;
   const hint=el('screenHint');
   const text=(timed>manual?'免打扰生效中，当前'+(timed===2?'黑屏':'低亮显示')+'。结束后恢复所选模式。':
    '0% 即黑屏，调高即可点亮。背光为 10%，点正常恢复上次亮度。')+
    (backlight?'黑屏会关闭背光。':'黑屏显示纯黑，直连电源的背光仍亮。')+'仅影响实屏。';
   if(hint.textContent!==text)hint.textContent=text
  }
  el('quietBox').hidden=!next;
  if(!next){signature='';value=null;return}
  audio=!!speaker;
  if(!value){value=next;close()}
  value=next;
  el('quietAudio').hidden=!speaker;
  set(master,value.enabled);
  const active=!!value.active;
  el('quietStatus').textContent=!value.enabled?'已关闭':!value.synced?'等待校时':active?'生效中':'已开启';
  const summary=(value.dark?'黑屏':'低亮显示')+(speaker?
   '、'+(value.mute?'静音':'正常音量')+'、'+(value.blockAlarm?'闹钟不响':'闹钟可响'):'');
  el('quietHint').textContent=!value.enabled?'开关关闭时，所有时段均暂停。':
   !value.synced?'等待本地校时，暂不生效。请保持页面打开。':
   active?'当前时段设置为'+summary+'。预览和控制可继续使用。':
   value.periods.some(p=>p&&p[2]&1)?'每天按设备当地时间执行，点时段即可修改。':'还没有启用的时段。';
  el('quietHelp').textContent='背光模式保留画面，亮度最多 10%。'+
   (backlight?'黑屏模式同时关闭背光。':'外接屏黑屏时显示纯黑，直连电源的背光仍亮。');
  el('quietOverlap').textContent='可设 6 段，结束早于开始表示跨夜。重叠时优先黑屏'+
   (speaker?'、静音和禁止闹钟。':'。');
  const sig=JSON.stringify([value.active,value.periods,audio]);
  if(sig!==signature){signature=sig;render()}
 }
 return paint
};
// 仅试玩。使用浏览器系统时间和本地进度，不访问设备。
window.makeDemoQuiet=function(modelForProfile,save,notify){
 const draw=window.createQuietPanel((i,a,b,c,d)=>{
  const model=modelForProfile();
  if(!model)return false;
  const q=model.quiet;
  if(i===6)q.enabled=a;
  else q.periods[i]=d?[a,b,c,d]:null;
  save();refresh();return true
 },notify,mode=>{
  const model=modelForProfile();
  if(!model)return false;
  model.screenMode=mode;save();refresh();globalPanel();return true
 });
 function refresh(){
  const model=modelForProfile();
  if(!model){draw(null);return}
  const q=model.quiet||(model.quiet={enabled:0,periods:[[1380,420,15,'睡眠'],null,null,null,null,null]});
  const local=new Date(),m=local.getHours()*60+local.getMinutes();
  const report={...q,synced:1,active:0};
  if(q.enabled)q.periods.forEach((item,i)=>{
   if(!item)return;
   const [s,e,f]=item;
   if((f&1)&&(s<e?m>=s&&m<e:m>=s||m<e)){
    report.active|=1<<i;report.dark|=f&2;report.mute|=f&4;report.blockAlarm|=!(f&8)
   }
  });
  draw(report,true,true,model.screenMode??0)
 }
 return refresh
};
