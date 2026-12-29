// 在 Node 中模拟 worldsync 写入资源与状态，输出每一帧以供逐像素比较。
const fs=require('node:fs'), assert=require('node:assert/strict');
const src=fs.readFileSync(process.argv[2],'utf8').split("'")[1];
let bytes=Buffer.from(src,'base64');
if(process.argv[3]){
  // 和实机控制台采用相同的 3.2 基础文件，独立复原 3.3 扩展，按摘要核对。
  const {size,wasm,delta}=JSON.parse(fs.readFileSync(process.argv[3],'utf8').trim().slice('const scenePatch='.length,-1));
  const patch=Buffer.from(delta,'base64'),parts=[];
  for(let p=0;p<patch.length;){
    const cmd=patch.readUInt16LE(p),n=cmd&32767;p+=2;
    if(cmd&32768){const from=patch.readUIntLE(p,3);p+=3;parts.push(bytes.subarray(from,from+n))}
    else{parts.push(patch.subarray(p,p+n));p+=n}
  }
  bytes=Buffer.concat(parts);
  assert.equal(bytes.length,size);
  assert.equal(require('node:crypto').createHash('sha256').update(bytes).digest('hex'),wasm)
}
const v=new WebAssembly.Instance(new WebAssembly.Module(bytes),{}).exports;
const memory=Buffer.from(v.memory.buffer);
const input=JSON.parse(fs.readFileSync(0,'utf8'));
const program=Buffer.from(input.program,'base64');
const base=input.base.map(x=>Buffer.from(x,'base64'));
const atlas=Buffer.from(input.atlas,'base64');
const meta=v.sceneProgram(),extras=v.extrasAddress();
assert.equal(atlas.length,524288);
assert.ok(meta && v.sceneAtlas() && extras);
program.copy(memory,meta);
assert.equal(v.defineScene(8193),0);
assert.equal(v.defineScene(program.length-1),0);
memory[meta+24]=60; // 禁用名称字符
assert.equal(v.defineScene(program.length),0);
program.copy(memory,meta);
const sprite=meta+24+(program[4]+program[5]+program[6]+11)*32;
memory[sprite+12]=0; // 帧数不能为零
assert.equal(v.defineScene(program.length),0);
program.copy(memory,meta);
for(const invalid of input.invalid||[]){
  Buffer.from(invalid,'base64').copy(memory,meta);
  assert.equal(v.defineScene(program.length),0);
}
program.copy(memory,meta);
assert.equal(v.defineScene(program.length),1);
atlas.copy(memory,v.sceneAtlas());
memory.fill(0,extras,extras+56);
assert.equal(v.setExtras(9,0,0),0);
const frames=[];
for(const row of input.cases){
  const {bg,style,mask,ms,op,elapsed,duration,dt,brightness,mirror,vars}=row;
  base[bg].copy(memory,v.baseAddress());
  memory.writeUInt32LE(0x31564c53,extras);
  memory.writeUInt32LE(42,extras+4);
  memory.writeUInt32LE(11,extras+8);
  memory.writeUInt32LE(ms,extras+12);
  memory.writeUInt16LE(elapsed,extras+16);
  memory.writeUInt16LE(duration,extras+18);
  Buffer.from(vars).copy(memory,extras+20);
  assert.equal(v.setExtras(9,0,ms+1),0);
  assert.equal(v.setExtras(9,0,ms),1);
  const now=ms*.001+dt*.001;
  v.draw(9,bg,style,0,mask,now,op,elapsed*.001+now-ms*.001,120,120,brightness,mirror,0,0,0);
  frames.push(Buffer.from(memory.subarray(v.frameAddress(),v.frameAddress()+115200)));
}
// 无脚本包关灯后画面仅剩底色，用它逐项观察 DCR1、FWR1、后六个点缀和 HUD。
if(input.id==='sample.signal'){
  function overlay(ms,fire,prop,hud){
    const d=extras+32,f=d+16;
    memory.fill(0,extras,extras+32+16+112+24);
    memory.writeUInt32LE(0x31564c53,extras);
    memory.writeUInt32LE(ms,extras+12);
    memory.writeUInt32LE(0x31524344,d);
    memory[d+5]=255;
    if(fire){
      memory[d+7]=1;
      memory.writeFloatLE(1.5,d+12);
      memory.writeUInt32LE(0x31525746,f);
      memory.writeUInt16LE(1,f+6);
      memory.writeFloatLE(4,f+12);
      memory.writeFloatLE(.3,f+16);
      memory.set([90,75,3,60,203,0,1],f+20);
    }
    if(prop)memory.writeUInt32LE(9|(120<<8)|(65<<16),f+(fire?112:0));
    assert.equal(v.setExtras(9,2+(fire?4:0)+(prop?8:0),ms),1);
    const h=v.hudAddress();
    memory.fill(0,h,h+56);
    memory.writeUInt32LE(0x31445548,h);
    memory.writeInt32LE(49508,h+4);
    memory[h+20]=1;
    assert.equal(v.hudSet(hud?56:0),1);
    v.draw(9,0,0,0,0,ms*.001,-1,0,0,0,100,0,0,0,0);
    return Buffer.from(memory.subarray(v.frameAddress(),v.frameAddress()+115200));
  }
  const plain=overlay(0,false,false,false);
  const fire=overlay(0,true,false,false);
  assert(plain.equals(base[0]));
  assert(!plain.equals(fire));
  assert(fire.equals(overlay(0x80000000,true,false,false)));
  const decorated=overlay(0,true,true,false);
  assert(!decorated.equals(fire));
  assert(!decorated.equals(overlay(0,true,true,true)));
}
process.stdout.write(Buffer.concat(frames));
