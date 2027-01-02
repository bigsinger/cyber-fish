// 预设只在点添加时提交给盒子。网页与闹钟共用分类，旧电台无需迁移。
window.boxRadioPresets = [
 ["英语·慢速英语","https://slowenglish.fm/live.mp3"],
 ["英语·Fun Kids Junior","http://listen-funkids.sharp-stream.com/funkidsjunior.mp3"],
 ["英语·英式喜剧一台","http://streaming04.liveboxstream.uk:8077/stream"],
 ["英语·美式喜剧","http://streaming04.liveboxstream.uk:8162/stream"],
 ["英语·加拿大 CJME 访谈","http://rawlco.leanstream.co/CJMEAM-MP3"],
 ["国际·新西兰太平洋台","http://radionz-ice.streamguys.com/international.mp3"],
 ["国际·夏威夷 HPR-1","http://khpr-ice.streamguys1.com/khpr2"],
 ["国际·旧金山 KEST 多语","http://radiokest.serverroom.us:6670/stream.mp3"],
 ["新闻·中国之声","http://ngcdn001.cnr.cn/live/zgzs/index.m3u8"],
 ["新闻·星岛中文粤语","http://nap.casthost.net:8765/;?icy=http"],
 ["新闻·星岛中文国语","http://nap.casthost.net:8759/;?icy=http"],
 ["新闻·Replay 中文快讯","https://replaynewszh.ice.infomaniak.ch/replaynewszh-128.mp3"],
 ["新闻·得州 KERA 公共广播","http://kera-ice.streamguys.us/keralive"],
 ["音乐·WUMB 当代民谣","http://wumb.streamguys1.com/wumb919cf"],
 ["音乐·狮城粤语金曲","https://22253.live.streamtheworld.com/HARRYS_S02.mp3"],
 ["音乐·凯尔特民谣","http://wumb.streamguys1.com/wumb919cj"],
 ["音乐·新西兰音乐厅","http://radionz-ice.streamguys.com/concert.mp3"],
 ["音乐·夏威夷古典乐","http://khpr-ice.streamguys1.com/kipo2"],
 ["音乐·丹佛 KUVO 爵士","http://kuvo-ice.streamguys.org/kuvo-mp3-64"],
 ["故事·英国经典广播剧","http://streaming06.liveboxstream.uk:8174/stream"],
 ["故事·科幻广播剧","http://streaming05.liveboxstream.uk:8110/stream"],
 ["故事·英式喜剧二台","http://streaming05.liveboxstream.uk:8009/stream"],
 ["知识·新西兰深度访谈","http://radionz-ice.streamguys.com/national.mp3"],
 ["知识·费城 WHYY 人文","http://whyy.streamguys1.com/whyy-mp3"],
 ["知识·WUMB 原声音乐营","http://wumb.streamguys1.com/wumb919samw"]
];
window.boxRadioCategories=['英语','国际','新闻','音乐','故事','知识','其他'];
const radioGuess=(()=>{
 const presets=new Map(window.boxRadioPresets.map(([n,u])=>[u,n.split('·')[0]]));
 const rules=[
  ['知识',/KEC65|气象|天气|科普|科技|教育|知识|百家|1766|talkonly|weatherusa/i],
  ['故事',/故事|剧场|广播剧|有声书|story|drama|fiction/i],
  ['音乐',/音乐|乐曲|古典|民谣|爵士|金曲|动感101|宝岛联播|music|jazz|concert|WUMB/i],
  ['新闻',/新闻|快讯|时事|星岛|news|BBC|KERA/i],
  ['英语',/英语|英文|听力|english|fun kids/i],
  ['国际',/国际|海外|RNZ|KEST/i]
 ];
 return row=>{
  const name=(typeof row==='string'?row:row?.name||'').trim(),prefix=name.split('·',1)[0].trim();
  if(name.includes('·')&&window.boxRadioCategories.includes(prefix))return prefix;
  if(prefix==='广播剧'||prefix==='故事/广播剧')return '故事';
  return presets.get(row?.url)||rules.find(([,re])=>re.test(name))?.[0]||'其他'
 }
})();

