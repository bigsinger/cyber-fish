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
 function diagnostics(v){
  const key=v?.csiStatus,labels=states[key];
  diag.hidden=!Array.isArray(labels);
  if(diag.hidden)return;
  const set=(id,value)=>{const node=el(id);if(node.textContent!==value)node.textContent=value};
  diag.dataset.status=key;
  set('Health',labels[0]);
  if(!diag.open)return;
  const age=v.csiAgeMs;
  set('Mode',v.mode==='csi'?'CSI 信道变化':v.mode==='rssi'?'RSSI 信号强度':'暂无信号');
  set('Rate',v.csiHz10>=0?(v.csiHz10/10).toFixed(1)+' Hz':'—');
  set('Progress',v.csiProgress>=0?v.csiProgress+'%':'—');
  set('Age',!(age>=0)?'暂无样本':age<1000?age+' 毫秒':age<60000?(age/1000).toFixed(1)+' 秒':Math.floor(age/60000)+' 分钟');
  set('Count',v.csiSamples>=0?String(v.csiSamples):'—');
  set('Reason',labels[1]+(key==='driver'&&v.csiError?' 错误码 '+v.csiError:''))
 }
 diag.ontoggle=()=>{if(diag.open)diagnostics(info)};
 // 0 秒在上方，向左依次是过去 6、12、18 秒。每个点只对应一个已确认的秒格。
 const dots=[];
 function radar(v){
  const trail=v?.activity;
  const ready=Array.isArray(trail)&&trail.length===24&&trail.every(x=>Number.isInteger(x)&&x>=0&&x<=100)
   &&['activity','steady'].includes(v.phase);
  el('Radar').hidden=el('Legend').hidden=!ready;
  if(!ready){
   if(dots.length){el('Points').textContent='';dots.length=0}
   el('Active').textContent=el('Peak').textContent='—';
   return
  }
  let count=0,peak=0;
  for(let age=0;age<24;age++){
   const value=trail[age];
   if(!value)continue;
   const a=age*Math.PI/12,r=32+value*.38;
   let dot=dots[count++];
   if(!dot){
    dot=document.createElementNS('http://www.w3.org/2000/svg','circle');
    dots.push(dot);el('Points').append(dot)
   }
   dot.setAttribute('cx',(100-Math.sin(a)*r).toFixed(1));
   dot.setAttribute('cy',(100-Math.cos(a)*r).toFixed(1));
   dot.setAttribute('r',age===0?'4.5':'3.5');
   dot.setAttribute('opacity',(1-age*.028).toFixed(2));
   if(value>peak)peak=value
  }
  while(dots.length>count)dots.pop().remove();
  el('Active').textContent=count+' 秒';
  el('Peak').textContent=String(peak)
 }
 function render(v){
  info=v;diagnostics(v);radar(v);
  const state=v?.phase||'offline',off=state==='offline',cal=state==='calibrating',csi=v?.mode==='csi';
  panel.dataset.phase=state;
  el('Source').textContent=off?'无数据':csi?'CSI · 信道变化':'RSSI · 强度参考';
  const word=off?'等待家庭网络':cal?'正在校准':state==='activity'?'近期有波动':'信号平稳';
  if(el('State').textContent!==word)el('State').textContent=word;
  el('Readout').textContent=off?'尚未采到有效信号':v.rssi+' dBm · '+(cal?'进度 '+v.progress+'%':'波动 '+v.score+'/100');
  el('Bar').style.width=(off?0:cal?v.progress:v.score)+'%';
  el('Tip').textContent=off?'请连接家庭 Wi-Fi，仅开启盒子热点时无数据。':
   cal?'将盒子和路由器固定在观察区域两侧，尽量保持安静，校准约需 10 秒。':
   v.rssi<-82?'信号较弱，结果易受干扰。建议靠近路由器后重新校准。':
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
 document.addEventListener('visibilitychange',()=>{epoch++;schedule(0)});
 locks();
 return {visible,locks}
})();
