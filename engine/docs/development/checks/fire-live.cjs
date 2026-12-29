// node docs/development/checks/fire-live.cjs。加载实际控制台同步器和发布的 WASM，无需连接开发板。
'use strict';
const fs=require('node:fs'),path=require('node:path'),vm=require('node:vm'),assert=require('node:assert/strict');
const source=name=>fs.readFileSync(path.resolve(__dirname,'../../../web',name),'utf8');
const wasm=Uint8Array.from(Buffer.from(source('worldlive.js').split("'")[1],'base64'));
const S={dynamic:1,game:{mode:1}},stream={},assets={};
let now=100,raf,image,tiles=0,packet;
function state(bg=3,style=1,kind=0,op=-1){
 const fire=S.game.mode===1;
 packet=new Uint8Array(fire?176:64);
 const a=new Int32Array(packet.buffer);
 a.set([S.game.mode,bg,style,1,1<<kind,11250,op,1250,120,70,100,0,0,0,0,fire?(bg<3?26+bg:2-bg):-1]);
 if(!fire)return;
 const b=new DataView(packet.buffer,64);
 b.setUint32(0,0x31525746,true);b.setInt16(4,op,true);
 b.setFloat32(8,10,true);b.setFloat32(12,13.6,true);
 if(op===4||op===6)return; // 星雨、瀑布不依赖单发队列。
 b.setUint16(6,1,true);b.setFloat32(16,10,true);
 packet.set([101,70,kind,54,21,7,0,0],84);
}
const sync=vm.runInNewContext(source('worldsync.js')+'\nworldSync',{
 S,stream,assets,WebAssembly,frame:{title:'测试'},$:()=>({}),performance:{now:()=>now},
 requestAnimationFrame(fn){raf=fn;return 1},cancelAnimationFrame(){raf=null},
 pauseDraw(s){s.raf=0;raf=null},convert(rgb){return rgb},box:{report(){}},
 display(data){image=Buffer.from(new Uint8Array(data.buffer,data.byteOffset,data.byteLength))},
 async binary(s,url){
  if(url.startsWith('/world.wasm'))return wasm;
  if(url.startsWith('/world?art=')){tiles++;return new Uint8Array(115200).fill(22)}
  assert.equal(url,'/world');return packet;
 }
});
async function first(){
 assert.equal(await sync.paint(stream),true);
 assert.ok(raf);raf(now);
 return image;
}
(async()=>{
 for(let bg=0;bg<6;bg++)for(let kind=0;kind<15;kind++){
  state(bg,kind%3,kind);
  const a=await first();
  assert.ok(!a.equals(Buffer.from(assets.world.base.buffer,assets.world.base.byteOffset,115200)));
  raf(now+36);assert.ok(!a.equals(image),'两次同步之间也应绘制新帧');
 }
 assert.equal(tiles,3);
 for(const op of [4,6]){
  state(3,1,0,op);const a=await first();
  raf(now+500);assert.ok(!image.equals(a),'网络短时抖动仍需继续播放');
  raf(now+1000);assert.equal(raf,null);
 }
 state();const a=await first();assert.equal(stream.world.p.byteLength,176);
 const p=new Int32Array(packet.buffer);p[11]=1;
 const b=await first();
 for(let i=0;i<57600;i++)assert.equal(a.readUInt16LE(2*i),b.readUInt16LE(2*(i+239-2*(i%240))));
 p[10]=50;assert.ok(!b.equals(await first()));
 for(const bytes of [0,64,175]){
  packet=new Uint8Array(bytes);assert.equal(await sync.paint(stream),false);
  assert.equal(stream.world,null);
 }
 state();packet[70]=9;assert.equal(await sync.paint(stream),false);
 state();packet[64]=0;assert.equal(await sync.paint(stream),false);
 state();S.widgetMask=1;assert.equal(await sync.paint(stream),false);
 S.widgetMask=0;const current=assets.world.v;
 assets.world.v={};assert.equal(await sync.paint(stream),false,'旧 WASM 应回退实屏');
 assets.world.v=current;
 for(const mode of [3,4,6,7,8]){
  S.game.mode=mode;state();await first();assert.equal(stream.world.p.byteLength,64);
 }
 console.log('通过烟花 6 种底图、15 种弹型、无弹编排、镜像亮度、断流回退、旧缓存及其余 5 种场景同步');
})().catch(e=>{console.error(e);process.exitCode=1});
