// node engine/tests/checks/plugins-ui.cjs <小智 S3 构建目录>
// 使用内存中的插件目录、电台和虚构设备。浏览器断网，所有请求都由测试进程处理。
'use strict';
const assert=require('node:assert/strict'),fs=require('node:fs'),{resolve}=require('node:path');
const {chromium}=require('playwright-core');
const html=fs.readFileSync(resolve(process.argv[2],'web/index.html'),'utf8');
assert.ok(html.includes('id="tab-plugins"'),'请使用小智有声版构建目录');
assert.doesNotMatch(html,/Wi-Fi 探人|presenceBox|presenceUI|\/presence\b|addonPlot|wifi\.read/);
// 按固件实际的网页策略运行。控制台只访问盒子。
const homePolicy=fs.readFileSync(resolve(__dirname,'../../src/remote.h'),'utf8')
 .match(/"Content-Security-Policy",\s*"([^"]+)"\s*\)/)[1];
assert.doesNotMatch(homePolicy,/(?:^|;)\s*(?:default-src|connect-src)\s/i);
const game={bundle:10,mode:9,ready:1,bg:0,style:0,extra:1,mask:1,refs:[0,0,0,0,0],props:[],fxMask:0,fest:0,
 scene:{bg:['花园'],style:['晨光'],elements:['兰花'],actions:'浇水 施肥 修剪 换盆 播种 晒太阳 喷雾 收集'.split(' '),
 labels:['水分','阳光','能量'],values:[100,100,100],fault:0}};
const s={game,scene:0,style:0,locked:1,live:0,dynamic:1,automatic:0,saved:1,assets:1,
 angle:0,brightness:70,nearby:[],tank:[],quiet:{enabled:0,synced:1,periods:Array(6).fill(null)},
 bundles:{viewApi:1,playAbi:1,scope:2,ready:1,revision:1,free:1984000,total:3000000,undo:-1,reserved:0,items:[
  {slot:10,mode:9,name:'花园',id:'demo.garden',version:'1.0.0',bytes:3000,custom:1}]},
 notes:{enabled:1,mask:1,effective:1,follow:0,rev:1,playing:-1,folder:0,next:0,wait:30,minutes:1,count:1},
 sound:{names:['泡泡'],free:3000000,total:3000000,enabled:1,volume:30,minutes:5,mask:1,playing:-1,wait:0}};
const hosts=['box.invalid'];
const controls=[
 {key:'on',label:'打开功能',type:'switch',default:false},
 {key:'interval',label:'提醒间隔',type:'number',min:1,max:200,default:25},
 {key:'source',label:'提醒声音',type:'select',options:['甲','乙'],default:'甲'},
 {key:'note',label:'显示内容',type:'text',default:'休息片刻'},
 {key:'fire',label:'立即执行',type:'button'}
];
const water={id:'life.water',name:'喝水提醒<span>',description:'<b>工作时记得补充水分。</b>',version:'1.0.0',bytes:910,hosts,
 requires:['timer','message.show','http.get'],ui:{controls}};
const apps={api:1,capacity:8,maxZip:98304,free:1237600,items:[]};
const history=[];
const makeZip=n=>{const b=Buffer.alloc(910,n);b.writeUInt32LE(0x04034b50);return b};
const addonRequest=(route,u,req)=>{
 const fail=body=>route.fulfill({status:422,contentType:'text/plain; charset=utf-8',body});
 if(u.search){
  const zip=req.postDataBuffer();
  assert.equal(req.headers()['content-type'],'application/octet-stream');
  const ver=zip[10];
  if(!ver)return fail('不支持的能力');
  const p={...water};
  if(ver===2)p.version='2.0.0';
  if(ver===3){p.id='office.timer';p.name='测试计时器';p.hosts=[];p.requires=['timer','system.read']}
  const current=apps.items.find(e=>e.id===p.id);
  history.push(u.search);
  if(u.search==='?check=1')return route.fulfill({json:{...p,update:!!current}});
  assert.ok(u.search==='?install=0'||u.search==='?install=1');
  if(current)Object.assign(current,p,{backup:current.bytes});
  else apps.items.push({...p,installed:true,running:u.search==='?install=1',auto:u.search==='?install=1',
   ...idleCosts,status:'<b>正在工作</b>',error:'',used:19000,values:{on:false,interval:27,note:'下班',source:'甲'},backup:0});
 }else{
  const body=req.postData(),[id,op,arg,value]=body.split('\n');
  history.push(body);
  const p=apps.items.find(e=>e.id===id);
  if(op==='auto')p.auto=arg==='1';
  else if(op==='start'||op==='stop'){
   p.running=op==='start';Object.assign(p,p.running?{ramBytes:417,psramBytes:27136,cpu10:-1}:idleCosts)
  }
  else if(op==='set'){
   assert.ok(controls.some(c=>c.key===arg));
   p.values[arg]=value;
  }else if(op==='button'){
   assert.equal(arg,'fire');p.status='刚刚执行'
  }else if(op==='inspect')return route.fulfill({json:{...water,hosts:['archive.invalid']}});
  else if(op==='rollback'){assert.ok(p.backup);p.version='1.0.0'}
  else if(op==='release'){assert.ok(p.backup);p.backup=0}
  else if(op==='remove'){
   assert.ok(arg==='0'||arg==='1');
   apps.items.splice(apps.items.indexOf(p),1)
  }else assert.fail(body)
 }
 return route.fulfill({json:{ok:true}})
};
const empty=id=>({id,name:'',url:'',plays:0,pinned:false});
const stream={phase:'idle',station:-1,rate:44100,kbps:128,error:'',retries:0,minutes:0,remaining:0,radioRev:1,stations:[]};
// 外网只允许这两条被拦截的模拟清单。不请求清单里的台址或把盒子访问码发送到订阅源。
const primary='https://cdn.jsdelivr.net/gh/LiuQ780/m3utv@main/radio.m3u8',
      backup='https://raw.githubusercontent.com/LiuQ780/m3utv/refs/heads/main/radio.m3u8';
