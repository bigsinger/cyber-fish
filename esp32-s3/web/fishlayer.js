// 先把鱼群绘进 240×240 底层，再由场景模块统一叠加点缀、镜像和屏幕信息。
// 普通鱼缸仍走独立的 480×480 高清路径，两个模块共享浏览器中的鱼群资源。
const fishLayer={
 async prepare(s){
  if(!assets.viewer)await loadViewer(s);
  const {v,base,input}=assets.viewer;
  if(!v.layer||s!==stream)throw Error('等待鱼群模块更新');
  let data=await binary(s,'/motion',1300);
  const id=data[0],revision=S.bundles?.revision||0;
  if(data.length<8||data.length>input.length||id>=24+extras.length)throw Error('动作数据异常');
  if(s.layerId!==id||s.layerRev!==revision||performance.now()-s.layerTime>500){
   if(id<19||id>23){
    let plate=assets.plates.get(id);
    if(!(plate instanceof Uint8Array)||plate.byteLength!==115200){
     if(assets.rawFish?.id!==id||assets.rawFish.revision!==revision){
      const pixels=await binary(s,'/plate?id='+id,5500,true);
      if(pixels.length!==115200||s!==stream)throw Error('背景大小异常');
      assets.rawFish={id,pixels,revision};
      data=await binary(s,'/motion',1300);
      if(data.length<8||data.length>input.length||data[0]!==id)throw Error('鱼缸正在换景');
     }
     plate=assets.rawFish.pixels;
    }
    base.set(plate);
   }
   v.photo(-1);v.reset();s.layerId=id;s.layerRev=revision;s.layerPixels=null;s.layerStamp=null;
  }
  const stamp=new DataView(data.buffer,data.byteOffset).getUint32(4,true);
  if(stamp===s.layerStamp)return;
  input.set(data);
  const now=performance.now();
  if(v.push(data.length,now)!==1)throw Error('动作数据不匹配');
  s.layerTime=now;s.layerStamp=stamp;
 },
 base(s,now,a){
  const {v}=assets.viewer,p=v.layer(now);
  if(p)s.layerPixels=new Uint16Array(v.memory.buffer,p,57600);
  if(!s.layerPixels)return false;
  a.base.set(s.layerPixels);return true;
 }
};
const worldHud={
 apply(a,packet,length){
  const n=packet.byteLength-length,v=a.v;
  if(!v.hudSet)return !n;
  if(n){
   if(n<56||n>3320||!v.hudAddress)return false;
   new Uint8Array(v.memory.buffer,v.hudAddress(),n).set(packet.subarray(length));
  }
  return v.hudSet(n)===1;
 },
 tick(v,dt){if(v.hudTime)v.hudTime(Math.max(0,Math.round(dt)))}
};
