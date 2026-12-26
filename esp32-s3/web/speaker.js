// 仅在扬声器扩展版打包。音频在浏览器中转码，不上传原文件或调用外部服务。
const speaker=(()=>{
 const panel=$('soundBox'),list=$('soundList'),restore=$('soundRestore'),status=$('uploadState');
 const minutes=$('soundMinutes'),volume=$('soundVolume'),percent=$('soundPercent'),file=$('soundFile');
 const hours=$('alarmHour'),mins=$('alarmMinute'),seconds=$('alarmSeconds'),clip=$('alarmClip');
 const switches=[['soundEnable','enabled',0],['soundTimer','timer',1],['soundLink','linked',8]];
 const pad=i=>String(i).padStart(2,'0'),size=b=>b>=1048576?(b/1048576).toFixed(2)+' MiB':(b/1024).toFixed(1)+' KiB';
 let sliding=false,tracks=[],key='',converting=false;
 async function set(op,value){
  if(!S?.sound||!online||busy)return;
  if(!await command('sound',op,value)&&S?.sound)paint(S.sound)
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
 volume.oninput=()=>{sliding=true;percent.textContent=volume.value+'%'};
 volume.onchange=()=>{sliding=false;set(3,+volume.value)};
 volume.onpointercancel=()=>{sliding=false;paint(S?.sound)};
 for(const [el,op,warn,current] of [[minutes,2,'播放间隔请输入 1 到 1440 的整数。',()=>S.sound.minutes],
    [seconds,14,'响铃时长请输入 1 到 300 的整数。',()=>S.sound.alarm.seconds]]){
  el.onkeydown=e=>{if(e.key==='Enter'){e.preventDefault();el.blur()}};
  el.onchange=()=>{
   if(!el.validity.valid){el.value=current();message(warn);return}
   set(op,+el.value)
  }
 }
 for(let i=0;i<60;i++){
  if(i<24)hours.add(new Option(pad(i),i));
  mins.add(new Option(pad(i),i))
 }
 hours.onchange=mins.onchange=()=>set(13,60*+hours.value+ +mins.value);
 clip.onchange=()=>set(15,+clip.value);
 $('alarmEnable').onclick=()=>set(12,+!S.sound.alarm.enabled);
 $('alarmStop').onclick=()=>set(7,0);
 $('powerEnable').onclick=()=>set(11,+!S.sound.power.enabled);
 function catalog(a){
  list.replaceChildren();restore.lastElementChild.replaceChildren();clip.replaceChildren();
  tracks=[];
  const groups=['节日庆典','自然与动物','星空','佛教禅音','代码合成','自定义音频'];
  const group=[0,0,1,1,1,1,2,0,0,3,4];
  for(let g=0;g<groups.length;g++){
   let heading=false;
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
    if(!heading){
     const title=document.createElement('h3');title.textContent=groups[g];list.append(title);
     heading=true
    }
    clip.add(new Option(name,i));
    const row=document.createElement('div'),check=document.createElement('input'),play=document.createElement('button'),text=document.createElement('span');
    check.type='checkbox';check.setAttribute('aria-label','加入声效歌单'+name);
    check.onchange=()=>set(4,(S.sound.mask^(1<<i))>>>0);
    text.textContent=name;
    if(a.bytes?.[i]){
     const info=document.createElement('small');info.textContent=size(a.bytes[i]);text.append(info)
    }
    label.append(check,text);play.type='button';play.className='listen';
    play.onclick=()=>S.sound.playing===i?set(7,0):set(6,i);
    btn.className='remove';btn.textContent=custom?'删除':'移除';btn.setAttribute('aria-label',btn.textContent+name);
    btn.onclick=()=>{
     if(S.sound.alarm?.clip===i){message('这条是当前闹钟铃声，请先换一条铃声。');return}
     if(confirm(custom?'从盒子删除「'+name+'」并释放空间？删除后需重新上传。':'从列表移除「'+name+'」？预置声音可在下方恢复，不会释放上传空间。')){
      status.textContent='';set(9,i)
     }
    };
    row.append(label,play,btn);list.append(row);
    tracks.push({i,check,play,name})
   })
  }
  const title=document.createElement('h3');title.textContent='互动环境音 · 单独试听';list.append(title);
  const scene=document.createElement('section');scene.className='choices sceneAuditions';
  ['草原鸟鸣','铁板滋响','列车掠过'].forEach((name,i)=>{
   const b=document.createElement('button');b.type='button';b.textContent=name;
   b.onclick=()=>S.sound.playing===31+i?set(7,0):set(6,31+i);
   scene.append(b)
  });
  list.append(scene);
  restore.hidden=!restore.lastElementChild.childElementCount
 }
 function paint(a){
  $('volumeBox').hidden=panel.hidden=!a;
  const b=a?.power,r=a?.alarm;
  $('powerRow').hidden=!b;$('alarmBox').hidden=!r;
  if(!a)return;
  const names=JSON.stringify([a.names,a.hidden,a.bytes]);
  if(names!==key){key=names;catalog(a)}
  if(b){
   $('powerEnable').setAttribute('aria-checked',String(!!b.enabled));
   $('powerState').textContent=b.percent>=0?'约 '+b.percent+'%':b.enabled?'暂不可测':'已关闭'
  }
  if(r){
   const h=Math.floor(r.minute/60),m=r.minute%60;
   hours.value=h;mins.value=m;clip.value=r.clip;
   if(document.activeElement!==seconds)seconds.value=r.seconds;
   $('alarmEnable').setAttribute('aria-checked',String(!!r.enabled));
   $('alarmStop').hidden=!r.ringing;
   $('alarmState').textContent=r.ringing?'响铃中':!r.enabled?'已关闭':!r.synced?'等待校时':pad(h)+':'+pad(m);
   $('alarmHint').textContent=(r.enabled&&!r.synced?'还未校时，请保持页面打开。':'')+(S?.quiet?.blockAlarm?'免打扰时段已禁止闹钟响铃。':'闹钟独立于声效总开关，按免打扰时段的规则响铃。')+'在「全局 → 扬声器音量」调节音量，可响 1 到 300 秒。'
  }
  $('soundOptions').hidden=!a.enabled;
  for(const [id,field] of switches)$(id).setAttribute('aria-checked',String(!!a[field]));
  $('soundState').textContent=r?.ringing?'闹钟响铃中':!a.enabled?'已关闭':S?.quiet?.mute?'免打扰静音':a.error?'扬声器异常':a.running?'连续播放中':a.playing>=0?'播放中':a.timer?'定时开启':'已开启';
  if(!sliding){volume.value=a.volume;percent.textContent=a.volume+'%'}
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
   if(check.checked)count++;
   if(i>=11)custom++;
   const action=active?'停止':'播放';
   if(play.textContent!==action){play.textContent=action;play.setAttribute('aria-label',action+name);play.classList.toggle('playing',active)}
  });
  $('soundFree').textContent=!a.total?'上传区暂不可用':custom+' / 20 条 · 可用 '+size(a.free)+' / '+size(a.total);
  $('soundCount').textContent='已选 '+count+' / '+tracks.length;
  const wait=Math.max(0,a.wait||0);
  const next=(wait>=60?Math.floor(wait/60)+' 分 ':'')+(wait%60)+' 秒';
  const name=a.names[a.playing]||['草原鸟鸣','铁板滋响','列车掠过'][a.playing-31]||'';
  $('soundHint').textContent=r?.ringing?'闹钟响铃中，点中间的停止键可关闭本次响铃。':
   S?.quiet?.mute?'免打扰静音中，可在「全局 → 免打扰模式」更改。':
   a.error?'扬声器未就绪，请检查连接后重试。':
   a.running?('连播中 · '+name+(a.timer?'，停止后重新计时。':'')):
   !a.enabled?'可先勾选歌单，开启语音声效后即可播放。':
   a.playing>=0?'单曲播放 · '+name:
   !count?'未选声效，仍可单独播放。':a.timer?'约 '+next+' 后播放下一条。':'中间的播放键连续播放歌单，每行的播放键只听这一条。'
 }
 function locks(){
  const a=S?.sound,off=!online||busy||!a;
  all('#alarmBox input,#alarmBox select,#alarmBox button,#powerRow button,#soundBox input,#soundBox button,#soundBox select').forEach(el=>el.disabled=off);
  volume.disabled=off;
  if(off)return;
  $('soundUpload').disabled=converting||!a.total||a.free<1600||a.names.slice(11).filter(Boolean).length>=20;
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
 // 直接让浏览器按 16 kHz 解码、重采样，避免在 S3 端安装 MP3 解码器。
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
  const out=new Uint8Array(64+data.length),enc=new TextEncoder();
  let name='';
  for(const c of f.name.replace(/\.[^.]+$/,'').replace(/[\x00-\x1f\x7f-\x9f]/g,'').trim()){
   if(enc.encode(name+c).length>62)break;
   name+=c
  }
  out.set(enc.encode(name.trim()||'我的音频'));
  for(let i=0;i<data.length;i++){
   let sample=0;
   for(let j=0;j<channels.length;j++)sample+=channels[j][i];
   const pcm=Math.round(sample*32768/channels.length),u=Math.min(Math.abs(pcm),32635)+132,e=24-Math.clz32(u);
   out[64+i]=((e<<4)|((u>>(e+3))&15))^(pcm<0?127:255)
  }
  return out
 }
 $('soundUpload').onclick=()=>file.click();
 file.onchange=async()=>{
  const f=file.files[0];file.value='';
  if(!f||busy||converting||!online)return;
  converting=true;locks();
  status.textContent='正在本地转换音频…';
  try{
   const bytes=await convertFile(f);
   if(!online||busy)throw Error('控制台忙，请稍后重新上传。');
   status.textContent='正在写入盒子 · '+size(bytes.length-64)+'，请勿断电。';
   const ok=await refresh(bytes,'sound');
   if(ok)status.textContent='已保存到盒子，请在列表末尾的自定义音频中查看。';
   else if(status.textContent.startsWith('正在'))status.textContent='未收到确认，请刷新列表后再试。'
  }catch(e){status.textContent=e.message||'音频转换失败，请尝试其他文件。'}
  finally{converting=false;locks()}
 };
 return {paint,locks}
})();
