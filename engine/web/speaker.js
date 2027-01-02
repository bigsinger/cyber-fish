// 仅在扬声器扩展版打包。原生 MP3 保留音频帧，其他音频在浏览器内转码。
const speaker=(()=>{
 const panel=$('soundBox'),restore=$('soundRestore'),status=$('uploadState');
 const volume=$('soundVolume'),percent=$('soundPercent'),file=$('soundFile'),mode=$('mp3Mode');
 const hours=$('alarmHour'),mins=$('alarmMinute'),seconds=$('alarmSeconds');
 const switches=[['soundEnable','enabled',0],['soundTimer','timer',1],['soundLink','linked',8]];
 const pad=i=>String(i).padStart(2,'0'),size=b=>b>=1048576?(b/1048576).toFixed(2)+' MiB':(b/1024).toFixed(1)+' KiB';
 let sliding=false,tracks=[],key='',converting=false;
 async function set(op,value){
  if(!S?.sound||!online||busy)return;
  const ok=await command('sound',op,value);
  if(!ok&&S?.sound)paint(S.sound);
  return ok
 }
 for(const [id,field,op] of switches)$(id).onclick=()=>set(op,+!S.sound[field]);
 $('soundMode').onchange=e=>set(5,+e.target.value);
 $('soundPrev').onclick=()=>set(17,0);
 $('soundNext').onclick=()=>set(17,1);
 $('soundPlay').onclick=()=>{
  const a=S.sound;
  if(a.alarm?.ringing||a.timer||a.running||a.playing>=0)set(7,0);
  else set(16,+!a.running)
 };
 function showVolume(value){
  const text=value?value+'%':'0% · 静音';
  volume.setAttribute('aria-valuetext',text);
  percent.textContent=text
 }
 volume.oninput=()=>{sliding=true;showVolume(+volume.value)};
 volume.onchange=()=>{sliding=false;set(3,+volume.value)};
 volume.onpointercancel=()=>{sliding=false;paint(S?.sound)};
 for(let i=0;i<60;i++){
  if(i<24)hours.add(new Option(pad(i),i));
  mins.add(new Option(pad(i),i))
 }
 const alarmList=$('alarmList'),editor=$('alarmEditor'),repeat=$('alarmRepeat'),enable=$('alarmEnable');
 const alarmName=$('alarmName');
 const alarmTime=m=>pad(Math.floor(m/60))+':'+pad(m%60);
 const labels=['只一次','法定工作日','每天','按星期'],brief=['单次','工作日','每天','按星期'];
 repeat.add(new Option('按星期','3'));
 const week=document.createElement('div'),weekNames=[...'一二三四五六日'];
 week.id='alarmWeek';week.hidden=true;week.setAttribute('role','group');week.setAttribute('aria-label','选择重复的星期');
 $('alarmRule').before(week);
 function weekdays(){return [...week.children].reduce((n,b,i)=>b.getAttribute('aria-pressed')==='true'?n|(1<<i):n,0)}
 function describe(days){
  return days===127?'周一至周日':days===31?'周一至周五':days===96?'周末':'周'+weekNames.filter((_,i)=>days&(1<<i)).join('、')
 }
 weekNames.forEach((name,i)=>{
  const b=document.createElement('button');b.type='button';b.textContent=name;b.setAttribute('aria-label','星期'+name);
  b.onclick=()=>{b.setAttribute('aria-pressed',String(!(weekdays()&(1<<i))));rule();alarmLocks(S.sound)};
  week.append(b)
 });
 const addAlarm=$('alarmAdd'),duration=$('alarmDuration');
 let draft=null,alarmKey='';
 // 闹钟命令以 34 表示仅屏幕提示。资源选择器内部统一用 -1 表示没有引用。
 const silent=34;
 const alarmStatus=a=>a.alarms?.some(e=>e.id===a.alarm.active&&e.clip===silent&&!e.radio&&!e.tts)?'屏幕提醒中':
  a.volume===0?'闹钟静音中':'闹钟响铃中';
 const refreshAlarm=()=>alarmLocks(S.sound);
 const picker=soundPicker({items:{alarm:$('alarmSound')},libraryId:'alarmLibrary',changed:refreshAlarm,locks:refreshAlarm});
 function rule(){
  const r=S.sound.alarm;
  week.hidden=repeat.value!=='3';
  $('alarmRule').textContent=[
   '只在下一个设定时刻提醒一轮。首次提醒后开关自动关闭。',
   '按本年调休表执行，假日跳过，补班日提醒。导入表优先于 '+r.firstYear+'～'+r.lastYear+' 年内置日历。',
   '包括周末和节假日，每天都响。',
   weekdays()?'每'+describe(weekdays())+'提醒，不受节假日和调休影响。':'点选一个或多个星期。不受节假日和调休影响。'
  ][repeat.value]
 }
 function alarmLocks(a){
  if(draft){
   picker.sync(key);
   duration.textContent=picker.radios.alarm||picker.voiced()?'备用铃声时长':'提醒时长';
   resourceUI.lockAuditions(busy||!online,$('alarmSound'))
  }
  const stale=draft&&draft.rev!==a.alarm.rev;
  const warning=stale?'闹钟已在其他页面更改或到点，请取消后重新编辑。':
   draft&&repeat.value==='3'&&!weekdays()?'请至少选择一个星期。':
   draft&&picker.speechError()?picker.speechError():draft&&picker.missing('alarm')?'铃声已变化，请更换或移除后再保存。':'';
  $('alarmWarn').hidden=!warning;$('alarmWarn').textContent=warning;
  $('alarmSave').disabled=!!warning;$('alarmDelete').disabled=!!stale;
  addAlarm.disabled=!draft?.fresh&&a.alarms.length>=a.alarm.limit;
  // 避免列表开关写入新版本、使正在编辑的草稿失效。停止响铃始终可用。
  for(const el of alarmList.querySelectorAll('.alarmItem .wSwitch')){
   el.disabled=!!draft||busy||!online;
   el.title=draft?'请先保存或取消当前编辑':''
  }
 }
 function draftValue(){
  return JSON.stringify([alarmName.value,hours.value,mins.value,repeat.value,seconds.value,
   enable.getAttribute('aria-checked'),picker.refs.alarm,picker.radios.alarm,weekdays(),picker.speech.alarm])
 }
 function discard(){
  return !draft||draft.initial===draftValue()||confirm('闹钟还有未保存的修改。放弃这些修改？')
 }
 function itemFor(id){return alarmList.querySelector('.alarmItem[data-id="'+id+'"]')}
 function showEditor(a){
  const add=!!draft?.fresh,full=a.alarms.length>=a.alarm.limit;
  const selected=draft&&!add?itemFor(draft.id):null;
  addAlarm.textContent=add?'收起':full?'已满 '+a.alarm.limit+' 条':'＋ 添加闹钟';
  addAlarm.setAttribute('aria-expanded',String(add));
  for(const row of alarmList.querySelectorAll('.alarmItem')){
   const on=row===selected,edit=row.querySelector('.alarmEdit');
   row.classList.toggle('editing',on);edit.textContent=on?'收起':'编辑';
   edit.setAttribute('aria-expanded',String(on));
   edit.setAttribute('aria-label',(on?'收起 ':'编辑 ')+edit.title)
  }
 }
 function editAlarm(entry){
  if(busy||!online)return;
  const a=S.sound;
  const same=draft&&(entry?!draft.fresh&&draft.id===entry.id:draft.fresh);
  if(!discard())return;
  if(same){closeAlarm();return}
  let id=0;
  while(a.alarms.some(r=>r.id===id))id++;
  if(!entry&&id>=a.alarm.limit)return;
  const e=entry||{id,minute:420,repeat:1,enabled:1,seconds:30,clip:tracks.includes(10)?10:tracks[0]??silent};
  const anchor=entry?itemFor(e.id):addAlarm;
  const before=anchor.getBoundingClientRect().top;
  draft={id:e.id,rev:a.alarm.rev,fresh:!entry};
  alarmName.value=e.name||'';
  $('alarmTitle').textContent=entry?'编辑 '+alarmTime(e.minute):'添加闹钟';
  $('alarmDelete').hidden=!entry;
  hours.value=Math.floor(e.minute/60);mins.value=e.minute%60;repeat.value=e.repeat;
  [...week.children].forEach((b,i)=>b.setAttribute('aria-pressed',String(!!((e.week||0)&(1<<i)))));
  enable.setAttribute('aria-checked',String(!!e.enabled));
  seconds.value=e.seconds;picker.reset({alarm:e.clip===silent?-1:e.clip},-1,{alarm:e.radio||0},e.tts?{alarm:e.tts}:{});
  draft.initial=draftValue();
  if(entry)anchor.after(editor);else alarmList.prepend(editor);
  editor.hidden=false;showEditor(a);rule();alarmLocks(a);
  // 从下面一条切到上面一条时，只补偿前一编辑器移走产生的偏移。
  let pane=alarmList.parentElement;
  while(pane&&pane!==document.body&&!(pane.scrollHeight>pane.clientHeight&&/auto|scroll/.test(getComputedStyle(pane).overflowY)))pane=pane.parentElement;
  if(!pane||pane===document.body)pane=document.scrollingElement;
  if(pane)pane.scrollTop+=anchor.getBoundingClientRect().top-before;
  hours.focus({preventScroll:true})
 }
 function closeAlarm(){
  const id=draft?.id;
  picker.close();draft=null;editor.hidden=true;alarmList.after(editor);
  if(S?.sound){paintAlarms(S.sound);showEditor(S.sound)}
  if(id!=null){
   const target=itemFor(id)?.querySelector('.alarmEdit')||addAlarm;
   target.focus({preventScroll:true});target.scrollIntoView({block:'nearest'})
  }
 }
 function cancelAlarm(){if(!busy&&discard())closeAlarm()}
 editor.addEventListener('keydown',e=>{
  if(e.key==='Escape'&&!e.defaultPrevented&&!e.isComposing){e.preventDefault();cancelAlarm()}
 });
 async function writeAlarm(id,rev,entry){
  if(!online||busy)return;
  const args=entry?[entry.minute,entry.repeat,entry.seconds,entry.clip,+entry.enabled]:['del'];
  if(entry){
   args.push('name='+(entry.name||''));
   // 只传稳定引用，新增普通闹钟仍兼容原协议。清空旧电台必须显式提交零。
   if(entry.radio||S.sound.alarms.some(e=>e.id===id&&e.radio!=null))args.push('radio='+(entry.radio||0))
  }
  if(entry?.repeat===3)args.push('week='+entry.week);
  if(entry&&(entry.tts||S.sound.alarms.some(e=>e.id===id&&e.tts)))args.push('tts='+(entry.tts||''));
  if(await command('alarm',id,rev,...args))closeAlarm();
  else if(S?.sound){alarmKey='';paintAlarms(S.sound)}
 }
 function paintAlarms(a){
  const r=a.alarm,entries=a.alarms;
  const key=JSON.stringify([entries,r.active,r.rev,a.names]);
  if(key!==alarmKey){
   alarmKey=key;
   // 保留编辑器本身。刷新待重响倒计时、铃声列表时不重置输入框或光标。
   for(const old of alarmList.querySelectorAll('.alarmItem'))old.remove();
   let above=draft&&!draft.fresh&&entries.some(e=>e.id===draft.id);
   entries.forEach(e=>{
    const row=document.createElement('div'),edit=document.createElement('button'),sw=document.createElement('button');
    const time=document.createElement('b'),name=document.createElement('span'),text=document.createElement('span');
    const active=r.ringing&&r.active===e.id,pending=!active&&e.played>0;
    row.className='row alarmItem'+(active?' active':e.enabled||pending?'':' off')+(e.name?' named':'');
    row.dataset.id=e.id;
    edit.type=sw.type='button';edit.className='alarmEdit';sw.className='wSwitch';
    const stamp=alarmTime(e.minute);
    time.textContent=stamp;name.className='alarmName';name.textContent=e.name||'';
    const status=active?'第 '+(e.played||1)+' 次提醒':pending?(e.retryMinutes?'约 '+e.retryMinutes+' 分钟后再提醒':'排队中'):'';
    const when=e.week?describe(e.week):labels[e.repeat];
    const detail=e.tts?'语音播报 · '+e.tts:e.radio?'网络电台 · 持续播放':(e.clip===silent?'仅屏幕提示':a.names[e.clip]||'请选择铃声')+' · '+e.seconds+' 秒';
    const kind=e.tts?'语音':e.radio?'电台':e.clip===silent?'屏幕':'铃声';
    text.className='alarmSummary';
    text.textContent=active?'提醒中':e.week?when:e.name?brief[e.repeat]+' · '+kind:when+' · '+(e.tts?'语音播报':e.radio?'网络电台':e.clip===silent?'仅屏幕提示':a.names[e.clip]||'铃声');
    row.title=edit.title=[stamp,when,e.name,status,detail].filter(Boolean).join(' · ');
    edit.setAttribute('aria-controls','alarmEditor');
    edit.onclick=()=>editAlarm(e);
    sw.setAttribute('role','switch');sw.setAttribute('aria-label',stamp+' '+(e.name||'')+' '+when+'闹钟');
    sw.setAttribute('aria-checked',String(!!e.enabled));
    sw.onclick=()=>{if(!draft)writeAlarm(e.id,r.rev,{...e,enabled:+!e.enabled})};
    row.append(time);
    if(e.name)row.append(name);
    if(pending){
     const cancel=document.createElement('button');
     cancel.type='button';cancel.className='alarmDismiss';
     cancel.textContent=e.retryMinutes?e.retryMinutes+' 分后 ×':'取消重响';
     cancel.title='取消重响 · '+status+' · 第 '+(e.played+1)+' 次';
     cancel.setAttribute('aria-label','取消 '+stamp+' 闹钟后续提醒，'+cancel.title);
     cancel.onclick=()=>command('alarm',e.id,r.rev,'dismiss');
     row.append(cancel)
    }else row.append(text);
    row.append(edit,sw);
    if(above)editor.before(row);else alarmList.append(row);
    if(above&&e.id===draft.id)above=false
   });
   showEditor(a)
  }
  $('alarmStop').hidden=!r.ringing;
  const count=entries.filter(e=>e.enabled).length,pending=entries.filter(e=>e.played>0).length;
  $('alarmState').textContent=r.ringing?alarmStatus(a):pending?pending+' 条待提醒':!entries.length?'未设置':!r.synced&&count?'等待校时':count+' / '+entries.length+' 已开启';
  const info=[];
  if(a.volume===0)info.push('全局音量为 0%，闹钟静音。');
  if(!tracks.length)info.push('暂无本地铃声，可选电台、设屏幕提醒或在「资源 → 语音声效」添加音频。');
  if(!r.synced)info.push('等待校时，请保持控制台打开或连接家庭网络。');
  if(r.synced&&(r.year<r.firstYear||r.year>r.lastYear)&&!(typeof calendarUI!=='undefined'&&calendarUI.covered(r.year)))info.push('当前年份未使用内置日历。未导入调休表时按周一至周五执行。');
  if(S?.quiet?.blockAlarm)info.push('本段免打扰已暂停闹钟，结束后不补提醒。');
  info.push('铃声、语音或屏幕提示结束后，未手动停止时每隔 10 分钟再提醒，共 3 次。按机身键或点「停止」可结束本轮。');
  info.push('最多 '+r.limit+' 条，独立于声效开关。音量在「全局」调整。');
  $('alarmHint').textContent=info.join('');
  if(!busy&&online)alarmLocks(a)
 }
 $('alarmAdd').onclick=()=>editAlarm();
 $('alarmCancel').onclick=cancelAlarm;
 enable.onclick=()=>enable.setAttribute('aria-checked',String(enable.getAttribute('aria-checked')!=='true'));
 repeat.onchange=()=>{rule();alarmLocks(S.sound)};
 $('alarmSave').onclick=()=>{
  if(!draft||picker.missing('alarm')||draft.rev!==S.sound.alarm.rev)return;
  if(!seconds.validity.valid){message(duration.textContent+'请输入 1 到 300 的整数。');seconds.focus();return}
  if((repeat.value==='3'&&!weekdays())||picker.speechError()){alarmLocks(S.sound);return}
  const name=alarmName.value.trim();
  if([...name].length>8||/[\u0000-\u001f\u007f-\u009f]|[\ud800-\udfff]/u.test(name)){
   message('备注名请使用 8 个字以内的可显示文字。');alarmName.focus();return
  }
  writeAlarm(draft.id,draft.rev,{name,minute:60*+hours.value+ +mins.value,repeat:+repeat.value,week:weekdays(),tts:picker.values().alarm,
   seconds:+seconds.value,clip:picker.refs.alarm<0?silent:picker.refs.alarm,radio:picker.radios.alarm,enabled:enable.getAttribute('aria-checked')==='true'})
 };
 $('alarmDelete').onclick=()=>{
  if(!draft||draft.fresh||draft.rev!==S.sound.alarm.rev)return;
  const e=S.sound.alarms.find(x=>x.id===draft.id);
  if(e&&confirm('删除「'+[alarmTime(e.minute),e.name].filter(Boolean).join(' ')+'」闹钟？已保存的电台和音效会保留。'))writeAlarm(draft.id,draft.rev,null)
 };
 $('alarmStop').onclick=()=>set(7,0);
 $('powerEnable').onclick=()=>set(11,+!S.sound.power.enabled);
 function catalog(a){
  const stock=$('clipInventory');
  restore.lastElementChild.replaceChildren();stock.replaceChildren();
  tracks=[];
  let total=0;
  for(const [g,ids] of globalAudio.grouped(a,true).entries()){
   let inventory;
   for(const i of ids){
    const name=a.names[i];
    const custom=i>=11&&i<31,btn=document.createElement('button');
    btn.type='button';
    if(resourceUI.hiddenSound(a,i)){
     btn.textContent='恢复 · '+name;
     btn.onclick=()=>set(10,i);
     restore.lastElementChild.append(btn);
     continue
    }
    if(!inventory)inventory=resourceUI.category(stock,globalAudio.labels()[g]);
    tracks.push(i);
    const text=document.createElement('span');
    text.textContent=name;
    if(a.bytes?.[i]){
     const info=document.createElement('small');
     info.textContent=(a.mp3&(1<<i)&&custom?'原生 MP3 · ':custom?'已转码 · ':'')+size(a.bytes[i]);text.append(info)
    }
    btn.className='remove';btn.textContent=custom?'删除':'移除';btn.setAttribute('aria-label',btn.textContent+name);
    btn.onclick=async()=>{
     const a=S.sound;
     if((a.alarms??[a.alarm]).some(r=>r?.clip===i)){message('有闹钟使用这条铃声，请先更换或移除对应闹钟的铃声。');return}
     const question=custom?'从盒子永久删除「'+name+'」并释放空间？所有玩法中的对应引用将同时取消。':'从全局资源移除「'+name+'」？所有玩法将解除引用，可在下方恢复原件。';
     if(!confirm(question+'关联的日期提醒将改为仅屏幕提示。'))return;
     status.textContent='';
     const key=classUI.soundKey(i);
     if(await set(9,i)&&custom){
      status.textContent='已删除「'+name+'」，剩余可用 '+size(S.sound.free)+'。';
      try{await classUI.move(1,key,'')}catch(e){status.textContent+=e.message}
     }
    };
    const entry=document.createElement('div');
    entry.className='inventoryItem';entry.append(text,resourceUI.audition(i,name),btn);inventory.append(entry);total++
   }
  }
  $('clipTotal').textContent=total+' 条';
  resourceUI.totals(stock);
  restore.hidden=!restore.lastElementChild.childElementCount
 }
 function paint(a){
  $('clipLibrary').hidden=$('volumeBox').hidden=panel.hidden=!a;
  const b=a?.power,r=a?.alarm;
  $('powerRow').hidden=!b;$('alarmBox').hidden=!r;
  if(!a)return;
  const names=globalAudio.key(a);
  if(names!==key){key=names;catalog(a)}
  if(b){
   $('powerEnable').setAttribute('aria-checked',String(!!b.enabled));
   $('powerState').textContent=b.percent>=0?'约 '+b.percent+'%':b.enabled?'暂不可测':'已关闭'
  }
  if(r&&a.alarms)paintAlarms(a);
  else $('alarmBox').hidden=true;

  for(const [id,field] of switches)$(id).setAttribute('aria-checked',String(!!a[field]));
  $('soundState').textContent=r?.ringing?alarmStatus(a):a.volume===0?'全局静音':!a.enabled?'已关闭':S?.quiet?.mute?'免打扰静音':a.error?'扬声器异常':a.playing>=0?'播放中':a.timer||a.running?'轮播中':'已开启';
  if(!sliding){volume.value=a.volume;showVolume(a.volume)}

  $('soundMode').value=+a.shuffle;
  $('soundOrder').innerHTML=orderIcon(!!a.shuffle);
  $('soundMode').title=a.shuffle?'每轮打乱播放顺序':'按歌单顺序循环';
  const stop=!!(a.running||a.timer||a.playing>=0||r?.ringing),button=$('soundPlay');
  button.title=r?.ringing?'停止闹钟':stop?'停止播放声效':'开始轮播声效';
  button.setAttribute('aria-label',button.title);
  button.innerHTML=transportIcon(stop);
  const custom=a.names.slice(11,31).filter(Boolean).length;
  $('soundFree').textContent=!a.total?'上传区暂不可用':custom+' / 20 条 · 可用 '+size(a.free)+' / '+size(a.total);
  const wait=Math.max(0,a.wait||0);
  const next=(wait>=60?Math.floor(wait/60)+' 分 ':'')+(wait%60)+' 秒';
  const name=a.names[a.playing]||(a.playing===34?S.game.localAudio:'');
  $('soundHint').textContent=r?.ringing?alarmStatus(a)+'，点停止键可结束本轮提醒。':
   a.volume===0?'全局静音，可在「全局」调整音量。':
   S?.quiet?.mute?'免打扰时段已静音。':
   a.error?'扬声器未就绪，请检查连接。':
   !a.enabled?'开启语音声效后可播放。':
   a.playing>=0?'正在播放 · '+name:
   !resourceUI.playingSound(a)?'':a.timer||a.running?(wait?'约 '+next+' 后播放下一条。':'轮播中'):'自动事件不会触发音效。'
 }
 function locks(){
  const a=S?.sound,off=!online||busy||!a;
  all('#alarmBox input,#alarmBox select,#alarmBox button,#powerRow button,#soundBox input,#soundBox button,#soundBox select,#clipLibrary input,#clipLibrary select,#clipLibrary button').forEach(el=>el.disabled=off);
  volume.disabled=off;
  if(off)return;
  if(a.alarms)alarmLocks(a);
  mode.disabled=converting;
  $('soundFile').disabled=converting;
  $('soundUpload').disabled=converting||!a.total||a.free<256||a.names.slice(11,31).filter(Boolean).length>=20;
  const ready=resourceUI.playingSound(a),ring=!!a.alarm?.ringing;
  $('soundTimer').disabled=!a.enabled||(!ready&&!a.timer);
  const skip=!a.enabled||S?.quiet?.mute||ring||!ready;
  $('soundPrev').disabled=$('soundNext').disabled=skip;
  $('soundPlay').disabled=skip&&!ring&&!a.running&&!a.timer&&a.playing<0
 }
 // 两条上传路径都用 64 字节的 UTF-8 名称头，按字符边界截断。
 function packet(f,length){
  const out=new Uint8Array(64+length),enc=new TextEncoder();
  let name='';
  for(const c of f.name.replace(/\.[^.]+$/,'').replace(/[\x00-\x1f\x7f-\x9f]/g,'').trim()){
   if(enc.encode(name+c).length>62)break;
   name+=c
  }
  out.set(enc.encode(name.trim()||'我的音频'));
  return out
 }
 async function nativeMp3(f){
  const bad='MP3 格式不支持或文件不完整，请尝试「兼容转码」。';
  const limit='原生 MP3 去掉标签后限 256～1,920,000 字节，请剪短或尝试「兼容转码」。';
  // 仅读取 ID3v2 头以跳过封面，不将大图载入手机内存。
  let start=0;
  for(let tags=0;;tags++){
   const h=new Uint8Array(await f.slice(start,start+10).arrayBuffer());
   if(h[0]!==73||h[1]!==68||h[2]!==51)break;
   if(tags>=4||h.length!==10||h[3]<2||h[3]>4||(h[6]|h[7]|h[8]|h[9])&128)throw Error(bad);
   start+=10+(h[6]<<21)+(h[7]<<14)+(h[8]<<7)+h[9]+(h[3]===4&&(h[5]&16)?10:0);
   if(start>=f.size)throw Error(bad)
  }
  if(f.size-start>1920000+128||f.size-start<256)throw Error(limit);
  const raw=new Uint8Array(await f.slice(start).arrayBuffer());
  const high=[0,32,40,48,56,64,80,96,112,128,160,192,224,256,320];
  const low=[0,8,16,24,32,40,48,56,64,80,96,112,128,144,160];
  let pos=0,rate=0,samples=0;
  while(pos<raw.length){
   // 只在帧边界识别 128 字节的 ID3v1 尾标，避免截掉有效数据。
   if(raw.length-pos===128&&raw[pos]===84&&raw[pos+1]===65&&raw[pos+2]===71)break;
   const b=raw[pos+1],c=raw[pos+2],ver=b>>3&3;
   if(pos+4>raw.length||raw[pos]!==255||(b&0xe6)!==0xe2||ver===1)throw Error(bad);
   const hz=[44100,48000,32000][c>>2&3]/(ver===3?1:ver===2?2:4);
   const kbps=(ver===3?high:low)[c>>4];
   if(!hz||!kbps||(rate&&hz!==rate))throw Error(bad);
   rate=hz;
   samples+=ver===3?1152:576;
   pos+=Math.floor((ver===3?144000:72000)*kbps/hz)+(c>>1&1);
   if(pos>raw.length)throw Error(bad)
  }
  if(pos<256||pos>1920000)throw Error(limit);
  if(samples<rate/10||samples>rate*120)throw Error('请把音频剪辑到 0.1 至 120 秒。');
  if(pos>S.sound.free)throw Error('音频占用 '+size(pos)+'，可用空间不足。');
  const out=packet(f,pos);
  out.set(raw.subarray(0,pos),64);
  return out
 }
 // 兼容模式由浏览器解码并重采样为 16 kHz 单声道。
 // 某些内嵌浏览器没有 Web Audio。标准单/双声道 PCM16 WAV 仍可直接解码。
 function pcmWav(raw){
  const d=new DataView(raw),n=d.byteLength;
  if(n<44||d.getUint32(0)!==0x52494646||d.getUint32(8)!==0x57415645)return null;
  let rate=0,channels=0,start=0,bytes=0;
  for(let pos=12;pos+8<=n;){
   const id=d.getUint32(pos),len=d.getUint32(pos+4,true);pos+=8;
   if(pos+len>n)return null;
   if(id===0x666d7420){
    if(len<16||d.getUint16(pos,true)!==1||d.getUint16(pos+14,true)!==16)return null;
    channels=d.getUint16(pos+2,true);rate=d.getUint32(pos+4,true)
   }else if(id===0x64617461){start=pos;bytes=len}
   pos+=len+(len&1)
  }
  if(![1,2].includes(channels)||rate<8000||rate>192000||!bytes||bytes%(2*channels))return null;
  const length=Math.round(bytes/(2*channels)*16000/rate);
  if(length<1600||length>1920000)throw Error('请把音频剪辑到 0.1 至 120 秒。');
  const mono=new Float32Array(length);
  for(let i=0;i<length;i++){
   const a=Math.floor(i*rate/16000),b=Math.max(a+1,Math.floor((i+1)*rate/16000));
   let count=0,sum=0;
   for(let k=2*a*channels;k<Math.min(bytes,2*b*channels);k+=2){sum+=d.getInt16(start+k,true);count++}
   mono[i]=sum/(count*32768)
  }
  return {length,sampleRate:16000,numberOfChannels:1,getChannelData:()=>mono}
 }
 async function convertFile(f){
  if(!/\.(mp3|wav)$/i.test(f.name)||!f.size)throw Error('请选择 MP3 或 WAV 文件。');
  if(f.size>12*1048576)throw Error('单个文件不能超过 12 MiB。');
  const C=window.OfflineAudioContext||window.webkitOfflineAudioContext;
  const raw=await f.arrayBuffer();
  if(!C&&!/\.wav$/i.test(f.name))throw Error('浏览器不支持 MP3 解码，请换用新版 Safari、Chrome，或上传 16 位 PCM WAV。');
  const data=C?await new Promise((ok,bad)=>{
   // 老版只触发回调，新版还会返回一个 Promise，解码失败时两条路径都要处理。
   const job=new C(1,1,16000).decodeAudioData(raw,ok,bad);
   if(job)job.catch(bad)
  }).catch(()=>null):pcmWav(raw);
  if(!data||data.sampleRate!==16000)throw Error('无法解码，请使用普通 MP3 或 16 位 PCM WAV。');
  if(data.length<1600||data.length>1920000)throw Error('请把音频剪辑到 0.1 至 120 秒。');
  if(data.length>S.sound.free)throw Error('转换后占用 '+size(data.length)+'，可用空间不足。');
  const channels=Array.from({length:data.numberOfChannels},(_,k)=>data.getChannelData(k));
  const out=packet(f,data.length);
  for(let i=0;i<data.length;i++){
   let sample=0;
   for(let j=0;j<channels.length;j++)sample+=channels[j][i];
   const pcm=Math.round(sample*32768/channels.length),u=Math.min(Math.abs(pcm),32635)+132,e=24-Math.clz32(u);
   out[64+i]=((e<<4)|((u>>(e+3))&15))^(pcm<0?127:255)
  }
  return out
 }
 mode.onchange=()=>{status.textContent='';locks()};
 let destination='';
 function upload(owner=''){
  if(converting||!online||busy||$('soundUpload').disabled)return;
  destination=owner;file.click()
 }
 $('soundUpload').onclick=()=>upload();
 file.onchange=async()=>{
  const f=file.files[0],owner=destination;
  file.value='';destination='';
  if(!f||busy||converting||!online||owner&&!resourceUI.scopeValid(owner))return;
  const info=owner?$('soundUseState'):status;
  converting=true;locks();resourceUI.locks();
  const native=mode.value==='native'&&/\.mp3$/i.test(f.name);
  info.textContent=native?'正在检查 MP3 音频帧…':'正在本地转换音频…';
  try{
   const bytes=await (native?nativeMp3(f):convertFile(f));
   if(!online||busy)throw Error('控制台忙，请稍后重新上传。');
   if(owner&&!resourceUI.scopeValid(owner)){info.textContent='';return}
   info.textContent='正在写入盒子 · '+size(bytes.length-64)+'，请勿断电。';
   const ok=await refresh(bytes,native?'mp3':'sound',owner);
   if(ok){
    info.textContent=owner?'':'已保存，可在「互动 → 语音声效」中导入。';
    if(owner)message('已添加本玩法专用音频。')
   }else if(info.textContent.startsWith('正在'))info.textContent='未收到确认，请刷新列表后重试。'
  }catch(e){info.textContent=e.message||'音频转换失败，请尝试其他文件。'}
  finally{converting=false;locks();resourceUI.locks()}
 };
 return {paint,locks,upload}
})();
