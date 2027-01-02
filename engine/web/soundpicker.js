// 资源库、闹钟和提醒共用全局音效目录。34 号是玩法私有声槽，不能作为全局原件。
const globalAudio=(()=>{
 const member=(s,i)=>i>=0&&i<34&&!!s?.names?.[i]&&!resourceUI.personal(1,i);
 const available=(s,i)=>member(s,i)&&!resourceUI.hiddenSound(s,i);
 const key=s=>JSON.stringify([classUI.rev,s?.names,s?.hidden,s?.bytes,s?.mp3,s?.sceneHidden,S?.bundles?.private?.[1]]);
 function grouped(s,showHidden=false){
  const rows=classUI.labels(1).map(()=>[]);
  s?.names?.forEach((_,i)=>{
   if(member(s,i)&&(showHidden||!resourceUI.hiddenSound(s,i)))rows[classUI.index(1,classUI.soundKey(i,s),resourceUI.soundBase(i))].push(i)
  });
  return rows
 }
 return {available,key,grouped,labels:()=>classUI.labels(1)}
})();
// 一个编辑器内共享一个按需创建的列表。选择和移除只改草稿，保存与并发检查由调用方负责。
function soundPicker({items,libraryId,changed,locks}){
 const refs={},radios={},speech={},signature={},keys=Object.keys(items),alarm=libraryId==='alarmLibrary';
 const library=document.createElement('div'),stock=document.createElement('div'),empty=document.createElement('small');
 for(const node of Object.values(items))node.classList.add('soundPicker');
 library.id=libraryId;library.hidden=true;library.setAttribute('role','region');library.setAttribute('aria-label','全局语音声效');
 stock.id=libraryId+'List';stock.className='soundPickerList';empty.className='soundPickerEmpty';
 library.append(empty,stock);
 let picking='',assetsKey='';
 const available=i=>globalAudio.available(S?.sound,i);
 const identity=i=>available(i)?JSON.stringify([S.sound.names[i],S.sound.bytes?.[i]]):'';
 const missing=k=>refs[k]>=0&&(!available(refs[k])||signature[k]!==identity(refs[k]));
 function action(cls,text,fn){
  const b=document.createElement('button');
  b.type='button';b.className=cls;b.textContent=text;b.onclick=fn;return b
 }
 // 只请求设备的电台目录。使用稳定的 ref，不用列表位置、名称或网址识别电台。
 let stations=[],loaded=false,error='',choosing='',requestId=0,started=false,serviceKey='';
 const chooser=document.createElement('div');
 chooser.id=libraryId+'Radio';chooser.className='calStationPicker';
 function closeStations(){
  if(!choosing)return;
  const b=items[choosing].querySelector('.calStationPick');
  b.setAttribute('aria-expanded','false');b.textContent=radios[choosing]?'更换':'＋ 选择电台';
  choosing='';chooser.remove();chooser.replaceChildren()
 }
 function choose(k,ref){
  closeStations();radios[k]=ref;if(ref)delete speech[k];
  soundRow(k);changed();
  items[k].querySelector('.calStationPick').focus({preventScroll:true})
 }
 function serviceLink(node,reopen){
  const svc=window.boxRadioService?.();
  if(!svc?.installed)return;
  const start=!svc.running;
  if(!start&&svc.auto)return;
  const b=action('calRadioService',start?'启动网络电台':'开启电台自启',async()=>{
   if(b.disabled)return;
   b.disabled=true;
   try{
    if(start)await window.boxRadioStart();else await window.boxRadioAuto();
    const v=window.boxRadioService();
    if(start?v?.running:v?.auto){
     if(start&&reopen&&reopen===choosing)readStations();
     return
    }
    b.textContent='未生效，重试'
   }finally{if(online&&!busy)b.disabled=false}
  });
  node.append(b)
 }
 function stationRow(k){
  const node=items[k],ref=radios[k];
  if(k in speech){node.querySelector('.calStation')?.remove();return}
  const root=document.createElement('div'),row=document.createElement('div'),name=document.createElement('span');
  root.className='calStation';row.className='calStationRow';
  const pick=action('calStationPick',choosing===k?'收起':ref?'更换':'＋ 选择电台',()=>{
   const open=choosing!==k;closeLibrary();if(!open)return;
   choosing=k;pick.textContent='收起';pick.setAttribute('aria-expanded','true');
   node.append(chooser);readStations()
  });
  pick.setAttribute('aria-controls',chooser.id);pick.setAttribute('aria-expanded',String(choosing===k));
  const title=node.firstElementChild.firstElementChild.textContent;
  pick.setAttribute('aria-label',title+' · 选择网络电台');
  row.append(name,pick);root.append(row);
  if(!ref)name.textContent='网络电台';
  else{
   const current=stations.find(r=>r.ref===ref),svc=window.boxRadioService?.();
   name.textContent=current?'电台 · '+current.name:loaded?'电台已移除或更换地址':'已选网络电台';
   const remove=action('calStationRemove','移除',()=>choose(k,0));
   remove.setAttribute('aria-label','移除'+title+'的电台引用');row.append(remove);
   const tip=document.createElement('small');
   const reason=error||(!current&&loaded?'原引用已失效，请重选。':svc&&!svc.running?'电台服务未运行。':'');
   const fallback=refs[k]>=0?'播放备用音效':alarm?'改用内置提示音':'仅在屏幕提示';
   tip.textContent=reason+(alarm?'电台持续播放，直到手动停止、下一条闹钟响起或免打扰禁止闹钟。':'电台播放 60 秒。')+'8 秒内未开播或电台不可用时'+fallback+'。';
   if(reason)tip.className='warn';
   root.append(tip);serviceLink(root,k)
  }
  const old=node.querySelector('.calStation');
  if(old)old.replaceWith(root);else node.append(root)
 }
 function stationOptions(k){
  chooser.replaceChildren();
  const note=document.createElement('small');
  chooser.append(note);
  if(error||!stations.length){
   note.textContent=error||'暂无可选电台。请先在「插件 → 网络电台」中添加。';
   if(error)serviceLink(chooser,k);
   return
  }
  note.textContent='选中后优先播放电台，本地音效作为备用。';
  const search=document.createElement('input'),list=document.createElement('div');
  search.type='search';search.placeholder='搜索名称或分类';search.setAttribute('aria-label',search.placeholder);
  list.id=chooser.id+'List';list.className='soundPickerList';chooser.append(search,list);
  function paint(){
   const groups=new Map(),key=search.value.trim().toLowerCase();
   list.replaceChildren();
   for(const station of stations){
    const cat=window.boxRadioCategory?.(station)||'其他';
    if(key&&!(cat+' '+station.name).toLowerCase().includes(key))continue;
    if(!groups.has(cat))groups.set(cat,resourceUI.category(list,cat));
    const row=document.createElement('div'),label=document.createElement('span');
    row.className='inventoryItem';row.dataset.ref=station.ref;
    label.textContent=(station.pinned?'置顶 · ':'')+station.name;row.append(label);
    if(station.ref===radios[k]){
     const current=document.createElement('small');current.textContent='已选';row.append(current)
    }else{
     const use=action('calStationUse','选用',()=>choose(k,station.ref));
     use.setAttribute('aria-label','选用'+station.name);row.append(use)
    }
    groups.get(cat).append(row)
   }
   resourceUI.totals(list);
   if(key)for(const box of list.children)box.open=true;
   if(!groups.size)list.textContent='没有匹配的电台';
   list.scrollTop=0;locks()
  }
  search.oninput=paint;paint()
 }
 async function readStations(){
  const seq=++requestId;
  started=true;
  if(choosing)chooser.textContent='正在读取电台…';
  try{
   const data=await get('/radio',undefined,undefined,7000);
   if(seq!==requestId)return;
   stations=data.stations.filter(r=>Number.isInteger(r?.ref)&&r.ref>0&&r.ref<=4294967295&&r.name);
   loaded=true;error=''
  }catch(e){
   if(seq!==requestId)return;
   if(e===401){authFail();return}
   loaded=false;stations=[];
   error=(e?.status||e)===409?'请先在插件页安装并启动网络电台。':'未能读取电台，请重新展开。'
  }
  for(const k of keys)if(radios[k])stationRow(k);
  if(choosing)stationOptions(choosing);
  locks()
 }
 chooser.onkeydown=e=>{
  if(e.key==='Escape'&&choosing){
   const b=items[choosing].querySelector('.calStationPick');
   e.preventDefault();closeStations();b.focus({preventScroll:true})
  }
 };
 function closeLibrary(){
  closeStations();
  if(!picking)return;
  const b=items[picking].querySelector('.calPick');
  b.setAttribute('aria-expanded','false');b.textContent=refs[picking]<0?'＋ 从全局导入':'更换';
  picking='';library.hidden=true;library.remove();stock.replaceChildren()
 }
 function use(k,i){
  closeLibrary();
  refs[k]=i;signature[k]=identity(i);
  soundRow(k);changed();
  items[k].querySelector('.calPick').focus({preventScroll:true})
 }
 function openLibrary(k){
  const open=picking!==k;
  closeLibrary();
  if(!open)return;
  picking=k;
  const node=items[k],btn=node.querySelector('.calPick');
  btn.textContent='收起';btn.setAttribute('aria-expanded','true');
  for(const [g,entries] of globalAudio.grouped(S.sound).entries()){
   const ids=entries.filter(i=>i!==refs[k]||missing(k));
   if(!ids.length)continue;
   const box=resourceUI.category(stock,globalAudio.labels()[g]);
   for(const i of ids){
    const name=S.sound.names[i],row=document.createElement('div'),label=document.createElement('span');
    row.className='inventoryItem';row.dataset.asset=i;label.textContent=name;
    const add=action('calUse','导入',()=>use(k,i));
    add.setAttribute('aria-label','导入'+name);
    row.append(label,resourceUI.audition(i,name),add);box.append(row)
   }
  }
  resourceUI.totals(stock);
  empty.hidden=!!stock.childElementCount;
  if(!empty.hidden)empty.textContent=(refs[k]>=0&&!missing(k)?'暂无其他可用音效。':'')+'可在「资源 → 语音声效」添加音频。';
  node.append(library);library.hidden=false;stock.scrollTop=0;
  locks()
 }
 function voiced(){return Object.keys(speech).length>0}
 function values(){return Object.fromEntries(Object.entries(speech).map(([k,v])=>[k,v.trim()]))}
 function speechError(){
  for(const [k,t] of Object.entries(values())){
   const name=items[k].firstElementChild.firstElementChild.textContent;
   if(!t)return '请填写「'+name+'」的语音播报内容，或移除语音。';
   if(/[\u0000-\u001f\u007f-\u009f]|[\ud800-\udfff]/u.test(t)||new TextEncoder().encode(t).length>96)return '「'+name+'」的内容最多 96 字节（约 32 个汉字），请勿使用控制字符。';
   if(!alarm&&t.split('{标题}').length>2)return '每段播报内容只能包含一个 {标题}。'
  }
  return ''
 }
 function speechRow(k){
  const node=items[k],active=k in speech;
  node.querySelector('.calSpeech')?.remove();
  if(radios[k])return;
  const box=document.createElement('div'),line=document.createElement('div'),name=document.createElement('span');
  const title=node.firstElementChild.firstElementChild.textContent;
  box.className='calSpeech';line.className='calStationRow';name.textContent='语音合成 · TTS';
  const pick=action('calSpeechPick',active?'移除':'＋ 文字播报',()=>{
   closeLibrary();
   if(active)delete speech[k];else speech[k]='';
   soundRow(k);changed();
   node.querySelector(active?'.calSpeechPick':'.calSpeechText')?.focus({preventScroll:true})
  });
  pick.setAttribute('aria-label',(active?'移除':'添加')+title+'文字播报');
  line.append(name,pick);box.append(line);node.append(box);
  if(!active)return;
  const input=document.createElement('input'),hint=document.createElement('small'),state=document.createElement('small');
  input.type='text';input.autocomplete='off';input.className='calSpeechText';input.maxLength=96;
  input.setAttribute('aria-label',title+'的播报内容');input.value=speech[k];
  input.placeholder=alarm?'例如，早上好，该起床啦':'例如，今天有一项提醒，{标题}';
  state.className='calSpeechState';box.append(input,hint,state);
  const paint=()=>{
   const n=new TextEncoder().encode(input.value.trim()).length;
   hint.textContent=n+' / 96 字节 · '+(alarm?'到点朗读一次，失败时改用备用铃声。':'可用 {标题} 朗读当日事项名。');
   hint.classList.toggle('warn',n>96)
  };
  input.oninput=()=>{speech[k]=input.value;paint();changed()};paint()
 }
 function speechService(){
  if(!voiced())return;
  const svc=window.boxTtsService?.();
  for(const k of Object.keys(speech)){
   const e=items[k].querySelector('.calSpeechState');if(!e)continue;
   const v=!svc?.running?'请在插件页安装并启动 TTS，未运行时使用备用方式。':!svc.auto?'建议开启 TTS 开机自启，以便断电重启后继续播报。':'';
   if(e.textContent!==v)e.textContent=v
  }
 }
 function soundRow(k){
  const i=refs[k],node=items[k],head=node.firstElementChild;
  node.querySelector('.inventoryItem')?.remove();head.querySelector('.calPick')?.remove();node.querySelector('.calStation')?.remove();
  const row=document.createElement('div'),label=document.createElement('span');
  row.className='inventoryItem';row.append(label);
  const pick=action('calPick',i<0?'＋ 从全局导入':'更换',()=>openLibrary(k));
  pick.setAttribute('aria-expanded','false');pick.setAttribute('aria-controls',libraryId);
  pick.setAttribute('aria-label',head.firstElementChild.textContent+' · 从全局导入音效');
  if(i<0){
   label.className='calSilent';label.textContent=(radios[k]||k in speech)?(alarm?'备用 · 内置提示音':'备用 · 仅屏幕提示'):'仅屏幕提示';row.append(pick)
  }else{
   pick.classList.add('compact');head.insertBefore(pick,head.querySelector('.wSwitch'));
   if(missing(k)){
    label.className='warn';label.textContent='音效已变化，请更换或移除'
   }else{
    label.textContent=(radios[k]||k in speech?'备用 · ':'')+S.sound.names[i];row.append(resourceUI.audition(i,S.sound.names[i]))
   }
   const remove=action('calRemove','移除',()=>use(k,-1));
   remove.setAttribute('aria-label','移除'+head.firstElementChild.textContent+'的音效引用');
   row.append(remove)
  }
  node.append(row);stationRow(k);speechRow(k);speechService()
 }
 function sync(key=globalAudio.key(S?.sound)){
  const service=window.boxRadioService?.(),next=[service?.installed,service?.running,service?.auto].join();
  const updated=serviceKey!==next;
  serviceKey=next;
  if(key!==assetsKey){assetsKey=key;closeLibrary();keys.forEach(soundRow)}
  else if(updated)keys.forEach(stationRow);
  speechService();
  if((!started||updated)&&keys.some(k=>radios[k]))readStations()
 }
 function reset(values,fallback=-1,streams={},tts={}){
  closeLibrary();assetsKey=null;requestId++;started=loaded=false;error='';stations=[];
  for(const k of keys){
   delete speech[k];if(tts?.[k]&&!streams?.[k])speech[k]=tts[k];
   refs[k]=values?.[k]??fallback;radios[k]=streams?.[k]||0;
   signature[k]=identity(refs[k])
  }
 }
 library.onkeydown=e=>{
  if(e.key==='Escape'&&picking){
   const b=items[picking].querySelector('.calPick');
   e.preventDefault();closeLibrary();b.focus({preventScroll:true})
  }
 };
 return {refs,radios,speech,speechError,voiced,values,missing,reset,sync,close:closeLibrary}
}
