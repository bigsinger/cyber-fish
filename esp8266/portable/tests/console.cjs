// node tests/console.cjs <8266 构建副本> [<另一个构建副本> ...]
// 也可搭配 C3 的渲染器与图集，此时单独加载共享网页源码。所有请求在离线浏览器内截获。
const assert=require('node:assert/strict');
const {resolve}=require('node:path');
const {readFileSync}=require('node:fs');
const {chromium}=require('playwright-core');
const viewer=require('../../../esp32-c3/tests/console.cjs');
const profiles=require('../../../esp32-s3/docs/development/checks/profiles.cjs');

const screen=Buffer.alloc(240*240*2);
for(let i=0;i<57600;i++)screen.writeUInt16LE([0xf800,0x07e0,0x001f][Math.floor(i/19200)],i*2);
async function snapshot(page){
 const [file]=await Promise.all([page.waitForEvent('download'),page.click('#capture')]);
 try{
  const chunks=[];
  for await(const c of await file.createReadStream())chunks.push(c);
  const good=await page.evaluate(async data=>{
   const bitmap=await createImageBitmap(new Blob([new Uint8Array(data)],{type:'image/png'}));
   if(bitmap.width!==240||bitmap.height!==240)return false;
   const canvas=document.createElement('canvas');
   canvas.width=canvas.height=240;
   const c=canvas.getContext('2d');c.drawImage(bitmap,0,0);bitmap.close();
   const p=c.getImageData(0,0,240,240).data;
   for(let i=0;i<p.length;i+=4){
    const k=Math.floor(i/76800);
    if(p[i+k]!==255||p[i+(k+1)%3]||p[i+(k+2)%3]||p[i+3]!==255)return false;
   }
   return true;
  },[...Buffer.concat(chunks)]);
  assert(good,'截图与 240 × 240 RGB565LE 实屏不符');
 }finally{await file.delete()}
}

async function check(browser,dir){
 const name=readFileSync(resolve(dir,'.cyber-fish-work'),'utf8').trim();
 const extra=name.endsWith('-extra'),native=name.startsWith('8266-');
 const html=native?resolve(dir,'web/index.html'):resolve(__dirname,'../../../esp32-s3/web/index.html');
 const label='ESP8266 '+name;
 await profiles.check(browser,extra?2:1,390,{esp8266:true,html,web:resolve(dir,'web')});
 const external=[],sent=[];
 let shots=0,clocks=0;
 await viewer.check(browser,dir,{
  html,label,
  // 模拟早期存档带有天气位置和已打开的天气位。即使没有能力字段，也必须停用。
  state:{esp8266:1,noteUpload:6144,widgetMask:7,weather:{place:'杭州',lat:3027,lon:12016,temp:20,code:2,status:5,age:0}},
  async intercept(route,url){
   if(url.origin!=='http://aquarium.test'){
    external.push(url.origin);
    await route.abort();
    return true;
   }
   if(url.pathname==='/screen'){
    shots++;
    await route.fulfill({body:screen});
    return true;
   }
   if(url.pathname==='/control'){
    const body=route.request().postData();
    if(body.startsWith('settime\n'))clocks++;
    sent.push(body);
   }
   return false;
  },
  async verify(p,state,moving){
   assert(clocks>0,'时间组件未校时');
   assert.equal(shots,0);
   await snapshot(p);assert.equal(shots,1);
   await moving();
   await p.click('#tab-components');
   assert(await p.isEnabled('#noteAdd'));
   for(const key of ['clock','calendar'])assert.equal(await p.getAttribute('#'+key,'aria-checked'),'true');
   // 过期事件、页面重新联网或旧配置不能触发定位、查询和坐标下发。
   await p.evaluate(async()=>{
    $('weather').click();
    $('locate').click();
    $('cityName').value='北京';
    $('citySearch').requestSubmit();
    $('clearPlace').click();
    window.dispatchEvent(new Event('online'));
   });
   await moving();
   assert(await p.isDisabled('#weather'));
   assert.equal(await p.getAttribute('#weather','aria-checked'),'false');
   assert(await p.isVisible('#weatherUnavailable'));
   assert(await p.isHidden('#weatherFold'));
   assert(await p.isHidden('#weatherOptions'));
   assert.deepEqual(external,[]);
   assert.deepEqual(sent.filter(v=>/^(place|forgetPlace|forecast|widget\n1)(\n|$)/.test(v)),[]);
   console.log(label+' 通过实屏 PNG、校时、关闭天气及旧配置无外部请求检查');
  }
 });
}
(async()=>{
 assert(process.argv.length>2,'请指定 ESP8266 或 C3 构建副本');
 const browser=await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH||undefined,
  args:['--no-proxy-server','--disable-background-networking','--disable-sync','--host-resolver-rules=MAP * ~NOTFOUND']});
 try{for(const dir of process.argv.slice(2))await check(browser,dir)}
 finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
