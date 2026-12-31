// 资源库、闹钟和提醒共用全局音效目录。34 号是玩法私有声槽，不能作为全局原件。
const globalAudio=(()=>{
 const member=(s,i)=>i>=0&&i<34&&!!s?.names?.[i]&&!resourceUI.personal(1,i);
 const available=(s,i)=>member(s,i)&&!resourceUI.hiddenSound(s,i);
 const key=s=>JSON.stringify([s?.names,s?.hidden,s?.bytes,s?.mp3,s?.sceneHidden,S?.bundles?.private?.[1]]);
 function grouped(s,showHidden=false){
  const {groups,group}=resourceUI.audio;
  const rows=groups.map(()=>[]);
  s?.names?.forEach((_,i)=>{
   if(member(s,i)&&(showHidden||!resourceUI.hiddenSound(s,i)))rows[i>=31?6:group[i]??5].push(i)
  });
  return rows
 }
 return {available,key,grouped}
})();
// 一个编辑器内共享一个按需创建的列表。选择和移除只改草稿，保存与并发检查由调用方负责。
function soundPicker({items,libraryId,changed,locks}){
 const refs={},signature={},keys=Object.keys(items);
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
 function closeLibrary(){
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
   const box=resourceUI.category(stock,resourceUI.audio.groups[g]);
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
 function soundRow(k){
  const i=refs[k],node=items[k],head=node.firstElementChild;
  node.querySelector('.inventoryItem')?.remove();head.querySelector('.calPick')?.remove();
  const row=document.createElement('div'),label=document.createElement('span');
  row.className='inventoryItem';row.append(label);
  const pick=action('calPick',i<0?'＋ 从全局导入':'更换',()=>openLibrary(k));
  pick.setAttribute('aria-expanded','false');pick.setAttribute('aria-controls',libraryId);
  pick.setAttribute('aria-label',head.firstElementChild.textContent+' · 从全局导入音效');
  if(i<0){
   label.className='calSilent';label.textContent='仅屏幕提示';row.append(pick)
  }else{
   pick.classList.add('compact');head.insertBefore(pick,head.querySelector('.wSwitch'));
   if(missing(k)){
    label.className='warn';label.textContent='音效已变化，请更换或移除'
   }else{
    label.textContent=S.sound.names[i];row.append(resourceUI.audition(i,label.textContent))
   }
   const remove=action('calRemove','移除',()=>use(k,-1));
   remove.setAttribute('aria-label','移除'+head.firstElementChild.textContent+'的音效引用');
   row.append(remove)
  }
  node.append(row)
 }
 function sync(key=globalAudio.key(S?.sound)){
  if(key===assetsKey)return;
  assetsKey=key;closeLibrary();keys.forEach(soundRow)
 }
 function reset(values,fallback=-1){
  closeLibrary();assetsKey='';
  for(const k of keys){
   refs[k]=values?.[k]??fallback;
   signature[k]=identity(refs[k])
  }
 }
 library.onkeydown=e=>{
  if(e.key==='Escape'&&picking){
   const b=items[picking].querySelector('.calPick');
   e.preventDefault();closeLibrary();b.focus({preventScroll:true})
  }
 };
 return {refs,missing,reset,sync,close:closeLibrary}
}