// 离开插件页或折叠面板时暂停对应状态轮询。通用 ZIP 和原生服务共用访问码和写入锁。
const pluginUI=((lockPage)=>{
 const pane=$('plugins'),file=$('pluginFile'),rows=new Map(),radio=$('radioBox');
 const active=()=>online&&!awaiting&&!document.hidden&&!pane.hidden;
 const tuning=()=>active()&&!radio.hidden&&!$('radioBoxContent').hidden;
 const fmt=n=>n>=1048576?(n/1048576).toFixed(2)+' MiB':Math.ceil(n/1024)+' KiB';
 // 原生服务和扩展服务共用一套计量单位与占用视图，刷新时保留整个卡片和表单。
 const measured=p=>p.installed!==false&&[p.ramBytes,p.psramBytes,p.cpu10].some(Number.isFinite);
 function usageView(el){
  el.append($('serviceMeter').content.cloneNode(true));
  const [ram,ps,cpu]=el.querySelectorAll('b');
  const show=(node,text)=>{if(node.textContent!==text)node.textContent=text};
  function bytes(node,n){
   const valid=Number.isFinite(n)&&n>=0;
   show(node,!valid?'—':n<1024?n+' B':n>=1048576?fmt(n):(n/1024).toFixed(1)+' KiB');
   node.title=valid?n+' B':''
  }
  return p=>{
   el.hidden=!measured(p);
   if(el.hidden)return;
   el.classList.toggle('active',!!p.running);
   bytes(ram,p.ramBytes);bytes(ps,p.psramBytes);
   const n=p.cpu10;
   show(cpu,!Number.isFinite(n)||n>1000?'—':n===-1?'采样中':n<0?'不可用':(n/10).toFixed(1)+'%')
  }
 }
 const notices=(id,msg,warn=false)=>{const el=$(id+'Notice');el.textContent=msg;el.classList.toggle('warn',warn)};
 const apiError=e=>({
  'asr model busy':'请先停止 ASR 服务，等待识别任务退出后再试。','radio inactive':'请先启动网络电台。','local controls only':'请从盒子自己的控制台操作。',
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
 let program=null,edit=-1,original='',timing=false,handoffUntil=0;
 const minutes=$('radioMinutes'),name=$('radioName'),url=$('radioUrl');
 const working=()=>program&&!['idle','error'].includes(program.phase);
 window.boxTtsService=()=>rows.get('tts')?.data;
 let speechTimer=0,speechPending=false;
 const spoken=()=>$('ttsText').value.replace(/[\r\n]+/g,'，').trim();
 function speechControls(){
  const n=new TextEncoder().encode(spoken()).length;
  $('ttsBytes').textContent=n+' / 180 字节';
  $('ttsSay').disabled=busy||pending||speechPending||n>180||!/[\u4e00-\u9fff0-9]/.test(spoken());
  $('ttsStop').disabled=!speechPending;
 }
 async function speechCmd(action){
  clearTimeout(speechTimer);
  if(action)speechPending=true;
  speechControls();
  try{
   const a=await get('/tts',action||undefined);
   speechPending=!!a.phase;
   notices('tts',a.phase===1?'正在离线合成…':a.phase===2?'正在播报…':a.result===-2?'播报已停止':a.result<0?'合成失败，请使用简短中文并检查可用内存。':a.runs?'播报完成 · 合成用时 '+(a.ms/1000).toFixed(1)+' 秒':'请输入中文，建议每次使用一两句话。',a.result===-1);
  }catch(e){speechPending=false;notices('tts',e.status===409?'请检查插件状态、免打扰或其他播放任务。':apiError(e),true)}
  speechControls();
  if(speechPending&&active()&&!$('ttsBox').hidden)speechTimer=setTimeout(()=>speechCmd(),550)
 }
 $('ttsText').oninput=speechControls;
 $('ttsSay').onclick=()=>speechCmd('say\n'+spoken());
 $('ttsStop').onclick=()=>speechCmd('stop');
 function serviceView(){
  const t=$('ttsBox'),show=!!rows.get('tts')?.data.running&&!awaiting&&!restarting;
  if(t.hidden===show){t.hidden=!show;if(show)speechCmd();else clearTimeout(speechTimer)}
  if(show)speechControls();
  const box=$('calendarBox'),run=!!rows.get('calendar')?.data.running&&!awaiting&&!restarting;
  if(box.hidden===run)box.hidden=!run;
  calendarUI.visible(run&&active()&&!$('calendarBoxContent').hidden);
 }
 function locks(){
  serviceView();
  if(pane.hidden)return;
  const wait=pending||busy||!active();
  addons.loading(wait);calendarUI.locks(wait);
  $('pluginReload').disabled=wait;
  for(const el of pane.querySelectorAll('#pluginList button'))el.disabled=wait;
  model.paint();
  if(tuning()){
   const off=wait||!program;
   for(const el of radio.querySelectorAll('.foldBody button,input'))el.disabled=off||el.dataset.added==='1';
   $('radioStop').disabled=off||!working()||program.phase==='stopping';
   $('radioAdd').disabled=classSelect.disabled=off;updateFeedButtons(off);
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
   'sound.play':'播放音效','radio.control':'控制网络电台','http.get':'请求 HTTPS 数据',
   'system.read':'读取设备运行指标','tts.say':'本地中文播报'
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
   const row={el,find,id,fields:[],usage:usageView(find('.serviceUsage')),result:find('.addonResult'),auto:find('button[role=switch]'),run:find('.addonStart')};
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
   $('addonSpace').textContent='可用闪存 '+fmt(data.free);
   $('addonMeterNote').hidden=!data.items.some(measured);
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
    row.usage(p);
    const sizes=[p.version,'闪存 '+fmt(p.bytes)];
    if(p.backup)sizes.push('备份 '+fmt(p.backup));
    if(!measured(p)&&p.running&&p.used)sizes.push('Lua 内存 '+fmt(p.used));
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
   next=Date.now()+([...rows.values()].some(r=>r.data.running&&(r.el.open||measured(r.data)))?2000:10000)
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
   cancel();directory=null;requested='';rows.clear();list.replaceChildren();$('addonMeterNote').hidden=true;
   $('addonSpace').textContent=$('addonCount').textContent='';result(null,'')
  }
  const refresh=()=>{next=0};
  $('addonReload').onclick=()=>{refresh();result(null,'');schedule(0)};
  return {loading,clear,refresh,render,visible,due:()=>visible()&&Date.now()>=next,
   live:()=>visible()&&[...rows.values()].some(r=>r.el.open&&r.data.running)}
 })();
 // 模型和插件分别安装。只有展开模型栏时才向设备查询，插件未装时也能操作模型。
 const model=(()=>{
  let view=null,status=null,loading=false,stamp=0;
  const owner=()=>rows.get('asr')?.data;
  const stopped=()=>owner()&&!owner().running&&!owner().draining;
  function mount(row){
   view=$('asrModelPanel').content.firstElementChild.cloneNode(true);
   row.item.append(view);
   view.ontoggle=()=>{if(view.open&&active())read()};
   $('modelReload').onclick=read;
   $('modelInstall').onclick=()=>$('modelFile').click();
   $('modelFile').onchange=async()=>{
    const file=$('modelFile').files?.[0];$('modelFile').value='';
    if(!file||!ready())return;
    if(!/\.zip$/i.test(file.name)||file.size<30||file.size>status.limit)
     return notices('model','请选择完整的模型 ZIP，最大 '+fmt(status.limit)+'。',true);
    let bytes;
    try{
     bytes=new Uint8Array(await file.arrayBuffer());
     if(new DataView(bytes.buffer).getUint32(0,true)!==0x04034b50)throw Error()
    }catch{return notices('model','请使用 mn5q8-cn.zip 原文件，无需解压。',true)}
    if(!ready())return;
    if(confirm((status.installed?'更新':'安装')+'中文识别模型「'+file.name+'」？请保持供电、网络连接和页面打开。'))commit(bytes)
   };
   $('modelRemove').onclick=()=>{
    if(ready()&&status.installed&&confirm('移除中文识别模型？保留 ASR 插件和指令映射。重新安装模型后才能识别。'))commit('remove')
   }
  }
  function paint(){
   if(!view?.isConnected)return;
   const wait=loading||pending||busy||!active();
   $('modelReload').disabled=wait;
   $('modelInstall').disabled=$('modelRemove').disabled=wait||!status||!stopped();
   $('modelRemove').hidden=!status?.installed;
   $('modelInstall').textContent=status?.installed?'更新模型':'安装模型';
   $('modelState').textContent=loading?'正在读取…':status?status.installed?'已安装':'未安装':'MultiNet 5 Q8';
   $('modelInfo').textContent=status?.installed?(status.name||'MultiNet 5 Q8 · 中文')+' · '+status.version+' · '+fmt(status.bytes):'模型包 mn5q8-cn.zip 与插件 asr.zip 单独安装。';
   $('modelHelp').textContent=stopped()?status?.installed?'启动 ASR 后即可使用。移除模型会保留插件和指令映射。':'选择中文模型 ZIP，装好后再启动 ASR。':'要安装、更新或移除模型，请先停止上方的 ASR 服务。'
  }
  const ready=()=>active()&&view?.isConnected&&view.open&&stopped()&&status&&!loading&&!pending&&!busy;
  function verified(data){
   if(!data||!Number.isFinite(data.limit)||data.limit<=0||!Number.isFinite(data.bytes))throw Error();
   return data
  }
  async function read(){
   if(loading||pending||busy||!active()||!view?.isConnected)return;
   const id=++stamp;
   loading=true;paint();notices('model','');
   try{
    const data=verified(await get('/asr-model'));
    if(id===stamp)status=data
   }catch(e){
    if(e===401)authFail();
    else if(id===stamp){status=null;notices('model',apiError(e),true)}
   }finally{if(id===stamp){loading=false;paint()}}
  }
  async function commit(payload){
   if(!ready())return;
   const deleting=payload==='remove',id=++stamp,key=++tick;
   pending=busy=true;++revision;clearTimeout(timer);clearTimeout(clock);clock=0;
   lockPage();paint();$('modelProgress').hidden=false;
   notices('model',deleting?'正在移除模型…':'正在写入并校验 '+fmt(payload.length)+'，请勿断电或关闭网页。');
   try{
    const data=verified(await get('/asr-model',payload,undefined,180000));
    if(id!==stamp)return;
    status=data;
    notices('model',deleting?'已移除模型。':'模型安装完成。请启动 ASR，打开下方的离线语音面板。')
   }catch(e){
    if(e===401)authFail();
    else if(id===stamp){
     status=null;
     notices('model',({409:'请先停止 ASR，等资源释放后再试。',400:'模型包不匹配，请使用原版中文模型 ZIP。',422:'模型校验未通过，请核对模型版本。',507:'模型区空间不足。'})[e?.status||e]||apiError(e)+' 请刷新核对模型状态。',true)
    }
   }finally{
    pending=false;nextCheck=0;
    if(view?.isConnected)$('modelProgress').hidden=true;
    if(key===tick){busy=false;lockPage();timer=setTimeout(()=>refresh(),400)}
   }
  }
  function locate(){
   if(!view?.isConnected)return;
   if($('pluginBoxContent').hidden)$('pluginBox').querySelector('.panelFold').click();
   view.open=true;
   view.querySelector('summary').focus({preventScroll:true});
   view.closest('.pluginItem').scrollIntoView({block:'nearest'})
  }
  window.addEventListener('beforeunload',e=>{if(view?.isConnected&&!$('modelProgress').hidden){e.preventDefault();e.returnValue=''}});
  return {mount,paint,locate,clear(){++stamp;status=view=null;loading=false}}
 })();
 function create(id){
  const item=$('pluginItem').content.firstElementChild.cloneNode(true);
  const row={item,usage:usageView(item.querySelector('.serviceUsage')),run:item.querySelector('.pluginRun'),auto:item.querySelector('button[role=switch]'),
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
  if(id==='asr')model.mount(row);
  return row
 }
 function catalog(data){
  if(!Array.isArray(data.items))throw Error();
  $('pluginSpace').textContent='可用闪存 '+fmt(data.free);
  $('pluginMeterNote').hidden=!data.items.some(measured);
  const memory=$('pluginMemory');
  memory.hidden=![data.heap,data.psram].every(Number.isFinite);
  if(!memory.hidden){
   $('pluginHeap').textContent=(data.heap/1024).toFixed(1)+' KiB';
   $('pluginRam').textContent=(data.psram/1024).toFixed(1)+' KiB'
  }
  $('pluginCount').textContent='已安装 '+data.items.filter(p=>p.installed).length+' / '+data.items.length+' · ABI '+data.abi;
  const ids=new Set();
  for(const p of data.items){
   if(!/^[a-z][a-z0-9_-]*$/.test(p.id))continue;
   ids.add(p.id);
   const row=rows.get(p.id)||create(p.id),el=row.item;
   row.data=p;
   el.querySelector('strong').textContent=p.name;
   const label=el.querySelector('.pluginState');
   label.textContent=!p.installed?'未安装':p.running?'运行中':p.draining?'正在释放':'已停止';
   label.classList.toggle('running',!!p.running);
   row.usage(p);
   el.querySelector('.pluginSize').textContent=(p.installed?(p.version||'')+' · 闪存 '+fmt(p.bytes)+' / ':'闪存容量 ')+fmt(p.capacity);
   el.querySelector('.pluginError').textContent=p.error||'';
   row.run.hidden=row.remove.hidden=row.auto.parentElement.hidden=!p.installed;
   row.auto.setAttribute('aria-checked',String(!!p.auto));row.auto.setAttribute('aria-label',p.name+'开机自启');
   row.run.textContent=p.running?'停止':'启动';
   row.run.classList.toggle('primary',!p.running);
   row.upload.textContent=p.installed?'更新':'安装 ZIP';row.upload.classList.toggle('primary',!p.installed);
   for(const button of [row.run,row.upload,row.remove])button.setAttribute('aria-label',button.textContent+' '+p.name)
  }
  for(const [id,row] of rows)if(!ids.has(id)){row.item.remove();rows.delete(id);if(id==='asr')model.clear()}
  $('asrBox').hidden=!rows.get('asr')?.data.running;
  radio.hidden=!rows.get('radio')?.data.running;
  serviceView();
  if(radio.hidden&&program)resetRadio();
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
    $('asrBox').hidden=radio.hidden=true;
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
 const genres=window.boxRadioCategories,base=s=>genres.indexOf(radioGuess(s));
 const category=window.boxRadioCategory=s=>classUI.name(2,classUI.radioKey(s),base(s));
 const classSelect=$('stationClass');let classVersion=-1;
 function classField(s){
  classVersion=classUI.rev;
  classSelect.hidden=$('stationClassLabel').hidden=classVersion<0;
  const sel=classUI.choices(2,classUI.own(2,classUI.radioKey(s))??'auto',true);
  classSelect.replaceChildren(...sel.children);classSelect.value=classUI.own(2,classUI.radioKey(s))??'auto'
 }
 const filters=$('radioFilters'),catalogue=$('radioPresets'),choices=$('radioChoices');
 const selected=['全部','全部','全部'];
 let browsing=0;
 const shortName=s=>genres.includes(s.split('·',1)[0])&&s.includes('·')?s.slice(s.indexOf('·')+1).trim()||s:s;
 const knownUrl=u=>u.replace(/^https?:\/\//i,'');
 const presetRows=window.boxRadioPresets.map(([name,url])=>({name,url,category:radioGuess(name)}));
 const sets=genres.map(type=>[type,window.boxRadioPresets.filter(([n])=>radioGuess(n)===type)]);
 classUI.bind(2,filters,()=>program?.stations.map(s=>({id:classUI.radioKey(s),name:s.name,base:base(s)})),()=>{
  filters.replaceChildren();
  if(program)renderRows(program)
 });
 function resetRadio(){
  clearDrag();program=null;closeEditor();browsing=0;selected.fill('全部');
  ++feedVersion;feedBusy=feedBroken=false;queries.fill('');directory=[];feedRows.replaceChildren();feedStatus.textContent='';search.value='';
  stationList.replaceChildren();filters.replaceChildren();choices.replaceChildren();
  $('radioNotice').textContent=''
 }
 function picker(visible){
  const known=new Set(program.stations.map(s=>knownUrl(s.url)));
  if(!choices.childElementCount){
   for(const [type,items] of sets){
    if(!items.length)continue;
    const group=document.createElement('div'),title=document.createElement('strong');
    group.dataset.category=type;
    title.textContent=type==='故事'?'故事与广播剧':type;
    group.append(title);
    for(const [n,u] of items){
     const row=document.createElement('div'),label=document.createElement('span'),add=document.createElement('button');
     row.className='row';label.textContent=shortName(n);label.title=u;
     add.type='button';add.dataset.url=u;
     add.onclick=()=>{
      if(edit===-1&&!program.stations.some(s=>knownUrl(s.url)===knownUrl(u)))send('save','new',n,u)
     };
     row.append(label,add);group.append(row)
    }
    choices.append(group)
   }
  }
  for(const group of choices.children){
   let any=false;
   for(const add of group.querySelectorAll('button')){
    const show=visible.has(add.dataset.url);add.parentElement.hidden=!show;if(show)any=true
   }
   group.hidden=!any
  }
  for(const add of choices.querySelectorAll('button')){
   const saved=known.has(knownUrl(add.dataset.url));
   add.dataset.added=saved?'1':'0';
   add.textContent=saved?'已添加':'添加';
   add.setAttribute('aria-label',add.textContent+' '+add.previousElementSibling.textContent);
   add.disabled=saved||busy||pending
  }
 }
 const feed=window.radioFeed,feedRows=$('radioFeedRows'),feedStatus=$('radioFeedStatus'),search=$('radioSearch');
 const sources=['https://cdn.jsdelivr.net/gh/LiuQ780/m3utv@main/radio.m3u8','https://raw.githubusercontent.com/LiuQ780/m3utv/refs/heads/main/radio.m3u8'];
 const cacheURL='/radio?feed=1',perPage=30;
 let directory=[],feedPage=0,feedPages=0,feedBusy=false,feedVersion=0,feedBroken=false;
 const queries=['','',''];
 function updateFeedButtons(off){
  $('radioSync').disabled=$('radioFeedClear').disabled=off||feedBusy;
  $('radioPrev').disabled=off||feedPage<=0;
  $('radioNext').disabled=off||feedPage+1>=feedPages;
 }
 function messageFeed(s,warn=false){
  feedStatus.textContent=s;feedStatus.classList.toggle('warn',warn)
 }
 function installFeed(data,stamp,backup,note=''){
  directory=data.items;feedPage=0;feedBroken=false;
  if(!directory.length)messageFeed('点击「同步电台」获取最新目录。手机或电脑需能上网。');
  else{
   const date=new Date(stamp*1000);
   const when=(date.getMonth()+1)+'月'+date.getDate()+'日 '+String(date.getHours()).padStart(2,'0')+':'+String(date.getMinutes()).padStart(2,'0');
   messageFeed(note+directory.length+' 台 · '+(backup?'备用源':'主源')+' · 更新于 '+when+
    (data.duplicates?' · 去重 '+data.duplicates:'')+(data.skipped?' · 跳过 '+data.skipped:''))
  }
  if(browsing===2){filters.replaceChildren();filterRows()}
 }
 async function downloadFeed(url){
  // 外部请求不使用控制台的 get()，访问码、Cookie 和设备网址都留在本地。
  const c=new AbortController(),timer=setTimeout(()=>c.abort(),13000),max=256*1024;
  try{
   const res=await fetch(url,{signal:c.signal,cache:'no-store',credentials:'omit',referrerPolicy:'no-referrer'});
   if(!res.ok)throw Error('HTTP '+res.status);
   if(Number(res.headers.get('Content-Length'))>max)throw Error('清单超过 256 KiB');
   let text='';
   const decoder=new TextDecoder('utf-8',{fatal:true});
   if(res.body?.getReader){
    const reader=res.body.getReader();let size=0;
    for(;;){
     const {done,value}=await reader.read();
     if(done)break;
     if((size+=value.byteLength)>max)throw Error('清单超过 256 KiB');
     text+=decoder.decode(value,{stream:true})
    }
    text+=decoder.decode()
   }else text=decoder.decode(await res.arrayBuffer());
   text=text.replace(/\r\n?/g,'\n').trimStart().replace(/^#EXTM3U/i,'#EXTM3U');
   if(/^#EXTINF:/i.test(text))text='#EXTM3U\n'+text;
   return {text,data:feed.parse(text)}
  }finally{clearTimeout(timer);c.abort()}
 }
 async function refreshFeed(mode){
  if(feedBusy||!program)return;
  const session=++feedVersion;
  let saving=false;
  feedBusy=true;updateFeedButtons(true);
  messageFeed(mode==='load'?'读取盒子里的订阅…':mode==='clear'?'正在清空订阅…':'正在同步主源…');
  try{
   if(mode==='load'){
    const buf=await get(cacheURL,undefined,new AbortController(),12000);
    if(session!==feedVersion)return;
    const raw=new TextDecoder('utf-8',{fatal:true}).decode(buf),line=raw.indexOf('\n');
    if(line<0||!/^\d+ [01]$/.test(raw.slice(0,line)))throw Error('格式错误');
    const [stamp,backup]=raw.slice(0,line).split(' ').map(Number),body=raw.slice(line+1);
    installFeed(body?feed.parse(body):{items:[]},stamp,backup)
   }else if(mode==='clear'){
    await get(cacheURL,'clear',undefined,12000);
    if(session===feedVersion)installFeed({items:[]},0,false)
   }else{
    let batch,index=0;
    try{batch=await downloadFeed(sources[0])}
    catch(e){
     if(session!==feedVersion)return;
     messageFeed('主源暂不可用，正在尝试备用源…');
     index=1;batch=await downloadFeed(sources[1])
    }
    if(session!==feedVersion||awaiting||!rows.get('radio')?.data.running)return;
    saving=true;messageFeed('已解析 '+batch.data.items.length+' 台，正在保存到盒子…');
    const rec=await get(cacheURL,Math.floor(Date.now()/1000)+' '+index+'\n'+batch.text,undefined,24000);
    if(session===feedVersion)installFeed(batch.data,rec.stamp,rec.backup,rec.updated?'同步完成 · ':'已是最新 · ')
   }
  }catch(e){
   if(session!==feedVersion)return;
   if(e===401||e?.status===401)return authFail();
   if(mode==='load')feedBroken=true;
   const reason=mode==='load'?'读取失败，请重新打开或同步订阅。':mode==='clear'?'清除失败，请重试。':
     saving?'保存失败，请检查盒子连接和可用空间。':'主源和备用源均不可用，请检查网络或稍后重试。';
   messageFeed(reason+(directory.length?'已保留原目录。':''),true)
  }finally{
   if(session===feedVersion){
    feedBusy=false;$('radioFeedClear').hidden=!directory.length&&!feedBroken;
    if(program)locks()
   }
  }
 }
 const feedPlay=(s,saved)=>working()&&(program.station===-2?program.feedUrl===s.url:program.station===saved?.id);
 function showFeedPlaying(){
  if(browsing!==2)return;
  for(const row of feedRows.children){
   const on=feedPlay(row.entry,row.saved),play=row.lastElementChild;
   if(row.classList.contains('onAir')===on&&play.textContent)continue;
   row.classList.toggle('onAir',on);play.textContent=on?'停止':'播放';play.classList.toggle('primary',!on);
   play.setAttribute('aria-label',play.textContent+' '+row.entry.name)
  }
 }
 function renderFeed(list){
  feedPages=Math.ceil(list.length/perPage);feedPage=Math.max(0,Math.min(feedPage,feedPages-1));
  $('radioPager').hidden=feedPages<2;
  $('radioPage').textContent=(feedPage+1)+' / '+feedPages+' 页 · '+list.length+' 台';
  const known=new Map(program.stations.map(s=>[s.url,s])),start=feedPage*perPage,fragment=document.createDocumentFragment();
  for(const item of list.slice(start,start+perPage)){
   const row=document.createElement('div'),label=document.createElement('div'),title=document.createElement('strong'),
         meta=document.createElement('small'),add=document.createElement('button'),play=document.createElement('button');
   const saved=known.get(item.url),name=feed.saveName(item);
   row.className='row';row.entry=item;row.saved=saved;
   title.textContent=item.name;label.title=item.url;
   const host=item.url.split('/')[2],type=item.url.split('?')[0].match(/\.(mp3|aac|m3u8?)(?:$)/i)?.[1];
   meta.textContent=item.category+' · '+(type?type.toUpperCase()+' · ':'')+host;
   label.append(title,meta);
   add.type=play.type='button';
   add.textContent=saved?'已添加':'添加';add.setAttribute('aria-label',add.textContent+' '+item.name);
   add.dataset.added=saved?'1':'0';add.disabled=!!saved||busy||pending;
   add.onclick=()=>{if(!saved&&edit===-1)send('save','new',name,item.url)};
   play.onclick=()=>{
    if(feedPlay(item,saved))return send('stop');
    if(!minutes.checkValidity()){minutes.focus();return notices('radio','定时停止应为 0 到 1440 之间的整数分钟。',true)}
    if(saved)return send('play',saved.id,minutes.valueAsNumber);
    return send('listen',minutes.valueAsNumber,name,item.url)
   };
   row.append(label,add,play);fragment.append(row)
  }
  feedRows.replaceChildren(fragment);showFeedPlaying();updateFeedButtons(busy||pending)
 }
 function pageFeed(step){
  feedPage+=step;filterRows();
  if($('radioPager').getBoundingClientRect().top<0)$('radioPager').scrollIntoView({block:'start'})
 }
 $('radioPrev').onclick=()=>pageFeed(-1);$('radioNext').onclick=()=>pageFeed(1);
 $('radioSync').onclick=()=>refreshFeed('sync');
 $('radioFeedClear').onclick=()=>{if(confirm('清空盒子上的订阅目录？「我的电台」和正在播放的电台不受影响。'))refreshFeed('clear')};
 search.oninput=()=>{
  if(!program)return;
  clearDrag();queries[browsing]=search.value;feedPage=0;selected[browsing]='全部';filterRows()
 };
 $('radioSearchClear').onclick=()=>{search.value='';search.oninput();search.focus()};
 function filterRows(){
  if(!program)return;
  const source=browsing===2?directory:browsing?presetRows:program.stations;
  const query=queries[browsing].trim(),counts=new Map(),matched=[];
  const kind=s=>browsing?s.category:category(s);
  for(const s of source){
   const type=kind(s);
   if(query&&!feed.match(browsing?s:{...s,category:type},query))continue;
   matched.push(s);counts.set(type,(counts.get(type)||0)+1)
  }
  counts.set('全部',matched.length);
  if(!counts.get(selected[browsing]))selected[browsing]='全部';
  const current=selected[browsing],all=current==='全部',custom=browsing===0;
  choose($('radioSaved'),custom);choose($('radioBrowse'),browsing===1);choose($('radioSubscribe'),browsing===2);
  if(search.value!==queries[browsing])search.value=queries[browsing];
  $('radioSearchClear').hidden=!search.value;
  $('radioAdd').hidden=edit!==-1||browsing===2;
  $('radioFeedBar').hidden=$('radioSync').hidden=$('radioFeed').hidden=browsing!==2;
  $('radioFeedClear').hidden=!directory.length&&!feedBroken;
  if(!filters.childElementCount){
   const types=browsing===2?[...new Set([...feed.categories,...directory.map(kind)])]:browsing?genres:classUI.labels(2);
   for(const type of ['全部',...types]){
    const btn=document.createElement('button');
    btn.type='button';btn.dataset.category=type;
    btn.onclick=()=>{clearDrag();selected[browsing]=type;feedPage=0;filterRows()};
    filters.append(btn)
   }
  }
  for(const btn of filters.children){
   const type=btn.dataset.category,n=counts.get(type)||0;
   btn.hidden=!n;btn.textContent=type+' '+n;choose(btn,current===type)
  }
  stationList.hidden=!custom;catalogue.hidden=browsing!==1;
  $('radioEmpty').hidden=!custom||!!program.stations.length;
  $('radioNoMatch').hidden=!source.length||!!matched.length;
  $('radioSortHint').hidden=!custom||!all||!!query||source.length<2;
  const shown=all?matched:matched.filter(s=>kind(s)===current);
  if(browsing===2)return renderFeed(shown);
  if(browsing===1)return picker(new Set(shown.map(s=>s.url)));
  const visible=new Set(shown.map(s=>s.id));
  for(const row of stationList.children){
   row.hidden=!visible.has(+row.dataset.id);
   row.firstChild.hidden=!all||!!query
  }
 }
 function switchView(next){
  if(!program||browsing===next)return;
  if(edit!==-1&&!confirm('放弃正在编辑的电台？'))return;
  clearDrag();closeEditor();notices('radio','');browsing=next;filters.replaceChildren();filterRows();
  if(next===2)refreshFeed('load')
 }
 $('radioSubscribe').onclick=()=>switchView(2);
 $('radioSaved').onclick=()=>switchView(0);
 $('radioBrowse').onclick=()=>switchView(1);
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
   row.dataset.category=category(s);
   title.firstChild.textContent=shortName(s.name);title.firstChild.title=s.name;
   title.lastChild.textContent=(s.pinned?'已置顶':row.dataset.category)+' · 收听 '+s.plays+' 次'+(data.recent===s.id?' · 最近收听':'');
   handle.title='拖动排序，也可按上下方向键';handle.setAttribute('aria-label','排序 '+s.name);
   pin.textContent=s.pinned?'取消':'置顶';pin.title=s.pinned?'取消置顶':'置顶';
   pin.setAttribute('aria-label',pin.title+' '+s.name);pin.setAttribute('aria-pressed',String(s.pinned));
   modify.setAttribute('aria-label','编辑 '+s.name);
   showPlaying(i,s)
  });
  for(const row of Array.from(stationList.children))if(!used.has(row.id))row.remove();
  filterRows()
 }
 function showPlaying(i,s=findStation(i)){
  if(i<0)return;
  const row=$('station'+i);if(!row||!s)return;
  const play=row.lastElementChild,on=working()&&program.station===i;
  play.classList.toggle('primary',!on);play.textContent=on?'停止':'播放';
  play.setAttribute('aria-label',play.textContent+' '+s.name)
 }
 function closeEditor(){
  edit=-1;original='';name.value=url.value='';
  $('radioEditor').hidden=true;$('radioAdd').hidden=browsing===2
 }
 function openEditor(i){
  if(!program||edit===i)return;
  if(edit!==-1&&!confirm('放弃正在编辑的电台？'))return;
  const s=i==='new'?{name:'',url:''}:findStation(i);
  if(!s)return;
  edit=i;original=identity(i);classField(s);
  name.value=s.name;url.value=s.url;
  $('radioRemove').hidden=!s.name;
  $('radioNumber').hidden=!s.name;
  $('radioNumber').textContent=s.name?'电台编号 '+s.id+' · 拖动和置顶不会更改编号':'';
  if(browsing)filters.replaceChildren();
  browsing=0;queries[0]='';filterRows();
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
  const previous=program?.handoffs;
  program=data;
  const phase=data.phase,info=[],playing=phase==='playing',retry=phase==='retrying',failed=phase==='error';
  const state=({idle:'空闲',connecting:'正在连接',buffering:data.frames?'补充缓冲':'正在缓冲',playing:'收听中',retrying:'正在重连',offline:'等待联网',stopping:'正在停止',error:'播放失败'})[phase]||'待机';
  const badge=$('radioState'),line=$('radioInfo'),error=$('radioError');
  if(badge.textContent!==state)badge.textContent=state;
  badge.classList.toggle('warn',failed||phase==='offline');
  $('radioTitle').textContent=data.station===-2?data.feedName:findStation(data.station)?.name||'选择电台';
  if(!full)showFeedPlaying();
  const sec=n=>(n/1000).toFixed(1),target=data.targetMs||0,buffer=data.bufferMs||0;
  const loading=phase==='buffering'&&target>0,refill=loading&&(data.underruns>0||data.frames>0);
  // 只提示本次观察到的同台接续。刷新页面、切台或重新起播时，旧计数不再当作新事件。
  if(prior!==data.station||!data.handoffs||(!playing&&!refill))handoffUntil=0;
  else if(data.handoffs>previous)handoffUntil=Date.now()+6000;
  if(loading)line.style.setProperty('--fill',Math.min(100,100*buffer/target)+'%');
  else line.style.removeProperty('--fill');
  line.classList.toggle('filling',loading);
  // 码率和采样率可能属于上次响应。只展示已在播放的流，重连次数不代表仍在重试。
  const hls=data.format==='HLS';
  if(playing){
   if(hls||data.format==='M3U')info.push(data.format);
   if(data.codec)info.push(data.codec);
   if(data.kbps>0)info.push(data.kbps+' kbps');
   if(buffer)info.push('缓存 '+sec(buffer)+' 秒');
   if(hls&&data.segments)info.push('已收 '+data.segments+' 段');
   if(hls&&data.skippedSegments)info.push('跳过 '+data.skippedSegments+' 段');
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
   if(loading)info.push((refill?'恢复缓存 ':'起播缓存 ')+sec(buffer)+' / '+sec(target)+' 秒');
   else if(retry||data.attempt>1)info.push('第 '+Math.max(1,data.retries||data.attempt-1||1)+' 次重连');
   if(data.waitMs>=2000)info.push('已等待 '+Math.floor(data.waitMs/1000)+' 秒');
   else if(!loading&&!retry&&data.attemptStatus===200&&data.attemptBytes>0)info.push('正在识别音频')
  }
  // 最近供给与播放消耗对比，只在余量吃紧时解释，正常收听保持简洁。
  // HLS 按分片下载，等下一片时的空档不能用连续流速率衡量。
  const slow=!hls&&Number.isInteger(data.flowPct)&&data.flowPct>=0&&data.flowPct<85&&buffer<=4000;
  if((playing||refill)&&data.standby){
   info.push((slow?'线路偏慢，':'')+'正准备同台备用连接')
  }else if((playing||loading)&&slow){
   info.push('线路偏慢，仅达播放所需的 '+data.flowPct+'%')
  }else if(playing&&Date.now()<handoffUntil){
   info.push('已接续同台直播')
  }else if(!hls&&(loading&&data.flowPct===undefined||retry||failed)&&data.inputSpanMs>=5000&&data.inputMs>0&&data.inputMs<data.inputSpanMs*.8){
   info.push('收包偏慢，'+sec(data.inputSpanMs)+' 秒收到 '+sec(data.inputMs)+' 秒音频')
  }
  if(working()&&data.remaining>0)info.push('剩余 '+Math.floor(data.remaining/60)+' 分 '+data.remaining%60+' 秒');
  line.textContent=info.join(' · ');
  const message=failed?data.error||'请检查网络和电台地址，再点播放。':data.countError?'收听次数暂未保存，请检查资源区空间。':'';
  if(error.textContent!==message)error.textContent=message;
  if(full)renderRows(data);
  if(prior!==data.station)showPlaying(prior);
  showPlaying(data.station)
 }
 async function send(action,...args){
  if(pending||busy||!tuning())return;
  if(edit!==-1&&['save','remove'].includes(action)&&original!==identity(edit))
   return notices('radio','此电台已变更，请取消后重新编辑。',true);
  pending=true;++revision;clearTimeout(clock);clock=0;locks();
  const choice=edit!==-1&&action==='save'&&!classSelect.hidden?classSelect.value:undefined;
  const oldRef=classUI.radioKey(findStation(edit)),oldIds=action==='save'?new Set(program.stations.map(s=>s.id)):null;
  notices('radio','正在处理…');
  try{
   const data=await get('/radio',[action,...args].join('\n'),undefined,10000);
   if(awaiting)return;
   let warning='';
   if(action==='save'||action==='remove'){
    const row=action!=='save'?null:args[0]==='new'?data.stations.find(s=>!oldIds.has(s.id)&&s.url===args[2]):data.stations.find(s=>s.id===args[0]);
    const dest=classUI.radioKey(row);
    try{
     if(action==='remove'||dest)await classUI.move(2,oldRef,dest,choice,classVersion)
    }catch(e){warning='电台已保存，分类未更新。'+e.message}
    if(row&&!browsing&&selected[0]!=='全部')selected[0]=category(row)
   }
   paint(data);
   if(action==='save'||action==='remove')closeEditor();
   if(action==='play'||action==='listen')timing=false;
   if(warning)notices('radio',warning,true);
   else notices('radio',action==='save'?(browsing?'已添加到「我的电台」。':'电台已保存。'):action==='remove'?'电台已删除。':'');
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
    /[^\x21-\x7e]|[#\\]/.test(addr)||addr.length>320||/\.(pls|html?)$/i.test(u.pathname))throw Error()
  }catch{
   url.focus();return notices('radio','请输入 MP3、AAC、M3U 或 M3U8 的 HTTP / HTTPS 地址，最多 320 个英文字符，不能带账号密码。',true)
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
     catalog(data);nextCheck=Date.now()+(data.items.some(p=>measured(p)&&(p.running||p.draining))?2000:8000)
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
   addons.clear();++revision;restarting=false;upload=null;timing=false;resetRadio();
   $('pluginList').replaceChildren();rows.clear();model.clear();$('pluginMeterNote').hidden=$('pluginMemory').hidden=true;
   $('asrBox').hidden=radio.hidden=true;
   for(const id of ['radioTitle','radioInfo','radioError','pluginCount','pluginSpace','radioNotice','pluginNotice'])$(id).textContent=''
  }
  if(active())locks();else serviceView()
 }
 const observer=new MutationObserver(visibility);
 for(const el of [pane,$('home'),$('calendarBoxContent'),$('radioBoxContent'),$('pluginBoxContent'),$('addonBoxContent')])observer.observe(el,{attributes:true,attributeFilter:['hidden']});
 document.addEventListener('visibilitychange',visibility);
 $('pluginReload').onclick=()=>{nextCheck=0;notices('plugin','');schedule(0)};
 window.boxRadioService=()=>rows.get('radio')?.data;
 window.boxRadioAuto=()=>{const p=window.boxRadioService();if(p?.installed&&!p.auto)return change(p,'auto',1)};
 window.boxRadioStart=()=>{const p=window.boxRadioService();if(p?.installed&&!p.running)return change(p,'start')};
 return {locks,locateModel:model.locate}
})(locks);
