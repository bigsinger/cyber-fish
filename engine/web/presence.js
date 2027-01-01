// 样本只来自当前连接。只在用户打开插件详情时轮询，失联立即撤掉活动指示。
const presenceUI=(()=>{
 const el=id=>$('presence'+id),panel=el('Panel'),gain=Array.from(panel.querySelectorAll('[data-gain]'));
 let shown=false,paused=false,reading=false,writing=false,waiting=false,epoch=0,timer=0,info=null;
 const active=()=>shown&&!paused&&online&&!awaiting&&!document.hidden;
 function locks(wait){
  if(typeof wait==='boolean')waiting=wait;
  const lock=!active()||busy||waiting||writing||!info;
  for(const b of gain)b.disabled=lock;
  el('Pause').disabled=writing||!shown||!info;
  for(const b of ranges)b.disabled=paused||!info;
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
  brief:['短时波动','可能是短促干扰，尚未确认活动。留意黄色色带是否连续出现。'],
  active:['明显扰动','多个样本已达到确认条件。对照黄色色带观察变化是否持续。'],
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
 // 两张图共用按设备时间分格的渲染器。平均值和活动标记独立，避免短时活动被均值抵消。
 const plans={
  live:[60,1,['60 秒前','45','30','15','现在']],
  hour:[1200,3,['−60m','−45m','−30m','−15m','现在']],
  day:[1440,60,['−24h','−18h','−12h','−6h','现在']]
 };
 const ranges=Array.from(el('Ranges').querySelectorAll('[data-range]'));
 let range='hour',historyAt=0,historyPending=false;
 const valid=(a,n,min,max)=>Array.isArray(a)&&a.length===n&&a.every(x=>Number.isInteger(x)&&x>=min&&x<=max);
 function series(key,values,marks){
  const [n,step,ticks]=plans[key];
  if(!valid(values,n,-1,100)||!valid(marks,n,0,2))return null;
  let count=0,peak=0,hits=0;
  for(let i=0;i<n;i++)if(values[i]>=0){
   count++;peak=Math.max(peak,values[i]);if(marks[i]===2)hits++
  }
  return {n,step,ticks,values,marks,count,peak,hits}
 }
 const ageText=t=>t===0?'现在':t<60?t+' 秒前':t<3600?Math.floor(t/60)+' 分'+(t%60?' '+t%60+' 秒':'钟')+'前':
  Math.floor(t/3600)+' 小时'+(t%3600?' '+Math.floor(t%3600/60)+' 分':'')+'前';
 function plot(prefix){
  const graph=el(prefix+'Graph'),chart=el(prefix+'Chart'),meta=el(prefix+'Inspect'),axis=el(prefix+'Axis');
  const ctx=graph.getContext('2d');
  let data=null,index=-1,base='';
  function draw(){
   if(!data||chart.hidden||!graph.clientWidth)return;
   const w=graph.clientWidth,h=graph.clientHeight,dpr=Math.min(3,window.devicePixelRatio||1);
   const W=Math.round(w*dpr),H=Math.round(h*dpr);
   if(graph.width!==W||graph.height!==H){graph.width=W;graph.height=H}
   ctx.setTransform(W/w,0,0,H/h,0,0);ctx.clearRect(0,0,w,h);
   const {values,marks,n}=data,dx=w/n,x=i=>(i+.5)*dx,y=v=>h-3-v*(h-6)/100;
   // 每列只涂一次状态色，多个时间段压缩到同一列时优先显示已确认的活动。
   const cols=new Uint8Array(w);
   for(let i=0;i<n;i++)if(values[i]>=0&&marks[i])
    for(let j=Math.floor(i*dx),end=Math.max(j+1,Math.floor((i+1)*dx));j<end;j++)cols[j]=Math.max(cols[j],marks[i]);
   for(let i=0;i<w;){
    let j=i+1;while(j<w&&cols[j]===cols[i])j++;
    if(cols[i]){
     ctx.fillStyle=cols[i]===2?'#ffba481f':'#54e19818';ctx.fillRect(i,0,j-i,h);
     ctx.fillStyle=cols[i]===2?'#f9bd59':'#52c990';ctx.fillRect(i,h-2,j-i,2)
    }
    i=j
   }
   ctx.strokeStyle='#2d505f';ctx.lineWidth=.65;ctx.beginPath();
   for(let i=0;i<=4;i++){ctx.moveTo(0,y(i*25));ctx.lineTo(w,y(i*25));ctx.moveTo(i*w/4,0);ctx.lineTo(i*w/4,h)}
   ctx.stroke();
   const fill=ctx.createLinearGradient(0,0,0,h);
   fill.addColorStop(0,'#43d8e26b');fill.addColorStop(1,'#43d8e20d');
   ctx.lineJoin='round';ctx.strokeStyle='#59e6ec';ctx.lineWidth=n===60?1.8:1.2;
   for(let i=0;i<n;){
    if(values[i]<0){i++;continue}
    const start=i;
    ctx.beginPath();ctx.moveTo(x(i),y(values[i]));
    while(++i<n&&values[i]>=0)ctx.lineTo(x(i),y(values[i]));
    if(i===start+1){ctx.fillStyle='#59e6ec';ctx.arc(x(start),y(values[start]),2,0,Math.PI*2);ctx.fill()}
    else{
     ctx.stroke();ctx.lineTo(x(i-1),h-3);ctx.lineTo(x(start),h-3);
     ctx.closePath();ctx.fillStyle=fill;ctx.fill()
    }
   }
   if(index>=0){
    const at=x(index);ctx.strokeStyle='#fff';ctx.lineWidth=1;ctx.setLineDash([3,2]);ctx.beginPath();
    ctx.moveTo(at,0);ctx.lineTo(at,h);ctx.stroke();ctx.setLineDash([]);
    if(values[index]>=0){ctx.fillStyle='#fff';ctx.beginPath();ctx.arc(at,y(values[index]),3,0,Math.PI*2);ctx.fill()}
   }
  }
  function inspect(i){
   if(!data)return;
   index=i;
   const {values,marks,n,step}=data,k=i<0?n-1:i;
   const v=values[k],flag=['平稳','短时波动','确认活动'][marks[k]];
   const label=ageText((n-1-k)*step)+(v<0?' · 无样本':' · '+(prefix||info?.seconds?'均值 ':'峰值 ')+v+' · '+flag);
   graph.setAttribute('aria-valuenow',k);
   graph.setAttribute('aria-valuetext',label);
   meta.textContent=i<0?base:label;
   draw()
  }
  function point(e){
   if(!data)return;
   const rect=graph.getBoundingClientRect();
   if(!rect.width)return;
   const x=Math.max(0,Math.min(rect.width-.001,e.clientX-rect.left));
   let i=Math.floor(x*data.n/rect.width);
   // 密集历史中一个像素可能涵盖多段。触摸选择同列最高活动，键盘仍可逐格检查。
   if(data.n>rect.width){
    const at=Math.floor(x),lo=Math.min(data.n-1,Math.ceil(at*data.n/rect.width)),hi=Math.min(data.n,Math.ceil((at+1)*data.n/rect.width));
    i=lo;
    for(let j=lo+1;j<hi;j++)if(data.marks[j]>data.marks[i]||
     (data.marks[j]===data.marks[i]&&data.values[j]>data.values[i]))i=j
   }
   if(i!==index)inspect(i)
  }
  graph.onpointerdown=e=>{graph.setPointerCapture(e.pointerId);point(e)};
  graph.onpointermove=point;
  graph.onpointerleave=e=>{if(e.pointerType==='mouse')inspect(-1)};
  graph.onblur=graph.onpointercancel=()=>inspect(-1);
  graph.onkeydown=e=>{
   const offset={ArrowLeft:-1,ArrowRight:1,ArrowDown:-1,ArrowUp:1,PageDown:-10,PageUp:10}[e.key];
   if(!data||(!offset&&!['Home','End','Escape'].includes(e.key)))return;
   e.preventDefault();
   const last=data.n-1;
   inspect(e.key==='Escape'?-1:e.key==='Home'?0:e.key==='End'?last:
    Math.max(0,Math.min(last,(index<0?last:index)+offset)))
  };
  if(window.ResizeObserver)new ResizeObserver(draw).observe(graph);
  window.addEventListener('resize',draw);
  return d=>{
   if(!d||d.n!==data?.n){
    index=-1;
    if(d){
     graph.setAttribute('aria-valuemax',d.n-1);
     axis.replaceChildren(...d.ticks.map(label=>{const b=document.createElement('span');b.textContent=label;return b}))
    }
   }
   data=d;chart.hidden=!d;
   if(!d){
    graph.removeAttribute('aria-valuetext');meta.textContent='';if(graph.width!==1)graph.width=1;return
   }
   base=prefix?(d.step===3?'每 3 秒':'每 1 分钟')+' · '+d.count+' 段有效 · 活动 '+d.hits+' 段':
    '覆盖 '+d.count+' / 60 秒 · 横向滑动查看';
   inspect(index)
  }
 }
 const livePlot=plot(''),pastPlot=plot('Past');
 function hideHistory(note){
  pastPlot(null);el('PastNote').hidden=false;el('PastNote').textContent=note
 }
 async function history(){
  if(!active()||busy||waiting||writing||el('History').hidden||historyPending||Date.now()<historyAt)return;
  const view=range,key=epoch,validKey=()=>key===epoch&&active()&&range===view&&!el('History').hidden;
  historyPending=true;
  historyAt=Date.now()+(view==='hour'?3000:10000);
  try{
   const v=await get('/presence?history='+view,undefined,undefined,4500);
   if(!validKey())return;
   const d=v?.stepMs===plans[view][1]*1000&&series(view,v.values,v.marks);
   if(!d)throw Error();
   el('PastNote').hidden=true;pastPlot(d)
  }catch(e){
   if(e===401){authFail();return}
   if(validKey())hideHistory('历史暂时不可用，将自动重试。')
  }finally{
   historyPending=false;
   if(!validKey()&&!historyAt)history()
  }
 }
 for(const b of ranges)b.onclick=()=>{
  if(paused||range===b.dataset.range)return;
  range=b.dataset.range;
  for(const el of ranges)el.setAttribute('aria-pressed',String(el===b));
  hideHistory('正在读取历史…');historyAt=0;history()
 };
 function trend(v){
  const ready=['activity','steady'].includes(v?.phase);
  const now=series('live',v?.seconds,v?.marks);
  const a=v?.density;
  const density=valid(a,120,-1,100)?a.filter(n=>n>=0):[];
  let d=now;
  // 兼容上版接口，将相邻半秒峰合为一个观察格；历史只能从新接口取得。
  if(!d&&v?.seconds===undefined&&v?.stepMs===500&&valid(v.trend,120,-1,100)&&valid(a,120,-1,100)){
   const merge=xs=>Array.from({length:60},(_,i)=>Math.max(xs[2*i],xs[2*i+1]));
   d=series('live',merge(v.trend),merge(a).map(x=>x>0?2:0))
  }
  el('Stats').hidden=!ready;
  el('Measure').textContent=now?'每秒均值':'每秒峰值';
  el('Score').textContent=ready?v.score:'—';
  el('Peak').textContent=ready&&d?.count?d.peak:'—';
  const avg=density.length?density.reduce((s,x)=>s+x,0)/density.length:0;
  el('Active').textContent=ready&&d?.count&&density.length?(avg&&avg<1?'<1':avg>99&&avg<100?'>99':Math.round(avg))+'%':'—';
  livePlot(ready&&d?d:null);
  el('History').hidden=!now;
  if(!now){
   historyAt=0;hideHistory('正在读取历史…')
  }else history()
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
   if(body&&active())history();locks();schedule(key===epoch?(info?950:2500):100)
  }
 }
 function pause(value){
  paused=value;
  el('Pause').setAttribute('aria-pressed',String(value));
  el('Pause').textContent=value?'继续显示':'暂停显示';
  el('Paused').hidden=!value;
  historyAt=0;epoch++;locks();schedule(0)
 }
 el('Pause').onclick=()=>pause(!paused);
 function visible(on){
  if(shown===!!on){locks();if(active()&&!timer&&!writing&&!reading)schedule(0);return}
  shown=!!on;if(!shown&&paused)pause(false);epoch++;render(null);el('Warning').textContent='';schedule(0);locks()
 }
 for(const b of gain)b.onclick=()=>{if(info&&info.gain!==Number(b.dataset.gain))request('gain\n'+b.dataset.gain)};
 el('Dot').onclick=()=>{if(info)request('dot\n'+Number(!info.dot))};
 el('Learn').onclick=()=>request('calibrate');
 document.addEventListener('visibilitychange',()=>{epoch++;if(shown&&document.hidden&&!paused){render(null);locks()}schedule(0)});
 locks();
 return {visible,locks}
})();
