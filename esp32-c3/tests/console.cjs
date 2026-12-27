// node tests/console.cjs <构建副本> [<另一个构建副本> ...]
// 在浏览器内模拟设备状态、动作和 HTTP 路由。图集、网页和渲染器均读取 C3 构建产物。
const assert=require('node:assert/strict');
const {readFileSync}=require('node:fs'),{resolve}=require('node:path');
const {chromium}=require('playwright-core');
const origin='http://aquarium.test';

// 独立还原 base.fsr 首个场景，检查浏览器从图集解码的整幅底图。
function plate(data){
 assert.equal(data.toString('ascii',0,4),'FSR1');
 assert.equal(data.readUInt16LE(8),120);assert.equal(data.readUInt16LE(10),120);
 const palette=data.readUInt32LE(16),rows=data.readUInt32LE(20),image=Buffer.alloc(240*240*2);
 for(let y=0;y<120;y++){
  let p=data.readUInt32LE(rows+4*y),x=0;
  while(x<120){
   const tag=data[p++],n=1+(tag&127);
   assert(x+n<=120);
   for(let j=0;j<n;j++){
    const c=data.readUInt16LE(palette+3*data[p+(tag<128?j:0)]);
    for(const d of [0,2,480,482])image.writeUInt16LE(c,960*y+4*x+d);
    ++x;
   }
   p+=tag<128?n:1;
  }
 }
 return image;
}

// 与共享的 src/motion.h 对齐。定长头 819 字节，不附加留言。
function sample(state,ms){
 const b=Buffer.alloc(819),t=ms/1000;
 b.set([state.scene,state.style,state.tank.length,1]);b.writeUInt32LE(ms,4);
 b.writeInt32LE(state.activity,8);b.writeInt32LE(-1,12);b.writeInt32LE(-1,20);
 b.writeFloatLE(t,24);b.writeFloatLE(-1,36);b[89]=100;
 b.writeFloatLE(1.6,48);b.writeFloatLE(-1,52);
 b.writeFloatLE(120,56);b.writeFloatLE(84,60);b.writeFloatLE(120,64);b.writeFloatLE(16,68);
 state.tank.forEach(([id,kind],i)=>{
  const at=116+40*i;
  b.writeUInt32LE(id,at);
  [45+i%3*75+8*Math.sin(2*t+i),50+Math.floor(i/3)*65,47,0,0,6*t,-1,0]
    .forEach((v,n)=>b.writeFloatLE(v,at+4+4*n));
  b[at+36]=kind;b[at+38]=60;
 });
 for(let i=0;i<10;i++)b.writeFloatLE(2,628+i*12);
 return b;
}

// 固定同一时刻逐只少画一只，确认图集中的每个种类实际贡献像素，排除只看见水面变化的情况。
function checkArt(wasm,sprites,bg,species){
 const env={sin:Math.sin,cos:Math.cos,atan2:Math.atan2,pow:Math.pow,fmod:(x,y)=>x%y};
 const v=new WebAssembly.Instance(new WebAssembly.Module(wasm),{env}).exports;
 assert.equal(v.spriteBytes(),sprites.length);
 new Uint8Array(v.memory.buffer,v.sprites(),sprites.length).set(sprites);
 const raw=v.artPlate(4);
 assert(raw>0);
 assert.deepEqual(Buffer.from(v.memory.buffer,raw,bg.length),bg);
 assert.equal(v.artPlate(2),0);assert.equal(v.artPlate(20),0);
 for(let id=24;id<28;id++)assert.equal(!!v.artPlate(id),species===20);
 new Uint8Array(v.memory.buffer,v.plate(),bg.length).set(bg);
 for(const side of [240,480]){
  function frame(tank){
   const packet=sample({tank,style:2,scene:4,activity:0},1234);
   v.nativePixels(+(side===240));
   new Uint8Array(v.memory.buffer,v.input(),packet.length).set(packet);
   assert.equal(v.push(packet.length,1234),1);
   return new Uint16Array(v.memory.buffer,v.draw(1234),side*side).slice();
  }
  const water=frame([]);
  for(let k=0;k<species;k++){
   const fish=frame([[1,k]]);
   let different=0;
   for(let i=0;i<fish.length;i++)if(water[i]!==fish[i])different++;
   assert(different>30,side+'px 第 '+k+' 种宠物未画出');
  }
 }
}

