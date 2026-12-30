// node engine/tests/web_views.cjs。使用实际八个 view.bin，离线校验原生模块及旧包兼容路径。
'use strict';
const assert=require('node:assert/strict'),fs=require('node:fs'),{resolve}=require('node:path');
const {inflateSync}=require('node:zlib'),vm=require('node:vm'),crypto=require('node:crypto');
const ids='aquarium fireworks farm pets grassland space market city faith'.split(' ');
const file=mode=>fs.readFileSync(resolve(__dirname,'../../themes/modules',ids[mode],'view.bin'));
const view=mode=>inflateSync(file(mode));
module.exports=(url,s)=>{
 const q=url.searchParams;
 let mode;
 if(q.has('slot')){
  assert.equal(+q.get('rev'),s.bundles.revision);
  mode=s.bundles.items.find(item=>item.slot===+q.get('slot')).mode
 }else mode=+q.get('mode');
 assert.equal(mode,s.game.mode);
 return view(mode)
};
if(require.main===module)run().catch(e=>{console.error(e);process.exitCode=1});
async function run(){
 const read=path=>fs.readFileSync(resolve(__dirname,'..',path),'utf8');
 const src=read('web/worldbase.js'),wasm=text=>Buffer.from(text.split("'")[1],'base64');
 const base=wasm(src),full=wasm(read('web/worldlive.js'));
 const reference=(await WebAssembly.instantiate(full)).instance.exports;
 const catalog=src.slice(src.indexOf('const viewCatalog=')),js=read('web/view.js');
 const hashes=read('src/viewhash.h').match(/\{[0-9,]+\}/g).map(line=>Buffer.from(line.slice(1,-1).split(',').map(Number)));
 assert.equal(hashes.length,9);assert.equal(base.length<full.length,true);
 const art=inflateSync(fs.readFileSync(resolve(__dirname,'../art/box.z')));
 function sprite(id){
  const h=16+id*8,p=art.readUInt32LE(h);
  return art.subarray(p,p+art.readUInt16LE(h+4)*art.readUInt16LE(h+6)*2)
 }
 const farm=Buffer.concat([18,19,20,21,22,23,128,129,130,131,132,133,134,135,136,140].map(sprite));
 let bytes=0;
 for(let mode=1;mode<=8;mode++){
  const b=file(mode);bytes+=b.length+30+46+2*'view.bin'.length;
  assert.deepEqual(crypto.createHash('sha256').update(b).digest(),hashes[mode])
 }
 assert.ok(bytes<300*1024);
 for(const secure of [false,true]){
  const S={game:{bundle:12,mode:1},bundles:{viewApi:1,revision:18}};
  let fail=false,done=0;
  const env={S,crypto:secure?crypto.webcrypto:undefined,AbortController,TextDecoder,WebAssembly,
   online:true,$:()=>({}),paint:()=>done++,locks(){},
   async get(url){
    assert.equal(url,S.bundles.viewApi?'/bundle?slot=12&live=view&rev=18':'/bundle?mode='+S.game.mode+'&live=view');
    const v=new Uint8Array(view(S.game.mode));
    if(fail)v[v.length-2]^=1;
    return v.buffer
   }};
  const v=vm.runInNewContext(catalog+'\n'+js+'\n({api:nativeViews,c:viewCatalog})',env);
  const wait=async()=>{for(let n=0;n<150&&!v.api.ready(S.game.mode)&&!v.api.status().includes('失败');n++)await new Promise(r=>setTimeout(r,2))};
  fail=true;v.api.select(S);await wait();assert.ok(!v.api.ready(1)&&v.api.status().includes('失败'));
  assert.equal(done,0);assert.equal(v.c.menu.fireworks.icons,undefined);
  v.api.cancel();fail=false;
  // 下载中切换，旧响应即便已经到达也不能占用新页面。
  v.api.select(S);S.game.mode=9;v.api.select(S);
  await new Promise(r=>setTimeout(r,20));assert.equal(done,0);
  const mixed=Buffer.from(base);mixed[0]=1;
  await assert.rejects(v.api.instance(0,mixed));
  await v.api.instance(0,base);
  for(let i=1;i<=8;i++){
   S.game.mode=i;S.bundles.viewApi=i<5?1:0;
   assert.equal(v.api.select(S),false);await wait();assert.ok(v.api.ready(i));
   assert.equal(v.api.select(S),true);
   const ui=Object.values(v.c.menu)[i];
   assert.equal(ui.icons.length,8);assert.equal(ui.act.length,8);assert.equal(ui.look.length,3);assert.ok(ui.bg.length);
   const e=(await v.api.instance(i,base)).exports;
   // 用同一底图、时刻、动作、点缀、亮度和镜像逐像素对照单体绘制器。
   for(const engine of [e,reference]){
    const extras=Buffer.alloc(248),write=(address,buf)=>new Uint8Array(engine.memory.buffer,address,buf.length).set(buf);
    if(i===1){
     extras.writeUInt32LE(0x31525746);extras.writeInt16LE(-1,4);
     extras.writeFloatLE(12,8);extras.writeFloatLE(14,12);extras.writeUInt16LE(1,6);
     extras.writeFloatLE(11.4,16);extras.set([101,70,2,54,21,7,0,0],20);
     write(engine.fireAddress(),extras.subarray(0,112));assert.equal(engine.setFire(),1)
    }else if(i===2){
     write(engine.farmAddress(),farm);
     extras.writeUInt32LE(0x314d5246);extras.writeFloatLE(15,4);extras.writeInt32LE(-1,8);
     for(let j=0;j<12;j++)extras.set([j%6+1,j*8],16+2*j)
    }else if(i===5){
     const [dots,paths]=ui.charts[1],fig=Buffer.alloc(143);
     dots.forEach((d,k)=>fig.set(d,k*3));fig.write(paths,78);fig[142]=dots.length;
     write(engine.figureAddress(),fig);extras.writeUInt32LE(0x31594b53);extras.set([1,0,1,1],4);
     extras.writeFloatLE(18,8);extras.writeFloatLE(15,12);
     extras.writeFloatLE(12,24);extras.set([120,100,1,1],28);
    }
    write(engine.extrasAddress(),extras)
   }
   {
    function pixels(engine,op){
     const b=new Uint16Array(engine.memory.buffer,engine.baseAddress(),57600);
     for(let j=0;j<b.length;j++)b[j]=j*131;
     assert.equal(engine.setExtras(i,0,12760),1);
     engine.draw(i,0,op%3,1,0xffff,12.76,op,.49,68,120,80,op%2,9|44<<8|46<<16,0,0);
     return Buffer.from(engine.memory.buffer,engine.frameAddress(),115200)
    }
    for(let op=0;op<8;op++)assert.ok(pixels(e,op).equals(pixels(reference,op)),ids[i]+' 动作 '+op);
    // 使用正式 view.bin 的导出地址，检验独立模块与整体验证程序的每个像素。
    const palette=engine=>new Uint8Array(engine.memory.buffer,engine.inkAddress(),33);
    const prior=Buffer.from(pixels(e,0));
    palette(e)[10]=128;
    assert.ok(prior.equals(pixels(e,0)),ids[i]+' 不相关的元素不能串色');
    for(const engine of [e,reference])palette(engine).fill(255);
    assert.ok(!prior.equals(pixels(e,0)),ids[i]+' 新配色应可见');
    for(let op=0;op<8;op++)assert.ok(pixels(e,op).equals(pixels(reference,op)),ids[i]+' 随机配色 '+op);
    for(const engine of [e,reference])palette(engine).fill(0);
    assert.ok(prior.equals(pixels(e,0)),ids[i]+' 应可恢复素材原色');
   }
  }
  assert.equal(done,8);
  // 模拟发行者签名已由设备验证的独立更新。只换同长度的提示语，WASM 沿用原始摘要。
  S.bundles.viewApi=1;S.game.mode=2;
  const changed=view(2),pos=changed.indexOf('"hint":"')+8;
  assert.ok(pos>8);changed.write('新',pos);
  const proof=Buffer.concat([crypto.createHash('sha256').update(changed).digest(),Buffer.from(v.c.wasm[2],'hex')]);
  let proofCalls=0;
  for(const bad of [1,39,-1]){
   S.bundles.revision++;
   env.get=async url=>{
    const key='/bundle?slot=12&live=view&rev='+S.bundles.revision;
    if(url===key)return new Uint8Array(changed).buffer;
    assert.equal(url,key.replace('live=view','live=proof'));proofCalls++;
    const data=new Uint8Array(proof);if(bad>=0)data[bad]^=1;
    return data.buffer
   };
   v.api.cancel();assert.equal(v.api.select(S),false);await wait();
   assert.equal(v.api.ready(2),bad<0);assert.equal(v.c.menu.farm.hint.startsWith('新'),bad<0)
  }
  assert.equal(done,9);assert.equal(proofCalls,3);await v.api.instance(2,base)
 }
 console.log('八份预览通过 · 无效字节拒绝、两种 SHA-256 路径、切换、缓存、旧包、独立升级双摘要、原色和独立配色共 128 组逐像素对照，含 ZIP 开销 '+bytes+' 字节')
}