const feed={requests:[],responses:[],cache:'0 0\n',saved:0,loads:0};
function mockSubscription(route,req,u){
 const source=u.origin+u.pathname;
 assert.ok([primary,backup].includes(source),source);
 assert.equal(req.method(),'GET');
 for(const key of ['x-pin','x-lagoon','authorization','cookie','referer'])assert.equal(req.headers()[key],undefined);
 feed.requests.push(source);
 const reply=feed.responses.shift();
 assert.notEqual(reply,undefined,'同步读了额外的订阅源');
 if(reply===null)return route.abort('failed');
 return route.fulfill({body:reply,contentType:'application/vnd.apple.mpegurl; charset=utf-8',headers:{'Access-Control-Allow-Origin':'*'}})
}
function mockCache(route,req,post){
 assert.ok(services.items[1].running);
 if(!post){
  ++feed.loads;
  return route.fulfill({contentType:'text/plain; charset=utf-8',body:feed.cache})
 }
 assert.equal(req.headers()['x-lagoon'],'1');
 const value=req.postData();
 assert.ok(value==='clear'||/^\d{10} [01]\n#EXTM3U/.test(value));
 const text=value==='clear'?'0 0\n':value,updated=text.slice(text.indexOf('\n'))!==feed.cache.slice(feed.cache.indexOf('\n'));
 if(updated)feed.cache=text;
 ++feed.saved;
 const [stamp,isBackup]=feed.cache.split('\n')[0].split(' ');
 return route.fulfill({json:{updated,stamp:+stamp,backup:isBackup==='1'}})
}
const services={abi:1,free:4096,heap:60000,psram:4194304,items:['asr','radio'].map((id,i)=>({id,name:['ASR 离线语音','网络电台'][i],installed:!i,running:false,auto:false,bytes:1024,capacity:4096,version:'4.0.0',error:''}))};
services.items.push({id:'calendar',name:'日期时间',installed:true,running:false,auto:false,bytes:1024,capacity:65536,version:'4.2.0',error:''});
const idleCosts={ramBytes:0,psramBytes:0,cpu10:0};
services.items.push({id:'tts',name:'TTS 语音合成',installed:true,running:false,auto:false,bytes:154080,capacity:262144,version:'4.11.0',error:''});
let spokenTest=false;
Object.assign(services.items[0],idleCosts);
Object.assign(services.items[1],idleCosts,{cpu10:-2});
s.sound.alarm={enabled:0,minute:360,seconds:30,clip:0,ringing:0,synced:true,active:-1,limit:8,rev:1,year:2026,firstYear:2025,lastYear:2027};
s.sound.alarms=[];
const calendar={rev:1,today:20260101,lunar:'农历十一月十三',term:'',holiday:'元旦',builtIn:[2025,2026,2027],
 cfg:{enabled:false,minute:540,clip:-1,holiday:true,terms:true,lunar:true,events:true},years:[],events:[[20261225,'节日甲']]};
const names=Array.from({length:17},(_,i)=>'分类'+i),lists=names.map(n=>[n]);
const asr={enabled:false,wake:false,control:false,barge:true,idle:60,theme:'',powerOff:false,wakeAvailable:true,state:'off',level:0,peak:0,error:'',wakes:0,follow:6,remaining:0,recognized:0,switched:0,commands:3,modelReady:true,lastText:'',confidence:0,selfDone:0};
const model={installed:false,bytes:0,name:'MultiNet 5 Q8 · 中文',version:'1.0.0',limit:2300000};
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
   if(u.origin!=='http://box.invalid')return mockSubscription(route,req,u);
   if(path==='/')return route.fulfill({body:html,contentType:'text/html; charset=utf-8',headers:{'Content-Security-Policy':homePolicy}});
   if(path==='/screen'||path==='/bundle'){
    if(path==='/bundle'||!u.search)return binary(Buffer.alloc(115200));
    const b=Buffer.alloc(115208);b.writeUInt32LE(++seq,0);return binary(b)
   }
   if(path==='/state'&&req.headers()['x-pin']!=='012345')return route.fulfill({status:401});
   if(path==='/state')return route.fulfill({json:s});
   if(path==='/notes')return route.fulfill({json:{rev:1,names,lists,defaults:lists}});
   if(!['/plugins','/radio','/asr','/asr-model','/addons','/calendar','/tts'].includes(path))return binary(Buffer.alloc(0));
   assert.equal(req.headers()['x-pin'],'012345');
   if(expired)return route.fulfill({status:401});
   if(path==='/radio'&&u.search==='?feed=1')return mockCache(route,req,post);
   if(!post){
    reads.push(path);
    const data={'/addons':apps,'/plugins':services,'/radio':stream,'/asr':asr,'/asr-model':model,'/calendar':calendar,'/tts':{phase:0,runs:0,result:0}};
    if(path==='/radio'&&Number(u.searchParams.get('rev'))===stream.radioRev){
     const {stations,...brief}=stream;return route.fulfill({json:brief})
    }
    return route.fulfill({json:data[path]})
   }
   assert.equal(req.headers()['x-lagoon'],'1');writes.push(path);
   if(path==='/addons')return addonRequest(route,u,req);
   const body=req.postData();
   if(path==='/asr-model'){
    assert.ok(!services.items[0].running);
    if(body==='remove'){model.installed=false;model.bytes=0}
    else{
     assert.equal(req.headers()['content-type'],'application/octet-stream');
     if(!zip.equals(req.postDataBuffer()))return route.fulfill({status:422});
     model.installed=true;model.bytes=zip.length
    }
    return route.fulfill({json:model})
   }
   if(path==='/tts'){
    assert.ok(services.items[3].running);
    assert.equal(body,'say\n早上好');
    spokenTest=true;
    return route.fulfill({json:{phase:0,result:0,runs:1,ms:123}})
   }
   if(path==='/calendar'){
    assert.ok(services.items[2].running);
    const cfg=JSON.parse(body);
    assert.equal(cfg.rev,calendar.rev);
    assert.equal(typeof cfg.ink,'string');
    assert.ok(cfg.ink.length>0);
    assert.ok(Buffer.byteLength(body)<=24192);
    delete cfg.ink;
    Object.assign(calendar,cfg);calendar.rev++;
    return route.fulfill({json:calendar})
   }
   if(path==='/radio'){
    assert.ok(services.items[1].running);
    assert.equal(u.search,'');
    const [action,n,a,b]=body.split('\n');
    const items=stream.stations,index=items.findIndex(s=>s.id===+n),item=items[index];
    ++stream.radioRev;
    if(action==='save'){
     if(n==='new'){
      let id=0;while(items.some(s=>s.id===id))++id;
      items.push({...empty(id),name:a,url:b})
     }else Object.assign(item,{name:a,url:b})
    }
    else if(action==='remove')items.splice(index,1);
    else if(action==='pin'){
     items.splice(index,1);item.pinned=!!+a;
     items.splice(item.pinned?0:items.filter(s=>s.pinned).length,0,item)
    }
    else if(action==='move'){
     const to=items.findIndex(s=>s.id===+a);
     assert.equal(items[to].pinned,item.pinned);items.splice(index,1);items.splice(to,0,item)
    }
    else if(action==='listen'){
     assert.ok(Buffer.byteLength(a)>0&&Buffer.byteLength(a)<=48);
     assert.ok(b.startsWith('https://radio.invalid/'));
     Object.assign(stream,{phase:'playing',station:-2,minutes:+n,remaining:+n*60,feedUrl:b,feedName:a})
    }
    else if(action==='play'){
     ++item.plays;Object.assign(stream,{phase:'playing',station:+n,minutes:+a,remaining:+a*60})
    }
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
   else if(['start','stop'].includes(action)){
    item.running=action==='start';
    if(id==='asr')Object.assign(item,item.running?{ramBytes:12344,psramBytes:2039876,cpu10:-1}:idleCosts)
   }
   else assert.fail(body);
   return route.fulfill({json:{ok:true,reboot:action==='remove'}})
  });
  const $=q=>p.locator(q),wait=()=>p.waitForFunction(()=>!busy&&online);
  const click=async q=>{await $(q).tap();await wait()};
  const expectText=(q,text)=>p.waitForFunction(([q,text])=>document.querySelector(q)?.textContent.includes(text),[q,text]);
  const v='[data-plugin="asr"] ',r='[data-plugin="radio"] ';
  await p.goto('http://box.invalid/');
  await $('#pin').fill('012345');await $('#pin').press('Enter');await wait();
  assert.deepEqual(await $('#nav button').allTextContents(),['布置','互动','插件','资源','全局','设置']);
  assert.equal(await $('#global #asrBox').count(),0);assert.deepEqual(reads,[]);
  await click('#tab-plugins');await expectText('#pluginSpace','4 KiB');
  assert.deepEqual(await $('#pluginList .pluginItem').evaluateAll(rows=>rows.map(e=>e.dataset.plugin)),['asr','radio','calendar','tts']);
  await expectText('#pluginHeap','58.6 KiB');await expectText('#pluginRam','4096.0 KiB');
  await expectText('#addonCount','0 / 8');assert.deepEqual(reads,['/plugins','/addons']);assert.ok(await $('#asrBox').isHidden()&&await $('#radioBox').isHidden());
  // 旧接口无计量字段、或未安装时，不将闪存容量当作 RAM。
  const costs=q=>$(q+'.serviceUsage b').allTextContents();
  const zero=['0 B','0 B','0.0%'];
  assert.deepEqual(await costs(v),zero);
  assert.ok(await $(r+'.serviceUsage').isHidden()&&await $('[data-plugin="calendar"] .serviceUsage').isHidden());
  await expectText(v+'.pluginSize','闪存');await expectText('#pluginMeterNote','采样');
  // 独立 ZIP 无需重启，预检与安装使用同一份二进制。检查输入中的 HTML 只作文本处理。
  const add='[data-addon="life.water"] ',other='[data-addon="office.timer"] ';
  const fixture=async(n,trigger='#addonAdd')=>{
   const picker=p.waitForEvent('filechooser');await $(trigger).click();
   await (await picker).setFiles({name:'plugin.zip',mimeType:'application/zip',buffer:makeZip(n)})
  };
  const idle=()=>p.waitForFunction(()=>!document.querySelector('#addonReload').disabled);
  await expectText('#addonCount','0 / 8');
  await fixture(0);await expectText('#addonNotice','不支持的能力');
  await fixture(1);await expectText('#addonGrants','box.invalid');
  assert.ok((await $('#addonGrants').innerText()).includes('温馨提示'));
  assert.equal(await $('#addonTitle span,#addonSummary b').count(),0);
  await click('#addonCancel');assert.equal(apps.items.length,0);
  await fixture(1);await click('#addonKeep');await idle();
  await expectText(add+'.addonState','已停止');assert.ok(await $(add+'.addonFields').isHidden());
  assert.ok(!apps.items[0].running&&!apps.items[0].auto);
  await click(add+'.addonStart');await idle();
  assert.deepEqual(await costs(add),['417 B','26.5 KiB','采样中']);
  assert.doesNotMatch(await $(add+'.addonStorage').innerText(),/内存/);
  await click(add+'.addonRun [role=switch]');await idle();
  assert.ok(apps.items[0].running&&apps.items[0].auto);
  assert.equal(await $(add+'.addonStatus b').count(),0);
  const field=k=>add+'[data-control="'+k+'"] ';
  await click(field('on')+'button');await idle();
  assert.equal(apps.items[0].values.on,'1');
  await $(field('source')+'select').selectOption('乙');await idle();assert.equal(apps.items[0].values.source,'乙');
  const num=field('interval');
  await $(num+'input').fill('201');await click(num+'button');await expectText(add+'.addonResult','整数');
  await $(num+'input').fill('99');
  apps.items[0].values.interval=22;
  Object.assign(apps.items[0],{status:'重新计时',ramBytes:68,psramBytes:32325,cpu10:13});
  await expectText(add+'.addonStatus','重新计时');assert.equal(await $(num+'input').inputValue(),'99');
  assert.deepEqual(await costs(add),['68 B','31.6 KiB','1.3%']);
  await click(num+'button');await idle();assert.equal(apps.items[0].values.interval,'99');
  await $(field('note')+'input').fill('云'.repeat(33));
  await click(field('note')+'button');await expectText(add+'.addonResult','96');
  await $(field('note')+'input').fill('温馨提示');
  await click(field('note')+'button');await idle();assert.equal(apps.items[0].values.note,'温馨提示');
  await click(field('fire')+'button');await expectText(add+'.addonStatus','刚刚执行');
  await click(add+'.addonStart');await idle();assert.equal(apps.items[0].running,false);
  assert.deepEqual(await costs(add),zero);
  await fixture(3,add+'.addonUpload');await expectText(add+'.addonResult','ID 不一致');
  await fixture(2,add+'.addonUpload');await expectText('#addonSize','2.0.0');
  assert.ok(await $('#addonKeep').isHidden());
  await click('#addonInstall');await idle();await expectText(add+'.addonStorage','2.0.0');
  assert.equal(apps.items[0].running,false);assert.equal(apps.items[0].auto,true);
  await click(add+'.addonRollback');await expectText('#addonGrants','archive.invalid');await click('#addonInstall');await idle();
  await expectText(add+'.addonStorage','1.0.0');
  await click(add+'.addonRelease');await idle();assert.ok(await $(add+'.addonRollback').isHidden());
  await fixture(3);await expectText('#addonGrants','读取设备运行指标');
  await click('#addonInstall');await idle();
  const multi='当前状态\n▂▄▇▅▂  低负载\n<b>仅作纯文本</b>';
  apps.items[1].status=multi;
  await click('#addonReload');await expectText(other+'.addonStatus','低负载');
  assert.equal(await $(other+'.addonStatus').innerText(),multi);
  assert.equal(await $(other+'.addonStatus b').count(),0);
  assert.equal(await $(other+'.addonStatus').evaluate(el=>getComputedStyle(el).whiteSpace),'pre-wrap');
  assert.ok(apps.items[1].running&&apps.items[1].auto);
  await click(add+'summary');
  assert.ok(await $(add+'.serviceUsage').isVisible()&&await $(add+'.addonFields').isHidden());
  await click(add+'summary');
  await click(add+'.addonRemove');await click(add+'.addonRetain');await idle();assert.equal(history.at(-1),'life.water\nremove\n0');
  await click(other+'.addonRemove');
  accept=false;await click(other+'.addonErase');assert.equal(apps.items.length,1);accept=true;
  await click('#addonBox .panelFold');
  const closed=reads.filter(path=>path==='/addons').length;
  await p.waitForTimeout(3600);
  assert.equal(reads.filter(path=>path==='/addons').length,closed);
  await click('#addonBox .panelFold');
  // 已安装但停用时，插件面板不露出，闹钟不会同时出现在全局和插件中。
  const say='[data-plugin="tts"] .pluginRun';
  assert.ok(await $('#ttsBox').isHidden());
  await click(say);await expectText('#ttsNotice','请输入中文');
  if(await $('#ttsText').isHidden())await click('#ttsBox .panelFold');
  await $('#ttsText').fill('中文'.repeat(31));assert.ok(await $('#ttsSay').isDisabled());
  await $('#ttsText').fill('早上好');await click('#ttsSay');await expectText('#ttsNotice','播报完成');
  assert.ok(spokenTest);await click(say);
  await $('#ttsBox').waitFor({state:'hidden'});
  const cal='[data-plugin="calendar"] .pluginRun';
  assert.ok(await $('#calendarBox').isHidden());
  assert.equal(await $('#global #alarmBox').count(),0);
  assert.equal(await $('#calendarBox #alarmBox').count(),1);
  await click(cal);await expectText('#calSpecial','元旦');await expectText('#calLunar','农历');
  await click('#alarmAdd');await click('#alarmSound .calRemove');
  await expectText('#alarmSound','仅屏幕');
  await click('#calTabWork');await $('#calUpdate').waitFor();
  assert.ok(await $('#alarmBox').isHidden());
  await click('#calTabEvents');await $('#calNew').waitFor();
  await click('#calTabAlarms');await expectText('#alarmSound','仅屏幕');
  await click('#alarmSound .calPick');await click('#alarmLibrary .calUse');
  assert.equal(await $('#alarmSound .audition').getAttribute('data-clip'),'0');
  await click('#alarmCancel');
  assert.equal(await $('#alarmBox .panelFold,#calYear,#calCurrent,#calPeriod,#calClip').count(),0);
  await click('#calTabAlerts');await click('#calEnabled');
  await click('#calSounds [data-kind=holiday] .calPick');
  await $('#calLibrary button.audition').first().waitFor();
  await click('#calLibrary .calUse');await click('#calSave');
  await expectText('#calAlertNotice','已保存');assert.ok(calendar.cfg.enabled);
  assert.deepEqual(calendar.cfg.clips,{holiday:0,terms:-1,lunar:-1,events:-1});
  accept=false;await click(cal);accept=true;
  assert.ok(await $('#calendarBox').isVisible());
  await click(cal);await $('#calendarBox').waitFor({state:'hidden'});
  await click(cal);await expectText('#calAlertState','09:00');
  await click(v+'[role=switch]');assert.equal(await $(v+'[role=switch]').getAttribute('aria-checked'),'true');
  assert.equal(services.items[0].running,false);
  // 停止状态才允许换模型，拒绝非 ZIP、超限和错误模型，刷新后可继续。
  await click(v+'.asrModel summary');await expectText('#modelState','未安装');
  const choose=buffer=>$('#modelFile').setInputFiles({name:'mn5q8-cn.zip',mimeType:'application/zip',buffer});
  await choose(Buffer.alloc(model.limit+1));await expectText('#modelNotice','最大');
  await choose(Buffer.alloc(500));await expectText('#modelNotice','无需解压');
  assert.ok(!writes.includes('/asr-model'));
  await choose(Buffer.concat([zip,zip]));await expectText('#modelNotice','校验未通过');
  await click('#modelReload');await expectText('#modelState','未安装');
  await choose(zip);await expectText('#modelNotice','模型安装完成');
  assert.equal(model.bytes,zip.length);
  await click(v+'.pluginRun');await $('#asrBox').waitFor();
  assert.ok(await $('#modelRemove').isDisabled()&&await $('#modelInstall').isDisabled());
  assert.ok(!reads.includes('/asr'));
  assert.deepEqual(await costs(v),['12.1 KiB','1.95 MiB','采样中']);
  services.items[0].cpu10=287;
  await expectText(v+'.serviceUsage','28.7%');
  services.items[0].cpu10=0;
  await expectText(v+'.serviceUsage','0.0%');
  assert.deepEqual(await costs(v),['12.1 KiB','1.95 MiB','0.0%']);
  await click('#asrBox .panelFold');await expectText('#asrState','已关闭');assert.ok(reads.includes('/asr'));
  await click(v+'.pluginRun');assert.ok(await $('#asrBox').isHidden());
  assert.deepEqual(await costs(v),zero);
  await click('#modelRemove');await expectText('#modelNotice','已移除模型');
  assert.equal(model.installed,false);
  await click(v+'.asrModel summary');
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
  assert.deepEqual(await costs(r),['0 B','0 B','不可用']);
  await upload(zip);await expectText(r+'.pluginSize','4.0.1');await wait();
  await click(r+'.pluginRun');await $('#radioBox').waitFor();
  await click('#radioAdd');await $('#radioName').fill('<b>晨间电台</b>');
  for(const value of ['https://name:pass@radio.invalid/','https://radio.invalid/station.pls','https://radio.invalid/show.htm','ftp://example.invalid/','https://radio.invalid/stream#abc']){
   await $('#radioUrl').fill(value);await click('#radioSave');await expectText('#radioNotice','MP3');
   assert.ok(!writes.includes('/radio'))
  }
  await $('#radioUrl').fill('https://radio.invalid/test.mp3');await click('#radioSave');await $('#station0').waitFor();
  assert.equal(await $('#station0 strong').textContent(),'<b>晨间电台</b>');assert.equal(await $('#station0 b').count(),0);
  await expectText('#radioFormats','M3U8');
  for(const suffix of ['list.m3u?station=71','index.M3U8?x=1&y=2','audio.aac','test.mp3']){
   const address='https://radio.invalid/'+suffix;
   await click('#station0 [aria-label^="编辑"]');
   await $('#radioUrl').fill(address);await click('#radioSave');
   await $('#radioEditor').waitFor({state:'hidden'});
   assert.equal(stream.stations[0].url,address);assert.equal(stream.phase,'idle')
  }
  await $('#radioMinutes').fill('1441');await click('#station0 button:last-child');await expectText('#radioNotice','1440');
  assert.equal(stream.phase,'idle');
  await $('#radioMinutes').fill('5');await click('#station0 button:last-child');await expectText('#radioState','收听中');
  assert.equal(stream.remaining,300);
  // 服务状态按设备快照更新。旧连接的 200 与码率不能让新连接看起来已经起播。
  const updateRadio=async (fields,text)=>{
   Object.assign(stream,fields);
   await click('#pluginReload');await expectText('#radioState',text);
   assert.equal(await $('#radioNow').evaluate(e=>e.scrollWidth<=e.clientWidth+2),true);
   return $('#radioInfo').innerText()
  };
  const reconnect=await updateRadio({phase:'connecting',retries:2,attempt:3,attemptStatus:0,httpStatus:200},'正在连接');
  assert.doesNotMatch(reconnect,/kbps|kHz|200/);
  assert.match(reconnect,/第 2 次重连/);
  const buffering=await updateRadio({phase:'buffering',attemptStatus:200,attemptBytes:16414,bufferMs:2000,targetMs:4800,waitMs:2400},'正在缓冲');
  assert.match(buffering,/起播缓存 2\.0 \/ 4\.8 秒/);assert.match(buffering,/等待 2 秒/);
  assert.ok(await $('#radioInfo').evaluate(e=>e.classList.contains('filling')&&Math.round(parseFloat(e.style.getPropertyValue('--fill')))===42));
  await updateRadio({phase:'buffering',inputSpanMs:15000,inputMs:2500},'正在缓冲');
  // 同一缓冲状态不会改变徽标。等待下一次返回的计数进入详情。
  await expectText('#radioInfo','收包偏慢');
  const slow=await $('#radioInfo').innerText();
  assert.match(slow,/收包偏慢，15\.0 秒收到 2\.5 秒音频/);
  await updateRadio({phase:'buffering',targetMs:2400,inputSpanMs:0,inputMs:0,underruns:0},'正在缓冲');
  await expectText('#radioInfo','起播缓存 2.0 / 2.4 秒');
  await updateRadio({phase:'buffering',targetMs:3600,underruns:1},'正在缓冲');
  await expectText('#radioInfo','恢复缓存 2.0 / 3.6 秒');
  Object.assign(stream,{inputSpanMs:0,inputMs:0,underruns:0});
  const offline=await updateRadio({phase:'offline'},'等待联网');
  assert.match(offline,/Wi-Fi/);assert.ok(await $('#radioStop').isEnabled());
  assert.match(await updateRadio({phase:'retrying',retries:3},'正在重连'),/第 3 次重连/);
  const restored=await updateRadio({phase:'playing',recoveries:1,frames:87,waitMs:0},'收听中');
  assert.match(restored,/已恢复 1 次/);assert.doesNotMatch(restored,/重连|重试|等待/);
  assert.ok(await $('#radioInfo').evaluate(e=>!e.classList.contains('filling')));
  // 相同阶段的短响应仍须刷新供给情况。用定时停止的剩余秒数区分快照。
  let remaining=121;
  const supply=async(fields,text='收听中')=>{
   await updateRadio({...fields,remaining:--remaining},text);
   await expectText('#radioInfo','剩余 '+Math.floor(remaining/60)+' 分 '+remaining%60+' 秒');
   return $('#radioInfo').innerText()
  };
  // 切片之间等清单刷新时没有数据到达，不能误报线路偏慢。换线路后清除历史分片状态。
  const hls=await supply({format:'HLS',codec:'AAC',kbps:64,segments:11,skippedSegments:2,flowPct:0,bufferMs:1000});
  assert.match(hls,/HLS · AAC · 64 kbps.*已收 11 段 · 跳过 2 段/);assert.doesNotMatch(hls,/偏慢/);
  const list=await supply({format:'M3U',codec:'MP3',kbps:128,flowPct:100});
  assert.match(list,/M3U · MP3 · 128 kbps/);assert.doesNotMatch(list,/HLS|段/);
  const direct=await supply({format:'direct',codec:'AAC',segments:0,skippedSegments:0});
  assert.match(direct,/AAC · 128 kbps/);assert.doesNotMatch(direct,/HLS|M3U|段/);
  stream.codec='MP3';
  for(const [flowPct,bufferMs] of [[-1,0],[85,2000],[999,1000],[45,4001]]){
   const normal=await supply({flowPct,bufferMs,standby:false,handoffs:0});
   assert.doesNotMatch(normal,/偏慢|%|备用|接续/);
   assert.match(normal,/128 kbps.*已恢复 1 次/)
  }
  const tight=await supply({flowPct:84,bufferMs:4000});
  assert.match(tight,/缓存 4\.0 秒.*线路偏慢.*84%/);
  const waiting=await supply({standby:true,flowPct:0});
  assert.match(waiting,/线路偏慢，正准备同台备用连接/);
  assert.doesNotMatch(waiting,/已接续|重连|0%/);
  const prepared=await supply({standby:true,flowPct:-1});
  assert.match(prepared,/正准备同台备用连接/);assert.doesNotMatch(prepared,/偏慢/);
  const joined=await supply({standby:false,handoffs:1,flowPct:106});
  assert.match(joined,/已接续同台直播/);assert.doesNotMatch(joined,/偏慢|备用/);
  const refill=await supply({phase:'buffering',bufferMs:1000,targetMs:5200,underruns:1,flowPct:34,inputSpanMs:15000,inputMs:2500},'补充缓冲');
  assert.match(refill,/恢复缓存 1\.0 \/ 5\.2 秒.*线路偏慢.*34%/);
  assert.doesNotMatch(refill,/15\.0 秒收到|已接续/);
  assert.match(await supply({standby:true},'补充缓冲'),/正准备同台备用连接/);
  const resumed=await supply({phase:'playing',standby:false,handoffs:0,flowPct:100,inputSpanMs:0,inputMs:0,underruns:0});
  assert.doesNotMatch(resumed,/偏慢|%|备用|接续/);
  const failed=await updateRadio({phase:'error',error:'连接超时',attempt:5,attemptStatus:0,stalls:2,lastDrop:'connect',netErr:110},'播放失败');
  assert.match(failed,/已尝试 5 次.*断流 2 次.*110/);assert.doesNotMatch(failed,/200|kbps|重试/);
  await expectText('#radioError','连接超时');assert.ok(await $('#radioStop').isDisabled());
  assert.equal(stream.stations[0].url,'https://radio.invalid/test.mp3');
  Object.assign(stream,{error:'',retries:0,recoveries:0,attempt:1,netErr:0,stalls:0});
  await click('#station0 button:last-child');await expectText('#radioState','收听中');
  assert.equal(await $('#radioError').textContent(),'');
  await click('#radioStop');await expectText('#radioState','空闲');
  // 收听由设备独立维持，切换页签后仍可直接停止。
  await click('#station0 button:last-child');await expectText('#radioState','收听中');
  await click('#tab-layout');assert.equal(stream.phase,'playing');
  await click('#tab-plugins');await expectText('#radioState','收听中');
  await click('#station0 button:last-child');await expectText('#radioState','空闲');
  // 目录跨过二十项。排序、置顶和收听中途取消置顶不改变正在播放的编号。
  for(let i=1;i<24;i++)stream.stations.push({...empty(i),name:'频道'+i,url:'https://radio.invalid/'+i});
  ++stream.radioRev;await click('#pluginReload');await $('#station23').waitFor();
  const ids=()=>p.locator('#radioList .row').evaluateAll(rows=>rows.map(r=>r.id));
  assert.deepEqual(await ids(),Array.from({length:24},(_,i)=>'station'+i));
  assert.ok(await $('#radioAdd').isEnabled());
  await click('#station23 button:last-child');await expectText('#radioState','收听中');
  await expectText('#station23 small','收听 1 次');
  await click('#station23 .radioPin');await expectText('#station23 small','已置顶');
  assert.equal((await ids())[0],'station23');
  assert.equal(stream.station,23);await expectText('#station23 button:last-child','停止');
  await click('#station23 .radioPin');await expectText('#station23 .radioPin','置顶');
  await click('#radioStop');await expectText('#radioState','空闲');
  await $('#station23').scrollIntoViewIfNeeded();
  const grab=await $('#station23 .radioDrag').boundingBox(),drop=await $('#station0').boundingBox();
  await p.mouse.move(grab.x+9,grab.y+14);await p.mouse.down();
  await p.mouse.move(grab.x+9,drop.y+22,{steps:6});await p.mouse.up();
  await p.waitForFunction(()=>document.querySelector('#radioList').firstElementChild.id==='station0');
  assert.deepEqual((await ids()).slice(0,2),['station0','station23']);
  await $('#station23 .radioDrag').press('ArrowUp');
  await p.waitForFunction(()=>document.querySelector('#radioList').firstElementChild.id==='station23');
  // 浏览器真实触控事件，防止触摸滚动抢走拖动或误触播放。
  await $('#station23').scrollIntoViewIfNeeded();
  const touch=await p.context().newCDPSession(p);
  const tapStart=await $('#station23 .radioDrag').boundingBox(),tapEnd=await $('#station0').boundingBox();
  const gesture=(type,y)=>touch.send('Input.dispatchTouchEvent',{type,touchPoints:y?[{x:tapStart.x+10,y}]:[]});
  await gesture('touchStart',tapStart.y+16);
  // 按手指拖动的节奏发出触控事件，区分手势与随后独立的编辑点击。
  await p.waitForTimeout(85);
  await gesture('touchMove',tapEnd.y+20);
  await p.waitForTimeout(85);
  await gesture('touchEnd');
  await p.waitForFunction(()=>document.querySelector('#radioList').firstElementChild.id==='station0');
  await p.waitForFunction(()=>!document.querySelector("#station23 .radioPin").disabled);
  assert.deepEqual((await ids()).slice(0,2),['station0','station23']);
  assert.equal(stream.phase,'idle');
  await p.waitForTimeout(420);
  await click('#station23 [aria-label^="编辑"]');await click('#radioRemove');
  await $('#station23').waitFor({state:'detached'});await expectText('#radioFilters','全部 23');
  await click('#radioAdd');await $('#radioName').fill('新频道');
  await $('#radioUrl').fill('https://radio.invalid/new.mp3');await click('#radioSave');
  await $('#station23').waitFor();assert.equal(stream.stations[23].name,'新频道');
  await click('#station0 [aria-label^="编辑"]');
  for(const width of [320,375,768,1280]){
   await p.setViewportSize({width,height:825});
   const over=await p.evaluate(()=>[...document.querySelectorAll('#nav,#plugins,#plugins .foldBody,#plugins .row,#plugins .serviceUsage,#plugins .serviceUsage b')].filter(e=>e.scrollWidth>e.clientWidth+2).map(e=>[e.id,e.className,e.clientWidth,e.scrollWidth]));
   assert.deepEqual(over,[],'横向溢出 '+width+' '+JSON.stringify(over))
  }
  await click(other+'.addonErase');await idle();assert.equal(history.at(-1),'office.timer\nremove\n1');
  await click('#radioRemove');await $('#station0').waitFor({state:'detached'});
  // 预设通过原有保存接口写入。切分类、浏览和重复点击不会启动收听。
  await p.setViewportSize({width:320,height:830});
  const oldWrites=writes.length;
  await click('#radioBrowse');
  const presetInfo=await p.evaluate(()=>({
   presets:window.boxRadioPresets,groups:window.boxRadioCategories,
   kinds:['KEC65','英语·晨读','广播剧·经典','BBC','古典音乐','其他·英语','自定义'].map(window.boxRadioCategory)
  }));
  assert.deepEqual(presetInfo.kinds,['知识','英语','故事','新闻','音乐','其他','其他']);
  assert.equal(new Set(presetInfo.presets.map(v=>v[1])).size,presetInfo.presets.length);
  const cnr='http://ngcdn001.cnr.cn/live/zgzs/index.m3u8';
  assert.deepEqual(presetInfo.presets.filter(([,u])=>u===cnr),[['新闻·中国之声',cnr]]);
  assert.ok(await $('#radioChoices [data-category="新闻"] button[data-url="'+cnr+'"]').isEnabled());
  for(const [n,url] of presetInfo.presets){
   assert.ok(Buffer.byteLength(n)<=48&&url.length<=320&&/^https?:\/\//.test(url));
   assert.ok(presetInfo.groups.includes(n.split('·')[0]));
  }
  for(const type of presetInfo.groups.slice(0,-1)){
   const count=presetInfo.presets.filter(([n])=>n.startsWith(type+'·')).length;
   assert.ok(count>=3);
   await click('#radioFilters [data-category="'+type+'"]');
   assert.equal(await $('#radioChoices button:visible').count(),count);
   assert.equal(await $('#radioFilters .sel').textContent(),type+' '+count)
  }
  assert.equal(writes.length,oldWrites);
  const first=$('#radioChoices button:visible').first();
  await first.tap();await expectText('#radioChoices','已添加');
  assert.equal(writes.length,oldWrites+1);assert.equal(stream.phase,'idle');
  assert.ok(await first.isDisabled());
  await click('#radioSaved');await click('#radioFilters [data-category="知识"]');
  assert.equal(await $('#radioList .row:visible').count(),1);
  assert.ok(await $('#station0 .radioDrag').isHidden());
  assert.ok(await $('#station0').evaluate(e=>e.offsetHeight<=48&&e.scrollWidth<=e.clientWidth+1));
  await click('#station0 [aria-label^="编辑"]');await click('#radioRemove');
  await $('#station0').waitFor({state:'detached'});
  await expectText('#radioFilters .sel','全部 23');
  await click('#radioBrowse');assert.ok(await first.isEnabled());
  for(const width of [320,375,768,1280]){
   await p.setViewportSize({width,height:825});
   assert.ok(await $('#radioBox').evaluate(e=>[e,...e.querySelectorAll('#radioTools,#radioChoices .row,#radioFilters')].every(r=>r.scrollWidth<=r.clientWidth+2)))
  }
  // 浏览、过滤及同步独立于个人目录。只有点击添加才保存，订阅地址绝不被浏览器拿来播放。
  const search=$('#radioSearch'),rows=$('#radioFeedRows .row:visible');
  const typeSearch=q=>search.fill(q);
  const searchClear=()=>click('#radioSearchClear');
  await click('#radioSaved');await typeSearch('新频道');
  assert.equal(await $('#radioList .row:visible').count(),1);
  assert.ok(await $('#station23 .radioDrag').isHidden());
  await searchClear();assert.equal(await $('#radioList .row:visible').count(),23);
  await click('#radioBrowse');await click('#radioFilters [data-category="全部"]');
  await typeSearch('中国之声');
  assert.equal(await $('#radioChoices button:visible').count(),1);
  await searchClear();
  assert.equal(feed.loads,0);await click('#radioSubscribe');await $('#radioSync:enabled').waitFor();
  assert.equal(feed.loads,1);assert.deepEqual(feed.requests,[]);
  const oldBook=JSON.stringify(stream.stations),line=(name,url)=>'#EXTINF:-1,'+name+'\n'+url+'\n';
  const url1='https://radio.invalid/news1.m3u8',url2='https://radio.invalid/news2.m3u8';
  const a=line('CNR-1 中国之声',url1),b=line('中国之声',url2);
  const sample='#EXTM3U\n'+a+b+line('重复地址',url1)+
    line('<b>文字测试</b>', 'https://radio.invalid/text')+
    line('外语广播播客'.repeat(8),'https://radio.invalid/long')+
    Array.from({length:40},(_,i)=>line('音乐模拟频道'+i,'https://radio.invalid/song/'+i)).join('');
  const sync=async(...responses)=>{
   const start=feed.requests.length;
   feed.responses.push(...responses);
   await click('#radioSync');
   await $('#radioSync:enabled').waitFor();
   assert.equal(feed.responses.length,0);
   assert.deepEqual(feed.requests.slice(start),[primary,backup].slice(0,responses.length))
  };
  await sync(null,sample);
  assert.ok(feed.cache.endsWith(sample));assert.match(feed.cache,/^\d{10} 1\n/);
  assert.equal(JSON.stringify(stream.stations),oldBook);assert.equal(stream.phase,'idle');
  assert.equal(await rows.count(),30);
  await click('#radioNext');assert.equal(await rows.count(),14);
  await click('#radioPrev');assert.equal(await rows.count(),30);
  for(const width of [320,375,768,1280]){
   await p.setViewportSize({width,height:825});
   const over=await p.evaluate(()=>[...document.querySelectorAll('#radioBox,#radioTools,#radioFilters,#radioFeedRows,#radioFeedRows .row')].filter(e=>e.scrollWidth>e.clientWidth+2).map(e=>[e.id,e.className,e.clientWidth,e.scrollWidth]));
   assert.deepEqual(over,[],'订阅界面横向溢出 '+width+' '+JSON.stringify(over))
  }
  await p.setViewportSize({width:320,height:825});
  await click('#radioFilters [data-category="新闻"]');assert.equal(await rows.count(),2);
  await click('#radioFilters [data-category="全部"]');await typeSearch('文字测试');
  assert.equal(await rows.count(),1);assert.ok((await rows.first().innerText()).includes('<b>文字测试</b>'));
  assert.equal(await $('#radioFeedRows b:has-text("文字测试")').count(),0);
  await typeSearch('不存在的电台');assert.equal(await rows.count(),0);assert.ok(await $('#radioNoMatch').isVisible());
  await typeSearch('中國之聲');assert.equal(await rows.count(),2);
  await typeSearch('cnr 1');assert.equal(await rows.count(),1);
  const feedAction=title=>rows.first().locator('button').filter({hasText:title});
  await feedAction('播放').tap();await expectText('#radioState','收听中');
  assert.equal(stream.station,-2);assert.equal(stream.feedUrl,url1);await expectText('#radioTitle','中国之声');
  assert.equal(await feedAction('停止').count(),1);
  assert.equal(JSON.stringify(stream.stations),oldBook);
  await click('#radioStop');await expectText('#radioState','空闲');
  await feedAction('添加').tap();await expectText('#radioFeedRows','已添加');
  assert.ok(await feedAction('已添加').isDisabled());
  assert.equal(stream.stations.length,24);
  const added=stream.stations.find(s=>s.url===url1);assert.ok(added);
  await feedAction('播放').tap();await expectText('#radioState','收听中');
  assert.equal(stream.station,added.id);assert.equal(added.plays,1);
  await click('#radioStop');await expectText('#radioState','空闲');
  await searchClear();
  // 切回订阅只读盒子缓存；重复下载同一批内容不改变收藏、播放次数或更新时间。
  const previous=feed.requests.length,loads=feed.loads,snapshot=feed.cache;
  await click('#radioSaved');await click('#radioSubscribe');await $('#radioSync:enabled').waitFor();
  assert.equal(feed.loads,loads+1);assert.equal(feed.requests.length,previous);
  assert.equal(await rows.count(),30);
  await sync(sample);await expectText('#radioFeedStatus','已是最新');
  assert.equal(feed.cache,snapshot);assert.equal(added.plays,1);
  const saved=feed.saved;
  await sync('<html>错误页面</html>',null);
  assert.equal(feed.saved,saved);assert.equal(feed.cache,snapshot);assert.equal(await rows.count(),30);
  assert.match(await $('#radioFeedStatus').textContent(),/失败|保留|无法/);
  await sync('#EXTM3U\n'+b);
  assert.equal(await rows.count(),1);assert.ok(feed.cache.endsWith(b));
  assert.ok(!feed.cache.includes(url1));assert.ok(stream.stations.includes(added));
  accept=false;await click('#radioFeedClear');assert.ok(feed.cache.endsWith(b));
  accept=true;await click('#radioFeedClear');await $('#radioSync:enabled').waitFor();
  assert.equal(await rows.count(),0);assert.equal(feed.cache,'0 0\n');
  assert.ok(stream.stations.includes(added));assert.equal(stream.phase,'idle');
  accept=false;await click(r+'.pluginRemove');assert.ok(services.items[1].installed);
  accept=true;await click(r+'.pluginRemove');await expectText(r+'.pluginState','未安装');
  assert.ok(await $('#radioBox').isHidden());
  await click('#tab-layout');
  const count=reads.length;
  await p.waitForTimeout(3700);assert.equal(reads.length,count);
  expired=true;await $('#tab-plugins').tap();await $('#login').waitFor();assert.ok(await $('#home').isHidden());
  await $('#calendarBox').waitFor({state:'hidden'});
  assert.equal(await $('#pluginList .pluginItem').count(),0);
  calendar.today=20260104;calendar.holiday='调休上班';calendar.rev++;
  expired=false;
  await $('#pin').fill('012345');await $('#pin').press('Enter');await wait();
  if(await $('#plugins').isHidden())await click('#tab-plugins');
  await expectText('#calSpecial','调休上班');await expectText('#calDate','2026-01-04');
  assert.equal(await $('#pluginList .pluginItem').count(),4);
  await touch.detach();
  assert.deepEqual(errors,[]);
  console.log('插件控制台通过 · 中文识别模型安装与移除、TTS 启停与输入长度、逐插件 RAM/PSRAM/CPU 采样与无读数兼容、双扩展热插拔、权限确认、表单和回滚备份、访问码、安装更新、重启重连、启停自启、语音按需加载、电台管理和播放、订阅主备同步、搜索与翻页、日期闹钟和字模、扩展指标权限和多行状态、卸载、页签轮询及窄屏');
 }finally{await browser.close()}
})().catch(e=>{console.error(e.stack);process.exitCode=1});
