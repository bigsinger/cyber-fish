// 只有 S3 注入此模块。网页只读设备返回的标题和数值，包内脚本只在设备上运行。
const sceneMode=9,sceneGlyph='M3 8l9-5 9 5-9 5zM3 12l9 5 9-5M3 16l9 5 9-5';
window.bundles=(()=>{
 let key='',root,list,status,input,capacity,count,rollback,add,selection,menuItems=[],templates,writing=false;
 const fmt=n=>n>=1048576?(n/1048576).toFixed(2)+' MiB':Math.ceil(n/1024)+' KiB';
 function el(tag,cls,text){
  const node=document.createElement(tag);
  if(cls)node.className=cls;
  if(text!==undefined)node.textContent=text;
  return node
 }
 function btn(title,callback,cls){
  const b=el('button',cls,title);b.type='button';b.onclick=callback;return b
 }
 function notify(text,error=false){
  status.textContent=text;status.classList.toggle('problem',error);
  if(error)status.scrollIntoView({block:'nearest'})
 }
 function init(){
  root=$('bundleBox');
  $('restoreDefaults').onclick=async()=>{
   if(busy||writing||!online||!S?.bundles?.ready)return;
   if(!confirm('恢复所有玩法的布置和互动，以及全局播放和显示偏好？本玩法专用的自定义内容会保留到全局资源。\n\n不会删除玩法、养成进度、留言、音频、闹钟、免打扰、网络或语音配对。'))return;
   if(await command('restoreDefaults','confirm'))message('已恢复默认配置，个人内容已保留。')
  };
  const body=el('details','packs'),head=el('summary','packHead');
  head.innerHTML='<svg viewBox="0 0 24 24" aria-hidden="true"><path d="m12 2 9 5-9 5-9-5zM3 7v10l9 5 9-5V7M12 12v10M7.5 4.5l9 5"/></svg>玩法主题';
  count=el('small');head.append(count);
  const content=el('div','packBody'),tools=el('div','row');
  capacity=el('small');add=btn('＋ 添加主题',()=>select(null),'primary');add.id='packAdd';
  input=el('input');input.type='file';input.accept='.zip,application/zip';input.id='packFile';input.hidden=true;
  input.onchange=upload;
  tools.append(capacity,add,input);
  const bankInfo=el('small','packGuide');bankInfo.id='bankInfo';bankInfo.hidden=true;
  const bar=el('progress');bar.id='packSpace';bar.setAttribute('aria-label','玩法包已用空间');
  status=el('small','packNotice');status.setAttribute('role','status');
  list=el('div','packList');list.id='packList';
  rollback=el('div','packUndo');
  const how=el('small','packGuide');how.id='packHelp';
  content.append(tools,bar,bankInfo,how,status,list,rollback);
  body.append(head,content);root.append(body);
  templates=Array.from($('modes').querySelectorAll('button'),b=>b.cloneNode(true));
  // 独立的菜单模板，不占用内置玩法或提示语的编号。
  const scene=el('button'),label=el('div'),icon=el('i','tile sceneBadge');
  scene.type='button';scene.setAttribute('role','option');
  icon.innerHTML='<svg aria-hidden="true" viewBox="0 0 24 24"><path d="'+sceneGlyph+'"/></svg>';
  label.append(el('small','','独立场景包'));scene.append(icon,label);
  templates[sceneMode]=scene
 }
 function locks(){
  if(!root||!S?.bundles)return;
  const blocked=!online||busy||writing||!S.bundles.ready;
  root.querySelectorAll('button').forEach(b=>b.disabled=blocked||b.dataset.active==='1');
  $('restoreDefaults').disabled=$('play').disabled=blocked||!S.bundles.items.length;
  if(blocked)input.disabled=true;else input.disabled=false
 }
 async function control(action,item){
  const c=S.bundles;
  const slot=item?.slot??16;
  if(writing||busy||!online||item&&!c.items.includes(item)&&!c.items.some(b=>b.id===item.id&&b.slot===slot))return;
  if(action===1&&!confirm(item?'删除「'+item.name+'」的资源包并释放空间？如需保留，请先导出。':'只删除上一版玩法包并释放空间？当前版本和存档会保留，删除后无法回滚。'))return;
  if(action===2&&!confirm('将「'+item.name+'」切回上一版本？当前版本会成为新的备份。'))return;
  const ok=await command('bundle',action,slot,c.revision);
  if(ok)notify(action===0?'已切换到「'+item.name+'」。':action===1?(item?'已删除「'+item.name+'」。':'已释放备份空间。'):'已恢复上一版本。');
  else notify('目录已变化或写入未完成，请刷新核对。',true)
 }
 function select(item){
  selection={item,revision:S.bundles.revision};
  input.value='';input.click()
 }
 async function download(item){
  const ctl=new AbortController();
  try{
   const data=await get('/bundle?slot='+item.slot,undefined,ctl,45000);
   if(!S.bundles.items.some(b=>b.slot===item.slot&&b.id===item.id)||data.byteLength!==item.bytes)throw Error();
   const url=URL.createObjectURL(new Blob([data],{type:'application/zip'}));
   const a=el('a');a.href=url;a.download=item.id+'-'+item.version+'.zip';document.body.append(a);a.click();a.remove();
   setTimeout(()=>URL.revokeObjectURL(url),30000);
   notify('已导出「'+item.name+'」的主题包，不含个人设置。')
  }catch{notify('导出失败，请检查连接后重试。',true)}
 }
 // CBR1 的两个入口使用 ZIP_STORED。只读前两个本地记录，不展开外部路径。
 // 完整玩法 ZIP 由固件执行结构、资源和 CRC 校验。
 function playable(bytes,bank){
  const d=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength);
  const text=new TextDecoder();
  function part(pos){
   if(pos+30>bytes.length||d.getUint32(pos,true)!==0x04034b50)throw 400;
   const n=d.getUint16(pos+26,true),size=d.getUint32(pos+18,true),start=pos+30+n;
   if(n>64||d.getUint16(pos+6,true)||d.getUint16(pos+8,true)||d.getUint16(pos+28,true)||
      size!==d.getUint32(pos+22,true)||start>bytes.length||size>bytes.length-start)throw 400;
   return {name:text.decode(bytes.subarray(pos+30,start)),data:bytes.subarray(start,start+size),end:start+size}
  }
  if(!bank)return bytes;
  const first=part(0);
  if(first.name!=='resource.json')return bytes;
  if(first.data.length>1024)throw 400;
  let meta;
  try{meta=JSON.parse(text.decode(first.data))}catch{throw 400}
  if(meta?.format!=='CBR1')throw 400;
  if(meta.owner==='common')throw 'common';
  if(meta.layout!==bank.layout&&!(meta.owner==='aquarium'&&Array.isArray(meta.layouts)&&meta.layouts.includes(bank.layout)))throw 'layout';
  const next=part(first.end);
  if(next.name!=='play.zip'||next.data.length<100)throw 400;
  if(next.data.length>1048576)throw 413;
  return next.data
 }
 async function upload(){
  const f=input.files[0];input.value='';
  if(!f||!selection)return;
  const {item,revision}=selection;
  const c=S.bundles;
  if(busy||!online||writing||revision!==c.revision)return notify('设备忙或目录已变化，请重新选择。',true);
  if(f.size<100||f.size>(S.bank?4194304:1048576)||!/\.zip$/i.test(f.name))return notify(S.bank?'请选择不超过 4 MiB 的资源 ZIP 或 1 MiB 的玩法 ZIP。':'请选择不超过 1 MiB 的赛博盒子主题 ZIP。',true);
  if(!S.bank&&f.size>c.free)return notify('空间不足，更新时需要保留原版本。可先释放备份或删除其他包。',true);
  if(item&&!confirm('用「'+f.name+'」更新「'+item.name+'」？成功后仅保留本次更新前的一个备份。'))return;
  clearTimeout(timer);const token=++tick;writing=true;busy=true;window.bundles.locks();locksPage();
  try{
   notify('正在检查并写入 '+fmt(f.size)+'，请保持供电和网络连接。');
   const body=playable(new Uint8Array(await f.arrayBuffer()),S.bank);
   if(body.length>1048576)throw 413;
   if(body.length>c.free)throw 409;
   if(body.length!==f.size&&!confirm('只写入运行包（'+fmt(body.length)+'）。固定素材保持不变，继续吗？'))return notify('已取消。');
   const bytes=new Uint8Array(body.length+8),h=new DataView(bytes.buffer);
   h.setUint32(0,item?.slot??255,true);h.setUint32(4,revision,true);
   bytes.set(body,8);
   if(h.getUint32(8,true)!==0x04034b50)throw 400;
   const answer=await get('/bundle',bytes,undefined,105000);
   if(token!==tick)return;
   paintPage(answer);
   if(answer.reply)throw answer.reply===8?503:400;
   notify(item?'更新完成，可在列表底部回滚。':'安装完成，已同步到顶部玩法菜单。')
  }catch(e){
   notify(({common:'公共资源需在电脑上生成固定资源镜像，不占玩法槽位。',layout:'资源与固件布局不同，请用同版镜像或兼容当前引擎的独立玩法 ZIP。',400:'包无效或 ID 不匹配。已安装的主题请从对应条目的“更新”入口选择。',401:'请重新输入设备访问码。',409:'目录或剩余空间有变化，请重新选择。',413:'单包不能超过 1 MiB。',503:'存储或设备暂不可用，请刷新确认。'})[e]||'未收到确认，请刷新列表查看安装结果。',true)
  }finally{
   writing=false;
   if(token===tick){busy=false;locksPage();timer=setTimeout(()=>refresh(),600)}
  }
 }
 function menuItem(item,close){
  const b=templates[item.mode].cloneNode(true);
  const label=b.querySelector('div'),sub=label.querySelector('small');
  label.replaceChildren(document.createTextNode(item.name));
  if(sub)label.append(sub);
  b.dataset.slot=item.slot;b.setAttribute('aria-selected','false');
  b.onclick=()=>{close(false);$('play').focus();if(S.game.bundle!==item.slot)control(0,item)};
  return b
 }
 function render(s,games,close){
  const c=s.bundles;
  const info=$('bankInfo');
  info.hidden=!s.bank;
  $('packHelp').textContent=c.playAbi?'支持 3.2 模块包、3.4 独立鱼缸与 Lua 接口、3.0 场景包和 3.3 校时与三维投影（最大 1 MiB）。旧自定义玩法需先装同类官方模块。同版资源 ZIP 最大 4 MiB。':'可上传赛博盒子 3.0 玩法 ZIP，兼容 2.0 玩法 ZIP，单包最大 1 MiB。'+(s.bank?'也可选同版资源 ZIP（上限 4 MiB）。':'')+'展开一项可更新、导出或删除。';
  if(s.bank)info.textContent='固定素材 '+fmt(s.bank.bytes)+' / '+fmt(s.bank.capacity)+' · '+s.bank.layout+'。网页只更新玩法运行包。公共素材和固定图集随资源镜像更新。';
  count.textContent=c.ready?c.items.length+' 个':'存储不可用';
  capacity.textContent='可用 '+fmt(c.free)+' / '+fmt(c.total);
  $('packSpace').max=c.total;$('packSpace').value=c.total-c.free;
  const opened=new Set(Array.from(list.querySelectorAll('details[open]'),d=>d.dataset.id));
  list.replaceChildren();rollback.replaceChildren();
  menuItems=c.items.map(item=>menuItem(item,close));
  $('modes').replaceChildren(...menuItems);
  for(const item of c.items){
   const row=el('details','packRow'),head=el('summary');
   row.dataset.id=item.id;row.open=opened.has(item.id);
   const icon=templates[item.mode].querySelector('.tile')?.cloneNode(true);
   if(icon)head.append(icon);
   const name=el('div','packName'),tag=el('small','packNow','使用中');
   name.append(el('b','',item.name),el('small','',(item.mode===sceneMode?'独立场景 · ':'')+'v'+item.version+' · '+fmt(item.bytes)));
   head.append(name,tag);
   if(item.mode===0&&c.fishApi&&!c.fishReady)name.append(el('small','packGuide','请更新到 3.4 独立鱼缸包'));
   const actions=el('div','packActions');
   actions.append(btn('切换',()=>control(0,item),'packSwitch'),btn('更新',()=>select(item)),btn('导出',()=>download(item)),btn('删除',()=>control(1,item),'packRemove'));
   row.append(head,actions);list.append(row)
  }
  if(!c.ready)notify('请检查基础美术和玩法包分区。为保护原数据，当前只读。',true);
  else if(!c.items.length)list.append(el('small','packGuide',c.fishApi?'请先安装玩法。点「＋ 添加主题」选择玩法包。':'当前显示基础鱼缸。添加主题后即可切换。'));
  const old=c.items.find(i=>i.slot===c.undo);
  if(old){
   rollback.append(el('small','','上一版本 · '+old.name+' · '+fmt(c.reserved)),btn('回滚',()=>control(2,old)),btn('释放备份',()=>control(1,null)),
    el('small','packGuide','回滚会交换当前版和上一版。释放备份只删除上一版，保留当前玩法与存档。所有玩法共用一个备份位，下次更新时会替换。'))
  }
 }
 // 仅为已修改且可见的背景读取原图，各次只发一个请求。官方图块继续用随网页下发的缩略图。
 let tileKey,firstTile,tileObserver,loadingTiles=false;
 const tileQueue=new Set();
 async function drawTiles(){
  if(loadingTiles)return;
  loadingTiles=true;
  try{
   while(tileQueue.size){
    const node=tileQueue.values().next().value;tileQueue.delete(node);
    if(!node.isConnected)continue;
    const key=tileKey;
    try{
     const pixels=await get('/bundle?slot='+S.game.bundle+'&bg='+node.dataset.bg,null,new AbortController(),8000);
     if(tileKey!==key||!node.isConnected||pixels.byteLength!==115200)continue;
     const image=document.createElement('canvas');image.width=image.height=240;
     image.getContext('2d').putImageData(convert(new Uint16Array(pixels),240,{}),0,0);
     const thumb=document.createElement('canvas');thumb.width=thumb.height=80;
     thumb.getContext('2d').drawImage(image,0,0,80,80);
     node.style.backgroundImage='url('+thumb.toDataURL()+')'
    }catch{/* 不阻塞实时预览和其余控件。 */}
   }
  }finally{loadingTiles=false}
 }
 function customTiles(c,current){
  const item=c.items.find(v=>v.slot===current),mask=item?.custom||0;
  const key=[c.revision,current,item?.artMask||0,mask].join(':'),first=$('themes').firstElementChild;
  if(key===tileKey&&first===firstTile)return;
  tileKey=key;firstTile=first;tileObserver?.disconnect();tileQueue.clear();
  const nodes=$('themes').querySelectorAll('button .worldThumb');
  if(!nodes.length)return;
  if(mask&&window.IntersectionObserver)tileObserver=new IntersectionObserver(entries=>{
   for(const e of entries)if(e.isIntersecting){
    tileObserver.unobserve(e.target);tileQueue.add(e.target)
   }
   drawTiles()
  });
  nodes.forEach(node=>{
   const i=+node.parentElement.dataset.bg;
   if(item?.mode===sceneMode)node.hidden=!(mask&(1<<i));
   if(node.dataset.base===undefined)node.dataset.base=node.style.backgroundImage;
   node.style.backgroundImage=node.dataset.base;
   if(mask&(1<<i)){
    node.dataset.bg=i;
    if(tileObserver)tileObserver.observe(node);else tileQueue.add(node)
   }
  });
  if(tileQueue.size)drawTiles()
 }
 function paint(s,games,close){
  if(!s?.bundles)return;
  if(!root)init();
  const c=s.bundles,k=c.revision+':'+c.ready;
  if(key!==k){render(s,games,close);key=k}
  const current=s.game.bundle;
  customTiles(c,current);
  menuItems.forEach((b,i)=>{
   const active=c.items[i].slot===current;
   b.setAttribute('aria-selected',String(active));
   const row=list.children[i];
   row.querySelector('.packNow').hidden=!active;
   row.querySelector('.packSwitch').dataset.active=+active
  });
  $('play').querySelector('b').textContent=c.items.find(i=>i.slot===current)?.name||(c.fishApi?'请先安装玩法':'基础鱼缸');
  locks()
 }
 return {paint,locks}
})();
// 同一脚本内沿用控制台现有的访问码、命令互斥和重连处理。
function locksPage(){locks()}
function paintPage(answer){paint(answer)}
