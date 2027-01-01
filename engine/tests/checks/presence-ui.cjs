// node engine/tests/checks/presence-ui.cjs。仅本地 HTML 和模拟数据，禁止网络。
'use strict';
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const {chromium}=require('playwright-core');
const read=file=>fs.readFileSync(path.resolve(__dirname,'../../web',file),'utf8');
const style=read('index.html').split('<style>')[1].split('</style>')[0]+read('box.css')+read('plugins.css')+read('presence.css');
(async()=>{
 const browser=await chromium.launch({executablePath:process.env.CHROME_PATH,args:['--disable-background-networking']});
 try{
  const p=await browser.newPage({offline:true,hasTouch:true,deviceScaleFactor:2,viewport:{width:320,height:750}});
  const errors=[];p.on('pageerror',e=>errors.push(e.message));
  await p.setContent('<!doctype html><meta charset=utf-8><style>'+style+'</style>'+
   '<main style="width:100%;max-width:390px;padding:14px;display:block"><div id="pane"><section id="plugins">'+read('presence.html')+'</section></div></main>');
  await p.evaluate(()=>{
   window.$=id=>document.getElementById(id);
   window.online=true;window.awaiting=window.busy=false;window.authFail=()=>{window.denied=true};
   window.actions=[];window.sample={mode:'rssi',phase:'steady',gain:1,dot:false,samples:120,score:12,rssi:-50};
   window.get=async(url,body)=>{
    if(url.startsWith('/presence?history=')){
     const day=url.endsWith('day'),n=day?1440:1200;
     actions.push(url);
     if(window.failHistory)throw window.failHistory;
     if(window.delayHistory)await new Promise(resolve=>window.finishHistory=resolve);
     const values=Array(n).fill(-1),marks=Array(n).fill(0);
     if(!window.emptyHistory){
      values.fill(5,n-41,n);values[n-10]=87;marks[n-10]=2;marks[n-1]=1;
      if(day){values[0]=73;marks[0]=2}
     }
     return {stepMs:day?60000:3000,values,marks}
    }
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
  assert.ok(await p.isHidden('#presenceGraph'),'旧接口无记录时不虚构曲线');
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
  const trend=Array(120).fill(-1),density=Array(120).fill(-1);
  trend[0]=3;trend[116]=92;trend[117]=66;trend[119]=28;
  density[0]=0;density[116]=100;density[117]=30;density[119]=10;
  await set({csiStatus:'ready',csiHz10:71,csiProgress:100,csiAgeMs:123,csiSamples:729,stepMs:500,trend,density});
  const graph=p.locator('#presenceGraph'),history=p.locator('#presencePastGraph');
  assert.ok(await graph.isVisible());
  assert.equal(await p.innerText('#presenceActive'),'35%','密度不把空格计入分母');
  assert.equal(await p.innerText('#presencePeak'),'92','峰值取格内实测，不混用即时读数');
  assert.match(await p.innerText('#presenceInspect'),/覆盖 3 \/ 60 秒/);
  assert.ok(await history.isHidden(),'上版半秒接口只合并为 60 秒图，不伪造历史');
  const seconds=Array(60).fill(-1),marks=Array(60).fill(0);
  seconds[0]=3;seconds[57]=92;seconds[58]=66;seconds[59]=28;
  marks[57]=2;marks[59]=1;
  await set({seconds,marks,csiStatus:'ready'});
  await history.waitFor();
  assert.equal(await graph.getAttribute('aria-valuemax'),'59');
  assert.equal(await history.getAttribute('aria-valuemax'),'1199');
  assert.equal(await p.innerText('#presencePastInspect'),'每 3 秒 · 41 段有效 · 活动 1 段');
  assert.match(await p.innerText('#presencePastAxis'),/−60m/);
  assert.match(await p.innerText('#presenceInspect'),/覆盖 4 \/ 60 秒/);
  assert.equal(await graph.evaluate(c=>c.width),await graph.evaluate(c=>2*c.clientWidth),'绘图适配设备像素比');
  const pixels=await graph.evaluate(c=>{
   const ctx=c.getContext('2d');
   return [0,18,57,59].map(i=>Array.from(ctx.getImageData(Math.floor(c.width*(i+.5)/60),c.height-1,1,1).data))
  });
  assert.equal(pixels[1][3],0,'缺样未补零、未铺色带');
  assert.deepEqual(pixels[2],[249,189,89,255],'确认活动黄色标记');
  assert.deepEqual(pixels[3],[82,201,144,255],'短时扰动绿色标记');
  await history.press('Home');assert.match(await p.innerText('#presencePastInspect'),/无样本/);
  await history.press('End');assert.match(await p.innerText('#presencePastInspect'),/现在 · 均值 5 · 短时波动/);
  await p.click('[data-range="day"]');await history.waitFor();
  assert.equal(await history.getAttribute('aria-valuemax'),'1439');
  assert.equal(await p.innerText('#presencePastInspect'),'每 1 分钟 · 42 段有效 · 活动 2 段');
  assert.match(await p.innerText('#presencePastAxis'),/−24h/);
  await history.press('Home');assert.match(await p.innerText('#presencePastInspect'),/23 小时 59 分前 · 均值 73 · 确认活动/);
  await history.press('End');await history.press('ArrowLeft');
  assert.match(await p.innerText('#presencePastInspect'),/1 分钟前 · 均值 5 · 平稳/);
  await history.press('Escape');
  await p.click('#presencePause');
  const paused=await p.evaluate(()=>{sample.score=32;return actions.length});
  await p.waitForTimeout(1250);
  assert.equal(await p.evaluate(()=>actions.length),paused);
  assert.equal(await p.innerText('#presenceScore'),'100');
  assert.ok(await p.isDisabled('#presenceLearn'));
  await p.click('#presencePause');
  await p.waitForFunction(()=>$('presenceScore').textContent==='32');
  await p.click('[data-range="hour"]');await history.waitFor();
  // 延迟响应不能覆盖用户刚切换到的另一张图。
  await p.evaluate(()=>window.delayHistory=true);
  await p.click('[data-range="day"]');await p.waitForFunction(()=>!!window.finishHistory);
  await p.click('[data-range="hour"]');
  await p.evaluate(()=>{window.delayHistory=false;window.finishHistory()});
  await history.waitFor();assert.equal(await history.getAttribute('aria-valuemax'),'1199');
  await p.evaluate(()=>window.failHistory=503);
  await p.click('[data-range="day"]');
  await p.waitForFunction(()=>$('presencePastNote').textContent.includes('暂时不可用'));
  assert.ok(await graph.isVisible(),'历史失效不撤实时图');
  await p.evaluate(()=>{window.failHistory=0;window.emptyHistory=true});
  await p.click('[data-range="hour"]');await history.waitFor();
  assert.equal(await p.innerText('#presencePastInspect'),'每 3 秒 · 0 段有效 · 活动 0 段');
  await p.evaluate(()=>window.emptyHistory=false);
  const polls=await p.evaluate(()=>{window.busy=true;return actions.length});
  await graph.press('Home');assert.match(await p.innerText('#presenceInspect'),/59 秒前 · 均值 3 · 平稳/);
  await graph.press('ArrowRight');assert.match(await p.innerText('#presenceInspect'),/58 秒前 · 无样本/);
  await graph.press('End');assert.match(await graph.getAttribute('aria-valuetext'),/现在 · 均值 28/);
  await graph.press('ArrowLeft');await graph.press('ArrowLeft');
  assert.match(await graph.getAttribute('aria-valuetext'),/2 秒前 · 均值 92 · 确认活动/);
  await graph.press('Escape');assert.match(await p.innerText('#presenceInspect'),/横向滑动查看/);
  const rect=await graph.boundingBox();
  await graph.tap({position:{x:rect.width/2,y:40}});
  assert.match(await p.innerText('#presenceInspect'),/30 秒前 · 无样本|29 秒前 · 无样本/);
  await graph.hover({position:{x:rect.width-1,y:40}});
  assert.match(await p.innerText('#presenceInspect'),/现在 · 均值 28/);
  assert.equal(await p.evaluate(()=>actions.length),polls,'读取曲线不发额外请求');
  await p.evaluate(()=>{window.busy=false;sample.trend[116]=-1;sample.density[116]=-1;sample.seconds[57]=-1});
  await p.waitForFunction(()=>$('presencePeak').textContent==='66');
  assert.equal(await p.innerText('#presenceActive'),'13%');
  await set({csiStatus:'ready',seconds:Array(60).fill(-1),trend:Array(120).fill(-1),density:Array(120).fill(-1)});
  assert.ok(await graph.isVisible());assert.match(await p.innerText('#presenceInspect'),/覆盖 0 \/ 60 秒/);assert.equal(await p.innerText('#presenceActive'),'—');
  await set({csiStatus:'ready',seconds:undefined,trend:Array(120).fill(101),density:Array(120).fill(0)});
  assert.ok(await graph.isHidden(),'数值越界不绘制');
  await set({csiStatus:'ready',trend,density,stepMs:1000});assert.ok(await graph.isHidden(),'不同采样间隔不会误读');
  await set({csiStatus:'ready',trend,density,stepMs:500,phase:'calibrating'});
  assert.ok(await graph.isHidden(),'校准重置旧数据');
  await set({csiStatus:'ready',trend,density,phase:'activity'});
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
  assert.ok(await p.isHidden('#presenceCompare'),'旧接口不展示判定细节');
  for(const [motion,phase,title] of [['unknown','steady','等待采样'],['quiet','steady','信号平稳'],['brief','steady','短时波动'],['active','activity','明显扰动'],['sustained','activity','持续扰动'],['decay','activity','扰动回落']]){
   await set({motion,phase,csiStatus:'ready',delta:9,floor90:2,gate:6,hitAgeMs:phase==='activity'?1200:-1});
   assert.equal(await p.innerText('#presenceState'),title);
   assert.equal(await p.isVisible('#presenceCompare'),motion!=='unknown');
   assert.equal(await p.innerText('#presencePeak'),'92','不从峰值推断状态');
   if(motion==='brief'){
    assert.match(await p.innerText('#presenceTip'),/短促干扰/);
    assert.equal(await p.innerText('#presenceHit'),'近期无确认')
   }
  }
  assert.equal(await p.innerText('#presenceHit'),'1.2 秒');
  assert.equal(await p.innerText('#presenceGate'),'6');
  assert.equal(await p.innerText('#presenceDelta'),'9');
  assert.equal(await p.innerText('#presenceFloor'),'2');
  await set({phase:'calibrating',csiStatus:'calibrating',motion:'unknown'});
  assert.ok(await p.isHidden('#presenceCompare'));
  assert.equal(await p.innerText('#presenceState'),'正在校准');
  await set({mode:'rssi',phase:'steady',motion:'quiet',csiStatus:'sparse',csiAgeMs:3200,csiHz10:3,csiSamples:4294967295,trend:Array(120).fill(0),density:Array(120).fill(0)});
  assert.equal(await p.innerText('#presenceActive'),'0%');
  assert.equal(await p.innerText('#presenceGate'),'6 dB');
  assert.match(await p.innerText('#presenceTip'),/CSI 采样不足.*RSSI/);
  assert.match(await p.innerText('#presenceSource'),/CSI 样本不足/);
  assert.ok(await graph.isVisible());assert.equal(await p.innerText('#presencePeak'),'0');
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
  assert.ok(await graph.isHidden());assert.ok(await history.isHidden());
  await set({csiStatus:'driver',mode:'rssi',phase:'steady',csiAgeMs:120000,csiError:12289,seconds,marks,trend:Array(120).fill(100),density:Array(120).fill(100)});
  assert.ok(await graph.isVisible());assert.equal(await p.innerText('#presenceActive'),'100%');
  assert.match(await p.innerText('#presenceReason'),/12289/);
  assert.equal(await p.innerText('#presenceAge'),'2 分钟');
  await history.waitFor();
  for(const width of [320,375,768,1280]){
   await p.setViewportSize({width,height:825});
   assert.ok(await p.evaluate(()=>$('presenceGraph').offsetWidth>=$('presencePanel').offsetWidth-55),'横向用足面板空间');
   assert.ok(await p.evaluate(()=>[$('presenceBox'),$('presencePanel'),$('presenceChart'),$('presenceReadout'),$('presenceStats'),$('presenceHistory'),$('presencePastChart'),...document.querySelectorAll('.presenceTimes,.presencePlot'),...document.querySelectorAll('#presencePanel .row,#presenceDiag,#presenceDiag summary,#presenceDiag dl,#presenceDiag dl>div')].every(x=>x.scrollWidth<=x.clientWidth+2)))
  }
  await p.locator('#presenceDiag summary').press('Enter');
  assert.ok(await p.isHidden('#presenceReason'));
  await p.evaluate(()=>presenceUI.locks(true));assert.ok(await p.isDisabled('#presenceDot'));
  await p.evaluate(()=>{presenceUI.locks(false);window.failure=503});
  await p.waitForFunction(()=>$('presenceState').textContent==='连接中断');
  assert.equal(await p.getAttribute('#presencePanel','data-phase'),'offline');
  assert.ok(await p.isHidden('#presenceDiag'),'断网后不能继续显示旧读数');
  assert.ok(await graph.isHidden());assert.ok(await history.isHidden());
  const n=await p.evaluate(()=>{presenceUI.visible(false);return actions.length});
  await p.waitForTimeout(1150);assert.equal(await p.evaluate(()=>actions.length),n);
  await p.evaluate(()=>{window.failure=401;presenceUI.visible(true)});
  await p.waitForFunction(()=>window.denied);
  assert.deepEqual(errors,[]);
  console.log('Wi-Fi 探人面板通过 · 活动判定、基线与门槛、每秒扰动、1 小时和 24 小时曲线、暂停恢复、延迟历史响应、DPR 适配、键盘和触屏查值、空缺不连线、过期清除、校准、CSI/RSSI 切换、采样速率与回退原因、旧版兼容、开关、灵敏度、断网、访问码、折叠暂停和窄屏');
 }finally{await browser.close()}
})().catch(e=>{console.error(e.stack);process.exitCode=1});
