// node engine/tests/checks/playlist-ui.cjs <有声 S3 构建目录>
// 使用虚构的设备快照与内存中的静音 WAV，全部请求在断网浏览器里拦截。
'use strict';
const fs=require('node:fs'),assert=require('node:assert/strict'),{resolve}=require('node:path');
const {chromium}=require('playwright-core');
const html=fs.readFileSync(resolve(process.argv[2],'web/index.html'),'utf8');
assert.ok(html.includes('id="soundBox"'),'请使用有声版构建目录');
const games={},items=[10,14].map(slot=>{
 games[slot]={bundle:slot,mode:9,ready:1,bg:0,style:0,extra:1,mask:1,refs:[0,0,0,0,0],props:[],fxMask:0,fest:0,
  scene:{bg:['花园'],style:['晨光'],elements:['兰花'],actions:'浇水 施肥 修剪 换盆 播种 晒太阳 喷雾 收集'.split(' '),
   labels:['水分','阳光','能量'],values:[100,100,100],fault:0}};
 return {slot,mode:9,name:'花园'+slot,id:'demo.garden'+slot,version:'1.0.0',bytes:3000,custom:1}
});
const s={game:games[10],scene:0,style:0,locked:0,live:0,dynamic:1,automatic:0,saved:1,assets:1,
 angle:0,brightness:70,nearby:[],tank:[],quiet:{enabled:0,synced:1,periods:Array(6).fill(null)},
 bundles:{viewApi:1,playAbi:1,scope:2,ready:1,revision:1,free:1984000,total:3000000,undo:-1,reserved:0,items},
 notes:{enabled:1,mask:1,effective:1,follow:0,rev:1,playing:-1,folder:0,next:0,wait:30,minutes:1,count:1},
 sound:{free:3000000,total:3000000,enabled:1,volume:30,minutes:5,mask:1,playing:-1,preview:0,timer:0,wait:0}};
