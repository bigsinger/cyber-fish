// 样本只来自当前连接。只在用户打开插件详情时轮询，失联立即撤掉活动指示。
const presenceUI=(()=>{
 const el=id=>$('presence'+id),panel=el('Panel'),gain=Array.from(panel.querySelectorAll('[data-gain]'));
 let shown=false,reading=false,writing=false,waiting=false,epoch=0,timer=0,info=null;
 const active=()=>shown&&online&&!awaiting&&!document.hidden;
 function locks(wait){
  if(typeof wait==='boolean')waiting=wait;
  const lock=!active()||busy||waiting||writing||!info;
  for(const b of gain)b.disabled=lock;
  el('Dot').disabled=lock;
  el('Learn').disabled=lock||info.phase==='offline'||info.phase==='calibrating'
 }
 // 共用面板的读数，不额外请求。旧版无诊断字段时保持原布局。
 const diag=el('Diag'),states={
  offline:['等待联网','需连接家庭 Wi-Fi，直连热点不能提供采样。'],
  unsupported:['不支持 CSI','当前固件没有开启 CSI，仅使用信号强度。'],
  driver:['CSI 未就绪','无线驱动尚未就绪，盒子会自动重试。'],
  waiting:['等待 CSI','还没有收到有效的 CSI 样本。保持家庭 Wi-Fi 连接，等待采样。'],
  sparse:['CSI 样本不足','有效样本不够连续，暂用信号强度。样本稳定后会自动切换。'],
  calibrating:['CSI 校准中','正在建立信道基线，请让盒子和路由器保持静止。'],
  ready:['CSI 就绪','已完成信道校准。采样速率反映数据更新频率，与人体活动强度无关。']
 };
 // 只呈现设备端多帧判定。控制台轮询间隔不参与投票，也不从图表峰值推断活动。
 const motions={
  unknown:['等待采样','等待连续的有效样本，再判断是否有扰动。'],
  quiet:['信号平稳','近期未确认明显扰动。移动盒子或路由器后请重新校准。'],
  brief:['短时波动','可能是短促干扰，尚未确认活动。留意橙条是否连续亮起。'],
  active:['明显扰动','多个样本已达到确认条件。对照橙条观察变化是否持续。'],
  sustained:['持续扰动','近期反复确认到扰动。可对照走动时间，排查风扇等干扰。'],
  decay:['扰动回落','刚才检测到扰动，暂未再次确认。']
 };
 const elapsed=ms=>ms<1000?ms+' 毫秒':ms<60000?(ms/1000).toFixed(1)+' 秒':Math.floor(ms/60000)+' 分钟';
 function diagnostics(v){
  const key=v?.csiStatus,labels=states[key];
  diag.hidden=!Array.isArray(labels);
  if(diag.hidden)return;
  const set=(id,value)=>{const node=el(id);if(node.textContent!==value)node.textContent=value};
  diag.dataset.status=key;
  set('Health',labels[0]);
  if(!diag.open)return;
  const age=v.csiAgeMs;
  const show=Array.isArray(motions[v.motion])&&v.motion!=='unknown'&&['steady','activity'].includes(v.phase)
   &&[v.delta,v.floor90,v.gate].every(n=>Number.isInteger(n)&&n>=0);
  el('Compare').hidden=!show;
  if(show){
   const unit=v.mode==='rssi'?' dB':'';
   set('Delta',v.delta+unit);
   set('Floor',v.floor90+unit);
   set('Gate',v.gate+unit);
   set('Hit',v.hitAgeMs>=0?elapsed(v.hitAgeMs):'近期无确认')
  }
  set('Mode',v.mode==='csi'?'CSI 信道变化':v.mode==='rssi'?'RSSI 信号强度':'暂无信号');
  set('Rate',v.csiHz10>=0?(v.csiHz10/10).toFixed(1)+' Hz':'—');
  set('Progress',v.csiProgress>=0?v.csiProgress+'%':'—');
  set('Age',age>=0?elapsed(age):'暂无样本');
  set('Count',v.csiSamples>=0?String(v.csiSamples):'—');
  set('Reason',labels[1]+(key==='driver'&&v.csiError?' 错误码 '+v.csiError:''))
 }
 diag.ontoggle=()=>{if(diag.open)diagnostics(info)};
 // 固定 60 秒窗口，左旧右新。横坐标来自设备的半秒格，网络刷新不会挤压时间轴。
 const chart=el('Chart'),graph=el('Graph'),cursor=el('Cursor'),heat=el('Heat').children;
 let index=-1,coverage='';
 function inspect(i){
  index=i;
  const k=i<0?119:i,value=info.trend[k],age=(119-k)/2;
  const label=(age?age+' 秒前':'现在')+(value<0?' · 无样本':' · 扰动 '+value+' · 密度 '+info.density[k]+'%');
  graph.setAttribute('aria-valuenow',k);
  graph.setAttribute('aria-valuetext',label);
  cursor.toggleAttribute('hidden',i<0);
  if(i>=0)cursor.setAttribute('transform','translate('+(2*i+1)+' 0)');
  el('Inspect').textContent=i<0?coverage+' · 横向滑动查看':label
 }
 function point(e){
  if(chart.hidden)return;
  const rect=graph.getBoundingClientRect();
  if(!rect.width)return;
  const i=Math.max(0,Math.min(119,Math.floor((e.clientX-rect.left)*120/rect.width)));
  if(i!==index)inspect(i)
 }
 graph.onpointerdown=e=>{graph.setPointerCapture(e.pointerId);point(e)};
 graph.onpointermove=point;
 graph.onpointerleave=e=>{if(!chart.hidden&&e.pointerType==='mouse')inspect(-1)};
 graph.onblur=graph.onpointercancel=()=>{if(!chart.hidden)inspect(-1)};
 graph.onkeydown=e=>{
  const offset={ArrowLeft:-1,ArrowRight:1,ArrowDown:-1,ArrowUp:1,PageDown:-10,PageUp:10}[e.key];
  if(chart.hidden||(!offset&&!['Home','End','Escape'].includes(e.key)))return;
  e.preventDefault();
  inspect(e.key==='Escape'?-1:e.key==='Home'?0:e.key==='End'?119:
   Math.max(0,Math.min(119,(index<0?119:index)+offset)))
 };
 function trend(v){
  const wave=v?.trend,ratio=v?.density;
  const valid=a=>Array.isArray(a)&&a.length===120&&a.every(n=>Number.isInteger(n)&&n>=-1&&n<=100);
  const ready=['activity','steady'].includes(v?.phase);
  const ok=ready&&v.stepMs===500&&valid(wave)&&valid(ratio)&&wave.every((n,i)=>(n<0)===(ratio[i]<0));
  el('Stats').hidden=!ready;
  el('Score').textContent=ready?v.score:'—';
  let line='',area='',peak=0,sum=0,count=0;
  const bars=['','','','',''];
  // 每段独立收口。无样本不补零、不跨空窗连线，单个样本也可见。
  if(ok)for(let i=0;i<120;i++){
   const n=wave[i],d=ratio[i];
   if(n<0)continue;
   const x=i*2,y=100-n;
   if(!i||wave[i-1]<0){line+='M'+x+' '+y;area+='M'+x+' 100V'+y}
   const seg='L'+(x+1)+' '+y;
   line+=seg;area+=seg;
   if(i===119||wave[i+1]<0){line+='h1';area+='h1V100Z'}
   bars[Math.ceil(d/25)]+='M'+x+' 109h2';
   peak=Math.max(peak,n);sum+=d;count++
  }
  chart.hidden=!count;
  el('Line').setAttribute('d',line);el('Area').setAttribute('d',area);
  for(let n=0;n<bars.length;n++)heat[n].setAttribute('d',bars[n]);
  el('Peak').textContent=count?peak:'—';
  // 对有效半秒格等权取平均，避免采样速率不同扭曲时间占比。
  const avg=count?sum/count:0;
  el('Active').textContent=count?(avg&&avg<1?'<1':avg>99&&avg<100?'>99':Math.round(avg))+'%':'—';
  if(count){
   coverage='覆盖 '+count/2+' / 60 秒';
   inspect(index)
  }else{
   index=-1;el('Inspect').textContent='';cursor.setAttribute('hidden','');
   graph.removeAttribute('aria-valuetext')
  }
 }
 function render(v){
  info=v;diagnostics(v);trend(v);
  const state=v?.phase||'offline',off=state==='offline',cal=state==='calibrating',csi=v?.mode==='csi';
  panel.dataset.phase=state;
  const motion=!off&&!cal&&Array.isArray(motions[v.motion])?v.motion:'',label=motions[motion];
  panel.dataset.motion=motion;
  const sparse=v?.csiStatus==='sparse';
  el('Source').textContent=off?'无数据':sparse?'CSI 样本不足':csi?'CSI · 信道变化':'RSSI · 强度参考';
  const word=off?'等待家庭网络':cal?'正在校准':label?label[0]:state==='activity'?'近期有波动':'信号平稳';
  if(el('State').textContent!==word)el('State').textContent=word;
  el('Signal').textContent=off?'尚未采到有效信号':(cal?'':'信号 ')+v.rssi+' dBm'+(cal?' · 进度 '+v.progress+'%':'');
  el('Track').hidden=!cal;
  el('Bar').style.width=(cal?v.progress:0)+'%';
  el('Tip').textContent=off?'请连接家庭 Wi-Fi，仅开启盒子热点时无数据。':
   cal?'将盒子和路由器固定在观察区域两侧，尽量保持安静，校准约需 10 秒。':
   v.rssi<-82?'信号较弱，结果易受干扰。建议靠近路由器后重新校准。':
   sparse?csi?'CSI 采样不足，请等待样本恢复后再判断。':'CSI 采样不足，暂时只看 RSSI 信号强度。样本稳定后自动恢复。':
   csi&&label?label[1]:
   csi?'在盒子和路由器之间走动试试。位置改变后请重新校准，分值仅表示波动强弱。':
   v.csiStatus?'当前仅参考信号强度。展开「信号诊断」查看 CSI 采样情况。':
   'CSI 暂不可用或样本不足，强度变化仅供参考。收到稳定样本后自动切换。';
  if(v){
   el('Dot').setAttribute('aria-checked',String(!!v.dot));
   for(const b of gain){
    const on=Number(b.dataset.gain)===v.gain;b.classList.toggle('sel',on);b.setAttribute('aria-pressed',String(on))
   }
  }
 }
 function schedule(ms){
  clearTimeout(timer);timer=0;
  if(active()&&!reading&&!writing)timer=setTimeout(()=>request(),ms)
 }
 async function request(body){
  if(!active()||writing)return;
  if(!body&&(busy||waiting||reading))return schedule(400);
  if(body&&(busy||waiting||!info))return;
  if(body){writing=true;epoch++;el('Warning').textContent=''}else reading=true;
  const key=epoch;
  clearTimeout(timer);timer=0;locks();
  try{
   const v=await get('/presence',body,undefined,3600);
   if(key===epoch&&active()){render(v);if(!body&&el('Warning').dataset.net==='1')el('Warning').textContent=''}
  }catch(e){
   if(e===401){authFail();return}
   if(key!==epoch||!active())return;
   if(!body){
    render(null);el('State').textContent='连接中断';el('Tip').textContent='恢复连接后自动更新。'
   }
   el('Warning').dataset.net=body?'0':'1';
   el('Warning').textContent=e?.detail||(body?'未收到设置确认，请检查连接。':'暂时无法读取无线信号。')
  }finally{
   if(body)writing=false;else reading=false;
   locks();schedule(key===epoch?(info?950:2500):100)
  }
 }
 function visible(on){
  if(shown===!!on){locks();if(active()&&!timer&&!writing&&!reading)schedule(0);return}
  shown=!!on;epoch++;render(null);el('Warning').textContent='';schedule(0);locks()
 }
 for(const b of gain)b.onclick=()=>{if(info&&info.gain!==Number(b.dataset.gain))request('gain\n'+b.dataset.gain)};
 el('Dot').onclick=()=>{if(info)request('dot\n'+Number(!info.dot))};
 el('Learn').onclick=()=>request('calibrate');
 document.addEventListener('visibilitychange',()=>{epoch++;if(shown&&document.hidden){render(null);locks()}schedule(0)});
 locks();
 return {visible,locks}
})();
