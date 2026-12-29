// 观测实机网页真正画到 canvas 的帧数，不发控制命令，保留当前场景。
// node docs/development/checks/preview.cjs http://192.168.4.1/ 18
'use strict';
const {chromium}=require('playwright-core');
const url=new URL(process.argv[2]),seconds=Number(process.argv[3]||18);
if(url.protocol!=='http:'||url.username||url.password||url.pathname!=='/'||url.search||url.hash||
   !(seconds>=5&&seconds<=90))throw Error('请提供板载控制台根地址和 5～90 秒采样时长');
const median=a=>a.sort((x,y)=>x-y)[a.length>>1];
(async()=>{
 const browser=await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH,
   args:['--no-proxy-server','--disable-background-networking','--disable-renderer-backgrounding']});
 try{
  const page=await browser.newPage({viewport:{width:390,height:844},isMobile:true,hasTouch:true,locale:'zh-CN'});
  page.setDefaultTimeout(15000);
  const errors=[];
  page.on('pageerror',e=>errors.push(e.message));
  page.on('response',r=>{if(r.status()>=400)errors.push(r.status())});
  await page.goto(url.href,{waitUntil:'domcontentloaded'});
  await page.waitForFunction(()=>typeof online!=='undefined'&&online&&stream?.ready&&S.game);
  await page.evaluate(()=>{
    if(stream.live)throw Error('仅测实屏同步。请在控制台选择星海或其他实屏玩法。');
    window.framesShown=[];const show=display;
    display=image=>{show(image);framesShown.push([S.fps10,stream.baseId,S.game.mode,S.brightness])};
    performance.setResourceTimingBufferSize(6000);
  });
  await page.waitForTimeout(1600);
  const start=await page.evaluate(()=>{performance.clearResourceTimings();framesShown.length=0;return performance.now()});
  await page.waitForTimeout(seconds*1000);
  const {frames,dt,requests}=await page.evaluate(t=>({
    dt:performance.now()-t,frames:framesShown,
    requests:performance.getEntriesByType('resource').filter(r=>r.name.includes('/screen?delta='))
      .map(r=>[r.responseStart-r.startTime,r.responseEnd-r.responseStart,r.encodedBodySize,r.startTime,r.responseEnd])
  }),start);
  if(!requests.length||!frames.length||errors.length)throw Error('预览异常 '+errors.join(','));
  if(frames.some(f=>f[2]!==frames[0][2]||f[3]!==frames[0][3]))throw Error('采样期间玩法或亮度有变化');
  const gaps=requests.slice(1).map((r,i)=>r[3]-requests[i][4]);
  console.log('玩法',frames[0][2],'亮度',frames[0][3],'%','采样',Math.round(dt),'ms');
  console.log('网页',frames.length,'帧，平均',(frames.length*1000/dt).toFixed(2),'帧/秒，实屏读数中位数',
    median(frames.map(f=>f[0]))/10,'帧/秒');
  console.log('首字节、接收、帧间等待中位数（ms）',...[0,1].map(i=>median(requests.map(r=>r[i])).toFixed(1)),
    gaps.length?median(gaps).toFixed(1):'无');
  console.log('传输中位数',median(requests.map(r=>r[2])),'字节，整帧',requests.filter(r=>r[2]===115208).length,'次');
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
