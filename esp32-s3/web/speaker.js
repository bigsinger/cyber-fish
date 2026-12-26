// 只在带扬声器扩展的 S3 中打包。播放与计时都由盒子执行，浏览器仅发送操作。
const speaker=(()=>{
 const panel=$('soundBox'),options=$('soundOptions'),list=$('soundList');
 const minutes=$('soundMinutes'),volume=$('soundVolume'),percent=$('soundPercent');
 const switches=[['soundEnable','enabled',0],['soundTimer','timer',1],['soundLink','linked',8]];
 let sliding=false,tracks=[],key='';
 async function set(op,value){
  if(!S?.sound||!online||busy||(!S.sound.enabled&&op))return;
  if(!await command('sound',op,value)&&S?.sound)paint(S.sound)
 }
 for(const [id,field,op] of switches)$(id).onclick=()=>set(op,+!S.sound[field]);
 $('soundMode').onchange=e=>set(5,+e.target.value);
 volume.oninput=()=>{sliding=true;percent.textContent=volume.value+'%'};
 volume.onchange=()=>{sliding=false;set(3,+volume.value)};
 volume.onpointercancel=()=>{sliding=false;paint(S?.sound)};
 minutes.onkeydown=e=>{if(e.key==='Enter'){e.preventDefault();minutes.blur()}};
 minutes.onchange=()=>{
  if(!minutes.validity.valid){
   minutes.value=S.sound.minutes;message('播放间隔请输入 1 到 1440 的整数。');return
  }
  set(2,+minutes.value)
 };
 function catalog(names){
  list.replaceChildren();
  tracks=names.map((name,i)=>{
   const row=document.createElement('div'),label=document.createElement('label'),check=document.createElement('input'),play=document.createElement('button');
   check.type='checkbox';check.setAttribute('aria-label','定时播放'+name);
   check.onchange=()=>set(4,(S.sound.mask^(1<<i))>>>0);
   label.append(check,name);play.type='button';
   play.onclick=()=>S.sound.playing===i?set(7,0):set(6,i);
   row.append(label,play);list.append(row);
   return {check,play,name}
  })
 }
 function paint(a){
  panel.hidden=!a;
  if(!a)return;
  options.hidden=!a.enabled;
  for(const [id,field] of switches)$(id).setAttribute('aria-checked',String(!!a[field]));
  const status=$('soundState');
  status.textContent=!a.enabled?'已关闭':a.error?'扬声器异常':a.playing>=0?'播放中':a.timer?'定时开启':'已开启';
  if(!a.enabled)return;
  const names=JSON.stringify(a.names);
  if(names!==key){key=names;catalog(a.names)}
  if(!sliding){volume.value=a.volume;percent.textContent=a.volume+'%'}
  if(document.activeElement!==minutes)minutes.value=a.minutes;
  $('soundMode').value=+a.shuffle;
  let count=0;
  tracks.forEach(({check,play,name},i)=>{
   const active=i===a.playing;
   check.checked=!!(a.mask&(1<<i));
   if(check.checked)count++;
   const action=active?'停止':'播放';
   if(play.textContent!==action){play.textContent=action;play.setAttribute('aria-label',action+name);play.classList.toggle('playing',active)}
  });
  $('soundCount').textContent='已选 '+count+' / '+tracks.length;
  const wait=Math.max(0,a.wait||0);
  const next=(wait>=60?Math.floor(wait/60)+' 分 ':'')+(wait%60)+' 秒';
  $('soundHint').textContent=a.error?'扬声器未就绪，请检查连接后重试。':!count?'先勾选声效再开启定时，仍可单独播放。':
   a.timer?'约 '+next+' 后播放下一条。':'勾选要定时播放的声效，点「播放」让盒子立即发声。'
 }
 function locks(){
  const a=S?.sound,off=!online||busy||!a;
  $('soundEnable').disabled=off;
  all('#soundOptions input,#soundOptions button,#soundOptions select').forEach(el=>el.disabled=off||!a.enabled);
  $('soundTimer').disabled=off||!a.enabled||(!a.mask&&!a.timer)
 }
 return {paint,locks}
})();
