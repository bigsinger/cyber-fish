// node engine/tests/web_scene_live.cjs。使用发布版 WASM 和养花包，模拟设备快照，不联网。
'use strict';
const assert=require('node:assert/strict'),vm=require('node:vm');
const {resolve}=require('node:path'),{readFileSync}=require('node:fs'),{execFileSync}=require('node:child_process');
const {inflateSync}=require('node:zlib');
const read=file=>readFileSync(resolve(__dirname,'..',file));
const wasm=Buffer.from(read('web/worldbase.js').toString().split("'")[1],'base64');
const images=inflateSync(read('art/box.z'));
function sprite(id){
 const h=16+id*8,p=images.readUInt32LE(h);
 return images.subarray(p,p+images.readUInt16LE(h+4)*images.readUInt16LE(h+6)*2);
}
// 只提取绘图素材。完整图集传输时经 deflate 压缩，binary() 取得浏览器已解压的原始字节。
const bytes=execFileSync(process.env.PYTHON||'python',['-B','-c',[
 'import sys,zipfile,zlib',
 'z=zipfile.ZipFile(sys.argv[1])',
 'for n in ("atlas.rgbz","scenes/0.rgbz","scenes/1.rgbz"): sys.stdout.buffer.write(zlib.decompress(z.read(n)))',
 'sys.stdout.buffer.write(z.read("scene.bin"))'
].join('\n'),resolve(__dirname,'../../packages/themes/garden.zip')]);
const tables={'live=atlas':bytes.subarray(0,524288),'bg=0':bytes.subarray(524288,639488),
 'bg=1':bytes.subarray(639488,754688),'live=program':bytes.subarray(754688)};
