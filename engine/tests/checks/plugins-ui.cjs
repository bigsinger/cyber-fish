// node engine/tests/checks/plugins-ui.cjs <小智 S3 构建目录>
// 使用内存中的插件目录、电台和虚构设备。浏览器断网，所有请求都由测试进程处理。
'use strict';
const assert=require('node:assert/strict'),fs=require('node:fs'),{resolve}=require('node:path');
const {chromium}=require('playwright-core');
const html=fs.readFileSync(resolve(process.argv[2],'web/index.html'),'utf8');
assert.ok(html.includes('id="tab-plugins"'),'请使用小智有声版构建目录');
const game={bundle:10,mode:9,ready:1,bg:0,style:0,extra:1,mask:1,refs:[0,0,0,0,0],props:[],fxMask:0,fest:0,
 scene:{bg:['花园'],style:['晨光'],elements:['兰花'],actions:'浇水 施肥 修剪 换盆 播种 晒太阳 喷雾 收集'.split(' '),
 labels:['水分','阳光','能量'],values:[100,100,100],fault:0}};
const s={game,scene:0,style:0,locked:1,live:0,dynamic:1,automatic:0,saved:1,assets:1,
 angle:0,brightness:70,nearby:[],tank:[],quiet:{enabled:0,synced:1,periods:Array(6).fill(null)},
 bundles:{viewApi:1,playAbi:1,scope:2,ready:1,revision:1,free:1984000,total:3000000,undo:-1,reserved:0,items:[
  {slot:10,mode:9,name:'花园',id:'demo.garden',version:'1.0.0',bytes:3000,custom:1}]},
 notes:{enabled:1,mask:1,effective:1,follow:0,rev:1,playing:-1,folder:0,next:0,wait:30,minutes:1,count:1},
 sound:{names:['泡泡'],free:3000000,total:3000000,enabled:1,volume:30,minutes:5,mask:1,playing:-1,wait:0}};
