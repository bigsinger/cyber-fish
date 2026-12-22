// node docs/development/checks/live-ui.cjs <构建副本>
// 只模拟鱼缸的 HTTP 接口，浏览器运行构建副本的页面、图集和 WebAssembly。
const assert=require('node:assert/strict');
const {resolve}=require('node:path');
const {readFileSync}=require('node:fs');
const {gunzipSync}=require('node:zlib');
const {chromium}=require('playwright-core');
const root=resolve(process.argv[2]||process.cwd()),origin='http://aquarium.test';
const wasm=readFileSync(resolve(root,'viewer/viewer.wasm'));
const sprites=gunzipSync(readFileSync(resolve(root,'viewer/sprites.gz')));
const plate=readFileSync(resolve(root,'art/themes.bin')).subarray(0,240*240*2);
const policy=readFileSync(resolve(root,'src/remote.h'),'utf8').match(/"Content-Security-Policy",\s*"([^"]+)"/)[1];
const wait=ms=>new Promise(done=>setTimeout(done,ms));

// 对应 src/motion.h 的版本 1，无留言、单条鱼。坐标和摆尾随板端时间变化。
function sample(ms){
 const b=Buffer.alloc(819),t=ms*.001;
 b.set([4,0,1,1]);b.writeUInt32LE(ms,4);
 b.writeInt32LE(-1,12);b.writeInt32LE(-1,20); // 未咬钩、未睡眠
 b.writeFloatLE(t,24);b.writeFloatLE(-1,36);b[89]=100;
 const fish=116;
 b.writeUInt32LE(1,fish);
 [115+60*Math.sin(t),108+13*Math.cos(t),66,0,.08,6*t,-1,0]
  .forEach((v,i)=>b.writeFloatLE(v,fish+4+i*4));
 b[fish+38]=70;
 return b;
}

// 模拟屏显与动画刻意不同，验证 PNG 的实际像素、原生尺寸和 RGB565 字节序。
const screen=Buffer.alloc(240*240*2);
for(let i=0;i<240*240;i++)screen.writeUInt16LE([0xf800,0x07e0,0x001f][Math.floor(i/19200)],2*i);
async function verifyPNG(page){
 const [download]=await Promise.all([page.waitForEvent('download'),page.click('#capture')]);
 try{
  assert.match(download.suggestedFilename(),/^cyber-fish-\d+\.png$/);
  const parts=[];
  for await(const chunk of await download.createReadStream())parts.push(chunk);
  const result=await page.evaluate(async bytes=>{
   const img=await createImageBitmap(new Blob([new Uint8Array(bytes)],{type:'image/png'}));
   const canvas=document.createElement('canvas');
   canvas.width=img.width;canvas.height=img.height;
   const ctx=canvas.getContext('2d');ctx.drawImage(img,0,0);
   const rgb=ctx.getImageData(0,0,canvas.width,canvas.height).data;
   for(let i=0;i<rgb.length;i+=4){
    const channel=Math.floor(i/(19200*4));
    if(rgb[i+channel]!==255||rgb[i+(channel+1)%3]||rgb[i+(channel+2)%3]||rgb[i+3]!==255)return false;
   }
   return [img.width,img.height];
  },Array.from(Buffer.concat(parts)));
  assert.deepEqual(result,[240,240]);
 }finally{await download.delete()}
}

