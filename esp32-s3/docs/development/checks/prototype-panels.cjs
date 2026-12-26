// 离线试玩的组件折叠和播放器。以 --webkit 开启 WebKit，默认使用本机 Chromium。
const {chromium,webkit}=require('playwright-core'),assert=require('node:assert/strict');
const {resolve}=require('node:path');
(async()=>{
 const apple=process.argv.includes('--webkit');
 const browser=apple?await webkit.launch():await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH,args:['--disable-background-networking','--no-proxy-server']});
 try{
  const errors=[],p=await browser.newPage({serviceWorkers:'block',hasTouch:true,viewport:{width:390,height:844}});
  p.on('pageerror',e=>errors.push(e.message));
  p.setDefaultTimeout(15000);
  await p.route('**/*',route=>{
   const u=new URL(route.request().url());
   if(u.origin!=='https://demo.invalid'||!/^\/[\w.-]*$/.test(u.pathname))return route.abort();
   return route.fulfill({path:resolve(__dirname,'../../prototype',u.pathname.slice(1)||'index.html')})
  });
  const $=s=>p.locator(s);
  const tab=()=>p.tap('#tab-components');
  await p.goto('https://demo.invalid/');await tab();
  const heads=$('#components .foldHead'),buttons=$('#components .panelFold');
  assert.deepEqual(await buttons.allTextContents(),['屏幕信息','场景点缀','烟花效果','节日背景','温馨提示']);
  assert.equal(new Set(await heads.evaluateAll(rows=>rows.map(r=>getComputedStyle(r).backgroundColor))).size,5);
  assert.equal(await $('#notesContent #player + #noteSelection').count(),1);
  assert.equal(await $('#player').count(),1);
  for(const width of [320,360,390,768,834,1280]){
   await p.setViewportSize({width,height:844});
   const overflow=await $('#pane,.foldHead,.panelFold,#player').evaluateAll(nodes=>nodes.filter(n=>n.scrollWidth>n.clientWidth+1).map(n=>n.id||n.className));
   assert.deepEqual(overflow,[],width+'px 组件溢出 '+overflow);
  }
  await p.setViewportSize({width:390,height:844});
  await p.tap('#notePlay');
  for(let i=0;i<5;i++){
   const button=buttons.nth(i),body=$('#'+await button.getAttribute('aria-controls'));
   assert.ok(await body.isVisible());
   await button.tap();assert.equal(await button.getAttribute('aria-expanded'),'false');
   assert.ok(await body.isHidden());
  }
  assert.ok(await $('#player').isHidden());
  assert.equal(await p.evaluate(()=>continuous),true);
  await p.tap('#noteAuto');assert.equal(await $('#noteAuto').getAttribute('aria-checked'),'true');
  assert.ok(await $('#player').isHidden());
  await p.reload();await tab();
  assert.equal(await $('#components .panelFold[aria-expanded=false]').count(),5);
  await buttons.last().press('Enter');assert.ok(await $('#player').isVisible());
  await p.tap('#noteNone');assert.ok(await $('#notePlay').isDisabled());
  await p.tap('#noteAll');await p.tap('#notePlay');await p.tap('#noteNext');await p.tap('#notePlay');
  assert.equal(await p.evaluate(()=>continuous),false);
  await p.tap('#help');await $('#hardware').selectOption('8266');await tab();
  assert.equal(await $('#components .panelFold:visible').count(),2);
  assert.ok(await $('#player').isVisible());assert.deepEqual(errors,[]);
  console.log(apple?'WebKit':'Chromium','OK offline panels, fold state, playback, 320–1280px');
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