async function check(browser,dir,options={}){
 const read=file=>readFileSync(resolve(dir,file));
 const name=read('.cyber-fish-work').toString().trim();
 assert.match(name,options.state?.esp8266?/^(c3|8266)-(public|local)-(base|extra)$/:/^c3-(public|local)-(base|extra|box-base|box-extra)$/);
 const expanded=name.endsWith('-box-extra');
 const extra=!expanded&&name.endsWith('-extra'),base=read('base.fsr');
 const sprites=extra?Buffer.concat([base,read('extra.fsr')]):base;
 const wasm=read('viewer/viewer.wasm'),bg=plate(base);
 const policy=read('src/remote.h').toString().match(/"Content-Security-Policy",\s*"([^"]+)"/)[1];
 const build=read('src/viewerdata.h').toString().match(/build\[\]="([0-9a-f]+)"/)[1];
 checkArt(wasm,sprites,bg,extra?20:14);
 const state={
  build,c3:extra?2:1,live:1,assets:1,fps10:200,scene:4,style:2,activity:0,automatic:true,reply:0,
  sceneMinutes:60,styleMinutes:30,design:0,air:0,oxygen:100,meeting:0,setup:false,net:2,
  nearby:[],ip:'192.0.2.17',saved:1,synced:1,brightness:100,widgetMask:0,positions:[2,0,1],
  weather:{place:'',code:-1,temp:0,age:-1,status:0},tankLimit:9,boxLimit:20,box:[],
  tank:(extra?[0,14,15,16,17,18,19]:[0,1,2,3,4,7,12]).map((k,i)=>[i+1,k,0,1,0,6,60,'']),
  noteUpload:8192,notes:{rev:1,folder:0,mask:0,count:0,playing:-1,index:-1,next:0,minutes:5,wait:300,writable:1}
 };
 const box=expanded||name.endsWith('-box-base');
 if(box){
  state.game={mode:0,bg:0,style:0,mask:7,extra:1,tour:1,step:1,total:42};
  state.screenMode=0;state.quiet={enabled:0,synced:1,active:0,periods:Array(6).fill(null)}
 }
 if(!extra)state.weatherAvailable=0;
 Object.assign(state,options.state);
 const context=await browser.newContext({serviceWorkers:'block',isMobile:true,hasTouch:true,
  viewport:{width:390,height:844},locale:'zh-CN',offline:true});
 const images=['/pond-atlas.webp','/pets2.webp'];
 const hits={},errors=[],posted=[];
 let ms=0;
 await context.route('**/*',async route=>{
  const req=route.request(),url=new URL(req.url()),file=url.pathname;
  try{
   if(await options.intercept?.(route,url,state))return;
   assert.equal(url.origin,origin);
   hits[file]=(hits[file]||0)+1;
   if(req.method()==='POST'){
    assert.equal(file,'/control');assert.equal(req.headers()['x-lagoon'],'1');
    const [op,a,b,c]=req.postData().split('\n');
    if(op==='settime')return await route.fulfill({json:state});
    posted.push(req.postData());
    if(op==='scene'||op==='style')state[op]=+a;
    else if(op==='cast')state.activity=2;
    else if(box&&op==='screenMode')state.screenMode=+a;
    else if(box&&op==='box'){
     const field=['mode','bg','style','mask','extra',null,null,'tour'][+a];
     if(field)state.game[field]=+b;
     if(+a===0){
      assert.ok((expanded?[0,1,2,3,4,5,6,7,8]:[0,1,2,4,5,6]).includes(+b));state.live=+(+b===0);
      Object.assign(state.game,{mask:7,bg:0,style:0,extra:1});state.activity=0
     }
     assert.ok(c!=null)
    }
    else throw Error('未预期指令 '+op);
    return await route.fulfill({json:state});
   }
   if(file==='/')return await route.fulfill({path:options.html||resolve(dir,'web/index.html'),headers:{'Content-Security-Policy':options.policy?.(policy)||policy}});
   if(box&&file==='/screen')return await route.fulfill({body:Buffer.alloc(240*240*2)});
   if(file==='/state')return await route.fulfill({json:state});
   if(file==='/notes')return await route.fulfill({json:{rev:1,used:0,names:['我的留言'],lists:[[]],custom:[[]],defaults:[[]]}});
   if(file==='/motion')return await route.fulfill({body:sample(state,ms+=60)});
   if(images.includes(file))return await route.fulfill({path:resolve(dir,'web',file.slice(1))});
   assert.equal(url.searchParams.get('v'),build);
   if(file==='/viewer')return await route.fulfill({body:wasm,contentType:'application/wasm'});
   if(file==='/sprites')return await route.fulfill({body:sprites});
   throw Error('未预期资源 '+req.url());
  }catch(e){errors.push(e.message);await route.abort().catch(()=>{})}
 });
 const page=await context.newPage();
 page.on('pageerror',e=>errors.push(e.message));
 page.on('console',msg=>{if(msg.type()==='error')errors.push(msg.text())});
 page.setDefaultTimeout(15000);
 await page.addInitScript(()=>{
  const put=CanvasRenderingContext2D.prototype.putImageData;
  let previous;
  window.changes=0;
  CanvasRenderingContext2D.prototype.putImageData=function(image,...args){
   if(this.canvas.id==='frame'&&image.width===480){
    const pixels=new Uint32Array(image.data.buffer,image.data.byteOffset,image.data.byteLength/4);
    let hash=0;
    for(let i=0;i<pixels.length;i+=19)hash=Math.imul(hash^pixels[i],16777619);
    if(hash!==previous)window.changes++;
    previous=hash;
   }
   return put.call(this,image,...args);
  };
 });
 async function moving(){
  const prior=await page.evaluate(()=>window.changes);
  await page.waitForFunction(n=>window.changes>=n+3&&stream?.ready&&frame.width===480,prior);
 }
 async function change(selector,key,value){
  await page.click(selector);
  await page.waitForFunction(([key,val])=>!busy&&S[key]===val&&stream?.scene===S.scene,[key,value]);
  assert.equal(posted.at(-1),key+'\n'+value);
  await moving();
 }
 try{
  await page.goto(origin+'/');
  await moving();
  await page.waitForFunction(()=>$('rates').textContent.includes('网页'));
  assert.equal(await page.evaluate(()=>assets.viewer.v.spriteBytes()),sprites.length);
  assert.equal(await page.innerText('#caption'),'水草溪流 · 像素');
  if(!state.esp8266){
   assert.equal(read('web/index.html').includes('navigator.geolocation'),extra);
   assert.equal(read('web/index.html').includes('geocoding-api.open-meteo.com'),extra);
   await page.click('#tab-components');
   assert.equal(await page.isVisible('#weatherUnavailable'),!extra);
   assert.equal(await page.isDisabled('#weather'),!extra);
   assert.equal(await page.isEnabled('#clock'),true);
   assert.equal(await page.isEnabled('#calendar'),true);
  }
  await page.click('#tab-layout');
  await moving();
  assert.equal(await page.locator('#styles button').count(),extra?6:3);
  await change('[data-style="5"]','style',5);
  await page.click('#letters');
  await change('[data-scene="20"]','scene',20);
  await change('[data-style="4"]','style',4);
  await page.click('#classic');
  await change('[data-scene="4"]','scene',4);
  const thumbs=()=>page.waitForFunction(()=>[...document.querySelectorAll('#themes img')].every(t=>t.naturalWidth===240));
  assert.equal(await page.locator('#themes img').count(),9);await thumbs();
  if(extra){
   for(const [i,kind] of ['meadow','garden','abyss','lagoon'].entries()){
    await change('#'+kind,'scene',i+24);
    assert.equal(await page.locator('#themes img').count(),1);await thumbs();
   }
   await change('[data-style="7"]','style',7);
  }
  await change('[data-style="2"]','style',2);
  await page.click('#tab-interact');
  await page.click('#cast');
  await page.waitForFunction(()=>S.activity===2&&!busy);
  await moving();
  assert.equal(posted.at(-1),'cast');
  assert(await page.isVisible('#caption'));
  assert.equal(hits['/screen'],undefined,'有意外的全屏回退请求');
  assert.equal(hits['/plate'],undefined,'C3 应直接使用图集还原场景');
  for(const path of ['/viewer','/sprites'])assert.equal(hits[path],1,path);
  if(box){
   const $=sel=>page.locator(sel),ready=()=>page.waitForFunction(()=>!busy&&online);
   const press=async(sel,cmd)=>{await page.click(sel);await ready();assert.equal(posted.at(-1),cmd)};
   assert.deepEqual(await $('#play option').allTextContents(),expanded?['赛博鱼缸','赛博烟花','赛博农场','赛博萌宠','赛博草原','赛博星海','赛博夜市','赛博之城','信仰之光']:['赛博鱼缸','赛博烟花','赛博农场','赛博草原','赛博星海','赛博夜市']);
   await page.click('#tab-global');
   assert.deepEqual(await $('#global .panelFold').allTextContents(),['自动播放','免打扰模式','屏幕显示']);
   await press('#screenModes button:last-child','screenMode\n2');
   await press('#tour','box\n7\n0\n0');
   const games=[[1,15],[2,6],[4,6],[5,24],[6,12]];
   if(expanded)games.push([3,18],[7,8],[8,6]);
   for(const [i,count] of [...games,[0,0]]){
    await $('#play').selectOption(String(i));
    await page.waitForFunction(i=>!busy&&S.game.mode===i&&stream?.ready,i);
    if(!i)break;
    await page.click('#tab-pets');
    assert.equal(await $('#boxThings button').count(),count);
    await press('#boxThings button','box\n3\n6\n0');
    await page.click('#tab-layout');
    const backgrounds=[0,6,6,9,6,1,6,7,13][i];
    assert.equal(await $('#boxScenes button').count(),backgrounds);
    if(i!==5)await press('#boxScenes button:last-child','box\n1\n'+(backgrounds-1)+'\n0');
    await press('#boxStyles button:last-child','box\n2\n2\n0');
    await page.click('#tab-interact');
    assert.equal(await $('#boxActions button').count(),8);
    await press('#boxActions button:last-child','box\n5\n7\n0');
    await press('#boxExtra','box\n4\n0\n0');
    assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth&&$('pane').scrollWidth<=$('pane').clientWidth+1))
   }
   assert.ok(hits['/screen']>=games.length);
   await moving();await page.click('#tab-global');
   assert.equal(await $('#screenModes .sel').textContent(),'黑屏');
   await press('#screenModes button:first-child','screenMode\n0');
   console.log((expanded?'九':'六')+'玩法切换、模式控制、实屏取帧、全局设置与鱼缸预览恢复通过')
  }
  await options.verify?.(page,state,moving);
  assert.deepEqual(errors,[]);
  console.log((options.label||name)+' 通过预览、切景、换画风和抛竿。'+(extra?20:14)+' 种宠物的 240 和 480 像素绘制均已验证，WASM '+wasm.length+' B，图集 '+sprites.length+' B');
 }catch(e){if(errors.length)console.error(errors);throw e}
 finally{await context.close()}
}
module.exports={check};
if(require.main===module)(async()=>{
 assert(process.argv.length>2,'请传入构建副本路径');
 const browser=await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH||undefined,
  args:['--no-proxy-server','--disable-background-networking','--disable-sync','--host-resolver-rules=MAP * ~NOTFOUND']});
 try{for(const dir of process.argv.slice(2))await check(browser,dir)}
 finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
