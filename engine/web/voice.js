// 只控制盒子的麦克风。浏览器不采音，不保存令牌；面板关闭时不轮询。
const voiceUI=(()=>{
 const body=$('voiceBoxContent'),talk=$('voiceTalk'),stop=$('voiceAbort'),test=$('voiceTest');
 const sample=$('voiceSample'),follow=$('voiceFollow');
 const official=$('voiceOfficial'),custom=$('voiceCustom'),pair=$('voicePair'),code=$('voiceCode');
 const powerOn=$('voicePowerOn');
 const isOfficial=()=>official.getAttribute('aria-pressed')==='true';
 const url=$('voiceUrl'),token=$('voiceToken'),clear=$('voiceClear'),save=$('voiceSave'),notice=$('voiceNotice');
 const idle=$('voiceIdle'),theme=$('voiceTheme'),flags={enabled:$('voiceEnabled'),wake:$('voiceWake'),control:$('voiceControl'),barge:$('voiceBarge'),say:$('voiceSay')};
 const labels={off:'已关闭',idle:'空闲',test:'麦克风自检',connecting:'连接中',listening:'正在听',thinking:'思考中',speaking:'正在回答',standby:'待机中'};
 let v,dirty=false,remove=false,revision=-1,press=null,task='',after='',timer=0,reading=false,serial=0;
 const visible=()=>online&&!document.hidden&&!$('plugins').hidden&&!$('voiceBox').hidden&&!body.hidden&&!awaiting;
 const active=()=>v&&(v.pairing||v.remaining>0||['test','connecting','listening','thinking','speaking','follow'].includes(v.state));
 function say(text,warn=false){
  notice.textContent=text;notice.classList.toggle('warn',warn)
 }
 // 映射单独保存。状态轮询和收起面板都不能覆盖草稿。
 const rules=(()=>{
  const panel=$('voiceRules'),kind=$('voiceRuleKind'),editor=$('voiceRuleText'),size=$('voiceRuleSize');
  const load=$('voiceRuleImport'),file=$('voiceRuleFile'),out=$('voiceRuleExport'),reset=$('voiceRuleReset');
  const apply=$('voiceRuleSave'),retry=$('voiceRuleRetry'),message=$('voiceRuleNotice');
  const query=$('voiceRuleQuery'),match=$('voiceRuleTest'),result=$('voiceRuleResult');
  const max=12288,encoder=new TextEncoder(),bytes=s=>encoder.encode(s).length;
  let saved=null,custom=false,fallback=false,restore=false,needRead=true,reader=null,changed=false,valid=false;
  function info(text='',warn=false){
   message.textContent=text;message.classList.toggle('warn',warn)
  }
  function update(){
   const n=bytes(editor.value);
   valid=n<=max&&!!editor.value.trim();
   changed=saved!==null&&(restore||editor.value!==saved);
   panel.classList.toggle('pending',changed);
   kind.textContent=changed?'待保存':saved===null?'':custom?'自定义':'默认';
   size.textContent=saved===null?'':'UTF-8 · '+n+' / '+max+' 字节'+(n>max?' · 请缩短':!valid?' · 不能为空':'');
   size.classList.toggle('warn',!valid);
   result.textContent='';
   editor.removeAttribute('aria-invalid')
  }
  function lock(blocked){
   const wait=blocked||!!reader,off=wait||saved===null;
   editor.disabled=off;
   load.disabled=out.disabled=reset.disabled=off;
   apply.disabled=off||!changed||!valid;
   retry.disabled=wait;
   query.disabled=off;
   match.disabled=off||!query.value.trim()||bytes(query.value.trim())>191;
   if(panel.open&&needRead&&!wait){needRead=false;send('rules')}
  }
  function received(action,data){
   if(action==='rules-save'){
    if(!data.ok){
     editor.setAttribute('aria-invalid','true');
     info((data.line>0?'第 '+data.line+' 行 · ':'')+(data.error||'保存失败，请检查内容。'),true);
     return
    }
    custom=data.custom??!restore;fallback=false;restore=false;saved=editor.value;
    update();info(custom?'指令映射已保存。':'已恢复默认指令。')
   }else if(action==='rules-test'){
    if(typeof data.result!=='string')throw Error();
    result.textContent=data.result;info()
   }else{
    if(typeof data.rules!=='string')throw Error();
    editor.value=data.rules;editor.scrollTop=0;restore=action==='rules-default';
    if(!restore){saved=editor.value;custom=!!data.custom;fallback=!!data.fallback}
    else restore=fallback||custom||saved!==editor.value;
    update();info(restore?'已载入默认指令，点“保存映射”后生效。':fallback?'原表无法载入，暂用默认指令。请导入备份或恢复默认。':'',fallback&&!restore)
   }
  }
  function progress(action){
   retry.hidden=true;
   info(action==='rules-save'?'正在保存映射…':action==='rules-test'?'正在匹配…':'正在读取…')
  }
  function failed(text){
   retry.hidden=saved!==null;info(text,true)
  }
  function clear(){
   if(reader){reader.abort();reader=null}
   needRead=true;saved=null;restore=custom=fallback=false;
   query.value=editor.value=file.value='';retry.hidden=true;update();info()
  }
  const discard=()=>!changed||confirm('替换尚未保存的指令映射？');
  panel.ontoggle=locks;
  editor.oninput=()=>{restore=false;update();info();locks()};
  apply.onclick=()=>send('rules-save\n'+(restore?'':editor.value));
  retry.onclick=()=>send('rules');
  reset.onclick=()=>{if(discard())send('rules-default')};
  query.oninput=()=>{result.textContent=bytes(query.value.trim())>191?'短句最多 191 个 UTF-8 字节，请缩短。':'';locks()};
  query.onkeydown=e=>{
   if(e.key==='Enter'&&!e.isComposing&&e.keyCode!==229){e.preventDefault();match.click()}
  };
  match.onclick=()=>send('rules-test\n'+query.value.trim());
  load.onclick=()=>file.click();
  file.onchange=()=>{
   const f=file.files[0];file.value='';
   if(!f||saved===null||reader||task||active()||busy||awaiting)return;
   if(f.size>max)return info('文件过大，请选择不超过 12,288 字节的 UTF-8 文本。',true);
   if(!discard())return;
   const r=reader=new FileReader();
   info('正在导入…');locks();
   r.onloadend=()=>{
    if(reader!==r)return;
    reader=null;
    try{
     if(r.error||!r.result)throw Error();
     const text=new TextDecoder('utf-8',{fatal:true}).decode(r.result);
     if(!text.trim()||text.includes('\0'))throw Error();
     editor.value=text;editor.scrollTop=0;restore=false;update();
     info(changed?'已导入草稿，点“保存映射”后生效。':'与已保存的指令一致。')
    }catch{info('无法导入，请选择非空的 UTF-8 文本。',true)}
    locks()
   };
   r.readAsArrayBuffer(f)
  };
  out.onclick=()=>{
   const a=document.createElement('a'),href=URL.createObjectURL(new Blob([editor.value],{type:'text/plain;charset=utf-8'}));
   a.href=href;a.download='voice-commands.txt';document.body.append(a);a.click();a.remove();
   setTimeout(()=>URL.revokeObjectURL(href),60000)
  };
  window.addEventListener('beforeunload',e=>{
   if(changed){e.preventDefault();e.returnValue=''}
  });
  return {lock,received,failed,progress,clear}
 })();
 function options(){
  const c=S?.bundles;
  if(!v||!c||revision===c.revision)return;
  revision=c.revision;
  const selected=dirty?theme.value:v.theme;
  theme.replaceChildren(new Option('保持原玩法',''));
  for(const item of c.items)theme.add(new Option(item.name,item.id));
  theme.value=selected||'';
  if(!theme.value)theme.value='';
  $('voiceDelay').hidden=!theme.value
 }
 function locks(){
  if(!visible()&&press!==null)release('abort');
  if(!visible())return;
  if(!timer&&!reading&&!task)schedule(0);
  options();
  const waiting=!v||busy||!!task||active()||press!==null,blocked=waiting||v.powerOff;
  powerOn.disabled=waiting||!v.powerOff;
  for(const el of [test,url,token,clear,idle,theme,follow,official,custom,...Object.values(flags)])el.disabled=!!blocked;
  flags.wake.disabled=blocked||!v.wakeAvailable;
  flags.say.disabled=blocked||isOfficial();
  $('voiceReadRow').hidden=isOfficial()||flags.say.getAttribute('aria-checked')!=='true';
  $('voiceRead').disabled=blocked||dirty||isOfficial()||!v.enabled||!v.say||!v.online||!v.url||S?.sound?.volume===0;
  sample.disabled=blocked||dirty||!v.enabled||!v.online||!isOfficial()&&!v.url||S?.sound?.volume===0;
  pair.disabled=blocked||dirty||!v.enabled||!isOfficial();
  $('voiceFooter').classList.toggle('pending',dirty);
  talk.disabled=press===null&&(blocked||dirty||!v.enabled||!isOfficial()&&!v.url);
  stop.disabled=!v||task==='abort'||!(active()||press!==null||task==='start'||task==='test');
  save.disabled=blocked||!dirty;
  rules.lock(blocked)
 }
 function service(){
  const changed=v.hasToken&&url.value.trim()!==v.url;
  clear.hidden=!v.hasToken||changed;
  clear.textContent=remove?'撤销清除':'清除令牌';
  token.placeholder=!v.hasToken||changed||remove?'可留空':'留空保留已保存的令牌';
  $('voiceTokenHint').textContent=changed?'更换服务后将移除旧令牌。':remove?'保存后将清除令牌。':'';
  $('voiceDelay').hidden=!theme.value
 }
 function edit(){
  dirty=true;service();say('更改尚未保存。');locks()
 }
 function provider(on){
  for(const b of [official,custom]){
   const selected=(b===official)===on;
   b.setAttribute('aria-pressed',String(selected));b.classList.toggle('sel',selected)
  }
  $('voiceService').hidden=on;$('voiceSayGroup').hidden=on;$('voicePairing').hidden=!on
 }
 for(const b of [official,custom])b.onclick=()=>{
  if(isOfficial()!==(b===official)){provider(b===official);edit()}
 };
 for(const el of Object.values(flags))el.onclick=()=>{
  el.setAttribute('aria-checked',String(el.getAttribute('aria-checked')!=='true'));edit()
 };
 for(const el of [theme,idle,url,token])el.oninput=()=>{if(el===token&&token.value)remove=false;edit()};
 theme.onchange=follow.onchange=edit;
 clear.onclick=()=>{remove=!remove;token.value='';edit()};
 function render(data){
  v=data;
  const prompt=v.remaining>0?'请说话 · '+v.remaining+' 秒':'';
  $('voicePower').hidden=!v.powerOff;
  $('voiceState').textContent=v.powerOff?'已软关机':prompt||(v.pairing?'检查配对中':labels[v.state]||'等待设备');
  $('voiceCounts').textContent='已回答 '+(v.turns||0)+' 次 · 识别 '+(v.recognized||0)+' 次 · 切换玩法 '+(v.switched||0)+' 次 · 唤醒词打断 '+(v.interruptions||0)+' 次';
  $('voiceError').textContent=v.error||'';
  $('voiceMeter').value=v.level;
  $('voiceLevel').textContent=v.level+'% · 峰值 '+v.peak+'%';
  $('voiceHint').textContent=v.powerOff?'请先恢复开机。':prompt?prompt+'，直接对着盒子追问即可。':v.state==='test'?'正在本地自检，请对着盒子说话。':!v.enabled?'启用后按住上方按钮，对着盒子说话。':
   !v.official&&!v.url?'尚未配置语音服务。可先验证本地唤醒。':!v.online?'请先在「设置」连接家庭网络。':'按住上方按钮，对着盒子说话。';
  $('voiceMute').textContent=v.powerOff?'':S?.sound?.volume===0?'音量为 0%，请在「全局 → 扬声器音量」调高音量后再试听。':S?.quiet?.mute?'免打扰时段已静音。':'';
  $('voiceWakeHint').textContent=v.wakeAvailable?'启用对话和唤醒后，试说「你好小智」。本次开机已唤醒 '+(v.wakes||0)+' 次。':'当前设备未加载唤醒模型。';
  $('voicePairStatus').textContent=v.pairing?'检查配对中…':v.code?'等待绑定':v.paired?'已获取服务配置':v.enabled&&v.official?'首次对话时自动连接':'启用并保存后检查配对';
  code.hidden=!visible()||!v.official||!v.code;code.textContent=code.hidden?'':'激活码 '+v.code;
  if(!dirty){
   provider(!!(v.official??true));
   for(const [k,el] of Object.entries(flags))el.setAttribute('aria-checked',String(k==='barge'?v[k]!==false:!!v[k]));
   url.value=v.url||'';idle.value=v.idle||60;follow.value=v.follow??6;
   options();theme.value=v.theme||'';if(!theme.value)theme.value='';
   service()
  }
 }
 function schedule(delay){
  clearTimeout(timer);timer=0;
  if(visible()&&!task)timer=setTimeout(poll,delay)
 }
 async function poll(){
  timer=0;
  if(!visible()||task||reading)return;
  if(busy){schedule(400);return}
  const id=serial;
  reading=true;
  try{
   const data=await get('/voice');
   if(serial===id){render(data);locks()}
  }catch(e){
   if(serial===id&&visible()){
    if(e===401)authFail();
    else $('voiceState').textContent='等待连接'
   }
  }finally{
   reading=false;
   if(!task)schedule(active()?300:1750)
  }
 }
 async function send(op){
  if(task){if(op==='abort'||op==='stop'&&after!=='abort')after=op;return}
  const setting=typeof op==='object';
  const action=setting?'save':op.split('\n',1)[0],mapping=action.startsWith('rules');
  task=action;const id=++serial;clearTimeout(timer);timer=0;locks();
  if(mapping)rules.progress(action);
  if(op==='pair')$('voicePairStatus').textContent='检查配对中…';
  if(setting)say('正在保存…');
  else if(!dirty&&!mapping)say('');
  try{
   const data=await get('/voice',setting?JSON.stringify(op):op);
   if(serial!==id)return;
   if(mapping)return rules.received(action,data);
   if(setting){
    dirty=remove=false;token.value='';say('语音与待机设置已保存。')
   }
   render(data)
  }catch(e){
   if(serial!==id)return;
   if(e===401)authFail();
   else if(mapping)rules.failed(({400:'请检查指令格式和长度。',403:'请使用设备控制台操作。',409:'设备正在工作，结束后请重试。',413:'内容过长，请缩短后重试。',503:'设备忙，请稍后再试。'})[e]||'未收到确认，请检查连接后重试。');
   else say(({400:'请检查地址、令牌和待机设置。',403:'请使用设备控制台操作。',409:'设备正在工作，请先停止再试。',503:'设备忙，请稍后再试。'})[e]||'未收到确认，请核对盒子的状态。',true);
   if(op==='start')release('abort')
  }finally{
   task='';
   if(after){const next=after;after='';send(next)}
   else{schedule(250);locks()}
  }
 }
 save.onclick=()=>{
  const selected=isOfficial(),addr=selected?v.url||'':url.value.trim(),key=selected?'':token.value.trim();
  if(theme.value&&!idle.checkValidity())return say('空闲时长应为 10 至 3600 之间的整数秒。',true);
  if(!selected&&addr){
   try{
    const u=new URL(addr);
    if(!/^wss?:\/\/[a-zA-Z0-9.-]+(:\d+)?(\/|$)/.test(addr)||u.port==='0'||/[^\x21-\x7e]|[?#\\@]/.test(addr)||addr.length>240)throw Error();
    if(u.protocol==='ws:'&&(!/^ws:\/\/(10\.|172\.(1[6-9]|2\d|3[01])\.|192\.168\.)/.test(addr)||!/^\d+(\.\d+){3}$/.test(u.hostname)||u.hostname!==addr.slice(5).split(/[/:]/)[0]||key))
     return say('ws 仅支持可信局域网 IPv4 地址。需要令牌时请使用 wss。',true)
   }catch{
    url.focus();return say('请输入 ws:// 或 wss:// 地址，最多 240 字节，不含账号、查询或片段。',true)
   }
  }
  if(key&&(!addr||!/^(Bearer )?[\x21-\x7e]+$/.test(key)||key.length>256)){token.focus();return say('填写令牌前请先设置地址，令牌最多 256 字节。',true)}
  const data={official:selected,url:addr,token:key,clearToken:!selected&&!key&&(remove||!!v.hasToken&&addr!==v.url),theme:theme.value,idle:idle.checkValidity()?+idle.value:v.idle,follow:+follow.value};
  for(const [k,el] of Object.entries(flags))data[k]=el.getAttribute('aria-checked')==='true';
  if(selected)data.say=!!v.say;
  send(data)
 };
 powerOn.onclick=()=>send('power-on');
 pair.onclick=()=>send('pair');
 test.onclick=()=>send('test');
 sample.onclick=()=>send('sample');
 $('voiceRead').onclick=()=>send('read');
 function hold(id){
  if(talk.disabled||press!==null||task)return;
  press=id;talk.classList.add('held');talk.textContent='松开发送';send('start')
 }
 function release(op='stop'){
  if(press===null)return;
  press=null;talk.classList.remove('held');talk.textContent='按住说话';send(op)
 }
 stop.onclick=()=>press!==null?release('abort'):send('abort');
 talk.oncontextmenu=e=>e.preventDefault();
 talk.onpointerdown=e=>{
  if(e.button!==0||!e.isPrimary)return;
  e.preventDefault();talk.setPointerCapture(e.pointerId);hold(e.pointerId)
 };
 talk.onpointerup=e=>{if(e.pointerId===press)release()};
 talk.onlostpointercapture=talk.onpointercancel=e=>{if(e.pointerId===press)release('abort')};
 talk.onkeydown=e=>{if([' ','Enter'].includes(e.key)){e.preventDefault();if(!e.repeat)hold('key')}};
 talk.onkeyup=e=>{if(press==='key'&&[' ','Enter'].includes(e.key))release()};
 talk.onblur=()=>{if(press==='key')release('abort')};
 const leave=()=>release('abort');
 window.addEventListener('blur',leave);window.addEventListener('pagehide',leave);
 function visibility(){
  if(!visible()){
   leave();clearTimeout(timer);timer=0;
   code.textContent='';code.hidden=true;
   if(awaiting){rules.clear();v=null;token.value=url.value='';remove=dirty=false;serial++;revision=-1}
  }else locks()
 }
 const observer=new MutationObserver(visibility);
 for(const el of [body,$('plugins'),$('voiceBox'),$('home')])observer.observe(el,{attributes:true,attributeFilter:['hidden']});
 document.addEventListener('visibilitychange',visibility);
 return {locks}
})();
