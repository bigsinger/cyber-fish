// 离线试玩的组件折叠和播放器。以 --webkit 开启 WebKit，默认使用本机 Chromium。
const {chromium,webkit}=require('playwright-core'),assert=require('node:assert/strict');
const {resolve}=require('node:path');
(async()=>{
 const apple=process.argv.includes('--webkit');
 const browser=apple?await webkit.launch():await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH,args:['--disable-background-networking','--no-proxy-server']});
 try{
  const errors=[],p=await browser.newPage({serviceWorkers:'block',hasTouch:true,viewport:{width:390,height:844}});
  p.on('pageerror',e=>errors.push(e.message));
  p.setDefaultTimeout(20000);p.setDefaultNavigationTimeout(45000);
  await p.route('**/*',route=>{
   const u=new URL(route.request().url());
   if(u.origin!=='https://demo.invalid'||!/^\/[\w.-]*$/.test(u.pathname))return route.abort();
   return route.fulfill({path:resolve(__dirname,'../../../docs/prototype',u.pathname.slice(1)||'index.html')})
  });
  const $=s=>p.locator(s);
  const tab=()=>p.tap('#tab-components');
  await p.goto('https://demo.invalid/');await tab();
  await p.tap('#tab-global');
  assert.deepEqual(await $('#global .panelFold').allTextContents(),['自动播放','免打扰模式','屏幕显示','扬声器音量']);
  assert.equal(await $('#global .panelFold svg[aria-hidden=true]').count(),4);
  assert.equal(await $('#soundVolume').inputValue(),'25');
  await $('#soundVolume').fill('0');
  assert.equal(await $('#soundPercent').textContent(),'0% · 静音');
  await p.reload();await p.tap('#tab-global');
  assert.equal(await $('#soundVolume').inputValue(),'0');
  await $('#soundVolume').fill('100');
  assert.equal(await $('#soundPercent').textContent(),'100%');
  assert.equal(await $('#quietMaster').getAttribute('aria-checked'),'false');
  assert.equal(await $('.quietPeriod').count(),1);
  assert.equal(await $('#screenModes .sel').textContent(),'正常');
  await p.tap('#screenModes button:nth-child(2)');
  assert.equal(await $('#screenModes [aria-pressed=true]').textContent(),'背光');
  await p.tap('#screenModes button:last-child');
  assert.equal(await $('#bright').inputValue(),'0');
  await p.tap('#quietMaster');await p.tap('#quietAdd');
  await $('#quietName').fill('午间专注');
  await $('#quietStartH').selectOption('12');await $('#quietEndH').selectOption('12');
  await p.tap('#quietSave');assert.match(await $('#quietWarn').textContent(),/不能相同/);
  await $('#quietEndH').selectOption('14');await $('#quietScreen').selectOption('0');
  await p.tap('#quietAlarm');await p.tap('#quietSave');
  assert.match(await $('.quietPeriod').last().textContent(),/午间专注.*背光.*静音.*闹钟不响/);
  assert.equal(await $('#quietMaster').getAttribute('aria-checked'),'true');
  await p.reload();await p.tap('#tab-global');
  assert.deepEqual(await p.evaluate(()=>[model.quiet.enabled,model.quiet.periods[1]]),[1,[750,870,5,'午间专注']]);
  assert.equal(await $('#screenModes .sel').textContent(),'黑屏');
  await p.tap('#screenModes button:first-child');
  assert.equal(await p.evaluate(()=>model.screenMode),0);
  for(const value of ['100','0','1','100']){
   await $('#bright').fill(value);
   assert.equal(await $('#percent').textContent(),value+'%');
   assert.equal(await $('#screenModes .sel').textContent(),value==='0'?'黑屏':'正常')
  }
  await p.tap('[aria-label="启用午间专注"]');assert.equal(await p.evaluate(()=>model.quiet.periods[1][2]),4);
  await p.tap('[aria-label="编辑午间专注"]');p.once('dialog',d=>d.accept());await p.tap('#quietRemove');
  assert.equal(await $('.quietPeriod').count(),1);
  await p.tap('#quietMaster');

  await p.tap('#autoBox .foldHead',{position:{x:310,y:23}});
  await p.tap('#screenBox .foldHead',{position:{x:4,y:23}});
  assert.equal(await $('#global .panelFold[aria-expanded=false]').count(),2);
  await p.reload();await p.tap('#tab-global');
  assert.ok(await $('#auto').isHidden()&&await $('#bright').isHidden());
  await $('#autoBox .panelFold').press('Space');await $('#screenBox .panelFold').press('Enter');
  assert.ok(await $('#auto').isVisible()&&await $('#bright').isVisible());
  await tab();
  const heads=$('#components .foldHead'),buttons=$('#components .panelFold');
  assert.deepEqual(await buttons.allTextContents(),['屏幕信息','场景点缀','温馨提示']);
  assert.deepEqual(await $('.foldHead').evaluateAll(rows=>[...new Set(rows.map(r=>getComputedStyle(r).backgroundColor))]),['rgb(33, 56, 69)']);
  assert.equal(await $('#components .panelFold svg[aria-hidden=true]').count(),3);
  assert.equal(new Set(await $('#components .panelFold path').evaluateAll(paths=>paths.map(path=>path.getAttribute('d')))).size,3);
  assert.equal(await $('#notesContent #player + #noteSelection').count(),1);
  assert.equal(await $('#player').count(),1);
  // 全选时计数最长，窄屏上仍须保留图标和独立操作。
  await p.evaluate(()=>selectFx(0x7fff));
  for(const width of [320,360,366,390,768,801,834,1280]){
   await p.setViewportSize({width,height:844});
   const sizes=await $('#components .panelFold svg').evaluateAll(icons=>icons.map(icon=>icon.getBoundingClientRect().width));
   assert.deepEqual(sizes,Array(3).fill(width<=365?17:19));
   const overflow=await $('#pane,.foldHead,.panelFold,#player').evaluateAll(nodes=>nodes.filter(n=>n.scrollWidth>n.clientWidth+1).map(n=>n.id||n.className));
   assert.deepEqual(overflow,[],width+'px 组件溢出 '+overflow);
  }
  await p.evaluate(()=>selectFx(0));
  await p.setViewportSize({width:390,height:844});
  // 点副标题、边距或状态文字可折叠。放一朵、清空及开关仍是独立操作。
  await p.tap('#displayBox .foldHead',{position:{x:235,y:20}});
  assert.ok(await $('#widgets').isHidden());
  await p.tap('#displayBox .foldHead',{position:{x:3,y:21}});
  assert.ok(await $('#widgets').isVisible());
  assert.equal(await $('#friends #fxBox,#friends #festBox').count(),2);
  const groups=$('#propKinds button');
  assert.deepEqual(await groups.allTextContents(),['节日','天气','蝴蝶','云彩','飞鸟','烟花','火焰']);
  assert.equal(await $('#props button').count(),42);
  for(const [j,count] of [9,3,8,7,6,0,9].entries()){
   await groups.nth(j).tap();
   assert.equal(await $('#props button:visible').count(),count);
   assert.equal(await $('#fxList').isVisible(),j===5);
   assert.equal(await $('#fests').isVisible(),j===0);
   if(j&&count)await $('#props button:visible').first().tap()
   if(j===3||j===6)await p.tap('#clearProps')
  }
  await groups.first().tap();
  for(const b of await $('#props button:visible').all())await b.tap();
  assert.equal(await $('#clearProps').innerText(),'清空 9/9');
  await groups.nth(3).tap();await $('#props [data-accent="43"]').tap();
  assert.deepEqual(await p.evaluate(()=>model.props.map(p=>p.k)),[0,1,2,3,4,5,6,7,8]);
  await p.tap('#clearProps');
  assert.ok(await $('#props').isVisible());assert.equal(await $('#props .sel').count(),0);
  await groups.nth(5).tap();await $('#fxList button').first().tap();await p.tap('#fxPlay');await p.tap('#clearFx');
  assert.ok(await $('#fxList').isVisible());assert.equal(await $('#fxList .sel').count(),0);
  await p.tap('#notePlay');
  for(let i=0;i<3;i++){
   const button=buttons.nth(i),body=$('#'+await button.getAttribute('aria-controls'));
   assert.ok(await body.isVisible());
   const head=heads.nth(i),rect=await head.boundingBox();
   await head.tap({position:{x:i===3?rect.width-25:rect.width/2,y:21}});
   assert.equal(await button.getAttribute('aria-expanded'),'false');
   assert.ok(await body.isHidden());
  }
  assert.ok(await $('#player').isHidden());
  assert.equal(await p.evaluate(()=>continuous),true);
  await p.tap('#noteAuto');assert.equal(await $('#noteAuto').getAttribute('aria-checked'),'true');
  assert.ok(await $('#player').isHidden());
  await p.reload();await tab();
  assert.equal(await $('#components .panelFold[aria-expanded=false]').count(),3);
  await buttons.last().press('Enter');assert.ok(await $('#player').isVisible());
  await p.tap('#noteNone');assert.ok(await $('#notePlay').isDisabled());
  await p.tap('#noteAll');await p.tap('#notePlay');await p.tap('#noteNext');await p.tap('#notePlay');
  assert.equal(await p.evaluate(()=>continuous),false);
  // 旧火焰、旧飞鸟和新群体共存。试玩不显示硬件上自定义的保留编号。
  const migrated=await p.evaluate(()=>{
   const old=init();old.props=[20,29,30,31,39,40,41,42,43,12,13,14].map(k=>({k,x:238,y:240}));
   localStorage.setItem(storeKey+'s3',JSON.stringify(old));restore('s3');switchMode(model.key);
   const restored=model.props.map(p=>[p.k,p.x,p.y]);
   const art=document.createElement('canvas');art.width=art.height=480;
   const c=art.getContext('2d',{willReadFrequently:true});
   for(let k=32;k<=43;k++){
    c.clearRect(0,0,480,480);
    window.shoal.worlds.accent(c,k,240,240,1.25,0);
    if(!new Uint32Array(c.getImageData(0,0,480,480).data.buffer).some(n=>n>>>24))
     throw Error('空白群体 '+k)
   }
   return restored
  });
  assert.deepEqual(migrated,[20,29,39,40,41,42,43,12,13].map(k=>[k,238,240]));
  await p.tap('#help');await $('#hardware').selectOption('8266');await tab();
  assert.equal(await $('#components .panelFold:visible').count(),2);
  assert.ok(await $('#player').isVisible());assert.deepEqual(errors,[]);
  await p.tap('#tab-global');assert.ok(await $('#volumeBox').isHidden()&&await $('#quietBox').isHidden()&&await $('#manualScreen').isHidden());
  console.log(apple?'WebKit':'Chromium','OK offline panels, fold state, playback, 320–1280px');
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
