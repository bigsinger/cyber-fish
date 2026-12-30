// 插件页离开前台后停止状态轮询。安装或卸载会重启，沿用控制台的访问码与写入锁。
const pluginUI=((lockPage)=>{
 const pane=$('plugins'),file=$('pluginFile'),rows=new Map(),radio=$('radioBox');
 const active=()=>online&&!awaiting&&!document.hidden&&!pane.hidden;
 const tuning=()=>active()&&!radio.hidden&&!$('radioBoxContent').hidden;
 const fmt=n=>n>=1048576?(n/1048576).toFixed(2)+' MiB':Math.ceil(n/1024)+' KiB';
 const notices=(id,msg,warn=false)=>{const el=$(id+'Notice');el.textContent=msg;el.classList.toggle('warn',warn)};
 const apiError=e=>({
  'radio inactive':'请先启动网络电台。','local controls only':'请从盒子自己的控制台操作。',
  busy:'设备正忙，请稍后重试。',storage:'插件区不可写，请检查固件与存储。',
  id:'插件编号无效。',size:'文件大小与插件区不匹配。',op:'当前固件不支持此操作。',
  remove:'卸载失败，请刷新插件列表再试。',auto:'开机设置未保存，请重新操作。',
  missing:'插件尚未加载，请确认安装状态。'
 })[e?.detail]||e?.detail||({
  400:'内容或格式有误，请检查后重试。',403:'请使用设备控制台操作。',404:'当前固件或插件不支持此操作。',
  409:'设备状态有变化，请刷新后重试。',413:'文件或内容超过可用容量。',422:'插件与当前设备不匹配。',
  503:'服务暂不可用，请确认已启动。',507:'可用空间不足。'
 })[e?.status||e]||'未收到设备确认，请检查连接后刷新。';
 let upload=null,pending=false,revision=0,reading=false,clock=0,nextCheck=0,restarting=false;
 let program=null,edit=-1,original='',timing=false;
 const minutes=$('radioMinutes'),name=$('radioName'),url=$('radioUrl');
 const working=()=>program&&!['idle','error'].includes(program.phase);
 function locks(){
  if(pane.hidden)return;
  const wait=pending||busy||!active();
  $('pluginReload').disabled=wait;
  for(const el of pane.querySelectorAll('#pluginList button'))el.disabled=wait;
  if(tuning()){
   const off=wait||!program;
   for(const el of radio.querySelectorAll('.foldBody button,input'))el.disabled=off;
   $('radioStop').disabled=off||!working()||program.phase==='stopping';
   $('radioAdd').disabled=off||!program.stations.some(s=>!s.name);
   const muted=S?.sound?.volume===0||S?.quiet?.mute;
   $('radioHint').textContent=muted?'当前静音，请检查「全局」的音量和免打扰设置。':'声音从盒子播放，音量跟随「全局 → 扬声器音量」。';
   $('radioHint').classList.toggle('warn',!!muted)
  }
  if(active()&&!clock&&!reading&&!pending)schedule(0)
 }
 function create(id){
  const item=$('pluginItem').content.firstElementChild.cloneNode(true);
  const row={item,run:item.querySelector('.pluginRun'),auto:item.querySelector('button[role=switch]'),
   remove:item.querySelector('.pluginRemove'),upload:item.querySelector('.pluginUpload')};
  row.auto.onclick=()=>change(row.data,'auto',+!row.data.auto);
  row.run.onclick=()=>change(row.data,row.data.running?'stop':'start');
  row.remove.onclick=()=>{
   if(confirm('卸载「'+row.data.name+'」并重启盒子？'))change(row.data,'remove')
  };
  row.upload.onclick=()=>{upload=row.data;file.click()};
  item.dataset.plugin=id;
  rows.set(id,row);$('pluginList').append(item);
  return row
 }
 function catalog(data){
  if(!Array.isArray(data.items))throw Error();
  $('pluginSpace').textContent='可用 '+fmt(data.free);
  $('pluginCount').textContent='已安装 '+data.items.filter(p=>p.installed).length+' / '+data.items.length+' · ABI '+data.abi;
  const ids=new Set();
  for(const p of data.items){
   if(!/^[a-z][a-z0-9_-]*$/.test(p.id))continue;
   ids.add(p.id);
   const row=rows.get(p.id)||create(p.id),el=row.item;
   row.data=p;
   el.querySelector('strong').textContent=p.name;
   const label=el.querySelector('.pluginState');
   label.textContent=!p.installed?'未安装':p.running?'运行中':'已停止';
   label.classList.toggle('running',!!p.running);
   el.querySelector('.pluginSize').textContent=(p.installed?(p.version||'')+' · '+fmt(p.bytes)+' / ':'容量 ')+fmt(p.capacity);
   el.querySelector('.pluginError').textContent=p.error||'';
   row.run.hidden=row.remove.hidden=row.auto.parentElement.hidden=!p.installed;
   row.auto.setAttribute('aria-checked',String(!!p.auto));row.auto.setAttribute('aria-label',p.name+'开机自启');
   row.run.textContent=p.running?'停止':'启动';
   row.run.classList.toggle('primary',!p.running);
   row.upload.textContent=p.installed?'更新':'安装 ZIP';row.upload.classList.toggle('primary',!p.installed);
   for(const button of [row.run,row.upload,row.remove])button.setAttribute('aria-label',button.textContent+' '+p.name)
  }
  for(const [id,row] of rows)if(!ids.has(id)){row.item.remove();rows.delete(id)}
  $('voiceBox').hidden=!rows.get('voice')?.data.running;
  radio.hidden=!rows.get('radio')?.data.running;
  if(radio.hidden){program=null;closeEditor();$('radioList').replaceChildren()}
  if(restarting){restarting=false;notices('plugin','盒子已重新连接，请核对插件状态。')}
 }
 async function change(p,op,value=0){
  if(pending||busy||!active())return;
  const installing=op instanceof Uint8Array;
  const endpoint='/plugins'+(installing?'?id='+encodeURIComponent(p.id):'');
  const packet=installing?op:[p.id,op,value].join('\n');
  pending=true;++revision;clearTimeout(timer);const key=++tick;
  busy=true;lockPage();clearTimeout(clock);clock=0;
  notices('plugin',installing?'正在写入 '+fmt(op.length)+'，请保持供电和网络连接。':'正在处理…');
  try{
   const answer=await get(endpoint,packet,undefined,installing?120000:15000);
   if(key!==tick)return;
   if(!answer.ok)throw Error();
   if(answer.reboot){
    restarting=true;online=false;stopPreview();
    $('status').textContent='插件已更改 · 正在重启';
    $('voiceBox').hidden=radio.hidden=true;
    notices('plugin','正在重启盒子，连接恢复后会自动刷新。')
   }else{
    notices('plugin',op==='auto'?'下次开机设置已保存。':'操作完成。');
    catalog(await get('/plugins'))
   }
  }catch(e){
   if(e===401)authFail();
   else notices('plugin',apiError(e),true)
  }finally{
   pending=false;nextCheck=0;
   if(key===tick){
    busy=false;lockPage();timer=setTimeout(()=>refresh(),restarting?2300:450)
   }
  }
 }
 file.onchange=async()=>{
  const p=upload,f=file.files?.[0];upload=null;file.value='';
  if(!f||!p||pending||busy||!active())return;
  if(!/\.zip$/i.test(f.name)||f.size<=482||f.size>p.capacity+482)
   return notices('plugin','请选择匹配的插件 ZIP，最大 '+(p.capacity+482)+' 字节。',true);
  let bytes;
  try{
   bytes=new Uint8Array(await f.arrayBuffer());
   if(new DataView(bytes.buffer).getUint32(0,true)!==0x04034b50)throw Error()
  }catch{return notices('plugin','无法读取 ZIP，请检查文件。',true)}
  const now=rows.get(p.id)?.data;
  if(!now||!!now.installed!==!!p.installed||now.version!==p.version)return notices('plugin','设备上的插件已变化，请重新选择。',true);
  if(confirm('用「'+f.name+'」'+(p.installed?'更新':'安装')+'「'+p.name+'」并重启盒子？'))change(p,bytes)
 };

 function closeEditor(){
  edit=-1;original='';name.value=url.value='';
  $('radioEditor').hidden=true;$('radioAdd').hidden=false
 }
 function openEditor(i){
  if(i<0||!program||edit===i)return;
  if(edit>=0&&!confirm('放弃正在编辑的电台？'))return;
  const s=program.stations[i];
  edit=i;original=JSON.stringify(s);
  name.value=s.name;url.value=s.url;
  $('radioRemove').hidden=!s.name;
  $('radioEditor').hidden=false;$('radioAdd').hidden=true;
  notices('radio','');name.focus()
 }
 function paint(data){
  if(!Array.isArray(data.stations))throw Error();
  if(!program&&!timing)minutes.value=data.minutes||0;
  program=data;
  const state=({idle:'空闲',connecting:'正在连接',buffering:'正在缓冲',playing:'收听中',retrying:'重新连接',stopping:'正在停止',error:'播放失败'})[data.phase]||'待机';
  $('radioState').textContent=state;
  $('radioTitle').textContent=data.stations[data.station]?.name||'选择电台';
  const info=[];
  if(working()){
   if(data.rate>0)info.push(data.rate/1000+' kHz');
   if(data.kbps>0)info.push(data.kbps+' kbps');
   if(data.retries)info.push('重试 '+data.retries+' 次');
   if(data.remaining>0)info.push('剩余 '+Math.floor(data.remaining/60)+' 分 '+data.remaining%60+' 秒')
  }
  $('radioInfo').textContent=info.join(' · ');
  $('radioError').textContent=data.error||'';
  const list=$('radioList'),used=new Set();
  data.stations.forEach((s,i)=>{
   if(!s.name)return;
   const id='station'+i;used.add(id);
   let row=$(id);
   if(!row){
    row=document.createElement('div');row.className='row';row.id=id;
    for(const tag of ['strong','button','button'])row.append(document.createElement(tag));
    row.children[1].onclick=()=>openEditor(i);
    row.children[1].textContent='编辑';
    row.children[2].onclick=()=>{
     if(working()&&program.station===i)return send('stop');
     if(!minutes.checkValidity()){minutes.focus();return notices('radio','定时停止应为 0 到 1440 之间的整数分钟。',true)}
     send('play',i,minutes.valueAsNumber)
    };
    const after=Array.from(list.children).find(el=>el.id>id);
    list.insertBefore(row,after||null)
   }
   const [title,modify,play]=row.children,on=working()&&data.station===i;
   title.textContent=s.name;modify.setAttribute('aria-label','编辑 '+s.name);
   play.classList.toggle('primary',!on);play.textContent=on?'停止':'播放';
   play.setAttribute('aria-label',play.textContent+' '+s.name)
  });
  for(const row of Array.from(list.children))if(!used.has(row.id))row.remove();
  $('radioAdd').textContent=used.size<data.stations.length?'＋ 添加电台 · '+used.size+' / '+data.stations.length:'电台已满，可编辑或删除'
 }
 async function send(action,...args){
  if(pending||busy||!tuning())return;
  if(['save','remove'].includes(action)&&original!==JSON.stringify(program.stations[edit]))
   return notices('radio','此电台已变更，请取消后重新编辑。',true);
  pending=true;++revision;clearTimeout(clock);clock=0;locks();
  notices('radio','正在处理…');
  try{
   const data=await get('/radio',[action,...args].join('\n'),undefined,10000);
   if(awaiting)return;
   paint(data);
   if(action==='save'||action==='remove')closeEditor();
   if(action==='play')timing=false;
   notices('radio',action==='save'?'电台已保存。':action==='remove'?'电台已删除。':'')
  }catch(e){
   if(e===401)authFail();else notices('radio',apiError(e),true)
  }finally{
   pending=false;locks()
  }
 }
 $('radioStop').onclick=()=>send('stop');
 $('radioAdd').onclick=()=>openEditor(program.stations.findIndex(s=>!s.name));
 $('radioCancel').onclick=()=>{closeEditor();notices('radio','')};
 $('radioRemove').onclick=()=>{if(confirm('删除这个电台？'))send('remove',edit)};
 minutes.oninput=()=>{timing=true};
 $('radioSave').onclick=()=>{
  const title=name.value.trim(),addr=url.value.trim();
  if(!title||/[\x00-\x1f\x7f]/.test(title)||new TextEncoder().encode(title).length>48){
   name.focus();return notices('radio','名称不能为空，最多 48 字节，约 16 个汉字。',true)
  }
  try{
   const u=new URL(addr);
   if(!/^https?:\/\/[a-zA-Z0-9.-]+(:\d+)?([/?]|$)/i.test(addr)||u.username||u.password||u.port==='0'||
    /[^\x21-\x7e]|[#\\]/.test(addr)||addr.length>320||/\.(m3u8?|pls|html?|aac)$/i.test(u.pathname))throw Error()
  }catch{
   url.focus();return notices('radio','请输入 HTTP 或 HTTPS 的 MP3 直播直链，限 320 个 ASCII 字符，不能带账号密码。',true)
  }
  send('save',edit,title,addr)
 };
 function schedule(ms){
  clearTimeout(clock);clock=0;
  if(active()&&!pending)clock=setTimeout(poll,ms)
 }
 async function poll(){
  clock=0;
  if(!active()||pending||reading)return;
  if(busy)return schedule(400);
  reading=true;
  let target='plugin';
  const key=revision;
  try{
   if(Date.now()>=nextCheck){
    const data=await get('/plugins');
    if(key!==revision||!active())return;
    catalog(data);nextCheck=Date.now()+8000
   }
   if(tuning()){
    target='radio';
    const data=await get('/radio');
    if(key===revision&&tuning())paint(data)
   }
  }catch(e){
   if(e===401)authFail();
   else if(key===revision&&active()){
    if(target==='plugin')$('pluginSpace').textContent='暂时无法读取';
    else $('radioState').textContent='等待连接';
    notices(target,apiError(e),true)
   }
  }finally{
   reading=false;schedule(tuning()&&working()?1500:3500);locks()
  }
 }
 function visibility(){
  clearTimeout(clock);clock=0;nextCheck=0;
  if(awaiting){
   ++revision;restarting=false;program=null;upload=null;timing=false;closeEditor();
   $('radioList').replaceChildren();$('pluginList').replaceChildren();rows.clear();
   $('voiceBox').hidden=radio.hidden=true;
   for(const id of ['radioTitle','radioInfo','radioError','pluginCount','pluginSpace','radioNotice','pluginNotice'])$(id).textContent=''
  }
  if(active())locks()
 }
 const observer=new MutationObserver(visibility);
 for(const el of [pane,$('home'),$('radioBoxContent')])observer.observe(el,{attributes:true,attributeFilter:['hidden']});
 document.addEventListener('visibilitychange',visibility);
 $('pluginReload').onclick=()=>{nextCheck=0;notices('plugin','');schedule(0)};
 return {locks}
})(locks);