// 量测实际边界和点击目标，避免方屏被拉伸、工具被固定菜单遮挡。
async function checkLayout(p,mobile,posted){
 const screens=mobile?[[320,568,320],[375,667,375],[430,932,430],[844,390,250],[768,1024,430],[390,844,390]]:
  [[840,760,415],[1366,768,510],[1920,1080,720],[1200,844,590]];
 const original=await p.locator('#frame').elementHandle();
 for(const [width,height,minimum] of screens){
  await p.setViewportSize({width,height});
  const layout=await p.evaluate(()=>{
   window.scrollTo(0,0);
   const canvas=document.getElementById('frame').getBoundingClientRect();
   const nav=document.getElementById('nav').getBoundingClientRect();
   const blocked=Array.from(document.querySelectorAll('#frame,.tools button')).filter(el=>{
    const b=el.getBoundingClientRect();
    return b.top<0||b.left<0||b.right>innerWidth+1||b.bottom>innerHeight+1||(b.right>nav.left&&b.bottom>nav.top+1)||
     !el.contains(document.elementFromPoint(b.x+b.width/2,b.y+b.height/2));
   });
   const rail=document.getElementById('rail').getBoundingClientRect();
   return {left:canvas.left,right:canvas.right,gap:rail.top-canvas.bottom,across:rail.left-canvas.right,size:canvas.width,square:Math.abs(canvas.width-canvas.height)<1,
    overflow:document.documentElement.scrollWidth>innerWidth,blocked:blocked.map(el=>el.id||el.textContent)};
  });
  const label=width+'×'+height;
  assert(layout.size>=minimum&&layout.square&&!layout.overflow,label+' 画面尺寸异常');
  if(width<=430){
   assert.equal(layout.left,0,label+' 左侧有空白');
   assert.equal(layout.right,width,label+' 右侧有空白');
   assert.equal(layout.gap,0,label+' 预览与工具栏有间隙');
  }else if(height<=550&&width>=580){
   assert.equal(layout.left,0,label+' 横屏左侧有空白');
   assert.equal(layout.across,0,label+' 横屏工具栏有间隙');
  }
  assert.deepEqual(layout.blocked,[],label+' 控件被遮挡');
  await p.click('#expand');
  await p.waitForSelector('#cinema[open] #frame');
  const enlarged=await original.evaluate((el,before)=>{
   const exit=document.getElementById('shrink'),b=exit.getBoundingClientRect(),f=el.getBoundingClientRect();
   // 近方形窗口把退出按钮排在画布下方，预留 64 像素。
   return f.width>=before-1&&f.width>=Math.min(innerHeight-64,innerWidth)-1&&Math.abs(f.height-f.width)<1&&
    (b.right<=f.left||b.left>=f.right||b.top>=f.bottom||b.bottom<=f.top)&&
    exit.contains(document.elementFromPoint(b.x+b.width/2,b.y+b.height/2));
  },layout.size);
  assert(enlarged,label+' 放大画布或退出按钮异常');
  const samples=await p.evaluate(()=>window.framesSeen);
  await p.waitForFunction(n=>window.framesSeen>n,samples);
  if(mobile)await p.click('#shrink');else await p.keyboard.press('Escape');
  await p.waitForSelector('#stage #frame');
  assert(await original.evaluate(el=>el===document.getElementById('frame')));
 }
 assert.deepEqual(posted,[],'放大或退出不能触发投喂');
 await original.dispose();
}