const names=Array.from({length:17},(_,i)=>'分类'+i),lists=names.map(n=>[n]);
names.push('别人的私有');lists.push(['私有留言']);s.notes.writable=1;
Object.assign(s.bundles,{own:[0,0],private:[1<<17,1<<12]});
s.game.localAudio='雨滴';
s.sound.names=['水泡','鞭炮','小狗','小猫','海浪','游鱼','星空','彩炮','打鼓','禅音','生日','自传','私有',...Array(18).fill(''),'草原鸟鸣','铁板滋响','列车掠过'];
s.sound.bytes=s.sound.names.map(n=>n?1450:0);
Object.assign(s.sound,{sceneMask:0,sceneHidden:0,hidden:0,shuffle:0,alarms:[],linked:0,alarm:{enabled:0,active:-1,rev:1,limit:5,synced:true}});
const posts=[],errors=[],stub={official:true,paired:false,code:'',pairing:false,enabled:false,wake:false,control:false,idle:60,theme:'',url:'',hasToken:false,wakeAvailable:true,state:'off',level:0,peak:0,error:'',online:true,wakes:0};
const WAV=()=>{
 const b=Buffer.alloc(16044);b.write('RIFF');b.writeUInt32LE(b.length-8,4);b.write('WAVEfmt ',8);b.writeUInt32LE(16,16);b.writeUInt16LE(1,20);b.writeUInt16LE(1,22);b.writeUInt32LE(16000,24);b.writeUInt32LE(32000,28);b.writeUInt16LE(2,32);b.writeUInt16LE(16,34);b.write('data',36);b.writeUInt32LE(b.length-44,40);return b
};
(async()=>{
 const browser=await chromium.launch({executablePath:process.env.CHROME_PATH,args:['--disable-background-networking','--no-proxy-server']});
 try{
 const page=await browser.newPage({viewport:{width:365,height:875},offline:true,hasTouch:true});
 page.setDefaultTimeout(3500);
 page.on('pageerror',e=>{errors.push(e.message);console.error(e.stack)});
 let accept=true;
 page.on('dialog',d=>accept?d.accept():d.dismiss());
 let seq=0;
 await page.route('**/*', async route=>{
  const req=route.request(),u=new URL(req.url()),path=u.pathname;
  const binary=(body,contentType='application/octet-stream')=>route.fulfill({body,contentType});
  assert.equal(u.origin,'http://box.invalid');
  if(path==='/')return binary(html,'text/html; charset=utf-8');
  if(path==='/notes'&&req.method()==='GET')return route.fulfill({json:{rev:s.notes.rev,names,lists,defaults:lists.map((l,i)=>i<16?l:[]),custom:lists.map(a=>a.map(()=>false))}});
  if(path==='/voice')return route.fulfill({json:stub});
  if(path==='/screen'||path==='/bundle'){
   if(path==='/bundle'||!u.search)return binary(Buffer.alloc(115200));const b=Buffer.alloc(115208);b.writeUInt32LE(++seq,0);return binary(b)
  }
  if(req.method()==='POST'){
   const hdr=req.headers()['x-box-owner'],packet=req.postDataBuffer();
   let parts=path==='/control'?req.postData().split('\n'):[];
   if(parts[0]?.startsWith('@'))parts.shift();
   posts.push([path,parts,hdr]);
   if(path==='/notes'){
    assert.equal(hdr,'10:1');
    const i=packet[0]-128;
    names[i]=packet.subarray(6,6+packet[5]).toString();lists[i]=['句子'];s.notes.rev++;
    s.bundles.private[0]|=1<<i;s.bundles.own[0]|=1<<i;s.notes.mask|=1<<i;s.notes.effective=s.notes.mask;
   }else if(path==='/sound'){
    assert.equal(hdr,'10:1');
    const i=13;s.sound.names[i]='音频';s.bundles.private[1]|=1<<i;s.bundles.own[1]|=1<<i;s.sound.mask|=1<<i;
   }
   const [op,arg,v]=parts;
   if(op==='lock')s.locked=+arg;
   if(op==='refs')s.game.refs[v]=+parts[3];
   if(op==='sound'&&+arg===8)s.sound.linked=+v;
   if(op==='notemask'){s.notes.effective=s.notes.mask=+arg;}
   if(op==='noteremove'){assert.equal(hdr,'10:1');names.splice(+arg,1);lists.splice(+arg,1);s.notes.rev++;s.bundles.private[0]&=~(1<<arg);s.bundles.own[0]&=~(1<<arg);s.notes.effective=s.notes.mask&=~(1<<arg)}
   if(op==='sound'&&+arg===9){assert.equal(hdr,'10:1');s.sound.names[v]='';s.sound.mask&=~(1<<v);s.bundles.private[1]&=~(1<<v);s.bundles.own[1]&=~(1<<v);}
   if(op==='sound'&&+arg===4)s.sound.mask=+v;
   if(op==='sound'&&+arg===18)s.sound.sceneMask=+v;
   if(op==='sound'&&+arg===19)Object.assign(s.sound,{preview:1,playing:+v});
   if(op==='sound'&&+arg===20&&s.sound.preview&&s.sound.playing===+v)Object.assign(s.sound,{preview:0,playing:-1});
   if(op==='sound'&&+arg===6)s.sound.playing=+v;
   if(op==='sound'&&+arg===7)s.sound.playing=-1;
   if(op==='sound'&&+arg===2)s.sound.minutes=+v;
   if(op==='noteminutes')s.notes.minutes=+arg;
   return route.fulfill({json:s})
  }
  if(path==='/state')return route.fulfill({json:s});
  return binary(Buffer.alloc(0))
 });
 const $=q=>page.locator(q),wait=()=>page.waitForFunction(()=>!busy&&online);
 const click=async q=>{await $(q).first().click();await wait()};
 const add=async q=>{await $(q).evaluate(e=>e.closest('details').open=true);await click(q+' .refAction')};
 await page.goto('http://box.invalid/');
 await wait();await click('#tab-settings');
 // 演练设备页的触摸、键盘和鼠标。取消不能提前切换或向设备发请求。
 const writes=()=>posts.filter(([,args])=>args[0]==='lock').length;
 for(const before of [0,1]){
  const lock=$('#lock'),state=()=>lock.getAttribute('aria-checked');
  await lock.tap();
  assert.equal(await $('#accessTitle').innerText(),(before?'关闭':'开启')+'六位访问码？');
  assert.equal(await state(),String(!!before));assert.equal(writes(),before);
  if(before)await page.keyboard.press('Escape');else await $('#accessCancel').tap();
  await $('#accessPrompt').waitFor({state:'detached'});
  assert.equal(await state(),String(!!before));assert.equal(writes(),before);
  await lock.press('Space');await click('#accessConfirm');
  assert.equal(writes(),before+1);assert.equal(await state(),String(!before));
 }
 await click('#tab-interact');
 await $('#noteGroups .refEntry').waitFor();
 for(const width of [320,375,768,1280]){
  await page.setViewportSize({width,height:825});
  // 模拟内容很长的最后一组，覆盖页尾收起、原生嵌套折叠和再次展开。
  const stable=async (el,mode)=>{
   await el.evaluate(e=>e.scrollIntoView({block:'center'}));
   const y=async()=>el.evaluate(e=>e.getBoundingClientRect().top),top=await y();
   for(let n=0;n<2;n++){
    if(mode==='keyboard')await el.press('Enter');else if(mode==='touch')await el.tap();else await el.click();
    await page.evaluate(()=>new Promise(r=>requestAnimationFrame(()=>requestAnimationFrame(r))));
    assert.ok(Math.abs(await y()-top)<=1,width+'px '+mode+' 标题位置变化 '+top+' → '+await y());
   }
  };
  await stable($('#soundBox .panelFold'),width<600?'touch':'mouse');
  await click('#tab-components');
  const last=$('#clipInventory summary').last();
  await last.evaluate(el=>{
   el.parentElement.open=true;el.nextElementSibling.style.minHeight='110vh'
  });
  await stable(last,width<600?'touch':'keyboard');
  await last.evaluate(el=>{el.nextElementSibling.style.minHeight='';el.parentElement.open=false});
  await click('#tab-interact');
  const overflow=await page.evaluate(()=>[...document.querySelectorAll('#notesContent,#soundBoxContent,.refControls,.refItems,.componentPlayer')]
   .map(el=>[el.id||el.className,el.clientWidth,el.scrollWidth]).filter(([,w,b])=>w&&b>w+2));
  assert.deepEqual(overflow,[],'宽度 '+width+' 出现横向溢出 '+JSON.stringify(overflow));
 }
 assert.equal(await $('#noteGroups .refEntry').count(),1);
 assert.equal(await $('#soundList .refEntry').count(),1);
 assert.equal(await $('#noteGroups input,#soundList input').count(),0);
 assert.equal(await $('#noteInventory .inventoryItem').count(),17);
 assert.equal(await $('#clipInventory .inventoryItem').count(),15);
 assert.equal(await $('#soundImportList [data-asset="12"]').count(),0);
 assert.equal(await $('#noteImportList [data-asset="17"]').count(),0);
 await click('#soundBox .panelFold');assert.equal(await $('#soundList').isVisible(),false);
 await click('#soundBox .panelFold');assert.equal(await $('#soundList').isVisible(),true);
 await click('#noteLink');assert.equal(s.game.refs[0],s.notes.mask);
 await click('#soundLink');assert.equal(s.sound.linked,1);
 // 全局音效目录不列私有上传或玩法包，允许引用 31–33 号环境音。
 assert.deepEqual(await page.evaluate(()=>[12,31,32,33,34].map(i=>globalAudio.available(S.sound,i))),[false,true,true,true,false]);
 await click('#notesContent .refAdd button:first-child');
 await add('#noteImportList [data-asset="2"]');
 await click('#noteGroups [data-asset="2"] .remove');
 assert.equal(s.notes.mask,1);
 await click('#notesContent .refAdd button:first-child');
 await click('#soundBoxContent .refAdd button:first-child');
 // 在资源库试播后，可从导入列表停止，反向亦然。独立试播不应借用轮播开关或改动引用。
 const stock='#clipInventory',picker='#soundImportList';
 const audition=(root,id)=>root+' .audition[data-clip="'+id+'"]';
 const syncSound=async patch=>{Object.assign(s.sound,patch);await page.evaluate(()=>refresh());await wait()};
 const showAudition=async (root,id)=>{
  await click(root===stock?'#tab-components':'#tab-interact');
  const btn=$(audition(root,id));
  await btn.evaluate(e=>e.closest('details').open=true);
  const next=root===stock?'.remove':'.refAction';
  assert.ok(await btn.evaluate((e,after)=>{
   const a=e.getBoundingClientRect(),b=e.nextElementSibling?.getBoundingClientRect();
   return a.width&&b?.width&&e.nextElementSibling.matches(after)&&a.right<=b.left&&a.top<b.bottom&&a.bottom>b.top
  },next),root+' 试播应在 '+next+' 左侧且位于同一行');
 };
 const checkAudition=async (root,id,start)=>{
  await showAudition(root,id);
  const count=posts.length,expected=structuredClone([s.sound,s.game.refs,s.bundles]);
  await click(audition(root,id));
  assert.deepEqual(posts.slice(count).map(p=>p[1]),[['sound',start?'19':'20',String(id)]]);
  Object.assign(expected[0],{preview:+start,playing:start?id:-1});
  assert.deepEqual([s.sound,s.game.refs,s.bundles],expected);
  assert.equal(await $('#soundEnable').getAttribute('aria-checked'),String(!!s.sound.enabled));
  assert.equal(await $('#soundTimer').getAttribute('aria-checked'),String(!!s.sound.timer));
  assert.equal(await $('#soundMinutes').inputValue(),String(s.sound.minutes));
  for(const source of id===34?[picker]:[stock,picker]){
   const btn=$(audition(source,id));
   assert.equal(await btn.textContent(),start?'停止':'试播');
   assert.equal(await btn.evaluate(e=>e.classList.contains('current')),start);
  }
  assert.deepEqual(await $('#soundList .refEntry').evaluateAll(rows=>rows.map(e=>+e.dataset.asset)),[0]);
 };
 assert.equal(await $(stock+' .audition + .remove').count(),15);
 assert.equal(await $(picker+' .audition + .refAction').count(),await $(picker+' .refEntry').count());
 await page.setViewportSize({width:320,height:825});
 await syncSound({enabled:0});
 await checkAudition(stock,11,true);
 await checkAudition(picker,11,false);
 for(const [volume,mute,ringing] of [[0,0,0],[30,1,0],[30,0,1]]){
  s.quiet.mute=mute;s.sound.alarm.ringing=ringing;
  await syncSound({enabled:1,volume});
  for(const root of [stock,picker])assert.ok(await $(audition(root,11)).isDisabled());
 }
 s.sound.alarm.ringing=0;
 await syncSound({timer:1,playing:31,preview:0});
 for(const root of [stock,picker])assert.equal(await $(audition(root,31)).textContent(),'试播');
 await syncSound({playing:-1});
 await checkAudition(picker,31,true);
 await checkAudition(stock,31,false);
 await checkAudition(picker,34,true);
 await checkAudition(picker,34,false);
 await checkAudition(stock,1,true);
 await syncSound({playing:-1,preview:0});
 for(const root of [stock,picker])assert.equal(await $(audition(root,1)).textContent(),'试播');
 await syncSound({timer:0});
 await page.setViewportSize({width:1280,height:825});
 await click('#tab-interact');
 await add('#soundImportList [data-asset="11"]');
 assert.equal(s.sound.mask,1|(1<<11));
 await click('#soundList [data-asset="11"] .remove');
 assert.equal(s.sound.names[11],'自传');
 assert.equal(s.sound.mask,1);
 await add('#soundImportList [data-asset="34"]');
 assert.equal(s.game.refs[3],1);await click('#soundList [data-asset="34"] .remove');
 assert.equal(s.game.refs[3],0);
 await add('#soundImportList [data-asset="31"]');
 assert.equal(s.sound.sceneMask,1);
 await click('#soundList [data-asset="31"] .refAction');
 assert.equal(s.sound.playing,31);
 await click('#soundList [data-asset="31"] .refAction');
 await click('#soundList [data-asset="31"] .remove');
 assert.equal(s.sound.sceneMask,0);
 await click('#soundBoxContent .refAdd button:first-child');
 for(const id of ['#soundMinutes','#noteMinutes']){await $(id).fill('0');await $(id).press('Enter');await wait()}
 assert.equal(s.sound.minutes,0);assert.equal(s.notes.minutes,0);
 await click('#notesContent .refAdd button:last-child');
 await $('#noteName').fill('本地私有');await $('#noteText').fill('第一条\n第二条');await click('#notePrimary');
 await $('#noteGroups [data-asset="18"]').waitFor();
 await click('#noteGroups [data-asset="18"] .refAction');
 const more=$('#noteList .noteMore').last(),top=(await more.boundingBox()).y;
 for(let i=0;i<2;i++){
  await more.tap();
  assert.ok(Math.abs((await more.boundingBox()).y-top)<=1,'留言“更多”位置变化')
 }
 await click('#noteSecondary');await $('#noteName').fill('私有修改');await click('#notePrimary');
 await $('#noteGroups [data-asset="18"]').waitFor();
 assert.equal(names[18],'私有修改');
 assert.equal(await $('#noteInventory .inventoryItem').count(),17);
 await click('#noteGroups [data-asset="18"] .remove');
 assert.equal(s.notes.mask,1);
 const f=page.waitForEvent('filechooser');await click('#soundBoxContent .refAdd button:last-child');
 await (await f).setFiles({name:'样例.wav',mimeType:'audio/wav',buffer:WAV()});
 await $('#soundList [data-asset="13"]').waitFor();
 assert.equal(await $('#clipInventory .inventoryItem').count(),15);
 await click('#soundList [data-asset="13"] .remove');
 await click('#tab-components');
 assert.equal(await $('#clipInventory .inventoryItem').count(),15);
 assert.equal(await $('#clipInventory .assetGroup:last-child .inventoryItem').count(),3);
 await click('#tab-interact');await click('#notesContent .refAdd button:first-child');
 s.game=games[14];
 await page.evaluate(()=>refresh());
 assert.ok(await $('#noteImportList').isHidden());
 assert.equal(await $('#noteLink').getAttribute('aria-checked'),'false');
 await click('#tab-global');
 const restore=$('#restoreDefaults'),before=posts.length;
 if(!(await restore.isVisible()))await click('#defaultsBox .panelFold');
 accept=false;await click('#restoreDefaults');
 assert.equal(posts.length,before);
 accept=true;await click('#restoreDefaults');
 assert.equal(posts.length,before+1);
 assert.deepEqual(posts.at(-1)[1],['restoreDefaults','confirm']);
 assert.deepEqual(errors,[]);
 console.log('互动资源、试播与轮播测试通过，模拟写操作数',posts.length);
 }finally{await browser.close()}
})().catch(e=>{console.error(e.stack);process.exitCode=1})
