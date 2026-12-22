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
 const requests=[],forecasts=[];
 let shots=0,badWeather=false,delayed=false,release,clocks=0;
 await viewer.check(browser,dir,{
  html,label,
  policy:p=>p.replace("connect-src 'self'","connect-src 'self' https://api.open-meteo.com"),
  state:{esp8266:1,noteUpload:6144,widgetMask:7,weather:{place:'杭州',lat:3027,lon:12016,temp:0,code:-1,status:4,age:-1}},
  async intercept(route,url,s){
   const req=route.request();
   if(['https://api.open-meteo.com','https://geocoding-api.open-meteo.com'].includes(url.origin)){
    assert.equal(req.method(),'GET');
    for(const key of ['x-pin','x-lagoon','referer','cookie'])assert.equal(req.headers()[key],undefined);
    const headers={'Access-Control-Allow-Origin':'http://aquarium.test'};
    if(url.hostname.startsWith('geocoding-')){
     assert.equal(url.pathname,'/v1/search');
     await route.fulfill({headers,json:{results:[{name:'悉尼',latitude:-33.86,longitude:151.21}]}});
     return true;
    }
    assert.equal(url.pathname,'/v1/forecast');
    assert.equal(url.searchParams.get('current'),'temperature_2m,weather_code');
    const coord=['latitude','longitude'].map(n=>Number(url.searchParams.get(n)));
    requests.push(coord);
    if(delayed)await new Promise(done=>{release=done});
    const current={temperature_2m:badWeather?null:coord[0]<0?19.5:-4.5,weather_code:coord[0]<0?2:61};
    await route.fulfill({headers,json:{current}}).catch(e=>{if(!delayed)throw e});
    return true;
   }
   if(url.origin!=='http://aquarium.test')return false;
   if(url.pathname==='/screen'){
    shots++;
    await route.fulfill({body:screen});
    return true;
   }
   if(url.pathname!=='/control')return false;
   const [op,a,b,c]=req.postData().split('\n');
   if(op==='settime'){clocks++;return false}
   if(op==='forecast'){
    assert.equal(req.headers()['x-lagoon'],'1');
    forecasts.push(req.postData());
    Object.assign(s.weather,{code:+b,temp:+a-100,status:5,age:0});
   }else if(op==='place')s.weather={lat:+a-9000,lon:+b-18000,place:c,code:-1,temp:0,status:4,age:-1};
   else if(op==='forgetPlace')s.weather={lat:0,lon:0,place:'',code:-1,temp:0,status:1,age:-1};
   else if(op==='widget'&&a==='1')s.widgetMask=(s.widgetMask&~2)|(+b===6?0:2);
   else return false;
   await route.fulfill({json:s});return true;
  },
  async verify(p,state,moving){
   await p.waitForFunction(()=>S.weather.code===61&&!forecastJob&&!busy);
   assert.deepEqual(requests,[[30.27,120.16]]);
   assert.deepEqual(forecasts,['forecast\n95\n61']);
   assert(await p.evaluate(()=>forecastDue-Date.now()>1700000));
   assert(clocks>0,'时间组件未校时');
   assert.equal(shots,0);
   await snapshot(p);assert.equal(shots,1);
   await moving();
   await p.click('#tab-components');await p.click('#weatherFold');
   assert.match(await p.innerText('#weatherStatus'),/雨.*-5 °C/);
   assert.match(await p.innerText('#weatherSource'),/浏览器/);
   // 注入不可用数据。页面保留上次读数并定时重试，时间、日期和留言入口继续工作。
   badWeather=true;
   const due=()=>p.evaluate(()=>{forecastDue=0;return refresh()});
   await due();
   await p.waitForFunction(()=>!forecastJob&&$('weatherStatus').textContent.includes('5 分钟后重试'));
   assert.equal(forecasts.length,1);
   assert.equal(state.weather.temp,-5);
   assert(await p.evaluate(()=>forecastDue-Date.now()>280000&&forecastDue-Date.now()<=300000));
   assert(await p.isEnabled('#noteAdd'));
   for(const key of ['clock','calendar'])assert.equal(await p.getAttribute('#'+key,'aria-checked'),'true');
   await p.click('#weather');
   await p.waitForFunction(()=>!busy&&S.widgetMask===5);
   await due();assert.equal(requests.length,2);
   badWeather=false;
   await p.click('#weather');
   await p.waitForFunction(()=>!busy&&!forecastJob&&S.widgetMask===7);
   assert.equal(forecasts.length,2);
   await p.click('#weatherFold');await p.click('#chooseCity');
   await p.fill('#cityName','悉尼');await p.click('#citySearch button');
   await p.click('#cityResults button');
   await p.waitForFunction(()=>!busy&&!forecastJob&&S.weather.place==='悉尼'&&S.weather.code===2);
   assert.deepEqual(requests.at(-1),[-33.86,151.21]);
   assert.equal(forecasts.at(-1),'forecast\n120\n2');
   // 请求尚未完成就清除地点，旧结果必须丢弃。
   delayed=true;
   const received=p.waitForRequest(r=>new URL(r.url()).hostname==='api.open-meteo.com');
   await due();
   await received;
   await p.waitForFunction(()=>!!forecastJob);
   await p.click('#clearPlace');
   await p.waitForFunction(()=>!busy&&!forecastJob&&!S.weather.place);
   if(release)release();
   await moving();
   assert.equal(forecasts.length,3);
   assert.equal(state.weather.code,-1);
   console.log(label+' 通过实屏 PNG、温度和天气码同步、缓存、校时、关闭天气、换城市和丢弃迟到响应');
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