async function check(browser,width){
 const mobile=width<840;
 const p=await browser.newPage({viewport:{width,height:844},isMobile:mobile,hasTouch:mobile,
  locale:'zh-CN',serviceWorkers:'block'});
 p.setDefaultTimeout(9000);
 const state={live:1,build:'test10',fps10:382,scene:4,style:0,activity:0,automatic:true,visiting:false,
  caught:0,escaped:0,result:0,kind:0,reply:0,demo:0,design:0,clock:0,cycle:0,whale:0,sleep:0,shake:0,synced:1,
  widgetMask:0,positions:[2,0,1],weather:{place:'',status:0,code:-1,temp:0,age:-1},
  setup:false,net:2,ip:'',oxygen:100,air:0,meeting:0,angle:0,mirror:0,brightness:100,locked:0,saved:1,
  assets:1,scan:0,nearby:[],tankLimit:9,boxLimit:20,tank:[[1,0,0,1,0,6,70,'']],box:[],
  styleCycle:0,sceneMinutes:60,styleMinutes:30,notes:{mask:4,minutes:5,shuffle:0,enabled:0,folder:2,direction:4,playing:-1,index:-1,heading:-1,rev:1,count:8,next:0,wait:300,writable:1}};
 const errors=[],posted=[],hits={},fixed={'/viewer':wasm,'/sprites':sprites,'/plate':plate};
 let stamp=1000,freeze=false,failures=0;
 p.on('pageerror',e=>errors.push(e.message));
 await p.route('**/*',async route=>{
  const req=route.request(),url=new URL(req.url()),path=url.pathname;
  try{
   assert.equal(url.origin,origin);
   const resource=fixed[path];
   if(state.locked&&(resource||['/motion','/screen','/state','/notes','/control'].includes(path))&&
      req.headers()['x-pin']!=='123456')return route.fulfill({status:401,body:'pin'});
   hits[path]=(hits[path]||0)+1;
   if(req.method()==='POST'){
    assert.equal(path,'/control');assert.equal(req.headers()['x-lagoon'],'1');
    posted.push(req.postData());return route.fulfill({json:state});
   }
   assert.equal(req.method(),'GET');
   if(resource||['/motion','/screen','/state','/notes'].includes(path))
    assert.equal(url.searchParams.get('v'),resource&&!state.locked?state.build:null,
    '仅未锁定的静态渲染资源使用构建版本 '+path);
   if(path==='/state')return route.fulfill({json:state});
   if(path==='/notes')return route.fulfill({json:{rev:1,used:0,names:['我的留言','爱人表白','为自己加油','英语单词','生活关怀','晚安好梦'],lists:[[],...Array(5).fill(Array(8).fill('早安'))]}});
   if(path==='/motion'){
    if(failures>0){failures--;return route.abort('connectionfailed')}
    if(!freeze)stamp+=65;
    const frame=sample(stamp);
    frame[0]=state.scene;
    return route.fulfill({body:frame});
   }
   if(path==='/screen')return route.fulfill({body:screen});
   if(path==='/plate')assert(['4','1'].includes(url.searchParams.get('id')));
   if(path==='/themes/r1.webp'&&url.searchParams.has('v'))return route.fulfill({body:'broken'});
   if(resource)return route.fulfill({body:resource});
   const headers=path==='/'?{'Content-Security-Policy':policy}:{};
   return route.fulfill({path:resolve(root,'web',path==='/'?'index.html':path.slice(1)),headers});
  }catch(e){errors.push(e.message);return route.abort()}
 });
 // 只统计实际交给预览画布的区域，跳过同一块 WASM 内存中的其他内容。
 await p.addInitScript(()=>{
  const put=CanvasRenderingContext2D.prototype.putImageData;
  window.framesSeen=0;window.changes=0;
  let previous;
  CanvasRenderingContext2D.prototype.putImageData=function(image,...args){
   if(this.canvas.id==='frame'){
    window.framesSeen++;
    if(image.width===480){
     const a=new Uint32Array(image.data.buffer,image.data.byteOffset,image.data.byteLength/4);
     let hash=0;
     for(let i=0;i<a.length;i+=7)hash=Math.imul(hash^a[i],16777619);
     if(hash!==previous)window.changes++;
     previous=hash;
    }
   }
   return put.call(this,image,...args);
  };
 });
 const live=()=>p.waitForFunction(()=>document.getElementById('frame').width===480&&
  !document.getElementById('capture').disabled&&document.getElementById('rates').textContent.includes('网页'));
 const fallback=()=>p.waitForFunction(()=>document.getElementById('frame').width===240&&
  !document.getElementById('capture').disabled&&document.getElementById('shot').textContent.includes('实屏'));
 const paused=async()=>{
  await wait(100);
  const before=[hits['/motion'],await p.evaluate(()=>window.framesSeen)];
  await wait(260);
  assert.deepEqual([hits['/motion'],await p.evaluate(()=>window.framesSeen)],before);
 };
 await p.goto(origin+'/');await live();
 assert.equal(await p.locator('.camera select,#quality').count(),0);
 assert.equal(await p.evaluate(()=>document.documentElement.scrollWidth),width);
 assert.match(await p.innerText('#rates'),/网页 \d+ · 实屏 38.2 帧\/秒/);
 await p.waitForFunction(()=>window.changes>5);
 assert(!hits['/screen'],'正常启动不拉取实屏整帧');
 await checkLayout(p,mobile,posted);

 const rect=await p.locator('#frame').boundingBox();
 const tap=[rect.x+rect.width/4,rect.y+rect.height/2];
 const sent=p.waitForRequest(r=>r.url()===origin+'/control');
 if(mobile)await p.touchscreen.tap(...tap);else await p.mouse.click(...tap);
 await sent;await p.waitForSelector('#capture:enabled');
 assert.equal(posted.length,1);assert.match(posted[0],/^tap\n(59|60)$/);
 await verifyPNG(p);assert.equal(hits['/screen'],1);

 // 单个丢包不应切换到整帧。连丢后应自动恢复，无须切换页面。
 const dropped=p.waitForEvent('requestfailed',r=>r.url()===origin+'/motion');
 failures=1;await dropped;
 await p.waitForResponse(r=>r.url()===origin+'/motion'&&r.ok());
 assert.equal(hits['/screen'],1);
 failures=Infinity;await fallback();
 assert(!/网页/.test(await p.innerText('#rates')));
 failures=0;await live();

 for(const target of ['pets','layout','components','interact','settings']){
  const n=await p.evaluate(()=>window.framesSeen);
  await p.click('[data-tab='+target+']');await live();
  await p.waitForFunction(v=>window.framesSeen>v+1,n);
 }
 assert.deepEqual(['/viewer','/sprites','/plate'].map(path=>hits[path]),[1,1,1]);
 if(mobile){
  // 在远离宠物的海床上检查相邻采样，避免把 240 像素方格误判为高清。
  state.scene=0;
  await p.waitForFunction(()=>stream.scene===0&&stream.ready);
  const edges=await p.evaluate(()=>{
   const plate=assets.plates.get(0);
   if(!(plate instanceof Uint16Array)||plate.length!==480*480)return -1;
   const pixels=document.querySelector('#frame').getContext('2d').getImageData(0,340,480,130);
   const rgb=new Uint32Array(pixels.data.buffer);
   let different=0;
   for(let i=0;i<rgb.length;i+=2)if(rgb[i]!==rgb[i+1])different++;
   return different;
  });
  assert(edges>300,'高清底图应包含更细的边缘采样');
  assert.equal(hits['/plate'],1);
  state.scene=1;
  await p.waitForFunction(()=>stream.scene===1&&stream.ready);
  assert.equal(hits['/plate'],2,'高清图片损坏应恢复原屏底图');
  state.scene=4;
  await p.waitForFunction(()=>stream.scene===4&&stream.ready);
  console.log('仿真原图、底图缺失回退与像素场景切换通过，海床独立采样点',edges);
  // 固件持续应答同一时间戳，也必须停止计数和重绘。
  freeze=true;await p.waitForFunction(()=>document.getElementById('shot').textContent==='等待鱼缸数据');
  const frames=await p.evaluate(()=>window.framesSeen);
  await wait(240);assert.equal(await p.evaluate(()=>window.framesSeen),frames);
  assert.equal(await p.innerText('#rates'),'');freeze=false;await live();
  await p.evaluate(()=>{
   Object.defineProperty(document,'hidden',{value:true,configurable:true});
   document.dispatchEvent(new Event('visibilitychange'));
  });
  await paused();
  await p.evaluate(()=>{delete document.hidden;document.dispatchEvent(new Event('visibilitychange'))});
  await live();
  await p.click('#expand');
  state.locked=1;await p.waitForSelector('#pin');await paused();
  assert.equal(await p.locator('#cinema[open]').count(),0);
  await p.waitForSelector('#stage #frame',{state:'attached'});
  await p.fill('#pin','123456');await p.click('#auth button');await live();
  assert.deepEqual(['/viewer','/sprites','/plate'].map(path=>hits[path]),[2,2,3]);
 }else{
  await p.addInitScript(()=>{Object.defineProperty(window,'WebAssembly',{value:undefined})});
  await p.reload();await fallback();
  assert.equal(hits['/viewer'],1);
 }
 assert.deepEqual(errors,[]);
 console.log(width+'px 已验证横竖屏布局、放大与退出、480 动画、投喂坐标、240 实屏 PNG、短暂重试、自动恢复和暂停重进。');
 await p.close();
}

(async()=>{
 const browser=await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH||undefined,
  args:['--no-proxy-server','--disable-background-networking','--disable-sync']});
 try{await Promise.all([390,1200].map(width=>check(browser,width)))}
 finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
