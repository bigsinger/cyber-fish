// 浏览器只读状态和提交命令，不采音。按键识别和词表都由本机 ASR 提供。
const asrUI=(()=>{
 const body=$('asrBoxContent'),talk=$('asrTalk'),stop=$('asrAbort'),test=$('asrTest');
 const follow=$('asrFollow'),powerOn=$('asrPowerOn'),save=$('asrSave'),notice=$('asrNotice');
 const idle=$('asrIdle'),theme=$('asrTheme');
 const flags={enabled:$('asrEnabled'),wake:$('asrWake'),control:$('asrControl'),barge:$('asrBarge')};
 const labels={off:'已关闭',idle:'准备就绪',test:'麦克风自检',loading:'正在加载模型',listening:'正在听',standby:'待机中'};
 let v,dirty=false,revision=-1,press=null,task='',after='',timer=0,reading=false,serial=0;
 const visible=()=>online&&!document.hidden&&!$('plugins').hidden&&!$('asrBox').hidden&&!body.hidden&&!awaiting;
 const active=()=>v&&(v.remaining>0||['test','loading','listening'].includes(v.state));
 function say(text,warn=false){
  notice.textContent=text;notice.classList.toggle('warn',warn)
 }
 const phrase=$('asrPhrase'),check=$('asrCheck'),verification=$('asrCheckInfo');
 let selfWait=null,selfUntil=0;
 function checkNote(){
  const service=window.boxTtsService?.()?.running;
  const text=phrase.value.trim(),valid=/^[\u4e00-\u9fff0-9]{2,10}$/.test(text);
  if(selfWait!==null&&((v?.selfDone||0)!==selfWait||Date.now()>selfUntil))selfWait=null;
  check.disabled=!v?.enabled||!v?.modelReady||!service||!valid||busy||!!task||dirty||active()||selfWait!==null||v.powerOff;
  verification.textContent=!service?'请先启动 TTS 语音合成。':selfWait!==null?'正在合成并识别…':text&&!valid?'请用 2 至 10 个汉字或数字。':
   v?.selfDone?v.selfText?'上次自检识别为「'+v.selfText+'」 · '+v.selfConfidence+'% · '+(v.selfTailMs==null?v.selfMs+' 毫秒':'句尾等待 '+v.selfTailMs+' 毫秒 · 推理 '+v.selfWorkMs+' 毫秒'):'上次自检未识别出指令。':'可点上方短句填入。'
 }
 check.onclick=()=>{
  if(check.disabled)return;
  selfWait=v.selfDone||0;selfUntil=Date.now()+45000;
  send('selftest\n'+phrase.value.trim())
 };
 phrase.oninput=checkNote;
 const words=(()=>{
  const panel=$('asrWords'),count=$('asrWordCount'),list=$('asrChips'),filter=$('asrFilter'),reload=$('asrReload'),info=$('asrWordNotice');
  const key=()=>[S?.game?.bundle,S?.bundles?.revision,v?.commands,v?.modelReady,v?.enabled].join('.');
  let phrases=[],missing=0,seen='',disabled=true;
  function draw(){
   list.replaceChildren();
   const search=filter.value.trim();
   for(const phrase of phrases){
    if(!phrase.includes(search))continue;
    const chip=document.createElement('button');chip.type='button';chip.textContent=phrase;chip.onclick=()=>{$('asrPhrase').value=phrase;checkNote()};list.append(chip)
   }
   const shown=list.childElementCount;
   info.textContent=search&&!shown?'没有找到这条指令。':phrases.length?
    (search?'找到 '+shown+' 条。':'')+(missing?'有 '+missing+' 条未录入，可能是格式或词表容量限制。':''):'尚无可识别的短句。'
  }
  function clear(){
   seen='';phrases=[];missing=0;filter.value='';list.replaceChildren();info.textContent=''
  }
  function lock(blocked){
   disabled=blocked||!v?.modelReady||!v?.enabled;
   reload.disabled=disabled;filter.disabled=!phrases.length;
   count.textContent=v?.commands? v.commands+' 条':'';
   if(!panel.open)return;
   if(!v?.modelReady||!v?.enabled){clear();info.textContent='请先安装模型、启用离线识别并保存。';return}
   if(seen!==key()&&!disabled)read()
  }
  function read(){
   if(disabled||task||!visible())return;
   seen=key();info.textContent='正在读取…';send('phrases')
  }
  function receive(data){
   if(!Array.isArray(data.phrases)||data.phrases.some(p=>typeof p!=='string'))throw Error();
   phrases=data.phrases;missing=data.missing||0;draw()
  }
  panel.ontoggle=locks;reload.onclick=read;filter.oninput=draw;
  return {lock,clear,receive,failed:msg=>{clear();seen=key();info.textContent=msg}}
 })();
 // 映射单独保存。状态轮询和收起面板都不能覆盖草稿。
 const rules=(()=>{
  const panel=$('asrRules'),kind=$('asrRuleKind'),editor=$('asrRuleText'),size=$('asrRuleSize');
  const load=$('asrRuleImport'),file=$('asrRuleFile'),out=$('asrRuleExport'),reset=$('asrRuleReset');
  const apply=$('asrRuleSave'),retry=$('asrRuleRetry'),message=$('asrRuleNotice');
  const query=$('asrRuleQuery'),match=$('asrRuleTest'),result=$('asrRuleResult');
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
   a.href=href;a.download='asr-commands.txt';document.body.append(a);a.click();a.remove();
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
  theme.value=selected||'';if(!theme.value)theme.value='';
  $('asrDelay').hidden=!theme.value
 }
 function locks(){
  if(!visible()&&press!==null)release('abort');
  if(!visible())return;
  if(!timer&&!reading&&!task)schedule(0);
  options();
  const waiting=!v||busy||!!task||active()||press!==null,blocked=waiting||v.powerOff;
  powerOn.disabled=waiting||!v.powerOff;
  for(const el of [test,idle,theme,follow,...Object.values(flags)])el.disabled=!!blocked;
  flags.wake.disabled=flags.barge.disabled=blocked||!v.wakeAvailable;
  $('asrFooter').classList.toggle('pending',dirty);
  talk.disabled=press===null&&(blocked||dirty||!v.enabled||!v.modelReady);
  stop.disabled=!v||task==='abort'||!(active()||press!==null||task==='start'||task==='test');
  save.disabled=blocked||!dirty;
  checkNote();words.lock(blocked);
  rules.lock(blocked||!!task)
 }
 function edit(){
  dirty=true;$('asrDelay').hidden=!theme.value;say('更改尚未保存。');locks()
 }
 for(const el of Object.values(flags))el.onclick=()=>{
  el.setAttribute('aria-checked',String(el.getAttribute('aria-checked')!=='true'));edit()
 };
 idle.oninput=theme.onchange=follow.onchange=edit;
 function render(data){
  v=data;
  const prompt=v.remaining>0?'请说话 · '+v.remaining+' 秒':'';
  $('asrPower').hidden=!v.powerOff;
  $('asrMissing').hidden=!!v.modelReady;
  $('asrState').textContent=v.powerOff?'已软关机':prompt||(!v.modelReady&&v.enabled&&v.state!=='test'?'缺少模型':labels[v.state]||'等待设备');
  $('asrCounts').textContent='识别 '+(v.recognized||0)+' 次 · 换景 '+(v.switched||0)+' 次 · 唤醒 '+(v.wakes||0)+' 次';
  $('asrLast').textContent=v.lastText||'等待第一条指令';
  $('asrConfidence').textContent=v.lastText&&Number.isFinite(v.confidence)?'置信度 '+v.confidence+'%':'';
  $('asrError').textContent=v.error||'';
  $('asrMeter').value=v.level||0;
  $('asrLevel').textContent=(v.level||0)+'% · 峰值 '+(v.peak||0)+'%';
  $('asrHint').textContent=v.powerOff?'请先恢复开机。':prompt?prompt+'，可以直接说下一条指令。':v.state==='test'?'正在本地自检，请对着盒子说话。':!v.modelReady?'请先安装识别模型。':
   !v.enabled?'开启离线识别并保存后，即可按住说话。':!v.control?'只识别，不执行动作。':'也可按住 BOOT 约 1 秒，看到“请说话”后说一句，松开结束。';
  $('asrWakeHint').textContent=v.wakeAvailable?'开启并保存后，说“你好小智”，等屏幕显示“请说话”再说指令。':'当前设备未加载唤醒模型。';
  if(!dirty){
   for(const [k,el] of Object.entries(flags))el.setAttribute('aria-checked',String(!!v[k]));
   idle.value=v.idle||60;follow.value=v.follow??6;
   options();theme.value=v.theme||'';if(!theme.value)theme.value='';
   $('asrDelay').hidden=!theme.value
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
   const data=await get('/asr');
   if(serial===id){render(data);locks()}
  }catch(e){
   if(serial===id&&visible()){
    if(e===401)authFail();
    else $('asrState').textContent='等待连接'
   }
  }finally{
   reading=false;
   if(!task)schedule(active()||selfWait!==null?350:1750)
  }
 }
 async function send(op){
  if(task){if(op==='abort'||op==='stop'&&after!=='abort')after=op;return}
  const setting=typeof op==='object';
  const action=setting?'save':op.split('\n',1)[0],mapping=action.startsWith('rules');
  task=action;const id=++serial;clearTimeout(timer);timer=0;locks();
  if(mapping)rules.progress(action);
  if(setting)say('正在保存…');
  else if(!dirty&&!mapping&&action!=='phrases')say('');
  try{
   const data=await get('/asr',setting?JSON.stringify(op):op,undefined,setting||mapping||action==='phrases'?16000:5500);
   if(serial!==id)return;
   if(mapping){
    rules.received(action,data);
    if(action==='rules-save'&&data.ok)words.clear();
    return
   }
   if(action==='phrases')return words.receive(data);
   if(setting){dirty=false;say('识别与待机设置已保存。')}
   render(data)
  }catch(e){
   if(serial!==id)return;
   if(action==='selftest')selfWait=null;
   const error=e?.detail&&/[\u4e00-\u9fff]/.test(e.detail)?e.detail:(action==='selftest'&&e?.status===409)?'请确认 TTS 已启动，并在识别空闲时重试。':({400:'请检查内容和格式。',403:'请使用设备控制台操作。',409:'设备正在工作，请先停止再试。',413:'内容过长，请缩短后重试。',503:'设备忙，请稍后再试。'})[e?.status||e]||'未收到确认，请核对盒子状态。';
   if(e===401)authFail();
   else if(mapping)rules.failed(error);
   else if(action==='phrases')words.failed(error);
   else say(error,true);
   if(op==='start')release('abort')
  }finally{
   task='';
   if(after){const next=after;after='';send(next)}
   else{schedule(250);locks()}
  }
 }
 save.onclick=()=>{
  if(theme.value&&!idle.checkValidity())return say('空闲时长应为 10 至 3600 之间的整数秒。',true);
  const data={theme:theme.value,idle:idle.checkValidity()?+idle.value:v.idle,follow:+follow.value};
  for(const [k,el] of Object.entries(flags))data[k]=el.getAttribute('aria-checked')==='true';
  send(data)
 };
 powerOn.onclick=()=>send('power-on');
 test.onclick=()=>send('test');
 $('asrLocate').onclick=()=>pluginUI.locateModel();
 function hold(id){
  if(talk.disabled||press!==null||task)return;
  press=id;talk.classList.add('held');talk.textContent='说完松开';send('start')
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
   if(awaiting||$('asrBox').hidden){
    if(awaiting){rules.clear();dirty=false}
    words.clear();v=null;selfWait=null;phrase.value='';serial++;revision=-1
   }
  }else locks()
 }
 const observer=new MutationObserver(visibility);
 for(const el of [body,$('plugins'),$('asrBox'),$('home')])observer.observe(el,{attributes:true,attributeFilter:['hidden']});
 document.addEventListener('visibilitychange',visibility);
 return {locks}
})();
