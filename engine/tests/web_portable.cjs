// node engine/tests/web_portable.cjs <无声版网页与预览资源目录>。离线拦截全部请求。
const assert=require('node:assert/strict');
const {resolve}=require('node:path');
const {readFileSync}=require('node:fs');
const {chromium}=require('playwright-core');
const {check}=require('./portable_console.cjs');
const zip=readFileSync(resolve(__dirname,'../../packages/themes/aquarium.zip'));
const installed={
 ready:1,revision:0x1234abcd,undo:0,bytes:zip.length,limit:106496,
 id:'cyber.aquarium',name:'赛博鱼缸',version:'3.0.0',
 actions:['喂食','钓鱼','鱼群','相遇','惊鱼','爱心泡泡','鲸鱼','寻宝'],
 durations:[5500,8900,7200,4000,2800,4800,9000,4800]
};
async function verify(browser,dir,esp8266){
 const posted=[];
 await check(browser,dir,{
  label:esp8266?'ESP8266 无声版':'C3 无声版',state:{esp8266,portable:installed},
  async intercept(route,url,s){
   if(!['/bundle','/bundle/rollback'].includes(url.pathname))return false;
   const req=route.request(),data=req.postDataBuffer(),update=url.pathname==='/bundle';
   assert.equal(req.method(),'POST');
   assert.equal(req.headers()['x-lagoon'],'1');
   assert.equal(req.headers()['content-type'],'application/octet-stream');
   assert.equal(data.readUInt32LE(),0);
   assert.equal(data.readUInt32LE(4),s.portable.revision);
   assert.deepEqual(data.subarray(8),update?zip:Buffer.alloc(0));
   const next=s.portable={...installed,revision:s.portable.revision+1,undo:1};
   if(update){
    next.name='新版鱼缸';next.version='3.1.0';
    next.actions=['投喂',...installed.actions.slice(1)];
   }
   posted.push(url.pathname);
   await route.fulfill({json:s});
   return true;
  },
  async verify(page,state,moving){
   await page.click('#tab-settings');
   assert.equal(await page.innerText('#portableInfo'),'赛博鱼缸 · 3.0.0 · cyber.aquarium');
   assert.equal(await page.isEnabled('#portableUndo'),false);
   assert.match(await page.innerText('#portableSize'),/104 KiB/);
   await page.click('#portablePanel summary');
   assert.equal(await page.isVisible('#portableUpload'),false);
   await page.click('#portablePanel summary');
   async function select(buffer){
    const [chooser]=await Promise.all([page.waitForEvent('filechooser'),page.click('#portableUpload')]);
    await chooser.setFiles({name:'aquarium.zip',mimeType:'application/zip',buffer});
   }
   await select(Buffer.alloc(installed.limit+1));
   assert.match(await page.innerText('#portableState'),/超过/);
   assert.deepEqual(posted,[]);
   await select(zip);
   await page.waitForFunction(()=>!busy&&S.portable.version==='3.1.0');
   assert.equal(await page.textContent('#portableName'),'新版鱼缸');
   assert.equal(await page.textContent('#feed'),'投喂');
   assert.equal(await page.isEnabled('#portableUndo'),true);
   page.once('dialog',d=>d.accept());
   await page.click('#portableUndo');
   await page.waitForFunction(()=>!busy&&S.portable.version==='3.0.0');
   assert.equal(await page.textContent('#feed'),'喂食');
   assert.match(await page.innerText('#portableState'),/已回滚/);
   assert.deepEqual(posted,['/bundle','/bundle/rollback']);
   await moving();
  }
 });
}
(async()=>{
 assert(process.argv[2],'请指定含 web/index.html、图集与预览模块的目录');
 const browser=await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH||undefined,
  args:['--disable-background-networking','--no-proxy-server','--host-resolver-rules=MAP * ~NOTFOUND']});
 try{
  await verify(browser,process.argv[2],0);
  await verify(browser,process.argv[3]||process.argv[2],1);
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
