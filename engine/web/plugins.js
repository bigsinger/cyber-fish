// 离开插件页或折叠面板时暂停对应状态轮询。通用 ZIP 和原生服务共用访问码和写入锁。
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
 function serviceView(){
  for(const [id,ui] of [['calendar',calendarUI],['presence',presenceUI]]){
   const box=$(id+'Box'),run=!!rows.get(id)?.data.running&&!awaiting&&!restarting;
   if(box.hidden===run)box.hidden=!run;
   ui.visible(run&&active()&&!$(id+'BoxContent').hidden)
  }
 }
 function locks(){
  serviceView();
  if(pane.hidden)return;
  const wait=pending||busy||!active();
  addons.loading(wait);calendarUI.locks(wait);presenceUI.locks(wait);
  $('pluginReload').disabled=wait;
  for(const el of pane.querySelectorAll('#pluginList button'))el.disabled=wait;
  if(tuning()){
   const off=wait||!program;
   for(const el of radio.querySelectorAll('.foldBody button,input'))el.disabled=off;
   $('radioStop').disabled=off||!working()||program.phase==='stopping';
   $('radioAdd').disabled=off;
   const muted=S?.sound?.volume===0||S?.quiet?.mute;
   $('radioHint').textContent=muted?'当前静音，请检查「全局」的音量和免打扰设置。':'盒子直接收听，关闭网页后继续播放。音量可在「全局」调节。';
   $('radioHint').classList.toggle('warn',!!muted)
  }
  if(active()&&!clock&&!reading&&!pending)schedule(0)
 }
 // ZIP 插件的界面完全由宿主生成。所有文案和选项只写入文本节点。
 const addons=(()=>{
  const file=$('addonFile'),list=$('addonList'),review=$('addonCheck'),rows=new Map();
  const visible=()=>active()&&!$('addonBoxContent').hidden;
  const endpoint='/addons',caps=new Map(Object.entries({
   timer:'定时器',settings:'保存设置','theme.read':'查看当前玩法','message.show':'显示温馨提示',
   'sound.play':'播放音效','radio.control':'控制网络电台','http.get':'请求 HTTPS 数据'
  }));
  let directory=null,check=null,requested='',next=0,serial=0;
  function result(row,msg,warn=false){
   if(!row)return notices('addon',msg,warn);
   row.result.textContent=msg;row.result.classList.toggle('warn',warn)
  }
  function loading(wait){
   if(!visible())return;
   for(const el of $('addonBoxContent').querySelectorAll('button,input,select'))el.disabled=wait;
   $('addonAdd').disabled=wait||!directory;
   $('addonInstall').disabled=wait||!check||check.blocked;
   $('addonKeep').disabled=wait||!check||check.blocked;
   for(const row of rows.values())for(const control of row.fields)
    if(control.save)control.save.disabled=wait||!control.dirty
  }
  function card(id){
   const el=$('addonItem').content.firstElementChild.cloneNode(true),find=q=>el.querySelector(q);
   const row={el,find,id,fields:[],result:find('.addonResult'),auto:find('button[role=switch]'),run:find('.addonStart')};
   el.dataset.addon=id;
   el.ontoggle=()=>{if(el.open&&visible()){next=0;schedule(0)}};
   row.auto.onclick=()=>write(row,'auto',+!row.data.auto);
   row.run.onclick=()=>write(row,row.data.running?'stop':'start');
   find('.addonUpload').onclick=()=>choose(id);
   find('.addonRollback').onclick=()=>{cancel();write(row,'inspect')};
   find('.addonRelease').onclick=()=>{
    if(confirm('释放「'+row.data.name+'」的上版备份？当前版本和设置保持不变，之后将无法回滚。'))write(row,'release')
   };
   find('.addonRemove').onclick=()=>{const ask=find('.addonForget');ask.hidden=false;ask.scrollIntoView({block:'nearest'})};
   find('.addonUndo').onclick=()=>{find('.addonForget').hidden=true};
   find('.addonRetain').onclick=()=>write(row,'remove',0);
   find('.addonErase').onclick=()=>{
    if(confirm('彻底卸载「'+row.data.name+'」并永久删除插件设置？'))write(row,'remove',1)
   };
   rows.set(id,row);list.append(el);
   return row
  }
  // 配置草稿只属于当前控件，刷新状态不重建表单，不影响输入法或光标。
  function field(row,spec){
   const {key,label,type}=spec,el=document.createElement('div');
   const add=(tag,text='')=>{const n=document.createElement(tag);n.textContent=text;el.append(n);return n};
   el.className='row';el.dataset.control=key;
   if(type==='button'){
    const b=add('button',label);b.type='button';b.className='addonTrigger';
    b.onclick=()=>write(row,'button',key);
    return {el}
   }
   const title=add('label',label),input=add(type==='switch'?'button':type==='select'?'select':'input');
   const c={el,input,key,dirty:false};
   input.id='addonField'+(++serial);title.htmlFor=input.id;
   const save=value=>write(row,'set',key+'\n'+value,c);
   if(type==='switch'){
    input.type='button';input.className='wSwitch';input.setAttribute('role','switch');
    input.onclick=()=>save(input.getAttribute('aria-checked')==='true'?0:1);
    c.paint=value=>input.setAttribute('aria-checked',String(value===true||value===1||value==='1'))
   }else{
    if(type==='select'){
     for(const value of spec.options)input.append(new Option(value,value));
     input.onchange=()=>{c.dirty=true;save(input.value)}
    }else{
     input.type=type;
     if(type==='number'){
      input.required=true;input.step='1';input.min=spec.min;input.max=spec.max;
      if(Number(spec.min)>=0)input.inputMode='numeric';
      title.append(add('small',spec.min+' ~ '+spec.max))
     }else{el.classList.add('addonText');input.maxLength=96}
     c.save=add('button','保存');c.save.type='button';c.save.setAttribute('aria-label','保存'+label);
     input.oninput=()=>{c.dirty=true;c.save.disabled=false};
     input.onkeydown=e=>{if(e.key==='Enter'&&!e.isComposing){e.preventDefault();c.save.click()}};
     c.save.onclick=()=>{
      if(type==='number'&&(!input.checkValidity()||!Number.isInteger(input.valueAsNumber))){
       input.focus();return result(row,'请填写 '+spec.min+' 到 '+spec.max+' 之间的整数。',true)
      }
      if(type==='text'&&(/[\x00-\x1f\x7f]/.test(input.value)||new TextEncoder().encode(input.value).length>96)){
       input.focus();return result(row,'文本不能包含控制字符，最多 96 个 UTF-8 字节。',true)
      }
      save(type==='number'?input.valueAsNumber:input.value)
     }
    }
    c.paint=value=>{
     const v=String(value??spec.default??'');
     if(!c.dirty&&input.value!==v)input.value=v
    }
   }
   return c
  }
  function render(data){
   if(!Array.isArray(data.items)||!data.maxZip)throw Error();
   directory=data;
   $('addonCount').textContent=data.items.filter(p=>p.running).length+' 运行中 · '+data.items.length+' / '+data.capacity;
   $('addonSpace').textContent='可用 '+fmt(data.free);
   const ids=new Set();
   for(const p of data.items){
    const row=rows.get(p.id)||card(p.id),find=row.find;
    ids.add(p.id);
    row.data=p;
    find('strong').textContent=p.name;
    const state=find('.addonState');
    state.textContent=p.error?'异常':p.running?'运行中':'已停止';
    state.classList.toggle('running',!!p.running&&!p.error);state.classList.toggle('warn',!!p.error);
    find('.addonInfo').textContent=p.description||'';
    find('.addonCaps').textContent=permissions(p);
    const sizes=[p.version,fmt(p.bytes)];
    if(p.backup)sizes.push('备份 '+fmt(p.backup));
    if(p.running&&p.used)sizes.push('内存 '+fmt(p.used));
    find('.addonStorage').textContent=sizes.join(' · ');
    row.auto.setAttribute('aria-checked',String(!!p.auto));row.auto.setAttribute('aria-label',p.name+'开机自启');
    row.run.textContent=p.running?'停止':'启动';row.run.classList.toggle('primary',!p.running);
    find('.addonRollback').hidden=find('.addonRelease').hidden=!p.backup;
    find('.addonError').textContent=p.error||'';
    const status=find('.addonStatus'),msg=p.running?p.status||'':'';
    if(status.textContent!==msg)status.textContent=msg;
    const fields=find('.addonFields'),specs=Array.isArray(p.ui?.controls)?p.ui.controls:[];
    const schema=JSON.stringify([p.version,specs]);
    if(row.schema!==schema){
     row.schema=schema;
     row.fields=specs.map(spec=>field(row,spec));
     fields.replaceChildren(...row.fields.map(c=>c.el));
     find('.addonForget').hidden=true;
     result(row,'')
    }
    fields.hidden=!p.running;
    for(const c of row.fields)if(c.paint)c.paint(p.values?.[c.key])
   }
   for(const [id,row] of rows)if(!ids.has(id)){row.el.remove();rows.delete(id)}
   next=Date.now()+([...rows.values()].some(r=>r.el.open&&r.data.running)?2000:10000)
  }
  function cancel(){
   check=null;review.hidden=true;
   for(const k of ['Title','Summary','Size','Grants','Action'])$('addon'+k).textContent=''
  }
  $('addonCancel').onclick=()=>{cancel();result(null,'')};
  function permissions(p){
   const names=(p.requires||[]).map(v=>caps.get(v)||v).join('、');
   return (names?'权限 · '+names:'无额外权限')+(p.hosts?.length?' · 网络主机 '+p.hosts.join('、'):'')
  }
  function inspect(p,bytes,row){
   if(row&&row.id!==p.id)throw {detail:'插件 ID 不一致，请选择「'+row.data.name+'」的更新包。'};
   const current=rows.get(p.id)?.data;
   if(bytes&&!!current!==!!p.update)throw {detail:'插件列表已变化，请刷新后再试。'};
   const verb=!bytes?'回滚':current?'更新':'安装';
   const need=bytes?Math.ceil(bytes.length/4096)*4096:0;
   const issue=need>directory.free?'可用空间不足，请释放备份或移除不用的插件。':
    !current&&rows.size>=directory.capacity?'插件数量已满，请先卸载一个插件。':'';
   check={id:p.id,version:current?.version,bytes,blocked:!!issue};
   $('addonTitle').textContent=verb+'「'+p.name+'」';
   $('addonSummary').textContent=p.id+(p.description?' · '+p.description:'');
   $('addonSize').textContent=(current?current.version+' → ':'')+p.version+' · '+(need?'需 '+fmt(need)+' 可用空间':'使用本机备份');
   $('addonGrants').textContent=permissions(p);
   $('addonAction').textContent=issue||(current?('保留当前启停和自启设置。'+
    (bytes&&current.backup?'本次更新会替换旧备份。':'')):'仅安装时保持停止。安装并自启会立即启动，并在以后开机时启动。');
   $('addonKeep').hidden=!!current;$('addonInstall').textContent=current?'确认'+verb:'安装并自启';
   review.hidden=false;review.scrollIntoView({block:'nearest'});
   result(row,'');result(null,'')
  }
  function choose(id){requested=id;file.click()}
  $('addonAdd').onclick=()=>choose('');
  file.onchange=async()=>{
   const f=file.files?.[0],id=requested;file.value='';
   if(!f||pending||busy||!visible()||!directory)return;
   const row=rows.get(id);
   if(id&&!row)return;
   cancel();
   if(!/\.zip$/i.test(f.name)||f.size<22||f.size>directory.maxZip)
    return result(row,'请选择大小不超过 '+fmt(directory.maxZip)+' 的通用 ZIP 插件。',true);
   let bytes;
   try{
    bytes=new Uint8Array(await f.arrayBuffer());
    if(new DataView(bytes.buffer).getUint32(0,true)!==0x04034b50)throw Error()
   }catch{return result(row,'无法读取 ZIP，请检查文件。',true)}
   write(row,'check',bytes)
  };
  function install(start){
   if(!check||check.blocked)return;
   const row=rows.get(check.id);
   if(row?.data.version!==check.version){cancel();return result(null,'版本已变化，请重新确认权限。',true)}
   if(check.bytes)write(row,'install',check.bytes,null,start);
   else write(row,'rollback')
  }
  $('addonKeep').onclick=()=>install(false);
  $('addonInstall').onclick=()=>install(true);
  async function write(row,op,arg='',control=null,start=false){
   if(pending||busy||!visible())return;
   const preview=op==='check'||op==='inspect',apply=op==='install'||op==='rollback';
   const url=endpoint+(op==='check'?'?check=1':op==='install'?'?install='+Number(start):'');
   const body=arg instanceof Uint8Array?arg:[row.id,op,arg].join('\n');
   pending=true;const key=++revision;clearTimeout(clock);clock=0;locks();
   const target=apply?null:row;
   result(target,preview?'正在检查插件…':apply?'正在应用更改，请保持供电。':'正在处理…');
   try{
    const data=await get(url,body,undefined,30000);
    if(key!==revision||awaiting)return;
    if(preview)return inspect(data,op==='check'?arg:null,row);
    if(!data.ok)throw Error();
    const id=apply?check.id:row.id;
    if(control)control.dirty=false;
    if(apply)cancel();
    const info=await get(endpoint);
    if(key!==revision||awaiting)return;
    render(info);
    const now=rows.get(id);
    if(apply&&now)now.el.open=true;
    result(now,({set:'设置已保存。',auto:'开机设置已保存。',install:'插件安装完成。',rollback:'已切回上个版本。',
     release:'已释放备份。',remove:arg?'已卸载并清除设置。':'已卸载，已保留设置。',button:'已发送。'})[op]||'');
    if(apply){result(null,'');if(visible())now?.el.scrollIntoView({block:'nearest'})}
   }catch(e){
    if(control&&!control.save)control.dirty=false;
    if(e===401)authFail();
    else if(key===revision)result(target,apiError(e),true);
    next=0
   }finally{
    pending=false;locks()
   }
  }
  function clear(){
   cancel();directory=null;requested='';rows.clear();list.replaceChildren();
   $('addonSpace').textContent=$('addonCount').textContent='';result(null,'')
  }
  const refresh=()=>{next=0};
  $('addonReload').onclick=()=>{refresh();result(null,'');schedule(0)};
  return {loading,clear,refresh,render,visible,due:()=>visible()&&Date.now()>=next,
   live:()=>visible()&&[...rows.values()].some(r=>r.el.open&&r.data.running)}
 })();
 function create(id){
  const item=$('pluginItem').content.firstElementChild.cloneNode(true);
  const row={item,run:item.querySelector('.pluginRun'),auto:item.querySelector('button[role=switch]'),
   remove:item.querySelector('.pluginRemove'),upload:item.querySelector('.pluginUpload')};
  row.auto.onclick=()=>change(row.data,'auto',+!row.data.auto);
  row.run.onclick=()=>{
   if(id==='calendar'&&row.data.running&&!confirm('停止日期时间？全部闹钟、重响和日历提醒都会暂停，重新启动后恢复计划。'))return;
   change(row.data,row.data.running?'stop':'start')
  };
  row.remove.onclick=()=>{
   if(confirm('卸载「'+row.data.name+'」？'+(id==='calendar'?'全部闹钟和日历提醒将暂停。已保存的数据会保留到下次安装。':'通常无需重启，服务正在使用时请先停止。')))change(row.data,'remove')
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
  serviceView();
  if(radio.hidden){clearDrag();program=null;closeEditor();$('radioList').replaceChildren()}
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
  if(confirm('用「'+f.name+'」'+(p.installed?'更新':'安装')+'「'+p.name+'」？通常无需重启，服务正在使用时请先停止。'))change(p,bytes)
 };

 const findStation=i=>program?.stations.find(s=>s.id===i);
 const identity=i=>{const s=findStation(i);return JSON.stringify([s?.name,s?.url])};
 const stationList=$('radioList');
 let drag=null,scrollFrame=0;
 function clearDrag(){
  cancelAnimationFrame(scrollFrame);
  if(!drag)return;
  const {row,handle,pointer,mark}=drag;drag=null;
  row.classList.remove('moving');mark?.classList.remove('insertBefore','insertAfter');
  if(handle.hasPointerCapture(pointer))handle.releasePointerCapture(pointer)
 }
 function targetRow(y){
  const d=drag;if(!d)return;
  d.mark?.classList.remove('insertBefore','insertAfter');
  const rows=Array.from(stationList.children).filter(el=>el.classList.contains('pinned')===d.row.classList.contains('pinned'));
  const row=rows.find(el=>el.getBoundingClientRect().bottom>y)||rows[rows.length-1];
  d.mark=row;
  if(row&&row!==d.row)row.classList.add(rows.indexOf(row)<rows.indexOf(d.row)?'insertBefore':'insertAfter')
 }
 function autoScroll(){
  if(!drag)return;
  const {y,scroller}=drag,rect=scroller.getBoundingClientRect();
  const top=Math.max(0,rect.top),bottom=Math.min(innerHeight,rect.bottom);
  const step=y<top+36?-7:y>bottom-36?7:0;
  if(step){scroller.scrollTop+=step;targetRow(y)}
  scrollFrame=requestAnimationFrame(autoScroll)
 }
 function sortable(row,handle,id){
  handle.onpointerdown=e=>{
   if(pending||busy||drag||e.button!==0||!e.isPrimary)return;
   let scroller=stationList;
   while(scroller!==document.body&&!(scroller.scrollHeight>scroller.clientHeight&&/auto|scroll/.test(getComputedStyle(scroller).overflowY)))scroller=scroller.parentElement;
   if(scroller===document.body)scroller=document.scrollingElement;
   handle.setPointerCapture(e.pointerId);
   drag={row,handle,pointer:e.pointerId,scroller,y:e.clientY};
   row.classList.add('moving');scrollFrame=requestAnimationFrame(autoScroll)
  };
  handle.onpointermove=e=>{if(drag?.pointer===e.pointerId){drag.y=e.clientY;targetRow(e.clientY)}};
  handle.onpointerup=e=>{
   if(drag?.pointer!==e.pointerId)return;
   targetRow(e.clientY);
   const dest=drag.mark;clearDrag();
   if(dest&&dest!==row)send('move',id,dest.dataset.id)
  };
  handle.onlostpointercapture=handle.onpointercancel=()=>{if(drag?.handle===handle)clearDrag()};
  handle.onkeydown=e=>{
   if(e.key==='Escape')return clearDrag();
   if(!['ArrowUp','ArrowDown'].includes(e.key))return;
   e.preventDefault();
   const dest=e.key==='ArrowUp'?row.previousElementSibling:row.nextElementSibling;
   if(dest&&dest.classList.contains('pinned')===row.classList.contains('pinned'))
    send('move',id,dest.dataset.id).then(()=>handle.focus())
  }
 }
 function renderRows(data){
  const used=new Set();
  data.stations.forEach((s,pos)=>{
   const i=s.id,id='station'+i;used.add(id);
   let row=$(id);
   if(!row){
    row=document.createElement('div');row.className='row';row.id=id;row.dataset.id=i;
    row.innerHTML='<button class="radioDrag" type="button">⠿</button><div><strong></strong><small></small></div><button class="radioPin" type="button"></button><button type="button">编辑</button><button type="button"></button>';
    const [handle,,pin,modify,play]=row.children;
    sortable(row,handle,i);
    pin.onclick=()=>send('pin',i,findStation(i)?.pinned?0:1);
    modify.onclick=()=>openEditor(i);
    play.onclick=()=>{
     if(working()&&program.station===i)return send('stop');
     if(!minutes.checkValidity()){minutes.focus();return notices('radio','定时停止应为 0 到 1440 之间的整数分钟。',true)}
     send('play',i,minutes.valueAsNumber)
    }
   }
   if(stationList.children[pos]!==row)stationList.insertBefore(row,stationList.children[pos]||null);
   const [handle,title,pin,modify]=row.children;
   row.classList.toggle('pinned',s.pinned);
   title.firstChild.textContent=s.name;
   title.lastChild.textContent=(s.pinned?'已置顶 · ':'')+'收听 '+s.plays+' 次';
   handle.title='拖动排序，也可按上下方向键';handle.setAttribute('aria-label','排序 '+s.name);
   pin.textContent=s.pinned?'取消':'置顶';pin.title=s.pinned?'取消置顶':'置顶';
   pin.setAttribute('aria-label',pin.title+' '+s.name);pin.setAttribute('aria-pressed',String(s.pinned));
   modify.setAttribute('aria-label','编辑 '+s.name)
  });
  for(const row of Array.from(stationList.children))if(!used.has(row.id))row.remove();
  $('radioAdd').textContent='＋ 添加电台 · 已保存 '+used.size+' 个';
  $('radioSortHint').hidden=used.size<2
 }
 function showPlaying(i){
  if(i<0)return;
  const row=$('station'+i),s=findStation(i);if(!row||!s)return;
  const play=row.lastElementChild,on=working()&&program.station===i;
  play.classList.toggle('primary',!on);play.textContent=on?'停止':'播放';
  play.setAttribute('aria-label',play.textContent+' '+s.name)
 }
 function closeEditor(){
  edit=-1;original='';name.value=url.value='';
  $('radioEditor').hidden=true;$('radioAdd').hidden=false
 }
 function openEditor(i){
  if(!program||edit===i)return;
  if(edit!==-1&&!confirm('放弃正在编辑的电台？'))return;
  const s=i==='new'?{name:'',url:''}:findStation(i);
  if(!s)return;
  edit=i;original=identity(i);
  name.value=s.name;url.value=s.url;
  $('radioRemove').hidden=!s.name;
  $('radioNumber').hidden=!s.name;
  $('radioNumber').textContent=s.name?'电台编号 '+s.id+' · 拖动和置顶不会更改编号':'';
  $('radioEditor').hidden=false;$('radioAdd').hidden=true;
  notices('radio','');name.focus()
 }
 function paint(data){
  const full=Array.isArray(data.stations),prior=program?.station??-1;
  if(!full){
   if(!program||program.radioRev!==data.radioRev)throw Error();
   data.stations=program.stations
  }
  if(!program&&!timing)minutes.value=data.minutes||0;
  program=data;
  const phase=data.phase,info=[],playing=phase==='playing',retry=phase==='retrying',failed=phase==='error';
  const state=({idle:'空闲',connecting:'正在连接',buffering:data.frames?'补充缓冲':'正在缓冲',playing:'收听中',retrying:'正在重连',offline:'等待联网',stopping:'正在停止',error:'播放失败'})[phase]||'待机';
  const badge=$('radioState'),line=$('radioInfo'),error=$('radioError');
  if(badge.textContent!==state)badge.textContent=state;
  badge.classList.toggle('warn',failed||phase==='offline');
  $('radioTitle').textContent=findStation(data.station)?.name||'选择电台';
  const sec=n=>(n/1000).toFixed(1),target=data.targetMs||0,buffer=data.bufferMs||0;
  const loading=phase==='buffering'&&target>0;
  if(loading)line.style.setProperty('--fill',Math.min(100,100*buffer/target)+'%');
  else line.style.removeProperty('--fill');
  line.classList.toggle('filling',loading);
  // 码率和采样率可能属于上次响应。只展示已在播放的流，重连次数不代表仍在重试。
  if(playing){
   if(data.kbps>0)info.push(data.kbps+' kbps');
   if(buffer)info.push('缓存 '+sec(buffer)+' 秒');
   if(data.recoveries)info.push('已恢复 '+data.recoveries+' 次')
  }else if(phase==='offline')info.push('家庭 Wi-Fi 断开，联网后自动重连');
  else if(failed){
   if(data.attempt)info.push('已尝试 '+data.attempt+' 次');
   if(data.stalls)info.push('断流 '+data.stalls+' 次');
   if(data.attemptStatus>=400)info.push('HTTP '+data.attemptStatus);
   else if(data.tlsError)info.push('加密连接异常');
   else if(data.netErr)info.push('网络错误 '+data.netErr);
   else if(data.lastDrop==='connect')info.push('连接未建立');
   else if(data.lastDrop==='timeout')info.push('等候数据超时')
  }else if(phase==='connecting'||retry||phase==='buffering'){
   if(loading)info.push('缓存 '+sec(buffer)+' / '+sec(target)+' 秒');
   else if(retry||data.attempt>1)info.push('第 '+Math.max(1,data.retries||data.attempt-1||1)+' 次重连');
   if(data.waitMs>=2000)info.push('已等待 '+Math.floor(data.waitMs/1000)+' 秒');
   else if(!loading&&!retry&&data.attemptStatus===200&&data.attemptBytes>0)info.push('正在识别音频')
  }
  if(working()&&data.remaining>0)info.push('剩余 '+Math.floor(data.remaining/60)+' 分 '+data.remaining%60+' 秒');
  line.textContent=info.join(' · ');
  const message=failed?data.error||'请检查网络和电台的 MP3 直链，再点播放。':data.countError?'收听次数暂未保存，请检查资源区空间。':'';
  if(error.textContent!==message)error.textContent=message;
  if(full)renderRows(data);
  if(prior!==data.station)showPlaying(prior);
  showPlaying(data.station)
 }
 async function send(action,...args){
  if(pending||busy||!tuning())return;
  if(['save','remove'].includes(action)&&original!==identity(edit))
   return notices('radio','此电台已变更，请取消后重新编辑。',true);
  pending=true;++revision;clearTimeout(clock);clock=0;locks();
  notices('radio','正在处理…');
  try{
   const data=await get('/radio',[action,...args].join('\n'),undefined,10000);
   if(awaiting)return;
   paint(data);
   if(action==='save'||action==='remove')closeEditor();
   if(action==='play')timing=false;
   notices('radio',action==='save'?'电台已保存。':action==='remove'?'电台已删除。':'');
  }catch(e){
   if(e===401)authFail();else notices('radio',apiError(e),true)
  }finally{
   pending=false;locks()
  }
 }
 $('radioStop').onclick=()=>send('stop');
 $('radioAdd').onclick=()=>openEditor('new');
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
   if((!rows.size||!$('pluginBoxContent').hidden)&&Date.now()>=nextCheck){
    try{
     const data=await get('/plugins');
     if(key!==revision||!active())return;
     catalog(data);nextCheck=Date.now()+8000
    }catch(e){
     if(e===401)throw e;
     if(key!==revision||!active())return;
     $('pluginSpace').textContent='暂时无法读取';notices('plugin',apiError(e),true)
    }
   }
   if(addons.due()){
    target='addon';
    try{
     const data=await get('/addons');
     if(key!==revision||!active())return;
     if(addons.visible())addons.render(data)
    }catch(e){
     if(e===401)throw e;
     if(key===revision&&addons.visible())notices('addon',apiError(e),true)
    }
   }
   if(tuning()&&!drag){
    target='radio';
    const data=await get(program?.radioRev?'/radio?rev='+program.radioRev:'/radio');
    if(key===revision&&tuning()&&!drag)paint(data)
   }
  }catch(e){
   if(e===401)authFail();
   else if(key===revision&&active()){
    if(target==='plugin')$('pluginSpace').textContent='暂时无法读取';
    else $('radioState').textContent='等待连接';
    notices(target,apiError(e),true)
   }
  }finally{
   reading=false;schedule(tuning()&&working()?1500:addons.live()?2100:3500);locks()
  }
 }
 function visibility(){
  if(!tuning())clearDrag();
  clearTimeout(clock);clock=0;nextCheck=0;addons.refresh();
  if(awaiting){
   addons.clear();++revision;restarting=false;program=null;upload=null;timing=false;closeEditor();
   $('radioList').replaceChildren();$('pluginList').replaceChildren();rows.clear();
   $('voiceBox').hidden=radio.hidden=true;
   for(const id of ['radioTitle','radioInfo','radioError','pluginCount','pluginSpace','radioNotice','pluginNotice'])$(id).textContent=''
  }
  if(active())locks();else serviceView()
 }
 const observer=new MutationObserver(visibility);
 for(const el of [pane,$('home'),$('calendarBoxContent'),$('presenceBoxContent'),$('radioBoxContent'),$('pluginBoxContent'),$('addonBoxContent')])observer.observe(el,{attributes:true,attributeFilter:['hidden']});
 document.addEventListener('visibilitychange',visibility);
 $('pluginReload').onclick=()=>{nextCheck=0;notices('plugin','');schedule(0)};
 return {locks}
})(locks);
