// node engine/tests/checks/presence-ui.cjs。仅本地 HTML 和模拟数据，禁止网络。
'use strict';
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const {chromium}=require('playwright-core');
const read=file=>fs.readFileSync(path.resolve(__dirname,'../../web',file),'utf8');
const style=read('index.html').split('<style>')[1].split('</style>')[0]+read('box.css')+read('plugins.css')+read('presence.css');
(async()=>{
 const browser=await chromium.launch({executablePath:process.env.CHROME_PATH,args:['--disable-background-networking']});
 try{
  const p=await browser.newPage({offline:true,hasTouch:true,viewport:{width:320,height:750}});
  const errors=[];p.on('pageerror',e=>errors.push(e.message));
  await p.setContent('<!doctype html><meta charset=utf-8><style>'+style+'</style>'+
   '<main style="width:100%;max-width:390px;padding:14px;display:block"><div id="pane"><section id="plugins">'+read('presence.html')+'</section></div></main>');
  await p.evaluate(()=>{
   window.$=id=>document.getElementById(id);
   window.online=true;window.awaiting=window.busy=false;window.authFail=()=>{window.denied=true};
   window.actions=[];window.sample={mode:'rssi',phase:'steady',gain:1,dot:false,samples:120,score:12,rssi:-50};
   window.get=async(url,body)=>{
    if(url!='/presence')throw Error('unexpected URL');
    actions.push(body||'poll');
    if(window.failure)throw window.failure;
    if(body==='calibrate'){sample.phase='calibrating';sample.progress=13}
    if(body?.startsWith('dot'))sample.dot=body.endsWith('1');
    if(body?.startsWith('gain'))sample.gain=Number(body.slice(-1));
    return {...sample}
   };
   $('presenceBox').hidden=false
  });
  await p.addScriptTag({content:read('presence.js')});
  await p.evaluate(()=>{presenceUI.visible(true);presenceUI.visible(true)});
  await p.waitForFunction(()=>$('presenceState').textContent==='信号平稳');
  assert.equal(await p.evaluate(()=>actions.length),1);
  assert.ok(await p.isHidden('#presenceDiag'),'旧接口不显示诊断');
  await p.click('#presenceDot');await p.click('[data-gain="2"]');
  assert.deepEqual(await p.evaluate(()=>actions.filter(x=>x!=='poll')),['dot\n1','gain\n2']);
  assert.equal(await p.getAttribute('#presenceDot','aria-checked'),'true');
  assert.equal(await p.getAttribute('[data-gain="2"]','aria-pressed'),'true');
  await p.click('#presenceLearn');
  assert.ok(await p.isDisabled('#presenceLearn'));
  assert.match(await p.innerText('#presenceReadout'),/13%/);
  await p.evaluate(()=>{sample.mode='csi';sample.phase='activity';sample.score=100});
  await p.waitForFunction(()=>$('presencePanel').dataset.phase==='activity');
  assert.match(await p.innerText('#presenceSource'),/CSI/);
  assert.match(await p.innerText('#presenceReadout'),/100\/100/);
  const set=async fields=>{
   await p.evaluate(fields=>{Object.assign(sample,fields);presenceUI.visible(false);presenceUI.visible(true)},fields);
   await p.waitForFunction(status=>!$('presenceDiag').hidden&&$('presenceDiag').dataset.status===status,fields.csiStatus)
  };
  await set({csiStatus:'ready',csiHz10:71,csiProgress:100,csiAgeMs:123,csiSamples:729});
  const calls=await p.evaluate(()=>actions.length);
  assert.ok(await p.isHidden('#presenceRate'));
  assert.equal(await p.innerText('#presenceHealth'),'CSI 就绪');
  await p.tap('#presenceDiag summary');
  await p.waitForFunction(()=>$('presenceRate').textContent==='7.1 Hz');
  assert.equal(await p.evaluate(()=>actions.length),calls,'展开诊断不发额外请求');
  assert.equal(await p.innerText('#presenceMode'),'CSI 信道变化');
  assert.equal(await p.innerText('#presenceProgress'),'100%');
  assert.equal(await p.innerText('#presenceAge'),'123 毫秒');
  assert.equal(await p.innerText('#presenceCount'),'729');
  await set({mode:'rssi',phase:'steady',csiStatus:'sparse',csiAgeMs:3200,csiHz10:3,csiSamples:4294967295});
  assert.equal(await p.innerText('#presenceMode'),'RSSI 信号强度');
  assert.equal(await p.innerText('#presenceAge'),'3.2 秒');
  assert.match(await p.innerText('#presenceReason'),/不够连续/);
  await set({csiStatus:'waiting',csiAgeMs:-1,csiHz10:0});
  assert.equal(await p.innerText('#presenceAge'),'暂无样本');
  assert.equal(await p.innerText('#presenceRate'),'0.0 Hz');
  await set({csiStatus:'unsupported'});assert.match(await p.innerText('#presenceHealth'),/不支持/);
  await set({csiStatus:'calibrating',csiProgress:48});
  assert.equal(await p.innerText('#presenceProgress'),'48%');
  await set({csiStatus:'offline',mode:'none',phase:'offline'});
  assert.ok(await p.isDisabled('#presenceLearn'));
  assert.equal(await p.innerText('#presenceMode'),'暂无信号');
  await set({csiStatus:'driver',mode:'rssi',phase:'steady',csiAgeMs:120000,csiError:12289});
  assert.match(await p.innerText('#presenceReason'),/12289/);
  assert.equal(await p.innerText('#presenceAge'),'2 分钟');
  for(const width of [320,375,768,1280]){
   await p.setViewportSize({width,height:825});
   assert.ok(await p.evaluate(()=>[$('presenceBox'),$('presencePanel'),...document.querySelectorAll('#presencePanel .row,#presenceDiag,#presenceDiag summary,#presenceDiag dl,#presenceDiag dl>div')].every(x=>x.scrollWidth<=x.clientWidth+2)))
  }
  await p.locator('#presenceDiag summary').press('Enter');
  assert.ok(await p.isHidden('#presenceReason'));
  await p.evaluate(()=>presenceUI.locks(true));assert.ok(await p.isDisabled('#presenceDot'));
  await p.evaluate(()=>{presenceUI.locks(false);window.failure=503});
  await p.waitForFunction(()=>$('presenceState').textContent==='连接中断');
  assert.equal(await p.getAttribute('#presencePanel','data-phase'),'offline');
  assert.ok(await p.isHidden('#presenceDiag'),'断网后不能继续显示旧读数');
  const n=await p.evaluate(()=>{presenceUI.visible(false);return actions.length});
  await p.waitForTimeout(1150);assert.equal(await p.evaluate(()=>actions.length),n);
  await p.evaluate(()=>{window.failure=401;presenceUI.visible(true)});
  await p.waitForFunction(()=>window.denied);
  assert.deepEqual(errors,[]);
  console.log('Wi-Fi 探人面板通过 · 校准、CSI/RSSI 切换、采样速率与回退原因、旧版兼容、开关、灵敏度、断网、访问码、折叠暂停和窄屏');
 }finally{await browser.close()}
})().catch(e=>{console.error(e.stack);process.exitCode=1});
