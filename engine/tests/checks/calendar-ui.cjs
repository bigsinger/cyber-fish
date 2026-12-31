// node engine/tests/checks/calendar-ui.cjs。断网运行，所有年份、设备及外站响应均为测试桩。
'use strict';
const fs=require('node:fs'),assert=require('node:assert/strict'),path=require('node:path');
const {chromium}=require('playwright-core');
const src=f=>fs.readFileSync(path.resolve(__dirname,'../../web/'+f),'utf8');
(async()=>{
 const browser=await chromium.launch({executablePath:process.env.CHROME_PATH,args:['--disable-background-networking','--no-proxy-server']});
 try{
  const p=await browser.newPage({offline:true,viewport:{width:320,height:840},hasTouch:true});
  p.setDefaultTimeout(3500);
  const errors=[];p.on('pageerror',e=>errors.push(String(e)));p.on('dialog',d=>d.accept());
  const panel=src('calendar.html').replace('<!--ALARMS-->','<div id="alarmBox"><button id="alarmStop" hidden>停止</button><select id="alarmClip"><option value="2">本地声</option></select></div>');
  await p.setContent('<meta charset="utf-8"><style>*{box-sizing:border-box}[hidden]{display:none!important}.row{display:flex;align-items:center}body{margin:0}#pane{padding:12px}'+src('box.css')+src('calendar.css')+'</style><div id="pane"><div id="plugins">'+panel+'</div></div>');
  await p.addScriptTag({content:[
   "const $=id=>document.getElementById(id);let online=true,busy=false;const authFail=()=>{throw Error('auth')};",
   "const record={rev:1,today:20260101,lunar:'农历十一月',term:'',cfg:{enabled:false,minute:540,clip:-1,holiday:true,terms:true,lunar:true,events:true},years:[],events:[[20261225,'节日甲'],[20271231,'另一个年份']],builtIn:[2025,2026,2027]};",
   "window.posted=[];window.queries=[];window.calendarInk=d=>({...d,ink:'test'});",
   "async function get(path,body){if(path!=='/calendar')throw Error('bad path');if(body){const payload=JSON.parse(body);if(payload.rev!==record.rev)throw 409;posted.push(payload);Object.assign(record,payload);record.rev++}return JSON.parse(JSON.stringify(record))}",
   "window.fetch=async(url,opt)=>{queries.push({url,opt});if(url.includes('raw.github')||url.includes('2027'))return new Response('missing',{status:404});return new Response(JSON.stringify({year:2026,papers:['gov.cn'],days:Array.from({length:7},(_,i)=>({name:'假期',date:'2026-01-0'+(i+1),isOffDay:i!==3}))}))};",
   src('calendar.js'),
   "$('calendarBox').hidden=false;calendarUI.visible(true)"
  ].join('\n')});
  const read=async()=>{await p.waitForFunction(()=>!$('calReload').disabled);return p.evaluate(()=>({last:posted[posted.length-1],calls:posted.length,record,queries}))};
  const el=id=>p.locator('#'+id), click=async id=>el(id).click();
  const upload=async(events,work=false)=>{
   const text=['BEGIN:VCALENDAR','VERSION:2.0',...events.map(([d,n])=>'BEGIN:VEVENT\nDTSTART;VALUE=DATE:'+d+'\nSUMMARY:'+n+'\nEND:VEVENT'),'END:VCALENDAR'].join('\r\n');
   await click(work?'calImport':'calEventImport');
   await el('calFile').setInputFiles({name:'example.ics',mimeType:'text/calendar',buffer:Buffer.from(text)});
   await el('calPreview').waitFor()
  };
  assert.equal(await el('calDate').innerText(),'2026-01-01　星期四');
  const page=async name=>{
   const active=p.locator('#calTabs [aria-selected=true]');
   assert.equal(await active.getAttribute('aria-controls'),'cal'+name);
   assert.equal(await p.locator('#calendarBox [role=tabpanel]:visible').count(),1);
   assert.ok(await el('cal'+name).isVisible());
   assert.equal(await el('calPeriod').isVisible(),['Work','Events'].includes(name)&&!await el('calEditor').isVisible());
  };
  await page('Alarms');await el('calTabAlarms').press('ArrowRight');await page('Work');
  await p.evaluate(()=>$('alarmStop').hidden=false);await el('calRing').waitFor();
  await p.evaluate(()=>$('alarmStop').hidden=true);
  await click('calUpdate');await p.waitForFunction(()=>posted.length>0);
  const r=await read();
  assert.equal(r.calls,1);assert.equal(r.last.ink,'test');
  assert.deepEqual(r.last.years[0].days[3],[20260104,1,'假期']);
  assert.equal(r.queries.length,2);
  for(const q of r.queries){
   assert.equal(q.opt.credentials,'omit');assert.equal(q.opt.referrerPolicy,'no-referrer');
   assert.equal(q.opt.headers,undefined);assert.equal(q.opt.redirect,'error')
  }
  await el('calYear').selectOption('2027');
  await click('calUpdate');
  assert.equal((await read()).calls,1);
  assert.match(await el('calNotice').innerText(),/手动导入/);
  await click('calCurrent');
  await upload([[20260501,'劳动节'],[20260502,'补班']],true);
  await click('calBack');
  assert.equal((await read()).calls,1);
  await click('calTabEvents');await page('Events');
  await upload([[20261225,'节日甲'],[20261225,'<img onerror=1>']]);
  assert.equal(await p.locator('#calPreviewList img').count(),0);
  await click('calMerge');
  assert.equal((await read()).last.events.length,3);
  assert.deepEqual((await read()).last.years,r.last.years);
  await upload([[20260308,'妇女节']]);await click('calReplace');
  assert.deepEqual((await read()).last.events,[[20260308,'妇女节'],[20271231,'另一个年份']]);
  await click('calNew');
  await el('calWhen').fill('2026-11-02');await el('calName').fill('纪念日');
  await click('calTabWork');await click('calTabEvents');
  assert.equal(await el('calName').inputValue(),'纪念日');await el('calName').press('Enter');
  assert.deepEqual((await read()).last.events[1],[20261102,'纪念日']);
  await click('calTabAlerts');await page('Alerts');
  await click('calEnabled');await click('calTerms');await el('calTime').fill('12:30');await el('calClip').selectOption('2');
  await click('calTabAlarms');await page('Alarms');await el('calTabAlarms').press('End');await page('Alerts');
  assert.equal(await el('calTime').inputValue(),'12:30');
  await click('calSave');
  assert.deepEqual((await read()).last.cfg,{enabled:true,minute:750,clip:2,holiday:true,terms:false,lunar:true,events:true});
  await click('calTabWork');await click('calClearDays');
  assert.equal((await read()).last.years.length,0);assert.equal(await el('calSource').innerText(),'内置');
  for(const width of [320,375,768,1280]){
   await p.setViewportSize({width,height:840});
   for(const name of ['Alarms','Work','Events','Alerts']){
    await click('calTab'+name);await page(name);
    const over=await p.evaluate(()=>Array.from(document.querySelectorAll('#calendarBox,#calTabs,#calTabs button,[role=tabpanel],.row')).filter(el=>el.scrollWidth>el.clientWidth+2).map(el=>[el.id,el.className,el.scrollWidth,el.clientWidth]));
    assert.deepEqual(over,[],'宽度 '+width+' '+JSON.stringify(over))
   }
  }
  await click('calTabEvents');await p.evaluate(()=>record.rev++);
  const prior=(await read()).calls;
  await click('calClearEvents');assert.equal((await read()).calls,prior);
  assert.match(await el('calNotice').innerText(),/刷新/);
  await click('calReload');await click('calClearEvents');
  assert.deepEqual((await read()).last.events,[[20271231,'另一个年份']]);
  assert.deepEqual(errors,[]);
  console.log('日历控制台通过 · 四页切换、方向键、切页保留草稿、跨页停止闹钟、本年更新及失败保护、双源、权限、预览、取消、替换合并、多年、设置、冲突、清除及窄屏')
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
