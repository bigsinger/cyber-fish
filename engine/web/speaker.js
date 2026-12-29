// 仅在扬声器扩展版打包。原生 MP3 保留音频帧，其他音频在浏览器内转码。
const speaker=(()=>{
 const panel=$('soundBox'),list=$('soundList'),restore=$('soundRestore'),status=$('uploadState');
 const minutes=$('soundMinutes'),volume=$('soundVolume'),percent=$('soundPercent'),file=$('soundFile'),mode=$('mp3Mode');
 const hours=$('alarmHour'),mins=$('alarmMinute'),seconds=$('alarmSeconds'),clip=$('alarmClip');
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
 const available=()=>tracks.reduce((mask,t)=>mask|(1<<t.i),0)>>>0;
 $('soundMode').onchange=e=>set(5,+e.target.value);
 $('soundAll').onclick=()=>set(4,available());
 $('soundNone').onclick=()=>set(4,0);
 $('soundPrev').onclick=()=>set(17,0);
 $('soundNext').onclick=()=>set(17,1);
 $('soundPlay').onclick=()=>{
  const a=S.sound;
  if(a.alarm?.ringing||(!a.running&&a.playing>=0))set(7,0);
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
 minutes.onkeydown=e=>{if(e.key==='Enter'){e.preventDefault();minutes.blur()}};
 minutes.onchange=()=>{
  if(!minutes.validity.valid){minutes.value=S.sound.minutes;message('播放间隔请输入 1 到 1440 的整数。');return}
  set(2,+minutes.value)
 };
 for(let i=0;i<60;i++){
  if(i<24)hours.add(new Option(pad(i),i));
  mins.add(new Option(pad(i),i))
 }
 const alarmList=$('alarmList'),editor=$('alarmEditor'),repeat=$('alarmRepeat'),enable=$('alarmEnable');
 const alarmTime=m=>pad(Math.floor(m/60))+':'+pad(m%60);
 const labels=['只一次','法定工作日','每天'];
 let draft=null,alarmKey='';
 function rule(){
  const r=S.sound.alarm;
  $('alarmRule').textContent=[
   '只在下一个设定时刻提醒一轮。首次响铃后开关自动关闭。',
   '按中国大陆放假与调休安排，跳过假期，补班日响铃。内置 '+r.firstYear+'～'+r.lastYear+' 年日历。',
   '包括周末和节假日，每天都响。'
  ][repeat.value]
 }
 function alarmLocks(a){
  const stale=draft&&draft.rev!==a.alarm.rev;
  const warning=stale?'闹钟已在其他页面更改或到点，请取消后重新编辑。':
   draft&&clip.selectedIndex<0?'该铃声已不可用，请另选铃声。':'';
  $('alarmWarn').hidden=!warning;$('alarmWarn').textContent=warning;
  $('alarmSave').disabled=!!warning;$('alarmDelete').disabled=!!stale;
  $('alarmAdd').disabled=a.alarms.length>=a.alarm.limit||!tracks.length;
 }
 function editAlarm(entry){
  if(busy||!online)return;
  const a=S.sound;
  let id=0;
  while(a.alarms.some(r=>r.id===id))id++;
  if(!entry&&(id>=a.alarm.limit||!tracks.length))return;
  const e=entry||{id,minute:420,repeat:1,enabled:1,seconds:30,clip:tracks.some(t=>t.i===10)?10:tracks[0].i};
  draft={id:e.id,rev:a.alarm.rev};
  $('alarmTitle').textContent=entry?'编辑闹钟':'添加闹钟';
  $('alarmDelete').hidden=!entry;
  hours.value=Math.floor(e.minute/60);mins.value=e.minute%60;repeat.value=e.repeat;
  enable.setAttribute('aria-checked',String(!!e.enabled));
  seconds.value=e.seconds;clip.value=e.clip;
  alarmList.hidden=$('alarmAdd').hidden=true;editor.hidden=false;rule();alarmLocks(a);
  hours.focus()
 }
 function closeAlarm(){
  draft=null;editor.hidden=true;alarmList.hidden=$('alarmAdd').hidden=false;
  if(S?.sound)paintAlarms(S.sound);
 }
 async function writeAlarm(id,rev,entry){
  if(!online||busy)return;
  const args=entry?[entry.minute,entry.repeat,entry.seconds,entry.clip,+entry.enabled]:['del'];
  if(await command('alarm',id,rev,...args))closeAlarm();
  else if(S?.sound){alarmKey='';paintAlarms(S.sound)}
 }
 function paintAlarms(a){
  const r=a.alarm,entries=a.alarms;
  const key=JSON.stringify([entries,r.active,r.rev,a.names]);
  if(key!==alarmKey){
   alarmKey=key;alarmList.replaceChildren();
   entries.forEach(e=>{
    const row=document.createElement('div'),edit=document.createElement('button'),sw=document.createElement('button');
    const line=document.createElement('span'),time=document.createElement('b'),tag=document.createElement('em');
    const text=document.createElement('small'),more=document.createElement('i'),active=r.ringing&&r.active===e.id;
    const pending=!active&&e.played>0;
    row.className='row alarmItem'+(active?' active':e.enabled||pending?'':' off');
    edit.type=sw.type='button';edit.className='alarmEdit';sw.className='wSwitch';
    const stamp=alarmTime(e.minute);
    time.textContent=stamp;tag.textContent=labels[e.repeat];more.textContent='编辑';
    text.textContent=(active?'第 '+(e.played||1)+' 次响铃 · ':'')+e.seconds+' 秒 · '+(a.names[e.clip]||'请选择铃声');
    line.append(time,tag,more);edit.append(line,text);
    edit.onclick=()=>editAlarm(e);
    sw.setAttribute('role','switch');sw.setAttribute('aria-label',stamp+' '+labels[e.repeat]+'闹钟');
    sw.setAttribute('aria-checked',String(!!e.enabled));
    sw.onclick=()=>writeAlarm(e.id,r.rev,{...e,enabled:+!e.enabled});
    row.append(edit,sw);
    if(pending){
     const cancel=document.createElement('button');
     const when=e.retryMinutes?'约 '+e.retryMinutes+' 分钟后':'排队中';
     cancel.type='button';cancel.className='alarmDismiss';
     cancel.textContent=when+' · 第 '+(e.played+1)+' 次 · 取消重响';
     cancel.setAttribute('aria-label','取消 '+stamp+' 闹钟本轮重响');
     cancel.onclick=()=>command('alarm',e.id,r.rev,'dismiss');
     row.style.flexWrap='wrap';
     cancel.style.cssText='flex:1 0 100%;font-size:13px;min-height:38px;margin-bottom:10px;color:var(--glow)';
     row.append(cancel)
    }
    alarmList.append(row)
   })
  }
  $('alarmStop').hidden=!r.ringing;
  const count=entries.filter(e=>e.enabled).length,pending=entries.filter(e=>e.played>0).length;
  $('alarmState').textContent=r.ringing?(a.volume===0?'闹钟静音中':'响铃中'):pending?pending+' 条待重响':!entries.length?'未设置':!r.synced&&count?'等待校时':count+' / '+entries.length+' 已开启';
  $('alarmAdd').textContent=entries.length>=r.limit?'已满 '+r.limit+' 条':'＋ 添加闹钟';
  const info=[];
  if(a.volume===0)info.push('全局音量为 0%，闹钟静音。');
  if(!tracks.length)info.push('请先上传或恢复一条声音。');
  if(!r.synced)info.push('等待校时，请保持控制台打开或连接家庭网络。');
  if(r.synced&&(r.year<r.firstYear||r.year>r.lastYear))info.push('当前年份没有调休数据，法定工作日暂按周一至周五执行。');
  if(S?.quiet?.blockAlarm)info.push('本段免打扰已禁止响铃，结束后不补响。');
  info.push('未停止时每隔 10 分钟重响，含首次共 3 次。按机身键或点「停止」可结束本轮，间隔内可点「取消重响」。');
  info.push('最多 '+r.limit+' 条，独立于声效开关。音量在「全局」调整。');
  $('alarmHint').textContent=info.join('');
  if(!busy&&online)alarmLocks(a)
 }
 $('alarmAdd').onclick=()=>editAlarm();
 $('alarmCancel').onclick=closeAlarm;
 enable.onclick=()=>enable.setAttribute('aria-checked',String(enable.getAttribute('aria-checked')!=='true'));
 repeat.onchange=rule;
 $('alarmSave').onclick=()=>{
  if(!draft||clip.selectedIndex<0)return;
  if(!seconds.validity.valid){message('响铃时长请输入 1 到 300 的整数。');seconds.focus();return}
  writeAlarm(draft.id,draft.rev,{minute:60*+hours.value+ +mins.value,repeat:+repeat.value,
   seconds:+seconds.value,clip:+clip.value,enabled:enable.getAttribute('aria-checked')==='true'})
 };
 $('alarmDelete').onclick=()=>{
  if(draft&&confirm('删除这条闹钟？铃声文件会保留。'))writeAlarm(draft.id,draft.rev,null)
 };
 $('alarmStop').onclick=()=>set(7,0);
 $('powerEnable').onclick=()=>set(11,+!S.sound.power.enabled);
 function catalog(a){
  const chosen=clip.value;
  list.replaceChildren();restore.lastElementChild.replaceChildren();clip.replaceChildren();
  tracks=[];
  const {groups,group}=resourceUI.audio;
  const stock=$('clipInventory');stock.replaceChildren();
  for(let g=0;g<groups.length;g++){
   let playlist,inventory;
   a.names.forEach((name,i)=>{
    if(!name||g!==(group[i]??5))return;
    const custom=i>=11,label=document.createElement('label'),btn=document.createElement('button');
    btn.type='button';
    if(a.hidden&(1<<i)){
     btn.textContent='恢复 · '+name;
     btn.onclick=()=>set(10,i);
     restore.lastElementChild.append(btn);
     return
    }
    if(!playlist){
     playlist=resourceUI.category(list,groups[g]);inventory=resourceUI.category(stock,groups[g])
    }
    clip.add(new Option(name,i));
    const row=document.createElement('div'),check=document.createElement('input'),play=document.createElement('button'),text=document.createElement('span');
    check.type='checkbox';check.setAttribute('aria-label','加入声效歌单'+name);
    check.onchange=()=>set(4,(S.sound.mask^(1<<i))>>>0);
    text.textContent=name;
    if(a.bytes?.[i]){
     const info=document.createElement('small');
     info.textContent=(a.mp3&(1<<i)?'原生 MP3 · ':custom?'已转码 · ':'')+size(a.bytes[i]);text.append(info)
    }
    label.append(check,text);play.type='button';play.className='listen';
    play.onclick=()=>S.sound.playing===i?set(7,0):set(6,i);
    btn.className='remove';btn.textContent=custom?'删除':'移除';btn.setAttribute('aria-label',btn.textContent+name);
    btn.onclick=async()=>{
     const a=S.sound;
     if((a.alarms??[a.alarm]).some(r=>r?.clip===i)){message('有闹钟使用这条铃声，请先更换铃声或删除对应闹钟。');return}
     if(!confirm(custom?'从盒子永久删除「'+name+'」并释放空间？所有玩法中的对应引用将同时取消。':'从列表移除「'+name+'」？预置声音可在下方恢复，不会释放上传空间。'))return;
     status.textContent='';
     if(await set(9,i)&&custom)status.textContent='已删除「'+name+'」，剩余可用 '+size(S.sound.free)+'。'
    };
    const entry=document.createElement('div');
    entry.className='inventoryItem';entry.append(text.cloneNode(true),btn);inventory.append(entry);
    row.className='audioChoice';row.append(label,play);playlist.append(row);
    tracks.push({i,check,play,name})
   })
  }
  $('clipTotal').textContent=tracks.length+' 条';
  resourceUI.totals(stock);
  const scene=document.createElement('section');scene.className='choices sceneAuditions';
  ['草原鸟鸣','铁板滋响','列车掠过'].forEach((name,i)=>{
   const b=document.createElement('button');b.type='button';b.textContent=name;
   b.onclick=()=>S.sound.playing===31+i?set(7,0):set(6,31+i);
   scene.append(b)
  });
  resourceUI.category(list,'互动环境音 · 单独试听').append(scene);
  if(draft)clip.value=chosen;
  restore.hidden=!restore.lastElementChild.childElementCount
 }
 function paint(a){
  $('clipLibrary').hidden=$('volumeBox').hidden=panel.hidden=!a;
  const b=a?.power,r=a?.alarm;
  $('powerRow').hidden=!b;$('alarmBox').hidden=!r;
  if(!a)return;
  const names=JSON.stringify([a.names,a.hidden,a.bytes,a.mp3]);
  if(names!==key){key=names;catalog(a)}
  if(b){
   $('powerEnable').setAttribute('aria-checked',String(!!b.enabled));
   $('powerState').textContent=b.percent>=0?'约 '+b.percent+'%':b.enabled?'暂不可测':'已关闭'
  }
  if(r&&a.alarms)paintAlarms(a);
  else $('alarmBox').hidden=true;
  $('soundOptions').hidden=!a.enabled;
  for(const [id,field] of switches)$(id).setAttribute('aria-checked',String(!!a[field]));
  $('soundState').textContent=a.volume===0?'全局静音':r?.ringing?'闹钟响铃中':!a.enabled?'已关闭':S?.quiet?.mute?'免打扰静音':a.error?'扬声器异常':a.running?'连续播放中':a.playing>=0?'播放中':a.timer?'定时开启':'已开启';
  if(!sliding){volume.value=a.volume;showVolume(a.volume)}
  if(document.activeElement!==minutes)minutes.value=a.minutes;
  $('soundMode').value=+a.shuffle;
  $('soundOrder').innerHTML=orderIcon(!!a.shuffle);
  $('soundMode').title=a.shuffle?'每轮打乱已选曲目':'按歌单顺序循环';
  const stop=!!(a.running||a.playing>=0||r?.ringing),button=$('soundPlay');
  button.title=r?.ringing?'停止闹钟':stop?'停止播放声效':'连续播放已选声效';
  button.setAttribute('aria-label',button.title);
  button.innerHTML=transportIcon(stop);
  let count=0,custom=0;
  tracks.forEach(({i,check,play,name})=>{
   const active=i===a.playing;
   check.checked=!!(a.mask&(1<<i));
   check.parentElement.classList.toggle('sel',check.checked);
   if(check.checked)count++;
   if(i>=11)custom++;
   const action=active?'停止':'播放';
   if(play.textContent!==action){play.textContent=action;play.setAttribute('aria-label',action+name);play.classList.toggle('playing',active)}
  });
  $('soundFree').textContent=!a.total?'上传区暂不可用':custom+' / 20 条 · 可用 '+size(a.free)+' / '+size(a.total);
  resourceUI.totals(list);
  $('soundCount').textContent='已选 '+count+' / '+tracks.length;
  const wait=Math.max(0,a.wait||0);
  const next=(wait>=60?Math.floor(wait/60)+' 分 ':'')+(wait%60)+' 秒';
  const name=a.names[a.playing]||['草原鸟鸣','铁板滋响','列车掠过','玩法包音效'][a.playing-31]||'';
  $('soundHint').textContent=a.volume===0?'全局静音中，可在「全局 → 扬声器音量」调高音量。':
   r?.ringing?'闹钟响铃中，点中间的停止键可关闭本次响铃。':
   S?.quiet?.mute?'免打扰静音中，可在「全局 → 免打扰模式」更改。':
   a.error?'扬声器未就绪，请检查连接后重试。':
   a.running?('连播中 · '+name+(a.timer?'，停止后重新计时。':'')):
   !a.enabled?'可先勾选歌单，开启语音声效后即可播放。':
   a.playing>=0?'单曲播放 · '+name:
   !count?'未选声效，仍可单独播放。':a.timer?'约 '+next+' 后播放下一条。':'中间的播放键连续播放歌单，每行的播放键只听这一条。'
 }
 function locks(){
  const a=S?.sound,off=!online||busy||!a;
  all('#alarmBox input,#alarmBox select,#alarmBox button,#powerRow button,#soundBox input,#soundBox button,#soundBox select,#clipLibrary input,#clipLibrary select,#clipLibrary button').forEach(el=>el.disabled=off);
  volume.disabled=off;
  if(off)return;
  if(a.alarms)alarmLocks(a);
  mode.disabled=converting;
  $('soundFile').disabled=converting;
  $('soundUpload').disabled=converting||!a.total||a.free<(mode.value==='native'?256:1600)||a.names.slice(11).filter(Boolean).length>=20;
  list.querySelectorAll('.sceneAuditions button').forEach(b=>b.disabled=!a.enabled||!!S?.quiet?.mute||!!a.alarm?.ringing);
  $('soundTimer').disabled=!a.enabled||(!a.mask&&!a.timer);
  const mask=available(),ring=!!a.alarm?.ringing;
  $('soundAll').disabled=(a.mask&mask)===mask;
  $('soundNone').disabled=!(a.mask&mask);
  const skip=!a.enabled||S?.quiet?.mute||ring||!(a.mask&mask);
  $('soundPrev').disabled=$('soundNext').disabled=skip;
  $('soundPlay').disabled=skip&&!ring&&!a.running&&a.playing<0;
  for(const {play,i} of tracks)play.disabled=(!a.enabled||S?.quiet?.mute||ring)&&a.playing!==i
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
 $('soundUpload').onclick=()=>file.click();
 file.onchange=async()=>{
  const f=file.files[0];file.value='';
  if(!f||busy||converting||!online)return;
  converting=true;locks();
  const native=mode.value==='native'&&/\.mp3$/i.test(f.name);
  status.textContent=native?'正在检查 MP3 音频帧…':'正在本地转换音频…';
  try{
   const bytes=await (native?nativeMp3(f):convertFile(f));
   if(!online||busy)throw Error('控制台忙，请稍后重新上传。');
   status.textContent='正在写入盒子 · '+size(bytes.length-64)+'，请勿断电。';
   const ok=await refresh(bytes,native?'mp3':'sound');
   if(ok)status.textContent='已保存，可在「互动 → 语音声效」中选择。';
   else if(status.textContent.startsWith('正在'))status.textContent='未收到确认，请刷新列表后再试。'
  }catch(e){status.textContent=e.message||'音频转换失败，请尝试其他文件。'}
  finally{converting=false;locks()}
 };
 return {paint,locks}
})();
