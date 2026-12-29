// 按实屏时钟重放 worlddraw.h 和 boxfire.h。模块和最近三张底图按需加载。
const worldSync=(()=>{
 function stop(s){
  if(!s.world)return;
  cancelAnimationFrame(s.raf);s.raf=0;s.world=null;s.baseId=0;
 }
 function tick(s,now){
  if(s!==stream||!s.world)return;
  const {p,time,stamp}=s.world,dt=Math.max(0,now-stamp);
  // 发射队列已包含下一批烟花，容许无线网络短暂抖动。
  if(dt>(p[0]===1?960:480)){pauseDraw(s,'等待场景同步');return}
  const {v,rgb}=assets.world;
  const t=time+dt*.001;
  v.draw(p[0],p[1],p[2],p[3],p[4],t,p[6],p[7]*.001+t-p[5]*.001,p[8],p[9],p[10],p[11],p[12],p[13],p[14]);
  display(convert(rgb,240,s));box.report(s);s.ready=true;
  s.raf=requestAnimationFrame(n=>tick(s,n));
 }
 async function load(s){
  if(assets.world)return assets.world;
  const bytes=await binary(s,'/world.wasm?id=WORLDHASH',6000,true);
  const {instance}=await WebAssembly.instantiate(bytes,{});
  if(s!==stream)throw Error();
  const v=instance.exports;
  return assets.world={v,tiles:new Map(),base:new Uint16Array(v.memory.buffer,v.baseAddress(),57600),
   rgb:new Uint16Array(v.memory.buffer,v.frameAddress(),57600)};
 }
 async function sync(s){
  const a=await load(s);
  let packet=await binary(s,'/world',1100);
  const length=S.game.mode===1?176:64;
  if(packet.byteLength!==length)return false;
  let p=new Int32Array(packet.buffer);
  if(p[0]!==S.game.mode)return false;
  const key=(S.bundles?.revision||0)+':'+(S.game.bundle??S.game.mode);
  if(a.pack!==key){a.pack=key;a.tiles.clear();a.id=undefined}
  const id=p[15];
  if(a.id!==id){
   stop(s);
   if(id<0)a.base.fill(id===-1?0x0906:id===-2?65535:0);
   else{
    if(!a.tiles.has(id)){
     const bytes=await binary(s,'/world?art='+id,6200);
     if(bytes.byteLength!==115200)throw Error('底图尺寸不符');
     if(a.tiles.size>=3)a.tiles.delete(a.tiles.keys().next().value);
     a.tiles.set(id,new Uint16Array(bytes.buffer));
     // 首次传输大图可能跨过一次动作或换景。重新校时后再显示首帧。
     packet=await binary(s,'/world',1100);
     if(packet.byteLength!==length)return false;
     p=new Int32Array(packet.buffer);
     if(p[0]!==S.game.mode||p[15]!==id)return false;
    }
    a.base.set(a.tiles.get(id));
   }
   a.id=id;
  }
  if(p[0]===1){
   if(!a.v.fireAddress||p[2]<0||p[2]>2||packet.byteLength!==176)return false;
   if(!a.fire)a.fire=new Uint8Array(a.v.memory.buffer,a.v.fireAddress(),112);
   a.fire.set(packet.subarray(64));
   if(!a.v.setFire())return false;
  }
  const stamp=performance.now(),prev=s.world;
  let time=p[5]*.001;
  if(prev){
   const predicted=prev.time+(stamp-prev.stamp)*.001;
   if(Math.abs(time-predicted)<.21)time=predicted+(time-predicted)*.12;
  }
  s.world={p,stamp,time};
  if(!s.raf)tick(s,stamp);
  $('shot').textContent='动作同步 · '+frame.title;
  return true;
 }
 async function paint(s){
  if(S.dynamic&&[1,3,4,6,7,8].includes(S.game.mode)&&!S.widgetMask&&!(S.notes?.playing>=0)&&
      !S.sound?.power?.enabled&&typeof WebAssembly==='object'&&!(performance.now()<s.worldRetry)){
   try{if(await sync(s))return true}
   catch(e){
    if(s!==stream||e===401)throw e;
    s.worldRetry=performance.now()+6000;
   }
  }
  stop(s);return false;
 }
 function fish(v,now){
  const props=S.game.props,pack=i=>{const a=props[i];return a?a[0]|a[1]<<8|a[2]<<16:0};
  v.decor(((S.clockMs||0)+Math.max(0,now-stateAt))*.001,pack(0),pack(1),pack(2));
 }
 return {paint,fish};
})();
