const {chromium}=require('playwright-core'),assert=require('node:assert/strict'),{resolve}=require('node:path'),{pathToFileURL}=require('node:url');
// 从 ESP32-S3 项目目录执行，只访问本地原型并使用隔离的临时浏览器上下文。
const path=resolve(__dirname,'../../prototype/index.html');
(async()=>{
 const b=await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH,args:['--no-proxy-server','--disable-background-networking']});
 const errors=[];try{
 const p=await b.newPage({viewport:{width:1280,height:830},locale:'zh-CN',offline:true,acceptDownloads:false});
 p.setDefaultTimeout(3200);
 p.on('pageerror',e=>{console.error(e.stack.slice(0,440));errors.push(e.message)});
 p.on('console',m=>{if(['error','warning'].includes(m.type())){console.log(m.text().slice(0,195));errors.push(m.type())}});
 p.on('request',r=>{if(!r.url().startsWith('file:')&&!r.url().startsWith('data:'))errors.push(r.url())});
 const $=s=>p.locator(s),click=s=>$(s).click(),tab=t=>click('#tab-'+t);
 const mode=async i=>{await click('#play');await $('#modes button').nth(i).click();await p.waitForTimeout(100);assert.equal(await $('#play b').innerText(),['赛博鱼缸','赛博烟花','赛博农场','赛博猫屋','赛博星海'][i])};
 await p.goto(pathToFileURL(path).href);await p.waitForTimeout(300);assert.match(await p.title(),/多玩法控制台/);assert.equal(await p.url(),pathToFileURL(path).href);
 assert.equal(await $('#tank .pet').count(),8);
 assert.deepEqual(await $('#nav button').allTextContents(),['宠物','布置','互动','组件','设置']);
 await click('#add');await $('#species').selectOption('3');await $('#name').fill('试验');await click('#save');assert.equal(await $('#tank .pet').count(),9);
 await tab('components');await click('#clock');await click('#calendar');await click('#weather');await $('#clock').evaluate(e=>e.parentNode.querySelector('select').value='3');await $('[aria-label="时间位置"]').selectOption('4');
 await click('#noteAdd');await $('#noteName').fill('试播');await $('#noteText').fill('第一句\n第二句');await click('#notePrimary');assert.match(await $('#noteGroups').innerText(),/试播/);
 await click('#notePlay');await click('#noteNext');await click('#notePlay');await tab('settings');await click('#lock');
 for(let i=0;i<5;i++){
  if(i)await mode(i);
  await tab('pets');console.log(await $('#play').innerText(),await $('#tcount').innerText());
  if(i){await $('#tank button').first().click();await $('#tank button').first().click()}
  await click('#frame');await tab('interact');assert.equal(await $('.actions button').count(),8);
  for(let j=0;j<8;j++)await $('.actions button').nth(j).click();
  if(i===2)assert.ok(await p.evaluate(()=>V.state.harvest>0),'农场没有收获');
  if(i===3)assert.ok(await p.evaluate(()=>V.state.pats>0),'猫屋未响应抚摸');
  if(i===4)assert.ok(await p.evaluate(()=>V.state.found>0),'星尘未收集');
  await click('#auto');await click('#air');await tab('layout');
  assert.equal(await $('#fests button').count(),6);
  if(i)assert.equal(await $('#fests .sel').innerText(),'国庆');
  if(!i){
   assert.equal(await $('#styles button').count(),9);
   for(const x of await $('#categories button').all())await x.click();
   await $('#categories button').first().click();
  }
  for(let j=0;j<6;j++)await $('#fests button').nth(j).click();
  await $('#themes button').nth(1).click();await $('#styles button').nth(1).click();
  await tab('components');assert.equal(await $('#clock').getAttribute('aria-checked'),'true');
  await tab('settings');assert.equal(await $('#lock').getAttribute('aria-checked'),'true');
  assert.ok(await p.evaluate(()=>{const a=document.createElement('canvas');a.width=a.height=480;const ctx=a.getContext('2d',{willReadFrequently:true});ctx.drawImage(document.querySelector('#frame'),0,0);let d=ctx.getImageData(0,0,480,480);return new Set(new Uint32Array(d.data.buffer)).size>140}))
 }
 await mode(0);await tab('pets');assert.equal(await $('#tank .pet').count(),9);
 await click('#expand');await p.keyboard.press('Escape');await p.waitForTimeout(200);assert.equal(await $('#stage canvas').count(),1);
 await p.reload();await p.waitForTimeout(200);assert.match(await $('#tank').innerText(),/试验/);
 for(const [width,height] of [[320,680],[390,844],[430,932],[768,1024],[844,390],[1200,800],[1440,900]]){
  await p.setViewportSize({width,height});await mode(2);for(const id of ['pets','layout','interact','components','settings']){
   await tab(id);const dims=await p.evaluate(()=>{let d=id=>document.getElementById(id),r=d('stage').getBoundingClientRect(),s=d('rail').getBoundingClientRect();return [document.documentElement.scrollWidth-innerWidth,d('pane').scrollWidth-d('pane').clientWidth,r.left,r.width,s.top-r.bottom]});
   if(dims[0]>1||dims[1]>2||width<=430&&(dims[2]!==0||dims[3]!==width||Math.abs(dims[4])>1))errors.push([width,id,dims])
  }
  console.log(width,'ok')
 }
 for(const m of ['8266','c3','s3']){
  await click('#help');await $('#hardware').selectOption(m);await tab('components');
  assert.equal(await $('#weather').isDisabled(),m==='8266');assert.equal(await $('#play').isDisabled(),m!=='s3');
  console.log(m,await $('#play').innerText(),await $('#weatherUnavailable').isVisible())
 }
 const touch=await b.newPage({viewport:{width:390,height:844},isMobile:true,hasTouch:true,offline:true});
 await touch.goto(pathToFileURL(path).href);
 await touch.tap('#play');await touch.locator('#modes button').nth(1).tap();
 assert.equal(await touch.locator('#play b').innerText(),'赛博烟花');await touch.tap('#frame');
 await touch.tap('#tab-layout');await touch.locator('#fests button').nth(2).tap();
 assert.equal(await touch.locator('#fests .sel').innerText(),'圣诞');
 await touch.close();
 console.log('issues',errors.slice(0,20));assert.equal(errors.length,0)
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
