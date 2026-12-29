// S3 原生玩法与独立场景实测的浏览器端。配合 s3-benchmark.py 使用，串口采样由 Python 完成。
// 依赖 Node.js 20+、playwright-core、Chromium。可用 CHROME_PATH 指定 Chrome。
// 预览为 390 × 844 手机视口，预热 3 秒后记录 9.2 秒。独立运行时切换后等 8.5 秒。
// fps 为设备上报的最近一段实屏帧率，sram、psram 按字节计，min 是开机至今的低水位。
// web 为相邻主画布内容抽样不同的帧数/秒，submitted 包括重复提交，不等于显示器刷新率。
// gaps 为不同帧的间隔中位数、P95、最大值（毫秒）。rx 和 kb 分别是二进制响应数/秒和
// 十进制 kB/s，requests 统计各路径发起的请求次数，responses 统计成功读取的数据包数。
// 也可单独运行本文件，用 --preview --modes 9 --trace 对当前独立场景逐像素统计 24 秒。
// --webkit 测桌面 WebKit 的移动视口，--fallback 模拟不支持 WebAssembly 的浏览器。
// openMs 是首次导航至第一次主画布提交的时间，包含网页初始化，后续玩法不再记录。
// --modes 9 只读当前 SCN3 场景，不切换槽位。receiveMs 是预览请求至读完响应的中位数与 P95，
// canvasMs 只计 putImageData。kb 不含 HTTP 头、/state 和 /bundle 的资源请求。
// drawMax 是最长提交间隔。solidMax 和 activeMax 分别是纯色和非纯色画面最长停留时间，单位毫秒。
// JSON 不记录网络地址、访问码、留言或宠物信息。只允许写入玩法切换，退出时尝试恢复。
'use strict';
const fs=require('node:fs');
const {parseArgs}=require('node:util');
const {isIPv4}=require('node:net');
const {setTimeout:wait}=require('node:timers/promises');
const {values:args}=parseArgs({options:{
 url:{type:'string'},out:{type:'string'},modes:{type:'string',default:'0,1,2,3,4,5,6,7,8'},
 solo:{type:'boolean'},preview:{type:'boolean'},trace:{type:'boolean'},webkit:{type:'boolean'},fallback:{type:'boolean'},seconds:{type:'string'}
}});
const pin=process.env.CYBERBOX_PIN||'';
const modes=args.modes.split(',').map(Number);
let origin,host,interrupted=false,sceneKey;
const currentScene=args.modes==='9';
function validate(){
 if(args.seconds!==undefined&&(!Number.isFinite(+args.seconds)||+args.seconds<6||+args.seconds>120||args.solo||args.trace))
  throw Error('--seconds 允许指定 6 至 120 秒的预览采样时间，不能用于独立运行和逐像素统计');
 if(!args.url||!args.out||!currentScene&&!/^[0-8](,[0-8])*$/.test(args.modes)||args.solo&&args.preview)
  throw Error('请指定 --url、--out，原生编号 0 至 8，单独指定 9 测当前独立场景。--solo 和 --preview 互斥');
 const u=new URL(args.url);
 if(u.protocol!=='http:'||u.username||u.password||u.port||u.pathname!=='/'||u.search||u.hash||!isIPv4(u.hostname))
  throw Error('请指定设备的 HTTP 局域网 IPv4 地址，省略端口和路径');
 host=u.hostname;origin=u.origin;
 const [a,b]=host.split('.').map(Number);
 if(!(a===10||a===172&&b>=16&&b<=31||a===192&&b===168))
  throw Error('仅支持局域网内的赛博盒子');
 if(pin&&!/^\d{6}$/.test(pin))throw Error('CYBERBOX_PIN 应为六位数字');
}
function check(s,m){
 // game、quiet 和两种堆的统计仅由 S3 提供。避免以应用镜像大小推断板型。
 if(s.c3||s.esp8266||!s.game?.ready||!s.quiet||!(s.resources?.sram?.total>0)||
    !(s.resources?.psram?.total>0)||!Number.isInteger(s.game.mode)||s.game.mode<0||s.game.mode>(currentScene?9:8)||
    (s.ip!==host&&host!=='192.168.4.1'))throw Error('目标并非已就绪的 S3 固件，已中止');
 if(currentScene){
  const g=s.game,key=g.bundle+':'+s.bundles?.revision;
  if(g.mode!==9||g.scene?.fault!==0||!s.bundles?.ready||sceneKey&&sceneKey!==key)
   throw Error('请先切换到要测试的独立场景，测试时请勿切换或更新');
  sceneKey=key;
 }
 if(s.paused)throw Error('设备当前黑屏暂停，请先恢复显示');
 if(m!=null&&s.game.mode!==m)throw Error('玩法与目标不符，请勿同时操作控制台');
 return s
}
async function query(m=null){
 if(currentScene)m=null;
 for(let j=0;;j++){
  let r;
  try{
   r=await fetch(origin+(m==null?'/state':'/control'),{method:m==null?'GET':'POST',redirect:'error',
    headers:{'X-Lagoon':'1','Content-Type':'text/plain',...(pin?{'X-Pin':pin}:{})},
    body:m==null?undefined:'box\n0\n'+m+'\n0',signal:AbortSignal.timeout(6500)});
  }catch(e){if(j===3)throw Error('无法连接指定设备');await wait(300);continue}
  if(r.status===401)throw Error('访问码无效，请检查 CYBERBOX_PIN');
  if(!r.ok)throw Error('设备返回 HTTP '+r.status);
  return check(await r.json(),m)
 }
}
function snapshot(s){
 const g=s.game;
 return {mode:g.mode,bg:g.mode?g.bg:s.scene,style:g.mode?g.style:s.style,mask:g.mask,extra:g.extra,
  props:g.props.length,fx:g.fx,fest:g.fest,auto:s.automatic,app:s.resources.app,dma:s.dma,
  renderUs:s.renderUs,spiUs:s.spiUs,gapUs:s.gapUs,paused:s.paused,
  quiet:s.quiet.active,fps:s.fps10/10,sram:s.resources.sram,psram:s.resources.psram}
}
// 注入到测试页，在浏览器内统计，不经 Playwright 路由逐包转发。
function instrument({pin,trace,fallback}){
 if(fallback)Object.defineProperty(window,'WebAssembly',{value:undefined});
 const send=window.fetch,read=Response.prototype.arrayBuffer,put=CanvasRenderingContext2D.prototype.putImageData;
 const path=u=>new URL(u,location.href).pathname;
 const sent=new WeakMap();
 const reset=()=>{
  const counters=()=>({screen:0,motion:0,world:0});
  window.bench={latency:[],paint:[],raf:0,pts:[],sizes:[],requests:counters(),responses:counters(),ts:performance.now()};
  return Date.now()
 };
 window.resetBench=reset;reset();
 // 与主画布同页、同时间窗计数，区分浏览器刷新节奏与绘制器漏帧。
 requestAnimationFrame(function count(){bench.raf++;requestAnimationFrame(count)});
 window.fetch=function(input,options={}){
  const u=new URL(input.url||input,location.href);
  if(u.origin!==location.origin)throw Error('测量时不访问外部网址');
  if((options.method||input.method||'GET').toUpperCase()!=='GET'){
   // 读状态代替控制台自动校时，避免改动时区、时钟或访问设置。
   if(u.pathname!=='/control'||!/^box\n0\n[0-8]\n0$/.test(options.body)){
    input='/state';options={signal:options.signal,cache:'no-store'}
   }
  }
  const k=u.pathname.slice(1);
  if(Object.hasOwn(bench.requests,k))bench.requests[k]++;
  if(pin)options={...options,headers:{...options.headers,'X-Pin':pin}};
  const start=performance.now();
  return send.call(this,input,options).then(r=>{if(Object.hasOwn(bench.requests,k))sent.set(r,start);return r})
 };
 Response.prototype.arrayBuffer=async function(){
  const data=await read.call(this),k=path(this.url).slice(1);
  if(this.ok&&Object.hasOwn(bench.responses,k)){bench.responses[k]++;bench.sizes.push(data.byteLength);const t=sent.get(this);if(t>=bench.ts)bench.latency.push(performance.now()-t)}
  return data
 };
 CanvasRenderingContext2D.prototype.putImageData=function(f,...args){
  const start=performance.now(),r=put.call(this,f,...args);
  if(this.canvas.id==='frame'){
   window.benchFirst??=performance.now();
   bench.paint.push(performance.now()-start);
   const a=new Uint32Array(f.data.buffer,f.data.byteOffset,f.data.byteLength/4);
   let h=0;
   for(let i=0;i<a.length;i+=trace?1:7)h=Math.imul(h^a[i],16777619);
   if(trace){
    let solid=true;
    for(let j=1;j<a.length;j++)if(a[j]!==a[0]){solid=false;break}
    bench.pts.push([performance.now(),h,solid])
   }else bench.pts.push([performance.now(),h])
  }
  return r
 }
}
function result(){
 const {pts,sizes,requests,responses,ts}=window.bench,dur=performance.now()-ts;
 const real=pts.filter((a,i)=>!i||a[1]!==pts[i-1][1]).map(a=>a[0]);
 const gaps=real.slice(1).map((t,i)=>t-real[i]).sort((a,b)=>a-b);
 const fps=a=>+(a.length*1000/dur).toFixed(2);
 const percentiles=a=>{
  a.sort((x,y)=>x-y);
  return [.5,.95].map(p=>+(a[Math.floor((a.length-1)*p)]||0).toFixed(2))
 };
 const detail={receiveMs:percentiles(bench.latency),canvasMs:percentiles(bench.paint)};
 if(pts.length&&pts[0].length===3){
  let at=0;
  detail.drawMax=detail.solidMax=detail.activeMax=0;
  for(let i=1;i<pts.length;i++){
   detail.drawMax=Math.max(detail.drawMax,pts[i][0]-pts[i-1][0]);
   if(pts[i][1]===pts[at][1]&&i+1<pts.length)continue;
   const key=pts[at][2]?'solidMax':'activeMax';
   detail[key]=Math.max(detail[key],pts[i][0]-pts[at][0]);
   at=i
  }
 }
 return {...detail,dur:+dur.toFixed(1),raf:bench.raf,web:fps(real),submitted:fps(pts),frames:real.length,
  gaps:[.5,.95,1].map(p=>Math.round(gaps[Math.floor((gaps.length-1)*p)]||0)),
  rx:fps(sizes),kb:+(sizes.reduce((a,b)=>a+b,0)/dur).toFixed(1),requests,responses,
  side:frame.width,live:!!stream?.live,world:!!stream?.world,errors:stream?.errors}
}
async function main(){
 validate();
 const rows=[],file=args.out+'.json';
 if(fs.existsSync(file))throw Error('输出文件已存在，请更换 --out');
 const init=await query();
 fs.writeFileSync(file,'[]\n',{flag:'wx'});
 function save(row){
  rows.push(row);fs.writeFileSync(file,JSON.stringify(rows,null,2)+'\n');
  console.log(row.phase,row.mode,row.bg,row.style,row.fps,row.sram?.free,row.psram?.free,row.web??'',row.error||'')
 }
 let browser;
 const stop=()=>{interrupted=true;process.exitCode=130};
 process.once('SIGINT',stop);process.once('SIGTERM',stop);
 try{
  if(!args.preview)for(const m of modes){
   if(interrupted)return;
   await query(m);
   const start=Date.now();
   await wait(8500);
   const state=check(await query(),m);
   save({start,end:Date.now(),phase:'solo',...snapshot(state)})
  }
  if(args.solo||interrupted)return;
  const {chromium,webkit}=require('playwright-core');
  browser=args.webkit?await webkit.launch({headless:true}):await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH,
   args:['--no-proxy-server','--disable-background-networking','--disable-sync','--disable-background-timer-throttling']});
  const page=await browser.newPage({viewport:{width:390,height:844},isMobile:true,hasTouch:true,deviceScaleFactor:2});
  let errors=0;
  page.on('pageerror',()=>errors++);
  await page.addInitScript(instrument,{pin,trace:!!args.trace,fallback:!!args.fallback});
  await page.goto(origin+'/',{timeout:70000,waitUntil:'domcontentloaded'});
  for(const m of modes){
   if(interrupted)return;
   try{
    await page.waitForFunction(()=>typeof S!=='undefined'&&S?.game&&online&&!busy,null,{timeout:20000});
    // 等页面初次校时让出控制权，避免 busy 使首个切换被忽略。
    for(let attempt=0;attempt<3;attempt++){
     const ok=await page.evaluate(async m=>{
      if(busy)return false;
      return S.game.mode===m||m!==9&&!!await command('box',0,m,0)
     },m);
     if(ok)break;
     await wait(350)
    }
    await page.waitForFunction(m=>S?.game?.mode===m&&stream?.ready&&online&&!busy,m,{timeout:47000});
    await wait(3000);
    const start=await page.evaluate(()=>window.resetBench());
    await wait(args.trace?24000:args.seconds===undefined?9200:1000*Number(args.seconds));
    const data=await page.evaluate(result),end=Date.now(),s=snapshot(check(await query(),m));
    const openMs=m===modes[0]&&m===init.game.mode?await page.evaluate(()=>Math.round(window.benchFirst)||null):undefined;
    save({phase:'web',...s,start,end,...data,openMs,engine:args.webkit?'webkit':'chromium',fallback:!!args.fallback})
   }catch(e){
    process.exitCode=1;
    save({phase:'web',mode:m,error:e.name==='TimeoutError'?'预览超时':'测量失败'});
    await page.reload({waitUntil:'domcontentloaded',timeout:60000})
   }
  }
  if(errors){console.warn('控制台脚本错误数',errors);process.exitCode=1}
 }finally{
  try{if(browser)await browser.close()}
  finally{
   const restored=await query(init.game.mode);
   console.log(currentScene?'已核对当前场景':'已切回初始玩法',restored.game.mode)
  }
 }
}
main().catch(e=>{
 console.error('测试中止',e.message?.match(/^[\u4e00-\u9fa5]/)?e.message:'请检查参数、输出目录、依赖与局域网连接');
 process.exitCode=1
});
