// 直接使用发布给浏览器的两份 WebAssembly。无需设备或额外的测试导出。
'use strict';
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
function engine(file,pattern){
 const encoded=fs.readFileSync(path.join(__dirname,'../../..',file),'utf8').match(pattern)[1];
 const wasm=new WebAssembly.Module(Buffer.from(encoded,'base64'));
 return new WebAssembly.Instance(wasm,{env:{sin:Math.sin,cos:Math.cos,fmod:(x,y)=>x%y}}).exports;
}
const demo=engine('docs/prototype/worlds.js',/atob\('([^']+)'\)/);
const live=engine('web/worldlive.js',/worldWasm='([^']+)'/);
function draw(v,bg,mask,t,action=-1,target=-1){
 v.draw(3,bg,bg%3,1+2*(target+1),mask,t,action,action<0?9:1.1,120,76,100,0,0,0,0);
}
function snapshot(v){
 const bytes=v===live?2:4;
 return Buffer.from(new Uint8Array(v.memory.buffer,v.frameAddress(),240*240*bytes));
}
for(let bg=0;bg<9;bg++){
 const pet=bg%6,seen=new Set(),masks=new Set();
 for(let i=0;i<120;i++){
  const together=i%2,mask=together?0xc3:1<<pet;
  draw(demo,bg,mask,i*.35);
  let visible=0,left=240,right=0;
  for(let y=0;y<240;y+=8)for(let x=0;x<240;x+=8){
   const k=demo.hitPet(x,y);
   if(k<0)continue;
   assert(mask&(1<<k));
   visible|=1<<k;
   left=Math.min(left,x);right=Math.max(right,x);
  }
  assert(visible,'地面上应有可点按的伙伴');
  if(together)masks.add(visible);
  else seen.add(Math.round((left+right)/32));
 }
 assert(seen.size>=6,'单养时应往返漫步');
 assert(masks.size>=3,'多只伙伴应交错入场');
}
for(const v of [demo,live])for(let k=0;k<18;k++){
 const j=(k+5)%18,mask=1<<k|1<<j;
 const frames=[-1,k,j].map(target=>{
  draw(v,1,mask,6.25,1,target);return snapshot(v);
 });
 assert(!frames[0].equals(frames[1])&&!frames[0].equals(frames[2])&&!frames[1].equals(frames[2]));
 // 客户端可以随时打开，也可以漏过若干同步包。恢复时只用场景、时钟和互动参数。
 for(let op=-1;op<=8;op++){
  const args=[k%9,mask,16.9+k*.4,op];
  draw(v,...args);const before=snapshot(v);
  draw(v,2,0xc3,100.2,7);
  draw(v,...args);assert(before.equals(snapshot(v)));
 }
}
// 分别验证每种元素独选与空选、全选与取消该元素两组结果确实不同。
// 时刻覆盖进出画面。高铁和城际共用同一条轨道，另测进站时的车型。
for(const v of [demo,live]){
 const frame=(mode,bg,mask,t,extra=0,op=-1)=>{
  v.draw(mode,bg,1,extra,mask,t,op,op<0?12:1.6,120,76,100,0,0,0,0);
  return snapshot(v);
 };
 for(const [m,num,bgs] of [[3,18,9],[4,6,6],[6,12,6],[7,8,7],[8,6,13]]){
  const full=(1<<num)-1;
  for(let i=0;i<num;i++){
   const bg=m===7?i>>1:i%bgs,op=m===7&&i===5?4:-1;
   let alone=false,together=false;
   for(const t of [0,1.5,3.5,8.5,12,18,22,29,41,57,64]){
    if(!frame(m,bg,0,t,0,op).equals(frame(m,bg,1<<i,t,0,op)))alone=true;
    if(!frame(m,bg,full,t,0,op).equals(frame(m,bg,full^(1<<i),t,0,op)))together=true;
    if(alone&&together)break;
   }
   assert(alone&&together,JSON.stringify({m,bg,i,alone,together}));
  }
  for(let b=0;b<bgs;b++)for(let op=-1;op<8;op++)for(const mask of [0,full])frame(m,b,mask,30,1,op);
 }
}
console.log('通过 9 种背景的漫步、进出与点按，18 种伙伴定向互动、两套绘制器的跳时复现及 5 种玩法的 50 项独选、全选与清空');
