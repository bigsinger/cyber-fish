// node docs/development/checks/profiles.cjs <S3 完整构建副本>
// 仅在浏览器内模拟三个设备。只允许当前设备实际提供的图集和缩略图。
const assert=require('node:assert/strict');
const {resolve}=require('node:path');
const {chromium}=require('playwright-core');
const web=resolve(process.argv[2]||process.cwd(),'web'),origin='http://aquarium.test';
async function check(browser,c3,width,options={}){
 const label=options.esp8266?'ESP8266 '+(c3===1?'基础':'扩展'):c3===1?'C3 基础':c3===2?'C3 扩展':'S3';
 const page=await browser.newPage({viewport:{width,height:844},isMobile:width<600,hasTouch:width<600,locale:'zh-CN',offline:true,serviceWorkers:'block'});
 const errors=[],requests=new Set(),posted=[],notes=[];
 page.on('pageerror',e=>errors.push(e.message));
 page.setDefaultTimeout(8000);
 const state={
  scene:4,style:2,activity:0,automatic:1,visiting:0,reply:0,design:0,air:1,oxygen:100,meeting:0,
  setup:false,net:2,nearby:[],ip:'192.0.2.43',saved:1,assets:1,synced:1,brightness:100,
  widgetMask:1,positions:[2,0,1],weather:{place:'',code:-1,temp:0,age:-1,status:0},
  tankLimit:9,boxLimit:20,tank:[[1,0,0,1,0,6,50,''],[2,18,0,1,0,6,50,'']],box:[[3,19,0,1,0,6,60,'']],
  notes:{rev:5,count:0,enabled:0,direction:4,folder:0,mask:0,playing:-1,index:-1,next:0,minutes:5,wait:300,writable:1}
 };
 if(c3)Object.assign(state,{c3,noteUpload:8192});
 if(options.esp8266)Object.assign(state,{esp8266:1,noteUpload:6144,weatherAvailable:0});
 const lib={rev:5,used:0,names:['我的留言'],lists:[[]],defaults:[[]],custom:[[]]};
 const extras=['meadow','garden','abyss','lagoon',...(c3?[]:['ocean'])];
 const images=new Set(['/pond-atlas.webp','/pets2.webp']);
 for(let i=0;i<9;i++){
  images.add('/themes/p'+i+'.webp');
  if(!c3)images.add('/themes/r'+i+'.webp');
 }
 if(c3!==1)for(const id of extras)images.add('/'+id+'.png');
 if(!c3)for(const file of ['pcyber','pets0','pets1','pets3'])images.add('/'+file+'.webp');
 let received=false;
 await page.route('**/*',async route=>{
  const req=route.request(),url=new URL(req.url()),file=url.pathname;
  try{
   if(!options.esp8266&&url.origin==='https://geocoding-api.open-meteo.com'){
    assert.equal(url.pathname,'/v1/search');
    assert.equal(url.searchParams.get('name'),'杭州');
    assert.equal(req.headers()['x-pin'],undefined);
    return await route.fulfill({headers:{'Access-Control-Allow-Origin':origin},
      json:{results:[{name:'杭州',latitude:30.27,longitude:120.16}]}});
   }
   assert.equal(url.origin,origin);
   if(file==='/')return await route.fulfill({path:options.html||resolve(web,'index.html')});
   if(file==='/state'){
    if(!received)await new Promise(done=>setTimeout(done,120));
    received=true;
    return await route.fulfill({json:state});
   }
   if(c3&&file==='/plate'){
    assert.equal(url.searchParams.get('thumb'),'1');
    return await route.fulfill({body:Buffer.alloc(7200)});
   }
   if(file==='/screen')return await route.fulfill({body:Buffer.alloc(115200)});
   if(file==='/notes'){
    if(req.method()==='GET')return await route.fulfill({json:lib});
    notes.push(req.postDataBuffer().length);
    return await route.fulfill({json:state});
   }
   if(file==='/control'){
    const [key,arg,pos,name]=req.postData().split('\n');
    if(key!=='settime')posted.push(req.postData());
    if(key==='scene'||key==='style')state[key]=+arg;
    else if(key==='cast')state.activity=2;
    else if(key==='widget'){
     assert.equal(arg,'1');assert(!options.esp8266);
     state.widgetMask=(state.widgetMask&~2)|(+pos===6?0:2);
    }else if(key==='place'){
     assert(!options.esp8266);
     assert.deepEqual([+arg,+pos,name],[12027,30016,'杭州']);
     state.weather={place:name,code:2,temp:23,age:0,status:5};
    }
    else assert.equal(key,'settime');
    return await route.fulfill({json:state});
   }
   assert(received,label+' 状态返回前请求了 '+file);
   assert(images.has(file),label+' 不存在 '+file);
   requests.add(file);
   return await route.fulfill({path:resolve(options.web||web,file.slice(1))});
  }catch(e){
   if(!page.isClosed())errors.push(e.message);
   await route.abort().catch(()=>{});
  }
 });
 const select=async(selector,key,n)=>{
  await page.click(selector);
  await page.waitForFunction(([k,v])=>S[k]===v&&!busy,[key,n]);
  assert.equal(posted.at(-1),key+'\n'+n);
 };
 await page.goto(origin+'/');
 await page.waitForFunction(()=>online&&library);
 await page.click('#tab-settings');
 const alias='http://lagoon-'+(options.esp8266?'8266':c3?'c3':'ab4c')+'.local/';
 assert.equal(await page.innerText('#alias'),alias);
 assert.equal(await page.getAttribute('#alias','href'),alias);
 assert.equal(await page.getAttribute('#address','href'),'http://192.0.2.43/');
 assert.match(await page.textContent('#board'),options.esp8266?/ESP8266/:c3?/ESP32-C3/:/ESP32-S3/);
 await page.click('#tab-pets');
 // 卸载扩展包前已入缸、入库的生物仍能正确查看。
 assert.equal(await page.innerText('#tank .pet:last-child b'),'小丑鱼');
 const icon=page.locator('#tank .pet:last-child .icon');
 assert.equal(await icon.evaluate(el=>el.style.getPropertyValue('--ay')),c3===2?'0%':'25%');
 await page.click('#box button');
 assert.equal(await page.innerText('#title'),'美人鱼');
 assert.equal(await page.getAttribute('#avatar','data-kind'),'19');
 await page.click('#close');
 await page.click('#add');
 const count=c3===1?14:c3?20:24;
 assert.deepEqual(await page.locator('#species option').evaluateAll(o=>o.map(v=>+v.value)),Array.from({length:count},(_,i)=>i));
 await page.selectOption('#species',String(count-1));
 assert.equal(await page.getAttribute('#avatar','data-kind'),String(count-1));
 await page.click('#close');
 await page.click('#tab-layout');
 const expected=c3===1?['letters','classic']:['letters','classic','meadow',...(c3?[]:['photo']),...extras.slice(1)];
 assert.deepEqual(await page.locator('#categories button').evaluateAll(btn=>btn.map(b=>b.id)),expected);
 const styles=c3===1?[2,5,4]:c3===2?[2,5,4,6,7,8]:[0,1,2,5,3,4,6,7,8];
 assert.deepEqual(await page.locator('#styles button').evaluateAll(btn=>btn.map(b=>+b.dataset.style)),styles);
 const scenes=()=>page.locator('#themes button').evaluateAll(btn=>btn.map(b=>+b.dataset.scene));
 assert.deepEqual(await scenes(),[4,5,6,7,8,9,10,11,12,...(c3?[]:[3])]);
 await page.waitForFunction(()=>[...document.querySelectorAll('#themes img')].every(img=>S.c3?img.naturalWidth===60:img.naturalWidth));
 await select('[data-scene="12"]','scene',12);
 await page.click('#letters');
 assert.deepEqual(await scenes(),[19,20,21,22,23]);
 await select('[data-scene="23"]','scene',23);
 if(!c3){
  await page.click('#photo');
  assert.deepEqual(await scenes(),[0,1,2,13,14,15,16,17,18,3]);
  await select('[data-scene="18"]','scene',18);
 }
 if(c3!==1)for(const [i,id] of extras.entries())await select('#'+id,'scene',24+i);
 for(const i of styles)await select('[data-style="'+i+'"]','style',i);
 assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth),width);
 await page.click('#tab-interact');
 await page.click('#cast');
 await page.waitForFunction(()=>S.activity===2&&!busy);
 assert(await page.isVisible('#caption'));
 assert.doesNotMatch(await page.textContent('#activity'),/钓鱼|钓起|脱钩/);
 assert.equal(await page.innerText('#cast'),'钓鱼');
 await page.click('#tab-components');
 if(options.esp8266){
  assert(await page.isDisabled('#weather'));
  assert.equal(await page.getAttribute('#weather','aria-checked'),'false');
  assert.equal(await page.innerText('#weatherUnavailable'),'设备资源有限，天气暂不可用');
  assert(await page.isVisible('#weatherUnavailable'));
  assert(await page.isVisible('#weather'));
  for(const s of ['#weatherOptions','#weatherFold','#locate','#chooseCity','#clearPlace','[aria-label="天气位置"]'])
   assert(await page.isHidden(s),s);
  assert(await page.evaluate(()=>widgetRows[1].scrollWidth<=widgetRows[1].clientWidth));
 }else{
  assert(await page.isEnabled('#weather'));
  assert(await page.isHidden('#weatherUnavailable'));
  await page.click('#weather');
  await page.waitForFunction(()=>!busy&&S.widgetMask===3);
  assert(await page.isVisible('[aria-label="天气位置"]'));
  assert(await page.isVisible('#locate'));
  await page.click('#chooseCity');
  await page.fill('#cityName','杭州');
  await page.click('#citySearch button');
  await page.click('#cityResults button');
  await page.waitForFunction(()=>!busy&&S.weather.place==='杭州');
  assert.match(await page.innerText('#weatherStatus'),/多云.*23 °C/);
  await page.click('#weather');
  await page.waitForFunction(()=>!busy&&S.widgetMask===1);
 }

 await page.click('#noteAdd');
 await page.fill('#noteName','测试');
 const lines=['甲','乙','丙'].map(c=>c.repeat(64));
 await page.fill('#noteText',lines.join('\n'));
 await page.click('#notePrimary');
 if(c3){
  assert.match(await page.innerText('#noteFeedback'),new RegExp(state.noteUpload+'.*分批保存'));
  assert.equal(await page.inputValue('#noteText'),lines.join('\n'));
  assert.deepEqual(notes,[]);
  await page.fill('#noteText',lines.slice(0,options.esp8266?1:2).join('\n'));
  await page.click('#notePrimary');
 }
 await page.waitForFunction(()=>!$('noteEditor').open);
 assert.equal(notes.length,1);
 assert(c3?notes[0]<=state.noteUpload:notes[0]>8192);
 assert(requests.has('/pond-atlas.webp')&&requests.has('/pets2.webp'));
 assert.deepEqual(errors,[]);
 await page.close();
 console.log(label+' '+width+'px 已验证图集请求、背景、画风、投放限制、旧存档、局域网地址、钓鱼标题、天气设置和上传限制');
}
module.exports={check};
if(require.main===module)(async()=>{
 const browser=await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH||undefined,
  args:['--host-resolver-rules=MAP * ~NOTFOUND','--no-proxy-server','--disable-background-networking','--disable-sync']});
 try{
  for(const c3 of [1,2,0])await check(browser,c3,c3?390:1200);
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
