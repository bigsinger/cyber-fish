// 直接运行验证离线试玩，也由 box-ui.cjs 带入实机控制台的模拟页面。
const assert=require('node:assert/strict'),{resolve}=require('node:path');

async function check(page,{offline=false,touch=false}={}){
 const at=s=>page.locator(s);
 const tap=s=>touch?at(s).tap({timeout:9000}):at(s).click();
 const before=page.viewportSize();
 const rect=s=>at(s).boundingBox();
 const wide=before.width>=801 && before.width>before.height;
 const landscape=before.width>=480 && before.width>before.height && before.height<=550;
 const toggle=at('#previewFold'),events=await page.evaluateHandle(()=>{
  const events=[];
  window.addEventListener('previewfold',e=>events.push([e.detail.folded,document.body.classList.contains('previewFolded')]));
  return events
 });
 await at('#stage #frame').waitFor();
 const original=await rect('#pane'),icon=await rect('#previewFold'),expand=await rect('#expand');
 assert.ok(icon.x>=expand.x+expand.width-.1&&icon.width>=40&&icon.height>=40);
 assert.ok(icon.x+icon.width<=before.width+1);
 await tap('#previewFold');
 assert.equal(await toggle.getAttribute('aria-expanded'),'false');
 assert.equal(await toggle.getAttribute('aria-label'),'展开预览');
 for(const s of ['#frame','#expand','#capture'])assert.equal(await at(s).isVisible(),false,s);
 await tap('#tab-global');
 await at('#global .panelFold').first().waitFor();
 const folded=await rect('#pane'),bar=await rect('.camera');
 assert.ok(folded.y+folded.height<=before.height+1);
 assert.ok(landscape?bar.width<=46:bar.height<=46);
 assert.ok(landscape||wide?folded.width>original.width:folded.height>original.height+150,
           JSON.stringify({before,original,folded}));
 assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1));
 if(offline){
  const time=await page.evaluate(()=>now);
  await page.waitForTimeout(85);
  assert.equal(await page.evaluate(()=>now),time);
 }
 // 点整条恢复栏的空白处，事件只触发一次，当前面板保持不变。
 const x=bar.x+(landscape?bar.width/2:12),y=bar.y+(landscape?14:bar.height/2);
 if(touch)await page.touchscreen.tap(x,y);else await page.mouse.click(x,y);
 await at('#stage #frame').waitFor();
 assert.equal(await toggle.getAttribute('aria-expanded'),'true');
 assert.ok(await at('#global').isVisible());
 assert.deepEqual(await events.jsonValue(),[[true,true],[false,false]]);
 assert.deepEqual(await rect('#pane'),original);
 if(offline){
  const time=await page.evaluate(()=>now);
  await page.waitForFunction(t=>now>t,time);
 }
 await tap('#tab-layout');
 await tap('#expand');await at('#cinema #frame').waitFor();
 await tap('#shrink');await at('#stage #frame').waitFor();
 console.log(before,'控制区',Math.round(original.width),Math.round(original.height),'→',Math.round(folded.width),Math.round(folded.height));
}
module.exports=check;
if(require.main===module)(async()=>{
 const {chromium,webkit}=require('playwright-core');
 const browser=process.argv.includes('--webkit')?await webkit.launch():
   await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH,args:['--disable-background-networking','--no-proxy-server']});
 try{
  const page=await browser.newPage({serviceWorkers:'block',hasTouch:true});
  page.setDefaultTimeout(9000);
  const errors=[];page.on('pageerror',e=>errors.push(e.message));
  await page.route('**/*',route=>{
   const url=new URL(route.request().url());
   if(url.origin!=='https://demo.invalid'||!/^\/[\w.-]*$/.test(url.pathname))return route.abort();
   return route.fulfill({path:resolve(__dirname,'../../../docs/prototype',url.pathname.slice(1)||'index.html')})
  });
  await page.goto('https://demo.invalid/');
  for(const [width,height] of [[320,568],[390,844],[844,390],[834,1194],[1194,834],[1440,960]]){
   await page.setViewportSize({width,height});
   await check(page,{offline:true,touch:true})
  }
  await page.locator('#previewFold').press('Enter');
  await page.setViewportSize({width:375,height:667});
  await page.locator('#global').waitFor({state:'hidden'});
  await page.locator('#tab-settings').tap();await page.locator('#settings').waitFor();
  await page.reload();
  assert.equal(await page.locator('#previewFold').getAttribute('aria-expanded'),'true');
  assert.deepEqual(errors,[])
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