const empty=()=>({name:'',url:''});
const stream={phase:'idle',station:-1,rate:44100,kbps:128,error:'',retries:0,minutes:0,remaining:0,stations:Array.from({length:6},empty)};
const services={abi:1,free:4096,items:['voice','radio'].map((id,i)=>({id,name:['智能语音','网络电台'][i],installed:!i,running:false,auto:false,bytes:1024,capacity:4096,version:'4.0.0',error:''}))};
const names=Array.from({length:17},(_,i)=>'分类'+i),lists=names.map(n=>[n]);
const voice={official:true,code:'',enabled:false,wake:false,control:false,idle:60,theme:'',url:'',hasToken:false,wakeAvailable:true,state:'off',level:0,peak:0,error:'',online:true};
const errors=[],writes=[],reads=[],zip=Buffer.alloc(603);zip.writeUInt32LE(0x04034b50);
(async()=>{
 const browser=await chromium.launch({executablePath:process.env.CHROME_PATH,args:['--disable-background-networking','--no-proxy-server']});
 try{
  const p=await browser.newPage({viewport:{width:320,height:830},offline:true,hasTouch:true});
  p.setDefaultTimeout(6000);p.on('pageerror',e=>{errors.push(e.message);console.error(e.stack)});
  let accept=true,expired=false,seq=0;
  p.on('dialog',d=>accept?d.accept():d.dismiss());
  await p.route('**/*',async route=>{
   const req=route.request(),u=new URL(req.url()),path=u.pathname,post=req.method()==='POST';
   const binary=(body,contentType='application/octet-stream')=>route.fulfill({body,contentType});
   assert.equal(u.origin,'http://box.invalid');
   if(path==='/')return binary(html,'text/html; charset=utf-8');
   if(path==='/screen'||path==='/bundle'){
    if(path==='/bundle'||!u.search)return binary(Buffer.alloc(115200));
    const b=Buffer.alloc(115208);b.writeUInt32LE(++seq,0);return binary(b)
   }
   if(path==='/state'&&req.headers()['x-pin']!=='012345')return route.fulfill({status:401});
   if(path==='/state')return route.fulfill({json:s});
   if(path==='/notes')return route.fulfill({json:{rev:1,names,lists,defaults:lists}});
   if(!['/plugins','/radio','/voice'].includes(path))return binary(Buffer.alloc(0));
   assert.equal(req.headers()['x-pin'],'012345');
   if(expired)return route.fulfill({status:401});
   if(!post){
    reads.push(path);return route.fulfill({json:path==='/plugins'?services:path==='/radio'?stream:voice})
   }
   assert.equal(req.headers()['x-lagoon'],'1');writes.push(path);
   const body=req.postData();
   if(path==='/radio'){
    assert.ok(services.items[1].running);
    const [action,n,a,b]=body.split('\n');
    if(action==='save')stream.stations[n]={name:a,url:b};
    else if(action==='remove')stream.stations[n]=empty();
    else if(action==='play')Object.assign(stream,{phase:'playing',station:+n,minutes:+a,remaining:+a*60});
    else if(action==='stop')Object.assign(stream,{phase:'idle',station:-1,remaining:0});
    else assert.fail(body);
    return route.fulfill({json:stream})
   }
   assert.equal(path,'/plugins');
   if(u.search){
    assert.equal(req.headers()['content-type'],'application/octet-stream');
    assert.equal(u.searchParams.get('id'),'radio');
    if(!zip.equals(req.postDataBuffer()))return route.fulfill({status:422,contentType:'text/plain; charset=utf-8',body:'插件签名错误'});
    const item=services.items[1];
    if(item.installed)item.version='4.0.1';
    item.installed=true;
    return route.fulfill({json:{ok:true,reboot:true}})
   }
   const [id,action,flag]=body.split('\n'),item=services.items.find(e=>e.id===id);
   if(action==='auto')item.auto=flag==='1';
   else if(action==='remove')item.installed=item.auto=item.running=false;
   else if(['start','stop'].includes(action))item.running=action==='start';
   else assert.fail(body);
   return route.fulfill({json:{ok:true,reboot:action==='remove'}})
  });
  const $=q=>p.locator(q),wait=()=>p.waitForFunction(()=>!busy&&online);
  const click=async q=>{await $(q).tap();await wait()};
  const expectText=(q,text)=>p.waitForFunction(([q,text])=>document.querySelector(q)?.textContent.includes(text),[q,text]);
  const v='[data-plugin="voice"] ',r='[data-plugin="radio"] ';
  await p.goto('http://box.invalid/');
  await $('#pin').fill('012345');await $('#pin').press('Enter');await wait();
  assert.deepEqual(await $('#nav button').allTextContents(),['布置','互动','插件','资源','全局','设置']);
  assert.equal(await $('#global #voiceBox').count(),0);assert.deepEqual(reads,[]);
  await click('#tab-plugins');await expectText('#pluginSpace','4 KiB');
  assert.deepEqual(reads,['/plugins']);assert.ok(await $('#voiceBox').isHidden()&&await $('#radioBox').isHidden());
  await click(v+'[role=switch]');assert.equal(await $(v+'[role=switch]').getAttribute('aria-checked'),'true');
  assert.equal(services.items[0].running,false);
  await click(v+'.pluginRun');await $('#voiceBox').waitFor();
  assert.ok(!reads.includes('/voice'));
  await click('#voiceBox .panelFold');await expectText('#voiceState','已关闭');assert.ok(reads.includes('/voice'));
  await click(v+'.pluginRun');assert.ok(await $('#voiceBox').isHidden());
  const upload=async buffer=>{
   const picker=p.waitForEvent('filechooser');await $(r+'.pluginUpload').click();
   await (await picker).setFiles({name:'radio.zip',mimeType:'application/zip',buffer})
  };
  const writesBefore=writes.length;
  await upload(Buffer.alloc(4600));await expectText('#pluginNotice','4578');
  await upload(Buffer.alloc(600));await expectText('#pluginNotice','无法读取');
  assert.equal(writes.length,writesBefore);
  await upload(Buffer.concat([zip,zip]));await expectText('#pluginNotice','插件签名错误');
  await upload(zip);await expectText(r+'.pluginState','已停止');await wait();
  await upload(zip);await expectText(r+'.pluginSize','4.0.1');await wait();
  await click(r+'.pluginRun');await $('#radioBox').waitFor();
  await click('#radioAdd');await $('#radioName').fill('<b>晨间电台</b>');
  for(const value of ['https://name:pass@radio.invalid/','https://radio.invalid/stream.m3u8','ftp://example.invalid/','https://radio.invalid/stream#abc']){
   await $('#radioUrl').fill(value);await click('#radioSave');await expectText('#radioNotice','MP3');
   assert.ok(!writes.includes('/radio'))
  }
  await $('#radioUrl').fill('https://radio.invalid/test.mp3');await click('#radioSave');await $('#station0').waitFor();
  assert.equal(await $('#station0 strong').textContent(),'<b>晨间电台</b>');assert.equal(await $('#station0 b').count(),0);
  await $('#radioMinutes').fill('1441');await click('#station0 button:last-child');await expectText('#radioNotice','1440');
  assert.equal(stream.phase,'idle');
  await $('#radioMinutes').fill('5');await click('#station0 button:last-child');await expectText('#radioState','收听中');
  assert.equal(stream.remaining,300);
  await click('#radioStop');await expectText('#radioState','空闲');
  await click('#station0 button:first-of-type');
  for(const width of [320,375,768,1280]){
   await p.setViewportSize({width,height:825});
   const over=await p.evaluate(()=>[...document.querySelectorAll('#nav,#plugins,#plugins .foldBody,#plugins .row')].filter(e=>e.scrollWidth>e.clientWidth+2).map(e=>[e.id,e.className,e.clientWidth,e.scrollWidth]));
   assert.deepEqual(over,[],'横向溢出 '+width+' '+JSON.stringify(over))
  }
  await click('#radioRemove');await $('#station0').waitFor({state:'detached'});
  accept=false;await click(r+'.pluginRemove');assert.ok(services.items[1].installed);
  accept=true;await click(r+'.pluginRemove');await expectText(r+'.pluginState','未安装');
  assert.ok(await $('#radioBox').isHidden());
  await click('#tab-layout');
  const count=reads.length;
  await p.waitForTimeout(3700);assert.equal(reads.length,count);
  expired=true;await $('#tab-plugins').tap();await $('#login').waitFor();assert.ok(await $('#home').isHidden());
  assert.deepEqual(errors,[]);
  console.log('插件控制台通过 · 访问码、安装更新、重启重连、启停自启、语音按需加载、电台管理和播放、卸载、页签轮询及窄屏');
 }finally{await browser.close()}
})().catch(e=>{console.error(e.stack);process.exitCode=1});
