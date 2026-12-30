// node tests/checks/farm-sky-live.cjs。读取真实图集与发布的 WASM，不访问开发板。
'use strict';
const fs=require('node:fs'),path=require('node:path'),vm=require('node:vm');
const assert=require('node:assert/strict'),{inflateSync}=require('node:zlib');
const read=name=>fs.readFileSync(path.resolve(__dirname,'../..',name));
const raw=inflateSync(read('art/box.z')),text=inflateSync(read('art/skytext.z').subarray(32));
const wasm=Buffer.from(read('web/worldlive.js').toString().split("'")[1],'base64');
const charts=JSON.parse(read('../docs/prototype/space.js').toString().split('const figures=')[1].split(';')[0]);
function sprite(id){
 const h=16+id*8,p=raw.readUInt32LE(h);
 return raw.subarray(p,p+raw.readUInt16LE(h+4)*raw.readUInt16LE(h+6)*2);
}
const atlas=Buffer.concat([18,19,20,21,22,23,128,129,130,131,132,133,134,135,136,140].map(sprite));
assert.equal(atlas.length,47230);
const S={dynamic:1,live:1,game:{mode:2}},stream={},assets={},tiles=[];
let packet,raf,image,now=100,switched=false,fish=0;
const env={
 S,stream,assets,WebAssembly,frame:{title:'测试'},$:()=>({}),performance:{now:()=>now},
 requestAnimationFrame(fn){raf=fn;return 1},cancelAnimationFrame(){raf=null},
 pauseDraw(s){s.raf=0;raf=null},convert(rgb){return rgb},box:{report(){},chartAt:i=>charts[i]},
 display(rgb){image=Buffer.from(new Uint8Array(rgb.buffer,rgb.byteOffset,rgb.byteLength))},
 fishLayer:{async prepare(){fish++},base(s,now,a){a.base.fill(0x1111);return true}},
 worldHud:vm.runInNewContext(read('web/fishlayer.js').toString()+'\nworldHud'),
 async binary(s,url){
  if(url.startsWith('/world.wasm'))return wasm;
  if(url==='/world')return new Uint8Array(packet);
  const i=+url.split('=')[1];
  tiles.push(i);
  if(switched){switched=false;S.game.mode=1}
  return new Uint8Array(i===32?atlas:i>=200?sprite(i-200):i>=33?text.subarray((i-33)*5016,(i-32)*5016):sprite(i-26));
 }
};
const sync=vm.runInNewContext(read('web/worldsync.js').toString()+'\nworldSync',env);
function state(mode,bg=0,style=0,flags=0,hud=false){
 S.game.mode=mode;
 const core=mode===2?104:mode===5?312:64,end=core+(flags&2?16:0)+(flags&4?112:0)+(flags&8?24:0);
 packet=Buffer.alloc(end+(hud?56:0));
 const head=new Int32Array(packet.buffer,packet.byteOffset,16);
 head.set([mode,bg,style,mode===5?1:0,63,11000,5,750,80,90,100,flags,0,0,0,
           mode===2?(bg<3?29+bg:2-bg):mode===0?-4:-3]);
 if(mode===2){
  packet.writeUInt32LE(0x314d5246,64);packet.writeFloatLE(15,68);
  packet.writeInt32LE(-1,72);packet.writeUInt16LE(0x555,76);
  for(let i=0;i<12;i++)packet.set([i%6+1,Math.floor(i*100/11)],80+2*i);
 }
 if(mode===5){
  packet.writeUInt32LE(0x31594b53,64);
  packet.set([1,0,1,1],68);
  packet.writeFloatLE(18,72);packet.writeFloatLE(10,76);packet.writeFloatLE(10,80);
  packet.set([5,0,0,4],84);
  packet.writeFloatLE(10.4,88);packet.set([120,100,1,1],92);
 }
 if(flags&2){
  packet.writeUInt32LE(0x31524344,core);
  packet.set([2,0,0,flags&4?1:0],core+4);
  packet.writeFloatLE(10.5,core+8);packet.writeFloatLE(1.25,core+12);
  if(flags&4){
   const at=core+16;
   packet.writeUInt32LE(0x31525746,at);packet.writeInt16LE(-1,at+4);packet.writeUInt16LE(1,at+6);
   packet.writeFloatLE(4,at+12);packet.set([101,70,2,54,21,7,0,0],at+20);
  }
 }
 if(hud){
  packet.writeUInt32LE(0x31445548,end);
  packet.writeInt32LE(3661,end+4);packet.writeInt16LE(1225,end+16);packet.set([2,73,5,0,0,4,3],end+18);
 }
 return head;
}
async function show(){
 assert.equal(await sync.paint(stream),true);assert.ok(raf);raf(now);return image;
}
async function reject(){
 assert.equal(await sync.paint(stream),false);assert.equal(stream.world,null);
}
(async()=>{
 for(let i=0;i<6;i++){
  const head=state(2,i,i%3);
  for(let op=0;op<8;op++){
   head[6]=op;
   const first=await show();raf(now+40);assert.ok(!image.equals(first));
   assert.equal(stream.world.p.byteLength,104);
  }
 }
 assert.equal(tiles.filter(i=>i===32).length,1);
 state(2);packet[80]=7;await reject();
 state(2);packet[64]=0;await reject();
 for(let i=0;i<88;i++){
  state(5,0,i%3);packet[68]=i;
  const first=await show();raf(now+48);assert.ok(!image.equals(first));
  assert.equal(stream.world.p.byteLength,312);
 }
 packet[69]=1;await show();assert.equal(tiles.at(-1),121);
 packet[68]=88;await reject();
 const packed=(k,x,y)=>k|(x<<8)|(y<<16);
 for(const mode of [0,2,5,6]){
  const head=state(mode,0,0,6,true);
  head[12]=packed(0,90,100);head[13]=packed(7,150,170);head[14]=packed(25,80,140);
  const first=await show();const count=tiles.length;
  raf(now+65);assert.ok(!image.equals(first));await show();assert.equal(tiles.length,count);
  head[11]|=1;const mirrored=await show();assert.ok(!mirrored.equals(first));
  // 左上角时钟后叠加，不应随镜像移到右侧。
  for(const frame of [first,mirrored])assert.equal(frame.readUInt16LE(2*(240*9+17)),0x775f);
  packet[packet.length-56]=0;await reject();
 }
 // 扩展段在烟花的可选数据后、HUD 前。切回三项时不能遗留高位点缀。
 for(const mode of [0,2,5,6]){
  const baseline=state(mode,0,0,6,true);baseline[12]=packed(0,100,110);
  const before=await show();
  const head=state(mode,0,0,14,true);
  head[12]=packed(0,100,110);head[13]=packed(1,60,90);head[14]=packed(2,110,75);
  const at=packet.length-56-24;
  for(let i=0;i<6;i++)packet.writeUInt32LE(packed(i+3,90+8*i,110),at+i*4);
  const nine=await show();
  assert.ok(!nine.equals(before));
  // 四种大云使用真实绘制模块。第九个点缀必须对画面有影响。
  packet.writeUInt32LE(0,at+20);
  const eight=await show();
  for(let k=40;k<=43;k++){
   packet.writeUInt32LE(packed(k,120,60),at+20);
   const cloud=await show();assert.ok(!cloud.equals(eight));
   assert.equal(cloud.readUInt16LE(2*(240*9+17)),0x775f)
  }
  packet.writeUInt32LE(packed(30,120,60),at+20);await reject();
  packet.writeUInt32LE(packed(44,120,60),at+20);await reject();
  const reset=state(mode,0,0,6,true);reset[12]=packed(0,100,110);
  assert.ok((await show()).equals(before));
  state(mode,0,0,8);packet=packet.subarray(0,packet.length-4);await reject()
 }
 assert.ok(fish>0);
 state(0);stream.live=true;await reject();stream.live=false;
 state(2,2);switched=true;await reject();
 state(2,2);await show();raf(now+501);assert.equal(raf,null);await show();
 // 请求还在路上才允许短暂续绘。连续两包超时后恢复，不能降级为像素差分。
 const request=env.binary;
 let fault,advance=0;
 env.binary=async(s,url,limit)=>{
  if(url==='/world'&&fault){
   if(stream.world?.pending)assert.equal(limit,580);
   now+=advance;raf?.(now);throw fault
  }
  return request(s,url,limit)
 };
 const cached=stream.world,firstFrame=image;
 advance=580;fault={name:'AbortError'};await show();
 assert.equal(stream.world,cached);assert.ok(!image.equals(firstFrame));
 advance=620;fault=503;await show();assert.equal(stream.world,cached);
 assert.ok(!stream.worldRetry);
 now+=80;fault=null;await show();assert.notEqual(stream.world,cached);
 assert.equal(stream.world.stamp,now);
 // 超过宽限、切换资源包或无权限时不能继续显示过期动作。
 fault={name:'TypeError',previewNetwork:true};advance=1490;await reject();assert.equal(raf,null);
 now+=400;fault=null;await show();
 S.game.bundle=4;fault=503;advance=10;await reject();
 now+=400;fault=null;await show();
 fault=401;await assert.rejects(sync.paint(stream),e=>e===401);
 env.binary=request;await show();
 console.log('通过超时、503 和断网模拟，验证短时续绘、恢复、超时停绘与切包保护');
 console.log('通过 6 张农场底图、8 个动作、88 张星图和问答、鱼缸混合图层、节日和烟花叠加、HUD、过期帧回退和恢复');
})().catch(e=>{console.error(e);process.exitCode=1});
