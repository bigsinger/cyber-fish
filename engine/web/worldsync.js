// 按实屏时钟重放原生玩法和 SCN3 场景。同一帧的场景、点缀、组件只校时一次。
const worldSync=(()=>{
 const unavailable=k=>k===30||k===31||k>43;
 const sceneLive=()=>S.dynamic&&S.bundles?.sceneLive===1&&S.game.scene?.fault!==2;
 // SLV1 的前四个字是标识、目录版本、槽位和场景时钟。最后 12 字节是设备已结算的变量。
 function sceneFrame(p){
  const elapsed=p[20]&65535,duration=p[20]>>>16;
  return p[16]===0x31564c53&&(p[17]>>>0)===S.bundles.revision&&p[18]===S.game.bundle&&
   p[19]===p[5]&&p[7]===elapsed&&p[1]===p[15]&&p[15]>=0&&p[15]<6&&
   (p[6]===-1?!duration&&!elapsed:p[6]>=0&&p[6]<8&&duration>0&&elapsed<=duration);
 }
 function stop(s){
  if(!s.world)return;
  cancelAnimationFrame(s.raf);s.raf=0;s.world=null;s.baseId=0;
 }
 // 只在同一场景等待新动作包时短暂续绘。换包、切景、暂停或实屏独占立即失效。
 const context=()=>[S.game.mode,S.game.bundle,S.bundles?.revision,S.game.bg,S.game.style,S.scene,S.style].join('/');
 function waiting(s,now){
  const w=s.world;
  return w?.pending&&now-w.stamp<=1450&&w.context===context()&&
   !S.paused&&!S.game.localActive&&!S.game.props?.some(p=>unavailable(p[0]));
 }
 function draw(s,now){
  const {p,time,stamp}=s.world,dt=Math.max(0,now-stamp);
  if(p[0]!==S.game.mode||(dt>(p[0]===1?960:480)&&!waiting(s,now)))return null;
  if(p[0]===9&&(!sceneLive()||!sceneFrame(p)))return null;
  const {v,rgb}=assets.world;
  if(p[0]===0&&!fishLayer.base(s,now,assets.world))return null;
  if(typeof worldHud!=='undefined')worldHud.tick(v,dt);
  const scene=p[0]===9,t=time+dt*.001,ms=scene?p[5]>>>0:p[5];
  if(scene)s.world.last=t;
  const age=p[7]*.001+t-ms*.001;
  v.draw(p[0],p[1],p[2],p[3],p[4],t,p[6],scene?Math.max(0,age):age,p[8],p[9],p[10],p[11]&1,p[12],p[13],p[14]);
  return rgb;
 }
 function tick(s,now){
  if(s!==stream||!s.world)return;
  let rgb;
  try{rgb=draw(s,now)}
  catch{stop(s);s.worldRetry=performance.now()+6000;return}
  if(!rgb){pauseDraw(s,'等待场景同步');return}
  display(convert(rgb,240,s));box.report(s);s.ready=true;
  s.raf=requestAnimationFrame(n=>tick(s,n));
 }
 async function load(s){
  const split=typeof nativeViews!=='undefined';
  const ext=split&&typeof scenePatch!=='undefined'&&S.game.mode===9&&S.game.scene?.features;
  const kind=ext?9:split?nativeViews.modeOf(S.game.mode):0;
  const version=split?nativeViews.version?.(kind):undefined;
  if(assets.world?.kind===kind&&assets.world.version===version)return assets.world;
  const bytes=assets.commonWorld||(split&&nativeViews.base?.())||await binary(s,'/world.wasm?id=WORLDHASH',6000,true);
  // 只保留当前玩法的工作内存。重新进入时复用已经校验、编译过的模块。
  const instance=split?await nativeViews.instance(kind,bytes):(await WebAssembly.instantiate(bytes,{})).instance;
  if(s!==stream)throw Error();
  const v=instance.exports;
  assets.commonWorld=bytes;
  return assets.world={v,kind,version,tiles:new Map(),base:new Uint16Array(v.memory.buffer,v.baseAddress(),57600),
   rgb:new Uint16Array(v.memory.buffer,v.frameAddress(),57600)};
 }
 function chart(a,index){
  if(a.chart===index)return;
  const [dots,paths]=box.chartAt(index);
  if(dots.length>26||paths.length>=64)throw Error('星图尺寸不符');
  const out=new Uint8Array(a.v.memory.buffer,a.v.figureAddress(),143);
  out.fill(0);
  dots.forEach((d,i)=>out.set(d,i*3));
  for(let i=0;i<paths.length;i++)out[78+i]=paths.charCodeAt(i);
  out[142]=dots.length;a.chart=index;
 }
 function copy(a,address,bytes){
  if(!address)throw Error('图像尺寸不符');
  new Uint8Array(a.v.memory.buffer,address,bytes.length).set(bytes);
 }
 // 图片按需下载，不传输连续的画面。切景时校验最新快照后才替换浏览器画布。
 async function sync(s){
  const mode=S.game.mode,scene=mode===9,a=await load(s),v=a.v;
  const slot=S.game.bundle,rev=S.bundles?.revision;
  if(scene&&(!v.sceneProgram||!v.sceneAtlas||!v.defineScene||!Number.isInteger(slot)||slot<0||slot>=16||
      rev!==(rev>>>0)))return false;
  if(!v.setExtras)return false;
  if(mode===0)await fishLayer.prepare(s);
  const key=()=>[S.bundles?.revision||0,S.game.bundle??S.game.mode,
   S.bundles?.items?.find(i=>i.slot===S.game.bundle)?.artMask||0].join(':');
  const pack=key();
  const current=()=>s===stream&&S.game.mode===mode&&pack===key()&&(!scene||sceneLive());
  if(a.pack!==pack){
   stop(s);a.pack=pack;a.tiles.clear();a.id=undefined;a.sprites=new Map();a.slots=[];a.farm=false;a.scene=null;
   a.chart=undefined;a.caption=undefined
  }
  const core=scene?96:mode===1?176:mode===2?104:mode===5?312:64;
  for(let pass=0;pass<3;pass++){
   const packet=await binary(s,'/world',s.world?.pending?580:1100);
   if(packet.byteLength<core||!current())return false;
   const head=new Int32Array(packet.buffer,packet.byteOffset,16),flags=head[11];
   const tail=core+((flags&2)?16:0)+((flags&4)?112:0);
   const length=tail+((flags&8)?24:0);
   if(head[0]!==mode||flags&~15||(flags&4)&&!(flags&2)||head[2]<0||head[2]>2||
      packet.byteLength<length||packet.byteLength>length+3328)return false;
   const p=new Int32Array(packet.buffer,packet.byteOffset,length/4),id=p[15];
   if((mode===0)!==(id===-4)||id< -4||id>31||scene&&!sceneFrame(p))return false;
   if(a.id!==id||s.world&&s.world.p[0]!==mode)stop(s);
   let fresh=false;
   async function tile(i){
    fresh=true;
    return await binary(s,'/world?art='+i,6200);
   }
   // 只下载有版本约束的场景表、图集和底图。Lua 在盒子上运行，浏览器不接收脚本。
   async function resource(part){
    fresh=true;
    const bytes=await binary(s,'/bundle?slot='+slot+'&'+part+'&rev='+rev,12000);
    if(!current())throw Error('场景已切换');
    return bytes
   }
   if(scene){
    if(!a.scene){
     const program=await resource('live=program');
     if(program.length<24||program.length>8192)throw Error('场景表尺寸不符');
     copy(a,v.sceneProgram(),program);
     if(v.defineScene(program.length)!==1)throw Error('场景表不兼容');
     const atlas=await resource('live=atlas');
     if(atlas.length!==524288)throw Error('场景图集尺寸不符');
     copy(a,v.sceneAtlas(),atlas);
     a.scene={backgrounds:program[4],styles:program[5]};
    }
    if(id>=a.scene.backgrounds||p[2]>=a.scene.styles)return false;
   }
   if(a.id!==id){
    if(id<0)a.base.fill(id===-1?0x0906:id===-2?65535:0);
    else{
     if(!a.tiles.has(id)){
      const bytes=scene?await resource('bg='+id):await tile(id);
      if(bytes.byteLength!==115200)throw Error('底图尺寸不符');
      if(a.tiles.size>=3)a.tiles.delete(a.tiles.keys().next().value);
      a.tiles.set(id,new Uint16Array(bytes.buffer,bytes.byteOffset,57600));
     }
     a.base.set(a.tiles.get(id));
    }
    a.id=id;
   }
   if(mode===2&&!a.farm){
    const bytes=await tile(32);
    if(bytes.length!==47230)return false;
    copy(a,v.farmAddress(),bytes);a.farm=true;
   }
   if(mode===5&&packet[71]){
    const star=packet[68],cap=packet[69]?88:star;
    if(star>=88)return false;
    if(a.caption!==cap){
     const bytes=await tile(33+cap);
     if(bytes.length!==5016)return false;
     copy(a,v.captionAddress(),bytes);a.caption=cap;
    }
    chart(a,star);
   }
   // 前三个点缀在固定头，后六个只在需要时追加到 HUD 前。节日图和星光独立缓存。
   const pics=[];
   for(let i=0;i<(flags&8?9:3);i++){
    const packed=p[i<3?12+i:(tail/4)+i-3];
    if(!packed)continue;
    if(packed>>>24||((packed>>>8)&255)>=240||((packed>>>16)&255)>=240)return false;
    const k=packed&255;
    if(unavailable(k))return false;
    if(k<9)pics[i]=k<6?38+k:144+k-6;
   }
   if(flags&2){
    if(packet[core+4])pics[9]=43+packet[core+4];
    if(packet[core+5]!==255&&!a.farm)pics[10]=140;
   }
   for(let i=0;i<pics.length;i++){
    const pic=pics[i];
    if(!pic||a.slots[i]===pic)continue;
    if(!a.sprites.has(pic))a.sprites.set(pic,await tile(200+pic));
    const bytes=a.sprites.get(pic);
    copy(a,v.spriteAddress(pic,i<9?i:0,bytes.length),bytes);a.slots[i]=pic;
   }
   // 大图首次加载可能跨过一次互动，更新事件时钟和队列。
   if(fresh)continue;
   if(mode===1){
    if(!a.fire)a.fire=new Uint8Array(v.memory.buffer,v.fireAddress(),112);
    a.fire.set(packet.subarray(64,176));if(!v.setFire())return false;
   }
   if(length>64)copy(a,v.extrasAddress(),packet.subarray(64,length));
   if(!v.setExtras(mode,flags,p[5]))return false;
   if(typeof worldHud!=='undefined'){
    if(!worldHud.apply(a,packet,length))return false;
   }else if(packet.length!==length)return false;
   const stamp=performance.now(),prev=s.world;
   let time=(scene?p[5]>>>0:p[5])*.001;
   if(prev){
    const predicted=prev.time+(stamp-prev.stamp)*.001;
    if(Math.abs(time-predicted)<.21){
     const corrected=predicted+(time-predicted)*.12;
     // 小幅校时时不倒退，也不早于新动作的开始。毫秒计数翻转时直接采用新时钟。
     time=scene?Math.max(prev.last??prev.time,corrected,time-p[7]*.001):corrected;
    }
   }
   s.world={p,stamp,time,context:context()};
   if(!s.raf)tick(s,stamp);
   if(!s.world)return false;
   $('shot').textContent='动作同步 · '+frame.title;
   return true;
  }
  return false;
 }
 async function paint(s){
  const mode=S.game.mode;
  const enabled=mode===0?!s.live&&S.live===1&&typeof fishLayer!=='undefined':mode===9?sceneLive():S.dynamic&&mode>=1&&mode<=8;
  // 当前引擎无法在浏览器重绘的私有点缀直接走实屏，避免每帧额外请求两次。
  if(enabled&&!S.game.localActive&&!S.game.props?.some(p=>unavailable(p[0]))&&(typeof worldHud!=='undefined'||!S.widgetMask&&!(S.notes?.playing>=0)&&!S.sound?.power?.enabled)&&
      typeof WebAssembly==='object'&&!(performance.now()<s.worldRetry)){
   if(s.world)s.world.pending=s.world.context===context();
   try{if(await sync(s))return true}
   catch(e){
    if(s!==stream||e===401)throw e;
    // 短时网络拥堵只重取小包，不因一次超时切到持续传输像素差分。
    if(e?.name==='AbortError'||e?.previewNetwork||[408,429,502,503,504].includes(e)){
     if(waiting(s,performance.now())&&s.raf)return true;
     s.worldRetry=performance.now()+350;
    }else s.worldRetry=performance.now()+6000;
   }
  }
  stop(s);return false;
 }
 function fish(v,now){
  const props=S.game.props,pack=i=>{const a=props[i];return a?a[0]|a[1]<<8|a[2]<<16:0};
  v.decor(((S.clockMs||0)+Math.max(0,now-stateAt))*.001,pack(0),pack(1),pack(2),pack(3),pack(4),pack(5),pack(6),pack(7),pack(8));
 }
 return {paint,fish};
})();
