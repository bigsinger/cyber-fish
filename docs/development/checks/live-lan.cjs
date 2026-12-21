// 从局域网读取实机预览。拒绝修改与外部请求，不录制任何图像。
const {chromium}=require('playwright-core');
const assert=require('node:assert/strict');
const url=new URL(process.argv[2]);
const duration=Number(process.argv[3]||10);
assert(Number.isInteger(duration)&&duration>=5&&duration<=600);
assert(url.protocol==='http:'&&!url.username&&!url.password&&url.pathname==='/');
(async()=>{
 const browser=await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH||undefined,
   args:['--no-proxy-server','--disable-background-networking','--disable-sync']});
 try{
  const p=await browser.newPage({viewport:{width:390,height:844}});
  const errors=[];
  let packets=0;
  p.on('pageerror',e=>errors.push(e.message));
  // 在浏览器内读取时间戳，不再经自动化通道搬运所有响应。
  p.on('response',r=>{if(r.url().endsWith('/motion')&&r.status()===200)packets++});
  await p.route('**/*',async route=>{
   const r=route.request();
   if(new URL(r.url()).origin!==url.origin)return route.abort();
   // 控制台可能自动校时。仅返回状态，确保这次测量没有写操作。
   if(r.method()!=='GET'){
    if(r.postData()?.startsWith('settime\n'))return route.fulfill({response:await p.request.get(url.origin+'/state')});
    return route.abort();
   }
   return route.continue();
  });
  await p.addInitScript(()=>{
    const put=CanvasRenderingContext2D.prototype.putImageData;
    window.samples=[];
    window.reboots=0;
    const response=Response.prototype.arrayBuffer;
    Response.prototype.arrayBuffer=async function(){
      const body=await response.call(this);
      if(this.url.endsWith('/motion')&&body.byteLength>=8){
        const stamp=new DataView(body).getUint32(4,true);
        if(window.stamp!==undefined&&((stamp-window.stamp)>>>0)>0x7fffffff)window.reboots++;
        window.stamp=stamp;
      }
      return body;
    };
    CanvasRenderingContext2D.prototype.putImageData=function(frame,...args){
      if(this.canvas.id==='frame'){
        const a=new Uint32Array(frame.data.buffer,frame.data.byteOffset,frame.data.byteLength/4);
        let hash=0;
        for(let i=0;i<a.length;i++)hash=Math.imul(hash^a[i],16777619);
        samples.push([performance.now(),hash]);
      }
      return put.call(this,frame,...args);
    };
  });
  const t=Date.now();
  await p.goto(url.href,{waitUntil:'domcontentloaded'});
  await p.waitForFunction(()=>document.querySelector('#rates').textContent.includes('网页'),null,{timeout:35000});
  console.log('首次显示帧率用时',Date.now()-t,'ms');
  const start=packets;
  await p.evaluate(()=>{window.samples=[]});
  const rates=[];
  for(let s=0;s<duration;s++){
   await p.waitForTimeout(1000);
   rates.push(await p.locator('#rates').innerText());
  }
  const frames=await p.evaluate(()=>window.samples);
  const delta=frames.filter((a,i)=>!i||a[1]!==frames[i-1][1]);
  const seconds=(frames.at(-1)[0]-frames[0][0])/1000;
  const fps=a=>((a.length-1)/seconds).toFixed(1);
  console.log('每秒位置包',((packets-start)/seconds).toFixed(1),'绘制',fps(frames),'实际相邻画面变化',fps(delta));
  if(duration<=10)console.log(rates.join(' / '));
  const stats=rates.map(s=>parseFloat(s.split('实屏 ')[1])).filter(x=>x>0).sort((a,b)=>a-b);
  console.log('有效实屏读数',stats.length,'共',duration,'次，最小值、中位数和最大值',
              stats[0],stats[Math.floor(stats.length/2)],stats.at(-1));
  const sync=await p.evaluate(()=>[window.stamp,window.reboots]);
  console.log('最新板端时间戳',sync[0],'向后跳变',sync[1]);
  assert(sync[0]>0&&sync[1]===0,'预览期间板端时间戳异常');
  assert(stats.length>duration*.9,'实屏帧率缺失');
  assert.equal(await p.locator('#quality').count(),0);
  assert.equal(await p.locator('#frame').getAttribute('width'),'480');
  assert.equal(await p.locator('#capture').isEnabled(),true);
  assert(delta.length>100);
  assert.deepEqual(errors,[]);
 }finally{await browser.close()}
})().catch(e=>{console.error(e.message);process.exitCode=1});
