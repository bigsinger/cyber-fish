// 对比同一批位姿下桌面 C++ 和浏览器 WASM 绘制的 240 方屏。只允许少量浮点边界误差。
const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path');
const moduleBytes=fs.readFileSync(path.join(process.argv[2],'viewer/viewer.wasm'));
const v=new WebAssembly.Instance(new WebAssembly.Module(moduleBytes),{env:{sin:Math.sin,cos:Math.cos,fmod:(x,y)=>x%y}}).exports;
const data=fs.readFileSync(process.argv[3]);
let pos=0,max=0,sum=0;
function send(to,n){
 new Uint8Array(v.memory.buffer,to,n).set(data.subarray(pos,pos+n));pos+=n;
}
const unpacked=require('node:zlib').gunzipSync(fs.readFileSync(path.join(process.argv[2],'viewer/sprites.gz')));
assert.deepEqual(data.subarray(0,v.spriteBytes()),unpacked);
send(v.sprites(),v.spriteBytes());
for(let bg=0;bg<28;bg++){
 send(v.plate(),115200);
 for(let style=0;style<9;style++){
  const n=data.readUInt32LE(pos);pos+=4;
  assert.equal(data[pos],bg);assert.equal(data[pos+1],style);assert(n<=v.capacity());
  send(v.input(),n);
  v.reset();assert.equal(v.push(n-1,100),0);assert.equal(v.push(n,100),1);
  const view=new Uint16Array(v.memory.buffer,v.draw(100),57600);
  let different=0;
  for(let i=0;i<57600;i++,pos+=2)if(view[i]!==data.readUInt16LE(pos))different++;
  max=Math.max(max,different);sum+=different;
  assert(different<576,[bg,style,different]);
 }
}
assert.equal(pos,data.length);
console.log('252 cases, mean different pixels '+(sum/252).toFixed(2)+', peak '+max+'/57600');
