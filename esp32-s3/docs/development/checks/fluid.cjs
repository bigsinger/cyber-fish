// node docs/development/checks/fluid.cjs <S3 构建目录>
// 每 16.67 ms 请求一帧，给同一个场景输入间隔不均的真实时间戳。
// 检查初次到达、第二个位置包、无线网络抖动、断流及恢复。
const fs=require('node:fs'),{resolve}=require('node:path'),assert=require('node:assert/strict');
const at=f=>fs.readFileSync(resolve(process.argv[2],'viewer',f));
const v=new WebAssembly.Instance(new WebAssembly.Module(at('viewer.wasm')),
 {env:{sin:Math.sin,cos:Math.cos,fmod:(x,y)=>x%y,atan2:Math.atan2,pow:Math.pow}}).exports;
new Uint8Array(v.memory.buffer,v.sprites(),v.spriteBytes()).set(require('node:zlib').gunzipSync(at('sprites.gz')));
const n=819,b=Buffer.from(v.memory.buffer,v.input(),n);
b.fill(0);b.set([28,0,1,1]);b.writeInt32LE(-1,12);b.writeInt32LE(-1,20);
b.writeFloatLE(-1,36);b[89]=100;
b.writeUInt32LE(1,116);b[152]=23;b[154]=70;
function move(stamp,now){
 b.writeUInt32LE(stamp,4);b.writeFloatLE(stamp*.001,24);
 [68+stamp*.006,90,111,0,.02,stamp*.0024,-1,0].forEach((x,i)=>b.writeFloatLE(x,120+i*4));
 assert.equal(v.push(n,now),1)
}
move(1,0);
assert(v.rgba(0));assert.equal(v.rgba(16),0);
move(81,80);
for(let i=1;i<=4;i++)assert(v.rgba(80+i*16),'第二个动作包应平滑插值');
v.reset();
const read=new Uint32Array(v.memory.buffer,v.plate(),28800);
read.fill(0x02120212);
let stamp=0,arrival=0,frame=0,count=0,peak=0,last=0,distinct=0,prior;
const jitter=[65,60,75,54,72,149,29,61,68,52,71,106,42,58,65,77,56,77,57,63];
for(let i=0;i<600;i++){
 const t=i*1000/60;
 if(t>=arrival){
  stamp=Math.floor(arrival/25)*25;
  move(stamp,arrival);
  arrival+=jitter[frame++%jitter.length]
 }
 const p=v.rgba(t);
 if(p){
  const pixels=new Uint32Array(v.memory.buffer,p,480*480);
  let hash=0;
  for(let j=0;j<pixels.length;j+=11)hash=Math.imul(hash^pixels[j],16777619);
  if(i>=60){
   if(prior!==hash)distinct++;
   if(last)peak=Math.max(peak,t-last);
   last=t;count++
  }
  prior=hash
 }
}
console.log({count,distinct,peak});
assert(count>=520&&distinct>=510&&peak<85);
v.rgba(10800);assert.equal(v.rgba(10817),0);
move(10900,10900);assert(v.rgba(10900));
b[0]=29;assert.equal(v.push(n,10950),0);
