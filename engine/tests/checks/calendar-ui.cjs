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
  const panel=src('calendar.html').replace('<!--ALARMS-->','<div id="alarmBox"><h3>闹钟</h3><button id="alarmStop" hidden>停止</button></div>');
  await p.setContent('<meta charset="utf-8"><style>*{box-sizing:border-box}[hidden]{display:none!important}.row{display:flex;align-items:center}body{margin:0}#pane{padding:12px}'+src('box.css')+src('calendar.css')+src('soundpicker.css')+'</style><div id="pane"><div id="plugins">'+panel+'</div></div>');
  await p.addScriptTag({content:[
   "const $=id=>document.getElementById(id);let online=true,busy=false;const authFail=()=>{throw Error('auth')};",
   "window.boxTtsService=()=>({running:true,auto:true});const record={rev:1,schedule:1,soundRev:10,today:20260101,lunar:'农历十一月',term:'',cfg:{enabled:false,minute:540,clip:-1,holiday:true,terms:true,lunar:true,events:true},years:[],events:[[20261225,'节日甲'],[20271231,'另一个年份']],builtIn:[2025,2026,2027]};",
   "window.posted=[];window.queries=[];window.calendarInk=d=>({...d,ink:'test'});",
   "window.service={running:true,auto:false,installed:true};window.boxRadioService=()=>service;window.boxRadioCategory=row=>row.name.split('·')[0];window.boxRadioStart=async()=>{service.running=true;calendarUI.locks()};window.boxRadioAuto=async()=>{service.auto=true;calendarUI.locks()};",
   "window.lookups=0;window.stations=[{name:'音乐·<img onerror=1>',ref:4294967295,id:102,pinned:true},{name:'英语·小故事',ref:34,id:10}];",
   "async function get(path,body){if(path==='/radio'){if(body)throw Error('unexpected playback');lookups++;if(!service.running)throw 409;return {stations:stations.map(s=>({...s}))}}if(path!=='/calendar')throw Error('bad path');if(body){const payload=JSON.parse(body);if(payload.rev!==record.rev)throw 409;posted.push(payload);Object.assign(record,payload);record.rev++}return JSON.parse(JSON.stringify(record))}",
   "window.fetch=async(url,opt)=>{queries.push({url,opt});if(url.includes('raw.github')||url.includes('2027'))return new Response('missing',{status:404});return new Response(JSON.stringify({year:2026,papers:['gov.cn'],days:Array.from({length:7},(_,i)=>({name:'假期',date:'2026-01-0'+(i+1),isOffDay:i!==3}))}))};",
   "window.sceneAccents={};const S={bundles:{private:[0,1<<11]},sound:{names:Array(35).fill(''),volume:28,hidden:1<<3,sceneHidden:2,playing:-1,alarm:{synced:true,year:2026}}};Object.assign(S.sound.names,{2:'清风',3:'隐藏',11:'私有',12:'用户文件',31:'风铃',32:'隐藏环境',33:'海岸',34:'玩法音效'});",
   "window.actions=[];const command=async (...args)=>{actions.push(args);S.sound.preview=args[1]===19;S.sound.playing=S.sound.preview?args[2]:-1;calendarUI.locks();return true};",
   src('classify.js'),src('resources.js'),src('soundpicker.js'),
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
   assert.equal(await p.locator('#calPeriod,#calYear,#calCurrent,#calClip').count(),0);
  };
  await page('Alarms');await el('calTabAlarms').press('ArrowRight');await page('Alerts');await el('calTabAlerts').press('ArrowRight');await page('Work');
  await p.evaluate(()=>$('alarmStop').hidden=false);await el('calRing').waitFor();
  await p.evaluate(()=>$('alarmStop').hidden=true);
  await click('calUpdate');await p.waitForFunction(()=>posted.length>0);
  const r=await read();
  assert.equal(r.calls,1);assert.equal(r.last.soundRev,10);assert.equal(r.last.ink,'test');
  assert.deepEqual(r.last.years[0].days[3],[20260104,1,'假期']);
  assert.equal(r.queries.length,2);
  for(const q of r.queries){
   assert.equal(q.opt.credentials,'omit');assert.equal(q.opt.referrerPolicy,'no-referrer');
   assert.equal(q.opt.headers,undefined);assert.equal(q.opt.redirect,'error')
  }
  await p.evaluate(()=>{record.today=20270101;S.sound.alarm.year=2027;calendarUI.locks()});
  assert.ok(await el('calUpdate').isDisabled());
  await click('calReload');await read();
  assert.equal(await el('calSource').innerText(),'内置');
  await click('calUpdate');
  assert.equal((await read()).calls,1);
  assert.match(await el('calNotice').innerText(),/手动导入/);
  await p.evaluate(()=>{record.today=0;S.sound.alarm.synced=false});
  await click('calReload');await read();
  assert.ok(await el('calUpdate').isDisabled());assert.ok(await el('calImport').isDisabled());
  await click('calTabEvents');assert.ok(await el('calNew').isDisabled());
  await click('calTabWork');await p.evaluate(()=>{record.today=20260101;Object.assign(S.sound.alarm,{synced:true,year:2026})});
  await click('calReload');await read();
  assert.equal(await el('calSource').innerText(),'已导入 · 7 天');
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
  await click('calEnabled');await click('calTerms');await el('calTime').fill('12:30');
  const card=k=>p.locator('#calSounds [data-kind='+k+']'),pick=k=>card(k).locator('.calPick').click();
  const item=i=>p.locator('#calLibraryList [data-asset="'+i+'"]');
  const open=async i=>{
   const box=item(i).locator('xpath=ancestor::details');
   if(!await box.evaluate(d=>d.open))await box.locator('summary').click()
  };
  const add=async i=>{await open(i);await item(i).locator('.calUse').click()};
  const trial=async row=>{
   const btn=row.locator('button.audition').first();
   await btn.click();assert.equal(await btn.innerText(),'停止');
   await btn.click();assert.equal(await btn.innerText(),'试播')
  };
  await pick('holiday');
  assert.deepEqual(await p.locator('#calLibraryList [data-asset]').evaluateAll(list=>list.map(e=>+e.dataset.asset)),[2,12,31,33]);
  await trial(item(2));await add(2);await trial(card('holiday'));
  await pick('terms');await add(33);
  await pick('lunar');await add(31);
  await pick('events');await add(12);
  await card('events').locator('.calRemove').click();
  assert.ok((await card('events').innerText()).includes('仅屏幕提示'));
  assert.equal(await p.evaluate(()=>S.sound.names[12]),'用户文件');
  assert.deepEqual(await p.evaluate(()=>actions),[['sound',19,2],['sound',20,2],['sound',19,2],['sound',20,2]]);
  await click('calTabAlarms');await page('Alarms');await el('calTabAlarms').press('End');await page('Events');await el('calTabEvents').press('Home');await el('calTabAlarms').press('ArrowRight');await page('Alerts');
  assert.equal(await el('calTime').inputValue(),'12:30');
  await click('calSave');
  assert.deepEqual((await read()).last.cfg,{enabled:true,minute:750,clips:{holiday:2,events:-1,terms:33,lunar:31},radios:{holiday:0,terms:0,lunar:0,events:0},holiday:true,terms:false,lunar:true,events:true});
  await p.evaluate(()=>{S.sound.volume=0;calendarUI.locks()});
  assert.ok(await card('holiday').locator('button.audition').isDisabled());
  await p.evaluate(()=>{S.sound.volume=30;S.sound.alarm.ringing=true;calendarUI.locks()});
  assert.ok(await card('holiday').locator('button.audition').isDisabled());
  await p.evaluate(()=>{S.sound.alarm.ringing=false;calendarUI.locks()});
  await pick('holiday');await add(12);await click('calSave');
  assert.deepEqual((await read()).last.cfg.clips,{holiday:12,events:-1,terms:33,lunar:31});
  await p.evaluate(()=>{S.sound.names[12]='同槽新文件';calendarUI.locks()});
  await el('calTime').fill('14:10');await click('calSave');
  assert.match(await el('calAlertNotice').innerText(),/音效已变化/);
  await card('holiday').locator('.calRemove').click();await click('calSave');
  assert.equal((await read()).last.cfg.clips.holiday,-1);
  await p.evaluate(()=>{delete record.cfg.clips;record.cfg.clip=2});
  await click('calReload');await read();
  assert.equal(await p.locator('#calSounds .inventoryItem > span').allTextContents().then(rows=>rows.filter(v=>v==='清风').length),4);
  // 打开选台器才读取目录，试播音效、选择电台均不应额外启动网络播放。
  assert.equal(await p.evaluate(()=>lookups),0);
  const stationsFor=k=>card(k).locator('.calStationPick').click();
  await p.evaluate(()=>{for(let i=0;i<30;i++)stations.push({name:'新闻·'+i+'A'.repeat(32),ref:i+300,id:200+i})});
  await stationsFor('holiday');
  await p.locator('#calLibraryRadio input').waitFor();
  assert.equal(await p.locator('#calLibraryRadio [data-ref]').count(),32);
  assert.equal(await p.locator('#calLibraryRadio img').count(),0);
  await p.locator('#calLibraryRadio input').fill('新闻');
  assert.equal(await p.locator('#calLibraryRadio [data-ref]').count(),30);
  assert.ok(await p.evaluate(()=>[...document.querySelectorAll('#calLibraryRadio,#calLibraryRadio .inventoryItem,.calStationRow')].every(x=>x.clientWidth+2>=x.scrollWidth)));
  await p.evaluate(()=>stations.length=2);
  await p.locator('#calLibraryRadio input').fill('英语');
  await p.locator('#calLibraryRadio [data-ref="34"] button').click();
  assert.match(await card('holiday').innerText(),/备用 · 清风/);
  assert.match(await card('holiday').innerText(),/8 秒内未开播/);
  assert.match(await card('holiday').innerText(),/60 秒/);
  assert.equal(await p.evaluate(()=>service.auto),false);
  await card('holiday').locator('.calRadioService').click();
  assert.equal(await p.evaluate(()=>service.auto),true);
  await stationsFor('events');
  await p.locator('#calLibraryRadio [data-ref="4294967295"] button').click();
  await card('events').locator('.calRemove').click();
  assert.match(await card('events').innerText(),/备用 · 仅屏幕/);
  await click('calSave');
  const saved=(await read()).last.cfg;
  assert.deepEqual(saved.radios,{holiday:34,events:4294967295,lunar:0,terms:0});
  assert.equal(saved.clips.holiday,2);assert.equal(saved.clips.events,-1);
  await p.evaluate(()=>{stations.reverse();stations[0].name='英语·新名字';stations[1].ref=99});
  await click('calReload');await read();
  await card('holiday').getByText('电台 · 英语·新名字').waitFor();
  assert.match(await card('events').innerText(),/移除或更换地址/);
  await card('events').locator('.calStationRemove').click();
  await click('calSave');assert.equal((await read()).last.cfg.radios.events,0);
  assert.equal(await p.evaluate(()=>stations.length),2);
  await p.evaluate(()=>{service.running=false;calendarUI.locks()});
  await card('holiday').getByRole('button',{name:'启动网络电台'}).click();
  await card('holiday').getByText('电台 · 英语·新名字').waitFor();
  assert.ok(await p.evaluate(()=>service.running));
  await stationsFor('holiday');await p.locator('#calLibraryRadio input').press('Escape');
  assert.equal(await p.locator('#calLibraryRadio').count(),0);
  await click('calTabWork');await click('calClearDays');
  assert.equal((await read()).last.years.length,0);assert.equal(await el('calSource').innerText(),'内置');
  for(const width of [320,375,768,1280]){
   await p.setViewportSize({width,height:840});
   for(const name of ['Alarms','Work','Events','Alerts']){
    await click('calTab'+name);await page(name);
    if(name==='Alerts')await pick('terms');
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
  // 同名同月日按公历、农历和单次独立保存，导入和清空仅影响本年单次。
  await p.setViewportSize({width:320,height:760});
  const annual=async mode=>{
   await click('calNew');
   assert.equal(await el('calRepeat').inputValue(),'once');
   await el('calRepeat').selectOption(mode);
   assert.ok(await el('calWhen').isHidden());
   await el('calMonth').selectOption('2');
   assert.equal(await p.locator('#calDay option').count(),mode==='solar'?29:30);
   await el('calDay').selectOption('29');
   assert.match(await el('calRule').innerText(),mode==='solar'?/28 日/:/闰月/);
   assert.ok(await el('calEditor').evaluate(e=>e.scrollWidth<=e.clientWidth+2));
   await el('calName').fill('生日');await click('calAdd');await read()
  };
  await annual('solar');await annual('lunar');
  const rows=[[229,'生日','solar'],[229,'生日','lunar'],[20271231,'另一个年份']];
  assert.deepEqual((await read()).last.events,rows);
  assert.equal((await read()).last.annual,1);
  assert.ok(await el('calClearEvents').isHidden());
  assert.match(await el('calEventList').innerText(),/农历 二月廿九/);
  await upload([[20260102,'本年']]);await click('calReplace');
  await click('calClearEvents');
  assert.deepEqual((await read()).last.events,rows);
  await p.evaluate(()=>{record.today=20270228;record.due=[0];S.sound.alarm.year=2027});
  await click('calReload');await read();
  assert.equal(await el('calSpecial').innerText(),'生日');
  await p.locator('#calEventList .calEdit').nth(1).click();
  assert.equal(await el('calRepeat').inputValue(),'lunar');
  assert.equal(await el('calDay').inputValue(),'29');
  await el('calDay').selectOption('30');await el('calName').fill('新生日');
  await click('calAdd');rows[1]=[230,'新生日','lunar'];
  assert.deepEqual((await read()).last.events,rows);
  await p.locator('#calEventList .calDanger').first().click();await read();
  await p.locator('#calEventList .calDanger').first().click();await read();
  assert.deepEqual((await read()).last.events,rows.slice(2));
  assert.equal((await read()).last.annual,1);
  await click('calNew');await el('calRepeat').selectOption('month');
  assert.ok(await el('calMonth').isHidden());
  await el('calDay').selectOption('31');await el('calName').fill('缴费');await click('calAdd');
  const monthly=(await read()).last;
  assert.ok(monthly.events.some(row=>row[2]==='month'&&row[0]===31));assert.equal(monthly.schedule,1);
  await click('calTabAlerts');
  for(const id of ['calEnabled','calCustom'])if(await el(id).getAttribute('aria-checked')==='false')await click(id);
  const eventSound=card('events');
  if(await eventSound.locator('.calStationRemove').isVisible())await eventSound.locator('.calStationRemove').click();
  await eventSound.locator('.calSpeechPick').click();
  await eventSound.locator('.calSpeechText').fill('提醒，{标题}');
  await click('calSave');assert.equal((await read()).last.cfg.tts.events,'提醒，{标题}');
  // 加载正式闹钟编辑器和同一个选择器，其他声音控件只需占位，不访问任何设备。
  await click('calTabAlarms');
  const alarm=src('box.py').match(/<div id="alarmBox"[^]*?<\/div>(?=<div id="decor">)/)[0];
  await p.evaluate(markup=>{
   $('alarmBox').outerHTML=markup;$('alarmBox').hidden=false;
   for(const id of ['soundBox','soundRestore','uploadState','soundVolume','soundPercent','soundFile','mp3Mode','soundEnable','soundTimer','soundLink','soundMode','soundPrev','soundNext','soundPlay','powerEnable','soundUpload']){
    const stub=document.createElement('button');stub.id=id;stub.hidden=true;document.body.append(stub)
   }
   S.sound.alarms=[];Object.assign(S.sound.alarm,{limit:8,rev:9,firstYear:2025,lastYear:2027,active:-1});
  },alarm);
  await p.addScriptTag({content:src('speaker.js')});
  await click('alarmAdd');
  await p.locator('#alarmSound .calStationPick').click();
  await p.locator('#alarmLibraryRadio [data-ref="34"] button').click();
  assert.ok(await p.evaluate(()=>[...document.querySelectorAll('#alarmSound,#alarmSound .inventoryItem,#alarmSound .calStationRow')].every(x=>x.clientWidth+2>=x.scrollWidth)));
  assert.match(await el('alarmSound').innerText(),/备用 · 内置提示音/);
  assert.equal(await el('alarmDuration').innerText(),'备用铃声时长');
  assert.match(await el('alarmSound').innerText(),/电台持续播放/);
  assert.doesNotMatch(await el('alarmSound').innerText(),/开播后按提醒时长/);
  await p.locator('#alarmSound .calPick').click();
  await p.locator('#alarmLibraryList [data-asset="2"] .calUse').click();
  await click('alarmSave');
  assert.deepEqual(await p.evaluate(()=>actions.at(-1)),['alarm',0,9,420,1,30,2,1,'name=','radio=34']);
  await p.evaluate(()=>S.sound.alarms=[{id:0,minute:420,repeat:1,clip:2,seconds:30,enabled:1,radio:34}]);
  await click('alarmAdd');await click('alarmCancel');
  await p.locator('#alarmList .wSwitch').click();
  assert.equal(await p.evaluate(()=>actions.at(-1).at(-1)),'radio=34');
  await p.locator('#alarmList .alarmEdit').click();
  assert.ok(await p.locator('.alarmItem + #alarmEditor').isVisible());
  assert.ok(await p.locator('.alarmItem').isVisible());
  await p.locator('#alarmSound .calStationRemove').click();
  assert.equal(await el('alarmDuration').innerText(),'提醒时长');
  await click('alarmSave');
  assert.equal(await p.evaluate(()=>actions.at(-1).at(-1)),'radio=0');
  await click('alarmAdd');await el('alarmRepeat').selectOption('3');
  assert.ok(await el('alarmSave').isDisabled());
  const weekdays=p.locator('#alarmWeek button');
  await weekdays.nth(0).click();await weekdays.nth(6).click();
  await p.locator('#alarmSound .calSpeechPick').click();
  assert.ok(await el('alarmSave').isDisabled());
  await p.locator('#alarmSound .calSpeechText').fill('起'.repeat(33));assert.ok(await el('alarmSave').isDisabled());
  await p.locator('#alarmSound .calSpeechText').fill('起床');
  await click('alarmSave');
  assert.deepEqual(await p.evaluate(()=>actions.at(-1).slice(-2)),['week=65','tts=起床']);
  assert.deepEqual(errors,[]);
  console.log('日历控制台通过 · 按星期多选、月末日程、TTS 字节限制、标题模板、电台选择、分类搜索、重排、失效引用、启用和自启、备用铃声、闹钟与提醒保存、四页切换、方向键、切页保留草稿、跨页停止闹钟、公历农历年重复、闰日策略、单次清空、改删及跨年、本年更新及失败保护、无时间保护、独立引用、试播、移除、旧档、双源、权限、预览、取消、替换合并、多年、设置、冲突、清除及窄屏')
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