const game={mode:9,bundle:9,scene:{fault:0},props:[]},bundles={sceneLive:1,revision:21};
const S={dynamic:1,game,bundles},assets={},stream={},requests=[];
let now=100,raf,image,packet,fail,swap;
const env={
 S,stream,assets,WebAssembly,frame:{title:'养花'},$:()=>({}),performance:{now:()=>now},
 requestAnimationFrame(fn){raf=fn;return 1},cancelAnimationFrame(){raf=null},
 pauseDraw(s){s.raf=0;raf=null},convert(rgb){return rgb},box:{report(){}},
 display(data){image=Buffer.from(new Uint8Array(data.buffer,data.byteOffset,data.byteLength))},
 worldHud:vm.runInNewContext(read('web/fishlayer.js').toString()+'\nworldHud'),
 async binary(s,url){
  if(url.startsWith('/world.wasm'))return wasm;
  if(url==='/world')return new Uint8Array(packet);
  if(url.startsWith('/world?art='))return sprite(Number(url.split('=')[1])-200);
  requests.push(url);
  const part=url.split('&')[1];
  assert.equal(url,'/bundle?slot='+game.bundle+'&'+part+'&rev='+bundles.revision);
  if(part===swap)bundles.revision++;
  if(part===fail)return new Uint8Array(10);
  return tables[part]
 }
};
const sync=vm.runInNewContext(read('web/worldsync.js').toString()+'\nworldSync',env);
function scene({bg=0,op=-1,elapsed=0,ms=30120,flags=0,hud=false}={}){
 const end=96+(flags&2?16:0)+(flags&4?112:0)+(flags&8?24:0);
 packet=Buffer.alloc(end+(hud?56:0));
 const p=new Int32Array(packet.buffer,packet.byteOffset,20);
 p.set([9,bg,0,1,255,ms,op,elapsed,120,120,100,flags,0,0,0,bg,0x31564c53,bundles.revision,game.bundle,ms]);
 packet.writeUInt16LE(elapsed,80);packet.writeUInt16LE(op<0?0:3000,82);
 packet.set(tables['live=program'].subarray(12,24),84);
 if(flags&2){
  packet.writeUInt32LE(0x31524344,96);packet.set([2,255,0,flags&4?1:0],100);
  packet.writeFloatLE(30.1,104);packet.writeFloatLE(1.25,108);
 }
 if(flags&4){
  packet.writeUInt32LE(0x31525746,112);packet.writeInt16LE(-1,116);packet.writeUInt16LE(1,118);
  packet.writeFloatLE(4,124);packet.set([101,70,2,54,21,7,0,0],132);
 }
 if(flags&8)packet.writeUInt32LE(6|120<<8|120<<16,end-24);
 if(hud){
  packet.writeUInt32LE(0x31445548,end);packet.writeInt32LE(3661,end+4);
  packet.writeInt16LE(1225,end+16);packet.set([2,73,5,0,0,4,3],end+18);
 }
 return p
}
async function show(){
 assert.equal(await sync.paint(stream),true);assert.ok(raf);raf(now);return image
}
async function fallback(){
 assert.equal(await sync.paint(stream),false);assert.ok(!stream.world&&!raf)
}
(async()=>{
 scene();const base=await show();
 assert.equal(requests.length,3);assert.ok(!base.equals(tables['bg=0']));
 raf(now+100);assert.ok(!image.equals(base),'两次快照之间继续绘制');
 now+=100;scene({ms:30260,op:0});
 const action=await show();assert.ok(stream.world.time>=30.26,'首帧不能早于动作开始');
 assert.ok(!action.equals(base));assert.equal(requests.length,3);
 scene({ms:0xfffffff0});await show();raf(now+32);now+=32;scene({ms:16});await show();
 assert.ok(stream.world.time<.1,'跨过 32 位毫秒计数翻转');
 scene();const a=await show();packet[92]=0;assert.ok(!a.equals(await show()),'变量变化应切换花朵生长阶段');
 scene({flags:1});const mirror=await show();
 for(let i=0;i<57600;i++)assert.equal(a.readUInt16LE(2*i),mirror.readUInt16LE(2*(i+239-2*(i%240))));
 scene({flags:14});const decorated=await show();
 scene({flags:14,hud:true});const hud=await show();
 assert.ok(!decorated.equals(a)&&!hud.equals(decorated));
 scene({bg:1});assert.ok(!a.equals(await show()));scene();await show();
 assert.equal(requests.length,4,'换背景只读新底图');
 S.dynamic=0;await fallback();S.dynamic=1;bundles.sceneLive=0;await fallback();bundles.sceneLive=1;
 game.localActive=1;await fallback();game.localActive=0;
 game.props=[[30,100,120]];await fallback();game.props=[];
 env.WebAssembly=undefined;await fallback();env.WebAssembly=WebAssembly;
 game.scene.fault=2;await fallback();game.scene.fault=0;
 for(const [index,value] of [[16,1],[17,22],[18,10],[19,1],[15,8],[7,1],[6,9],[12,30|50<<8|50<<16]]){
  scene()[index]=value;await fallback()
 }
 scene();packet=packet.subarray(0,95);await fallback();
 assert.equal(requests.length,4);
 for(const slot of [10,9,9]){
  game.bundle=slot;if(slot===9)bundles.revision++;
  const n=requests.length;scene();await show();await show();
  assert.equal(requests.length,n+3,'换包或同槽更新时只重取一次')
 }
 swap='live=atlas';bundles.revision++;scene();await fallback();swap=null;now+=6200;
 for(const path of Object.keys(tables)){
  fail=path;bundles.revision++;scene({bg:path==='bg=1'?1:0});await fallback();now+=6200
 }
 fail=null;scene();await show();raf(now+600);assert.equal(raf,null);
 // 旧的养花包没有 features。第一次有色号时也应使用扩展绘制器，取消后还原。
 env.atob=atob;env.crypto=require('node:crypto').webcrypto;
 env.scenePatch=vm.runInNewContext(read('web/scenepatch.js').toString()+';scenePatch');
 env.nativeViews=vm.runInNewContext(['web/worldbase.js','web/scenepatch.js','web/view.js'].map(f=>read(f).toString()).join('\n')+';nativeViews',{...env});
 now+=1000;scene();const before=await show();
 game.ink='7';const added=await show();
 assert.equal(assets.world.kind,9);assert.ok(!added.equals(before),'新增元素应该独立配色');
 const ink=()=>new Uint8Array(assets.world.v.memory.buffer,assets.world.v.inkAddress(),33);
 assert.deepEqual([ink()[0],ink()[11],ink()[22]],[1,1,1]);
 game.ink='700000002';await show();
 assert.deepEqual([ink()[0],ink()[1],ink()[12],ink()[23]],[1,0,1,0]);
 delete game.ink;assert.ok(before.equals(await show()));assert.equal(assets.world.kind,0);
 console.log('养花 SCN3 通过 · 动态绘制、校时与翻转、变量、镜像、HUD、节日与烟花、缓存、换包中断、坏帧与恢复')
})().catch(e=>{console.error(e);process.exitCode=1});
