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
 function render(v){
  info=v;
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
