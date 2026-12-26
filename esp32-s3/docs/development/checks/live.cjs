// 对比同一批位姿下桌面 C++ 和浏览器 WASM 绘制的 240 方屏。只允许少量浮点边界误差。
const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path');
const moduleBytes=fs.readFileSync(path.join(process.argv[2],'viewer/viewer.wasm'));
const v=new WebAssembly.Instance(new WebAssembly.Module(moduleBytes),{env:{sin:Math.sin,cos:Math.cos,fmod:(x,y)=>x%y}}).exports;
const data=fs.readFileSync(process.argv[3]);
let pos=0,max=0,sum=0,detail=0;
assert.equal(v.size(),480);
function send(to,n){
 new Uint8Array(v.memory.buffer,to,n).set(data.subarray(pos,pos+n));pos+=n;
}
const unpacked=require('node:zlib').gunzipSync(fs.readFileSync(path.join(process.argv[2],'viewer/sprites.gz')));
assert.deepEqual(data.subarray(0,v.spriteBytes()),unpacked);
send(v.sprites(),v.spriteBytes());
for(let bg=0;bg<29;bg++){
 if(bg===24||bg===28)continue;
 send(v.plate(),115200);
 for(let style=0;style<9;style++){
  const n=data.readUInt32LE(pos);pos+=4;
  assert.equal(data[pos],bg);assert.equal(data[pos+1],style);assert(n<=v.capacity());
  send(v.input(),n);
  v.nativePixels(1);assert.equal(v.size(),240);assert.equal(v.push(n-1,100),0);assert.equal(v.push(n,100),1);
  const view=new Uint16Array(v.memory.buffer,v.draw(100),57600);
  let different=0;
  for(let i=0;i<57600;i++,pos+=2)if(view[i]!==data.readUInt16LE(pos))different++;
  max=Math.max(max,different);sum+=different;
  assert(different<576,[bg,style,different]);
  assert.equal(v.draw(117),0);
  v.nativePixels(0);assert.equal(v.size(),480);assert.equal(v.push(n,100),1);
  const rgba=v.rgba(100);assert(rgba);assert.equal(v.rgba(117),0);
  const hi=new Uint32Array(v.memory.buffer,rgba,480*480);
  let finer=0;
  for(let j=0;j<hi.length;j+=2){
    assert(hi[j]>>>24===255);
    if(hi[j]!==hi[j+1])finer++;
  }
  if(finer)detail++;
  if(style===0)assert(finer>30,[bg,style,finer]);
 }
}
assert.equal(pos,data.length);
console.log('480px distinct subpixel samples',detail);
console.log('243 cases, mean different pixels '+(sum/243).toFixed(2)+', peak '+max+'/57600');
