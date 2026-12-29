// node docs/development/checks/box-ui.cjs <S3 构建目录> --ipad
// 需安装与 playwright-core 匹配的 WebKit。所有请求使用拦截器，整个测试不访问设备。
const assert=require('node:assert/strict'),{resolve}=require('node:path');
const {devices}=require('playwright-core');
const options={...devices['iPad Pro 11'],serviceWorkers:'block'};
const names=['赛博鱼缸','赛博烟花','赛博农场','赛博萌宠','赛博草原','赛博星海','赛博夜市','赛博之城','信仰之光'];

async function check(p,posts){
 const title=p.locator('#play b'),menu=p.locator('#modes'),options=menu.locator('button');
 const open=async()=>{
  await p.tap('#play');assert.equal(await menu.isVisible(),true);
  assert.equal(await options.count(),names.length)
 };
 const choose=async i=>{
  await open();
  // 真实轻触可触发 WebKit 的失焦顺序，DOM click() 无法覆盖这个问题。
  const start=posts?.length;
  await options.nth(i).tap();
  await p.waitForFunction(name=>document.querySelector('#play b').textContent===name,names[i]);
  assert.equal(await menu.isVisible(),false);
  if(posts)assert.deepEqual(posts.slice(start),['box\n0\n'+i+'\n0'])
 };
 for(const {width,height} of [{width:834,height:1194},{width:1194,height:834}]){
  await p.setViewportSize({width,height});
  for(const i of [1,2,3,4,5,6,7,8,0])await choose(i);
  await open();await p.tap('#play');assert.equal(await menu.isVisible(),false);
  await open();await p.tap('#brand');assert.equal(await menu.isVisible(),false);
  await open();await p.focus('#help');assert.equal(await menu.isVisible(),false);
  await p.focus('#play');await p.keyboard.press('ArrowDown');await p.keyboard.press('ArrowUp');
  assert.equal(await options.last().evaluate(b=>b===document.activeElement),true);
  await p.keyboard.press('Escape');assert.equal(await menu.isVisible(),false);
  assert.equal(await title.innerText(),names[0]);
  console.log(posts?'S3 模拟接口':'浏览器试玩',width,height,'九种玩法、收起、键盘 OK')
 }
}

async function demo(browser){
 const p=await browser.newPage(options),errors=[];
 p.setDefaultTimeout(6000);
 p.on('pageerror',e=>errors.push(e.message));
 await p.route('**/*',route=>{
  const u=new URL(route.request().url());
  if(u.origin!=='https://demo.invalid'||!/^\/[\w.-]*$/.test(u.pathname))return route.abort();
  return route.fulfill({path:resolve(__dirname,'../../prototype',u.pathname.slice(1)||'index.html')})
 });
 await p.goto('https://demo.invalid/');
 await p.waitForSelector('#tank .pet');await check(p);
 // 按旧版 WebKit 可用的 API 重载同一份存档，覆盖菜单缩略图和时钟。
 await p.addInitScript(()=>{
  delete Path2D.prototype.roundRect;
  delete CanvasRenderingContext2D.prototype.roundRect;
  delete Object.hasOwn;delete Array.prototype.at
 });
 await p.reload();
 await p.waitForSelector('#tank .pet');
 assert.ok(await p.evaluate(()=>!Path2D.prototype.roundRect&&!CanvasRenderingContext2D.prototype.roundRect&&!Object.hasOwn&&!Array.prototype.at));
 await p.tap('#tab-components');await p.tap('#clock');
 for(const i of [3,4,5]){
  await p.tap('#play');assert.equal(await p.locator('#modes canvas').count(),names.length);
  await p.locator('#modes button').nth(i).tap();
  await p.waitForFunction(name=>document.querySelector('#play b').textContent===name&&V.t>0,names[i])
 }
 await p.reload();
 await p.waitForFunction(()=>key==='space'&&model.open[0]&&V.t>0);
 assert.deepEqual(errors,[]);
 console.log('旧版 WebKit API 回退、缩略图、时钟与存档 OK');
 await p.close()
}
module.exports={options,check,demo};
