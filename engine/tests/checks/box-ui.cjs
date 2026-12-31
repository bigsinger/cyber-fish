// 传入经过 web/pack.py 处理的 S3 工作目录。仅用路由拦截模拟设备，不访问真实网络。
const ipad=process.argv.includes('--ipad')&&require('./ipad.cjs');
const {chromium,webkit}=require('playwright-core'),assert=require('node:assert/strict');
const {resolve}=require('node:path'),{readFileSync,existsSync}=require('node:fs');
const {gunzipSync}=require('node:zlib');
const entry=resolve(process.argv[2],'web/index.html');
const html=readFileSync(entry,'utf8');
// 有完整构建副本时，实际运行 WASM，验证点缀和烟花结束后回到 480px 鱼缸。
const viewer=resolve(process.argv[3]&&!process.argv[3].startsWith('--')?process.argv[3]:process.argv[2],'viewer');
const high=existsSync(resolve(viewer,'viewer.wasm'))&&existsSync(resolve(viewer,'sprites.gz'));
const wasm=high&&readFileSync(resolve(viewer,'viewer.wasm'));
const fishUI=html.includes('"externalFish":true')&&readFileSync(resolve(viewer,'fish-ui.json'));
const sprites=high&&gunzipSync(readFileSync(resolve(viewer,'sprites.gz')));
let stamp=0,worldTime=0,skipWorld=false;
const worldPath=resolve(process.argv[2],'web/world.wasm');
function motion(scene){
 const b=Buffer.alloc(819);b.set([scene,0,0,1]);stamp+=65;b.writeUInt32LE(stamp,4);
 b.writeInt32LE(-1,12);b.writeFloatLE(-1,36);b[89]=100;
 if(scene===25){
  // 与 motion::Sample 一致，深蓝海水上一条长 120 像素的金龙鱼。
  const t=stamp*.001,fish=116;
  b[2]=1;b.writeFloatLE(t,24);b.writeUInt32LE(2,fish);
  [120+40*Math.sin(t*.5),90,120,0,0,t,-1,0].forEach((v,i)=>b.writeFloatLE(v,fish+4+i*4));
  b[fish+36]=23;b[fish+38]=80
 }
 return b
}
assert.ok(html.includes('function boxFrame('));
(async()=>{
 const b=ipad?await webkit.launch():await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH,args:['--disable-background-networking','--no-proxy-server']});
 try{
 const p=await b.newPage(ipad?ipad.options:{viewport:{width:1190,height:825},offline:true});
 const errors=[],posts=[],names=['我的留言','爱人表白','为自己加油','英语单词','生活关怀','晚安好梦','鱼缸','烟花','农场','萌宠','草原','星海','夜市','城市','信仰','毛主席语录','自建'];
 const lists=names.map(n=>[n+'测试']);
 const prism=html.includes('id="prism"');
 const s={screenMode:0,quiet:{enabled:0,synced:1,active:0,periods:Array(6).fill(null)},reflect:prism?0:undefined,prism:prism?2:undefined,scene:4,live:+high,style:0,cycle:1,styleCycle:1,brightness:100,angle:0,automatic:true,widgetMask:0,synced:1,net:2,ip:'192.168.3.22',nearby:[],saved:1,assets:1,
  resources:{app:1827072,slot:8323072,sram:{free:100352,min:24576},psram:{free:7340032,min:6815744}},
  tankLimit:9,boxLimit:20,tank:[[2,18,0,1,1,6,8,'斑斑']],box:[[3,1,0,1,1,6,9,'星星']],positions:[0,1,2],
  notes:{enabled:1,follow:0,rev:1,mask:4,effective:4,folder:2,next:0,writable:1,minutes:5,playing:-1,wait:298,count:1}};
 const speaker=html.includes('id="soundBox"');
 if(speaker)s.sound={enabled:0,running:0,timer:0,minutes:5,volume:25,mask:3,shuffle:0,linked:0,playing:-1,wait:0,error:0,names:[
  '烟花绽放','生日欢呼和彩炮','鱼缸泡泡','农场咯咯鸡','猫咪撒娇','小狗问好','流星划过','圣诞铃铛 · 原创','生日快乐 · 音乐盒','木鱼与寺钟','生日快乐'],
  total:3000000,free:3000000,bytes:[113920,72960,68160,34240,44480,29760,74720,210560,308160,160000,0],hidden:0,mp3:0,
  alarms:[],alarm:{enabled:0,rev:1,limit:8,active:-1,ringing:0,synced:1,year:2026,firstYear:2025,lastYear:2027},power:{enabled:0,percent:65,mv:3900}};
 if(speaker){Object.assign(s.sound.names,{31:'草原鸟鸣',32:'铁板滋响',33:'列车掠过'});s.sound.sceneMask=0}
 // 48 kHz 静音帧，检查可变码率、字节保真及去标签。
 const frames=Buffer.concat(Array.from({length:42},(_,i)=>{
  const buf=Buffer.alloc(i%2?480:384);buf.set([255,251,i%2?0xa4:0x94,192]);return buf
 }));
 let refuseMp3=false;
 const modes=Array.from({length:9},(_,mode)=>({mode,ready:true,bg:0,style:0,mask:mode===5?0xffffffff:mode?3:1<<18,refs:[0,0,0,0,0],localAudio:mode===4?'风声':'',localProp:mode===4?'小木屋':'',skyMasks:[0xffffffff,0xffffffff,0xffffff],extra:1,fest:0,star:12,quiz:false,props:[],pats:1,harvest:1,ripe:3}));
 const shared={tour:1,fest:0,props:[],fx:0,fxMask:0,burst:0};
 function switchGame(i){
  s.game=modes[i];Object.assign(s.game,shared,{bundle:i,step:1,total:i===5?3:i?18:243})
 }
 switchGame(0);let seq=0,delta=0;
 const packs=require('./bundle-ui.cjs')(s,modes,switchGame,!!fishUI);
 const reads={'/motion':0,'/screen':0,'/plate':0,'/viewer':0,'/sprites':0};
 const lib={rev:1,names,lists,defaults:lists.map((a,i)=>i>0&&i<16?a:[]),used:2,custom:lists.map(()=>[0])};
 function post(txt){
  if(txt.startsWith('@')){
   const pos=txt.indexOf('\n');
   assert.equal(+txt.slice(1,pos).split(':')[0],s.game.bundle);txt=txt.slice(pos+1)
  }
  posts.push(txt);const [k,...v]=txt.split('\n'),[op,a,c]=v.map(Number),g=s.game;
  if(k==='bundle')return packs.manage(op,a,c);
  if(k==='screenMode'){s.screenMode=op;s.paused=+(op===2)}
  if(k==='bright'){s.paused=+!op;s.screenMode=op?0:2;if(op)s.brightness=op}
  if(k==='prism')s.prism=op;
  if(k==='reflect')s.reflect=op;
  if(k==='alarm'){
   const z=s.sound,r=z.alarm;
   assert.equal(a,r.rev);assert.ok(op>=0&&op<r.limit);
   z.alarms=z.alarms.filter(e=>e.id!==op);
   if(v[2]!=='del'){
    const [id,rev,minute,repeat,seconds,clip,enabled]=v.map(Number);
    assert(v.length===8&&v[7].startsWith("name=")&&minute<1440&&repeat<=2&&seconds>0&&seconds<=300&&(clip===34||z.names[clip])&&enabled<2);
    const name=v[7].slice(5);assert.ok([...name].length<=8);
    z.alarms.push({id,minute,repeat,seconds,clip,enabled,...(name?{name}:{})});
    z.alarms.sort((a,b)=>a.id-b.id)
   }
   r.rev++;r.enabled=+z.alarms.some(e=>e.enabled)
  }
  if(k==='sound'){
   const z=s.sound,prop=['enabled','timer','minutes','volume','mask','shuffle','','','linked'][op];
   assert.ok(z&&v.length===2&&Number.isInteger(a)&&([0,3,4,5].includes(op)||op>=7||z.enabled));
   if(prop)z[prop]=a;
   else if(op===6){z.running=0;z.playing=a}
   else if(op===7){z.playing=-1;z.running=0;if(!z.alarm.ringing)z.timer=0;z.alarm.ringing=0}
   else if(op===9){
    if(z.playing===a){z.playing=-1;z.running=0}
    if(a<11)z.hidden|=1<<a;
    else{z.names[a]='';z.free+=4096*Math.ceil(z.bytes[a]/4096);z.bytes[a]=0;z.mp3&=~(1<<a)}
    z.mask&=~(1<<a)
   }
   else if(op===10)z.hidden&=~(1<<a);
   else if(op===11)z.power.enabled=a;
   else if(op>=12&&op<=15)z.alarm[['enabled','minute','seconds','clip'][op-12]]=a;
   else if(op===16||op===17){
    const ids=z.names.flatMap((name,i)=>(name&&(i>=31?z.sceneMask&(1<<(i-31)):z.mask&(1<<i)))?[i]:[]);
    assert.ok(z.enabled&&!z.alarm.ringing&&ids.length);
    if(op===16){z.running=a;z.playing=a?ids[0]:-1}
    else z.playing=ids[(ids.indexOf(z.playing)+(a?1:-1)+ids.length)%ids.length]
   }
   else if(op===18)z.sceneMask=a;
   else if(op===19)Object.assign(z,{preview:1,playing:a});
   else if(op===20&&z.preview&&z.playing===a)Object.assign(z,{preview:0,playing:-1});
   else assert.fail('声效指令无效');
   if(!z.preview&&(!z.enabled||(z.running&&!z.mask&&!z.sceneMask))){z.playing=-1;z.running=0}
   if(!z.mask&&!z.sceneMask)z.timer=0;
   z.wait=z.timer?z.minutes*60:0
  }
  if(k==='auto')s.automatic=op;
  if(k==='scene')s.scene=op;
  if(k==='cycle'||k==='styleCycle')s[k]=op;
  if(k==='notemask'){
   assert.equal(a,s.notes.rev);
   if(c===1)s.notes.follow=0;
   s.notes.mask=s.notes.follow?(s.notes.mask&0x7fc0)|(op&~0x7fc0):op
  }
  if(k==='noteminutes')s.notes.minutes=op;
  if(k==='notefollow')s.notes.follow=op;
  if(k==='noteauto')s.notes.enabled=op;
  if(k==='refs'){
   assert.equal(op,g.bundle??g.mode);assert(a>=0&&a<=4);
   g.refs[a]=c;return
  }
  const action=k==='box'&&op===6?a:['feed','cast','visit','meet','scare','hearts','whale','treasure'].indexOf(k);
  if(action>=0){g.show=action;g.duration=g.remain=3000;g.pulse=(g.pulse||0)+1}
  if(k!=='box')return;
  if(op===0)switchGame(a);
  if(op===13){shared.fxMask=g.fxMask=a;shared.fx=g.fx=+!!a;g.burst=0}
  if(op===14&&g.fxMask)g.burst=1;
  if(op===11){shared.tour=g.tour=a;if(a)s.cycle=s.styleCycle=1}
  if(op===1)g.bg=a;if(op===2)g.style=a;if(op===3)g.mask=a;
  if(op===4)g.extra=a;if(op===5)shared.fest=g.fest=a;
  if(op===6&&g.mode===5&&a===7)g.quiz=!g.quiz;
  if(op===8)shared.props=g.props=c===2?[]:c?g.props.concat([[a,120,171]]):g.props.filter(e=>e[0]!==a);
  if(op===9)shared.props=g.props=[[a,c&255,c>>8]];
  if(op===10||op===15){
   const set=(i,on)=>g.skyMasks[i>>>5]=((g.skyMasks[i>>>5]&~(1<<(i&31)))|(+!!on<<(i&31)))>>>0;
   if(op===10){g.star=a;set(a,true);g.quiz=false}
   else if(a===6)g.skyMasks=c?[0xffffffff,0xffffffff,0xffffff]:[0,0,0];
   else{
    const start=[0,12,24,40,56,72][a];
    for(let i=0;i<(a<2?12:16);i++)set(start+i,c&(1<<i))
   }
   g.mask=g.skyMasks[0];if(!g.skyMasks.some(Boolean))g.star=255;else if(g.star===255)g.star=0
  }
 }
 p.on('pageerror',e=>{errors.push(e.message);console.error(e.stack.slice(0,400))});
 p.setDefaultTimeout(3600);
 await p.route('**/*',route=>{
  const req=route.request(),u=new URL(req.url()),path=u.pathname;
  if(u.origin!=='http://box.invalid')return route.abort();
  const body=(body,contentType='application/octet-stream')=>route.fulfill({body,contentType});
  if(path==='/')return body(html,'text/html; charset=utf-8');
  if(path==='/notes')return route.fulfill({json:lib});
  if(path==='/plugins')return route.fulfill({json:{abi:1,free:0,items:[
   {id:'calendar',name:'日期时间',running:true,auto:true,installed:true,version:'4.2.0',bytes:6000,capacity:65536}]}});
  if(path==='/addons')return route.fulfill({json:{items:[],capacity:8,maxZip:98304,free:0,abi:1}});
  if(path==='/calendar')return route.fulfill({json:{rev:1,today:20260101,lunar:'农历十一月十三',term:'',holiday:'元旦',
   builtIn:[2025,2026,2027],years:[],events:[],cfg:{enabled:false,clip:-1,minute:540,holiday:true,events:true,lunar:true,terms:true}}});
  if(path==='/bundle'&&u.searchParams.get('live')==='view')return body(require('../web_views.cjs')(u,s));
  if(path==='/bundle'&&u.searchParams.get('live')==='fish'){
   assert.ok(fishUI&&s.bundles.fishReady);
   assert.equal(u.search,'?slot=0&live=fish&rev='+s.bundles.revision);
   return body(fishUI,'application/json')
  }
  if(path==='/bundle')return packs.transfer(route,u);
  if(Object.hasOwn(reads,path))reads[path]++;
  if(path==='/world.wasm')return body(readFileSync(worldPath),'application/wasm');
  if(path==='/world'){
   if(u.searchParams.has('art'))return body(Buffer.alloc(115200,0x55));
   if(skipWorld)return body(Buffer.alloc(0));
   const g=s.game;
   worldTime+=95;
   const packet=Buffer.alloc(g.mode===1?176:64);
   Buffer.from(new Int32Array([g.mode,g.bg,g.style,g.extra,g.mask,worldTime,
    -1,100000,120,120,70,0,12|120<<8|175<<16,0,0,[0,26,0,20,0,0,3,6,10][g.mode]]).buffer).copy(packet);
   if(g.mode===1){
    packet.writeUInt32LE(0x31525746,64);packet.writeInt16LE(4,68);
    packet.writeFloatLE(worldTime*.001-.7,72);packet.writeFloatLE(worldTime*.001+2,76);
   }
   return body(packet)
  }
  if(path==='/viewer')return body(wasm,'application/wasm');
  if(path==='/sprites')return body(sprites);
  if(path==='/motion')return body(motion(s.scene));
  if(path==='/plate')return body(Buffer.alloc(115200));
  if(path==='/sound'||path==='/mp3'){
   const buf=req.postDataBuffer();
   assert.equal(req.headers()['x-lagoon'],'1');
   assert.equal(req.headers()['content-type'],'application/octet-stream');
   const name=buf.subarray(0,buf.indexOf(0)).toString(),data=buf.subarray(64);
   if(path==='/mp3'){
    assert.equal(name,'静音测试');assert.deepEqual(data,frames);
    if(refuseMp3)return route.fulfill({status:400});
    s.sound.mp3|=1<<11
   }else if(name==='静音测试'){
    assert.ok(data.length>=1600&&data.length<=1920000);assert.notDeepEqual(data,frames)
   }else{
    assert.equal(name,'我的铃声');assert.equal(data.length,16000);assert.ok(data.some(x=>x!==255))
   }
   s.sound.names[11]=name;s.sound.bytes[11]=data.length;s.sound.free-=4096*Math.ceil(data.length/4096);
   return route.fulfill({json:s})
  }
  if(path==='/control')post(req.postData());
  if(path==='/state'||path==='/control'){
   const z=s.notes;
   z.effective=z.follow?(z.mask&~0x7fc0)|(1<<(6+s.game.mode)):z.mask;
   z.count=lists.reduce((total,items,i)=>total+((z.effective>>i&1)?items.length:0),0);
   z.folder=z.follow?6+s.game.mode:lists.findIndex((items,i)=>z.mask>>i&1);
   return route.fulfill({json:s})
  }
  if(path==='/screen'){
   if(!u.search)return body(Buffer.alloc(115200));
   const ref=+u.searchParams.get('delta'),buf=Buffer.alloc(ref?14:115208);
   buf.writeUInt32LE(++seq,0);buf.writeUInt32LE(ref,4);
   if(ref){buf.writeUInt16LE(1,10);buf.writeUInt16LE(seq&65535,12);delta++}
   return body(buf)
  }
  return body(Buffer.from('R0lGODlhAQABAAD/ACwAAAAAAQABAAACADs=','base64'),'image/gif')
 });
 const $=q=>p.locator(q),click=async q=>{
  const el=typeof q==='string'?$(q):q;
  const category=el.locator('xpath=ancestor::details[@class="assetGroup" and not(@open)]');
  if(await category.count()&&!await el.isVisible())await category.locator('summary').click();
  await el.click();await p.waitForFunction(()=>!busy&&online)
 };
 const importRef=async(prefix,id)=>{
  const panel=prefix+'ImportList';
  if(await $('#'+panel).isHidden())await click('[aria-controls="'+panel+'"]');
  await click('#'+panel+' .refEntry[data-asset="'+id+'"] .refAction')
 };
 const unlink=(root,id)=>click('#'+root+' .refEntry[data-asset="'+id+'"] .remove');
 const mode=async n=>{await click('#play');await click($('#modes button').nth(n));await p.waitForFunction(i=>S.game.mode===i&&(typeof nativeViews==='undefined'||nativeViews.ready(i)),n)};
 await p.goto('http://box.invalid/');
 await p.waitForFunction(()=>online&&!!library&&nativeViews.ready(S.game.mode));
 async function checkVolume(){
  assert.equal(s.sound.enabled,0);
  assert.equal(await $('#soundVolume').getAttribute('min'),'0');
  await $('#soundVolume').fill('0');await p.waitForFunction(()=>!busy&&S.sound.volume===0);
  assert.equal(posts.at(-1),'sound\n3\n0');
  assert.equal(await $('#soundPercent').textContent(),'0% · 静音');
  assert.match(await $('#alarmHint').textContent(),/闹钟静音/);
  assert.equal(s.sound.enabled,0);
  await $('#soundVolume').fill('39');await p.waitForFunction(()=>!busy&&S.sound.volume===39);
  assert.equal(posts.at(-1),'sound\n3\n39');
  assert.equal(await $('#soundPercent').textContent(),'39%');
  assert.equal(s.sound.enabled,0);
 }
 if(process.argv.includes('--bundles')){
  if(speaker){await click('#tab-global');await checkVolume()}
  await packs.run(p,!!ipad);assert.deepEqual(errors,[]);return
 }
 if(high&&existsSync(worldPath)){
  // 老版状态不含 dynamic，以下只在支持此协议的“固件”中启用共享前景。
  s.dynamic=1;
  for(const m of [3,4,6,7,8,1]){
   await mode(m);
   await p.waitForFunction(n=>stream?.ready&&stream.world?.p[0]===n&&frame.width===240&&stream.frames>2,m);
  }
  // 组件遮罩或灯效临时接管，先收实屏，再恢复动作同步。
  const before=reads['/screen'];
  skipWorld=true;await p.waitForFunction(()=>!stream.world&&stream.ready&&stream.baseId>0);
  assert.ok(reads['/screen']>before);
  skipWorld=false;await p.waitForFunction(()=>stream.world&&stream.ready);
  delete s.dynamic;await mode(0);await p.waitForFunction(()=>stream?.live&&stream.ready);
  // 互动专属图暂时交给实屏传输，结束后无需用户操作即可恢复鱼缸动作同步。
  s.game.localActive=1;await p.evaluate(()=>refresh());
  await p.waitForFunction(()=>!stream?.live&&stream?.ready);
  s.game.localActive=0;await p.evaluate(()=>refresh());
  await p.waitForFunction(()=>stream?.live&&stream.ready);
  console.log('六个场景共享前景、烟花队列、差分回退与恢复 OK')
 }
 await require('./preview-fold.cjs')(p,{touch:!!ipad});
 // 预览暂停时切到布置页并更换场景，控制和状态更新继续工作。
 await p.waitForFunction(()=>stream?.ready);
 await click('#previewFold');await p.waitForFunction(()=>!stream);
 await p.waitForTimeout(80);const idle={...reads};
 await click('#tab-layout');assert.deepEqual(await $('#categories button').allTextContents(),['字符背景','像素背景','仿真背景','生态鱼缸']);
 await click('#classic');
 assert.deepEqual(await $('#themes button').evaluateAll(buttons=>buttons.map(b=>+b.dataset.scene)),[4,5,6,7,8,9,10,11,12,3,26,27]);
 await click('#garden');
 assert.equal(s.scene,25);await p.evaluate(()=>refresh());
 await p.waitForTimeout(260);
 assert.deepEqual(reads,idle);
 assert.ok(await p.evaluate(()=>S.scene===25&&!stream&&online));
 await click('#previewFold');
 if(high){
  // 生态鱼缸使用连续位姿包，避免回退至低频实屏截图。
  await p.waitForFunction(()=>stream?.ready&&stream.live&&stream.scene===25&&!stream.retry&&frame.width===480);
  const first=await p.evaluate(()=>stream.stamp);
  await p.waitForFunction(t=>stream?.ready&&stream.scene===25&&stream.stamp>t,first);
  assert.ok(reads['/motion']>idle['/motion']&&reads['/plate']>idle['/plate']);
  for(const asset of ['/viewer','/sprites','/screen'])assert.equal(reads[asset],idle[asset],asset);
  console.log('生态鱼缸 25 · 金龙鱼位姿包连续更新，恢复时复用图集和 480px WASM')
 }else await p.waitForFunction(()=>stream?.ready);
 await click('#classic');await click('#themes [data-scene="4"]');
 if(high)await p.waitForFunction(()=>stream?.ready&&stream.scene===4);
 // 已有互动且网络应答尚未返回时继续布置。连续点选基于上一条已确认的掩码计算。
 s.activity=1;
 const initial=s.game.mask;
 await p.evaluate(async()=>{
  await refresh();
  command('tap',110);
  await Promise.resolve();
  if(!busy)throw Error('未覆盖发送中状态');
  document.querySelector('#themes [data-scene="5"]').click();
  const picks=document.querySelectorAll('#tank .elementCard input');
  for(const i of [0,1,2])picks[i].click()
 });
 await p.waitForFunction(a=>!busy&&S.activity&&S.scene===5&&S.game.mask===(a^7),initial);
 assert.equal(await $('#tank .elementCard.sel').count(),4);
 assert.ok(await $('#toast').isHidden());
 s.activity=0;await p.evaluate(a=>command('box',3,a,0),initial);
 await click('#themes [data-scene="4"]');
 for(const tab of ['layout','interact','components','global','settings']){
  await click('#tab-'+tab);
  const spacing=await $('#'+tab+' > :visible').evaluateAll(els=>els.map((el,i)=>{
   const r=el.getBoundingClientRect();
   return Math.round(r.top-(i?els[i-1].getBoundingClientRect().bottom:el.parentElement.getBoundingClientRect().top))
  }));
  assert.ok(spacing.length>=2&&spacing.every(v=>v===10),tab+': '+spacing)
 }
 assert.equal(await $('#notes .foldBody #player').count(),1);
 assert.equal(await $('#rail > #player').count(),0);
 await click('#tab-global');
 const globalHeads=$('#global > :not(#bundleBox) .panelFold');
 assert.equal(await $('#global #bundleBox + #autoBox').count(),1);
 assert.equal(await $('#screenModes .sel').textContent(),'正常');
 for(const i of [1,2,0]){
  s.quiet.enabled=s.quiet.active=+(i===0);
  await click('#screenModes button:nth-child('+(i+1)+')');
  await p.waitForFunction(v=>!busy&&S.screenMode===v,i);
  assert.equal(posts.at(-1),'screenMode\n'+i);
  assert.equal(await $('#screenModes [aria-pressed=true]').textContent(),['正常','背光','黑屏'][i]);
  assert.equal(await $('#bright').inputValue(),['100','10','0'][i]);
  if(i===2){
   assert.ok(await p.evaluate(()=>!stream&&$('feed').disabled&&$('capture').disabled));
   await p.waitForTimeout(150);const before={...reads};
   await click('#tab-interact');await click('#tab-global');assert.deepEqual(reads,before)
  }else await p.waitForFunction(()=>stream?.ready)

 }
 assert.match(await $('#screenHint').textContent(),/免打扰生效中.*低亮显示/);
 assert.match(await $('#screenHint').textContent(),prism?/关闭背光/:/直连电源/);
 s.quiet.enabled=s.quiet.active=0;
 for(const value of [0,1,100]){
  await $('#bright').fill(String(value));
  await p.waitForFunction(v=>!busy&&S.screenMode===(v?0:2)&&(!v||S.brightness===v),value);
  assert.equal(posts.at(-1),'bright\n'+value);
  assert.equal(await $('#percent').textContent(),value+'%');
 }
 assert.deepEqual(await globalHeads.allTextContents(),['自动播放','免打扰模式','屏幕信息','屏幕显示',...(speaker?['扬声器音量']:[]),...(html.includes('id="defaultsBox"')?['恢复默认配置']:[])]);
 if(html.includes('id="defaultsBox"')){
  const before=posts.length;p.once('dialog',d=>d.dismiss());await click('#restoreDefaults');assert.equal(posts.length,before)
 }
 assert.equal(await $('#components #soundVolume').count(),0);
 assert.equal(await $('#global #soundVolume').count(),speaker?1:0);
 for(const id of ['autoBox','screenBox',...(speaker?['volumeBox']:[])]){
  const head=$('#'+id+' .foldHead'),button=$('#'+id+' .panelFold');
  await head.scrollIntoViewIfNeeded();
  const r=await head.boundingBox(),x=r.x+r.width-18,y=r.y+r.height/2;
  if(ipad)await p.touchscreen.tap(x,y);else await p.mouse.click(x,y);
  await $('#'+id+'Content').waitFor({state:'hidden'});
  assert.equal(await button.getAttribute('aria-expanded'),'false');
  await button.press('Enter');
  assert.ok(await $('#'+id+'Content').isVisible());
 }
 if(speaker)await checkVolume();
 await click('#tab-components');
 const typefaces=await $('#pane .panelFold,#bundleBox .packHead,#settings .panel h2').evaluateAll(nodes=>nodes.map(el=>{
  const css=getComputedStyle(el);return [css.fontFamily,css.fontSize,css.fontWeight,css.lineHeight].join('/')
 }));
 assert.equal(new Set(typefaces).size,1,JSON.stringify(typefaces));
 assert.equal(await $('#friendsContent :is(#props,#propKinds,#fxBox,#festBox)').count(),4);
 assert.equal(await $('#friends .useNav,#refGroup2').count(),0);
 const groupsByTab={
  layout:['背景','画风','元素'],
  interact:['互动动作','场景点缀','温馨提示',...(speaker?['语音声效']:[])],
  components:['场景点缀','温馨提示',...(speaker?['语音声效']:[])]
 };
 for(const [tab,labels] of Object.entries(groupsByTab)){
  await click('#tab-'+tab);
  assert.deepEqual(await $('#'+tab+' .panelFold').allTextContents(),labels);
  for(const fold of await $('#'+tab+' .panelFold').all()){
   const content=$('#'+await fold.getAttribute('aria-controls'));
   await click(fold);assert.ok(await content.isHidden());
   if(await content.getAttribute('id')==='friendsContent')assert.equal(await $('#friends :is(#props,#propKinds,#fxBox,#festBox):visible').count(),0);
   await click(fold);assert.ok(await content.isVisible())
  }
 }
 assert.equal(await $('#components input[type=checkbox],#components [role=switch],#components .componentPlayer,#components .listen,#interact .refEntry input,#interact input[type=file]').count(),0);
 assert.equal(await $('#noteInventory .inventoryItem').count(),names.length);
 const first=$('#noteInventory .assetGroup').first();
 assert.equal(await first.locator('summary span').textContent(),'通用');
 for(const open of [false,true]){
  await click(first.locator('summary'));
  assert.equal(await first.locator('.inventoryItem').first().isVisible(),open)
 }
 assert.equal(await $('#propStock .accentCard').count(),42);
 for(const [group,first,titles] of [[4,32,['雁阵','海鸥群','燕群']],[2,35,['金蝶群','蓝蝶群','彩蝶群','采蜜蜂群','蜜蜂花环']],[3,40,['层云海','夕照云霞','棉花云群','紫暮云带']]]){
  await click($('#stockKinds button').nth(group));
  const cards=$('#propStock .accentCard:visible');
  assert.equal(await cards.count(),titles.length+3);
  assert.deepEqual((await cards.locator('span').allTextContents()).slice(3),titles);
  assert.equal(await cards.locator('.accentArt svg').count(),titles.length+3);
  assert.deepEqual((await cards.evaluateAll(xs=>xs.map(x=>+x.dataset.accent))).slice(3),titles.map((_,i)=>first+i))
 }
 await click($('#stockKinds button').first());
 assert.ok(await $('#festCatalog').isVisible()&&await $('#fxCatalog').isHidden());
 await click($('#stockKinds button').nth(5));
 assert.ok(await $('#festCatalog').isHidden()&&await $('#fxCatalog').isVisible());
 assert.equal(await $('#fxCatalog .libraryTiles>div').count(),15);
 await click($('#stockKinds button').first());
 const allPanels=await $('.foldHead').count();
 assert.equal(await $('.foldHead').evaluateAll(a=>new Set(a.map(el=>getComputedStyle(el).backgroundColor)).size),1);
 assert.equal(await $('.foldHead .panelFold > svg[aria-hidden=true]').count(),allPanels);
 assert.equal(await $('.foldHead .panelFold > svg path').evaluateAll(a=>new Set(a.map(el=>el.getAttribute('d'))).size),allPanels);
 await click('#tab-global');
 assert.equal(await $('#weather,#weatherOptions,#weatherUnavailable,#locate,#chooseCity').count(),0);
 assert.equal(await $('#displayBox #clock,#displayBox #calendar').count(),2);
 const info=$('#displayBox .panelFold'),panel=$('#displayBox .foldBody');
 const hit=async()=>{
  // 点到标题按钮以外的说明文字区域，触屏也应响应。
  await $('#displayBox .foldHead').scrollIntoViewIfNeeded();
  const r=await $('#displayBox .foldHead').boundingBox();
  const x=r.x+r.width-18,y=r.y+r.height/2;
  if(ipad)await p.touchscreen.tap(x,y);else await p.mouse.click(x,y)
 };
 await hit();await panel.waitFor({state:'hidden'});
 await info.press('Enter');assert.ok(await panel.isVisible());
 await info.press('Space');assert.ok(await panel.isHidden());
 await hit();await panel.waitFor({state:'visible'});
 if(speaker){
  await click('#tab-interact');
  assert.equal(await $('#soundBox .foldBody #soundPlayer').count(),1);
  assert.ok(await $('#soundPlay').isDisabled());
  const songs=$('#soundList .refEntry .refAction');
  assert.equal(await songs.count(),2);
  assert.equal(await $('#soundList input').count(),0);
  assert.equal(await $('#soundRestore button').count(),0);
  assert.equal(await $('#soundEnable').getAttribute('aria-checked'),'false');
  await click('#soundEnable');assert.equal(s.sound.enabled,1);
  await click('#soundLink');assert.equal(s.sound.linked,1);
  await importRef('sound',31);assert.equal(s.sound.sceneMask,1);
  await click(songs.last());assert.equal(s.sound.playing,31);
  await click(songs.last());assert.equal(s.sound.playing,-1);
  await unlink('soundList',31);assert.equal(s.sound.sceneMask,0);
  assert.equal(s.sound.names[31],'草原鸟鸣');
  await click(songs.nth(1));assert.equal(posts.at(-1),'sound\n6\n1');
  assert.equal(await songs.nth(1).textContent(),'停止');
  await click(songs.nth(1));assert.equal(posts.at(-1),'sound\n7\n0');
  await click('#soundTimer');assert.equal(s.sound.timer,1);
  await click('#soundPlay');assert.equal(posts.at(-1),'sound\n7\n0');assert.equal(s.sound.timer,0);
  await click('#soundPlay');assert.equal(posts.at(-1),'sound\n16\n1');
  assert.match(await $('#soundHint').innerText(),/正在播放/);
  await click('#soundNext');assert.equal(s.sound.playing,1);assert.equal(s.sound.running,1);
  await click('#soundPrev');assert.equal(posts.at(-1),'sound\n17\n0');assert.equal(s.sound.playing,0);
  await click('#soundPlay');assert.equal(posts.at(-1),'sound\n7\n0');assert.equal(s.sound.timer,0);
  await click('#soundNext');assert.equal(s.sound.running,0);assert.equal(s.sound.playing,0);
  await click('#soundPlay');assert.equal(posts.at(-1),'sound\n7\n0');
  assert.equal(s.sound.timer,0);
  const input=$('#soundMinutes');
  await input.fill('0');await input.press('Enter');await p.waitForFunction(()=>!busy&&S.sound.minutes===0);
  await input.fill('17');
  await p.evaluate(()=>speaker.paint(S.sound));
  assert.equal(await input.inputValue(),'17');
  await input.press('Enter');
  await p.waitForFunction(()=>!busy&&S.sound.minutes===17);
  await input.fill('1441');await input.press('Enter');assert.equal(await input.inputValue(),'17');
  await $('#soundMode').selectOption('1');await p.waitForFunction(()=>!busy&&S.sound.shuffle===1);
  await unlink('soundList',0);await unlink('soundList',1);
  assert.equal(s.sound.mask,0);assert.equal(s.sound.timer,0);
  assert.ok(await $('#soundPlay').isDisabled());
  await click('#soundEnable');assert.equal(s.sound.playing,-1);
  await click('#tab-global');
  await click('#powerEnable');assert.equal(s.sound.power.enabled,1);assert.match(await $('#powerState').innerText(),/65%/);
  assert.equal(await $('#global #alarmBox').count(),0);
  await click('#tab-plugins');
  await $('#calendarBox #alarmBox').waitFor();
  assert.equal(await $('#alarmBox .panelFold').count(),0);
  const alarmSwitch=$('#alarmList .alarmItem [role=switch]'),editAlarm=$('#alarmList .alarmEdit');
  const fits=async id=>assert.ok(await $(id).evaluate(el=>el.scrollWidth<=el.clientWidth+1),id+' 太宽');
  const alarmAsset=id=>'#alarmLibraryList [data-asset="'+id+'"]';
  const addSound=async id=>{
   if(!await $('#alarmLibrary').isVisible())await click('#alarmSound .calPick');
   await click(alarmAsset(id)+' .calUse');
   assert.equal(await $('#alarmSound > .inventoryItem .audition').getAttribute('data-clip'),String(id))
  };
  await click('#alarmAdd');
  await fits('#alarmEditor');
  const preview='#alarmSound > .inventoryItem .audition';
  assert.equal(await $(preview).getAttribute('data-clip'),'10');
  await click(preview);assert.equal(posts.at(-1),'sound\n19\n10');
  await click(preview);assert.equal(posts.at(-1),'sound\n20\n10');
  await click('#alarmSound .calRemove');
  assert.match(await $('#alarmSound').innerText(),/仅屏幕/);
  assert.equal(s.sound.names[10],'生日快乐');
  await click('#alarmSound .calPick');
  const choices=$('#alarmLibraryList [data-asset]');
  assert.deepEqual(await choices.evaluateAll(a=>a.map(el=>+el.dataset.asset)),[0,1,7,8,2,3,4,5,6,9,10,31,32,33]);
  assert.equal(await $(alarmAsset(9)+' span').textContent(),'木鱼与寺钟');
  await click(alarmAsset(31)+' .audition');assert.equal(posts.at(-1),'sound\n19\n31');
  await click(alarmAsset(31)+' .audition');assert.equal(posts.at(-1),'sound\n20\n31');
  await addSound(31);
  // 编辑时别处停用音效，不可把失效的引用保存；无可用原件时仍可设屏幕闹钟。
  s.sound.sceneHidden=7;s.sound.hidden=2047;await p.evaluate(()=>refresh());
  assert.ok(await $('#alarmSave').isDisabled());
  await click('#alarmSound .calRemove');assert.ok(await $('#alarmSave').isEnabled());
  p.once('dialog',d=>d.accept());await click('#alarmCancel');await click('#alarmAdd');
  assert.match(await $('#alarmSound').innerText(),/仅屏幕/);
  await click('#alarmSound .calPick');assert.equal(await choices.count(),0);
  assert.match(await $('#alarmLibrary').innerText(),/资源/);
  await click('#alarmCancel');assert.equal(s.sound.alarms.length,0);
  s.sound.hidden=s.sound.sceneHidden=0;await p.evaluate(()=>refresh());
  await click('#alarmAdd');
  assert.equal(await $('#alarmRepeat').inputValue(),'1');
  assert.equal(await $('#alarmSeconds').inputValue(),'30');
  await $('#alarmHour').selectOption('23');await $('#alarmMinute').selectOption('59');
  const sec=$('#alarmSeconds');
  await sec.fill('301');await click('#alarmSave');assert.equal(s.sound.alarms.length,0);
  await sec.fill('9');await p.evaluate(()=>refresh());
  assert.equal(await sec.inputValue(),'9');
  await click('#alarmSave');
  assert.deepEqual(s.sound.alarms,[{id:0,minute:1439,seconds:9,clip:10,repeat:1,enabled:1}]);
  await click(editAlarm.first());await addSound(33);await click('#alarmSave');
  assert.equal(s.sound.alarms[0].clip,33);
  await click(editAlarm.first());await click('#alarmSound .calRemove');await click('#alarmSave');
  assert.equal(s.sound.alarms[0].clip,34);assert.match(await $('#alarmList .alarmItem').first().innerText(),/仅屏幕/);
  Object.assign(s.sound.alarm,{ringing:1,active:0});await p.evaluate(()=>refresh());
  assert.equal(await $('#alarmState').textContent(),'屏幕提醒中');
  assert.equal(await $('#soundState').textContent(),'屏幕提醒中');
  await click('#alarmStop');s.sound.alarm.active=-1;
  await click(editAlarm.first());await addSound(10);await click('#alarmSave');
  await click('#alarmAdd');await $('#alarmRepeat').selectOption('0');await addSound(4);
  await $('#alarmName').fill('123456789');await click('#alarmSave');assert.equal(s.sound.alarms.length,1);
  const label='早上提醒🎂"杯水';
  await $('#alarmName').fill('  '+label+'  ');await click('#alarmSave');
  assert.equal(await editAlarm.count(),2);await fits('#alarmList');
  assert.equal(s.sound.alarms[1].name,label);
  assert.equal(await $('#alarmList .alarmName').last().textContent(),label);
  assert.equal(await editAlarm.last().innerText(),'编辑');
  const vp=p.viewportSize();
  for(const width of [320,375,768,1200]){
   await p.setViewportSize({width,height:826});
   await fits('#alarmList');
   await click(editAlarm.last());await click('#alarmSound .calPick');
   for(const id of ['#alarmEditor','#alarmSound','#alarmLibraryList'])await fits(id);
   await click('#alarmCancel');
   for(const pending of [false,true]){
    Object.assign(s.sound.alarms[1],{played:pending?1:0,retryMinutes:pending?10:0});
    await p.evaluate(()=>refresh());
    assert.equal(await $('#alarmList .alarmDismiss').count(),+pending);
    const dims=await editAlarm.last().evaluate(e=>{
     const row=e.closest('.alarmItem'),r=row.getBoundingClientRect(),sw=row.querySelector('button.wSwitch').getBoundingClientRect();
     const name=row.querySelector('.alarmName'),t=row.querySelector('b').getBoundingClientRect(),i=e.getBoundingClientRect();
     return [row.scrollWidth-row.clientWidth,Math.abs(i.y+i.height/2-r.y-r.height/2),Math.abs(t.y+t.height/2-i.y-i.height/2),sw.right-r.right,name.clientWidth,r.height]
    });
    assert.ok(dims[0]<=1&&dims[1]<=1&&dims[2]<=1&&dims[3]<=1&&dims[4]>10&&dims[5]<=49,width+'px '+JSON.stringify(dims));
   }
  }
  await p.setViewportSize(vp);
  delete s.sound.alarms[1].played;delete s.sound.alarms[1].retryMinutes;
  await p.evaluate(()=>refresh());
  await click(alarmSwitch.last());assert.equal(s.sound.alarms[1].name,label);
  await click(alarmSwitch.last());assert.equal(s.sound.alarms[1].name,label);
  await click(editAlarm.last());assert.equal(await $('#alarmName').inputValue(),label);
  await $('#alarmName').fill('');await click('#alarmSave');assert.equal(s.sound.alarms[1].name,undefined);
  await click(alarmSwitch.first());
  assert.deepEqual(s.sound.alarms.map(a=>a.enabled),[0,1]);
  await click(editAlarm.last());await $('#alarmRepeat').selectOption('2');await click('#alarmSave');
  assert.equal(s.sound.alarms[1].repeat,2);assert.equal(s.sound.enabled,0);
  await click(editAlarm.last());
  assert.ok(await alarmSwitch.first().isDisabled());
  assert.equal(await editAlarm.last().getAttribute('aria-expanded'),'true');
  await click(editAlarm.first());assert.ok(await $('#alarmList .alarmItem:first-child + #alarmEditor').isVisible());
  await click(editAlarm.first());assert.ok(await $('#alarmEditor').isHidden());
  assert.ok(await alarmSwitch.first().isEnabled());
  await click(editAlarm.last());await $('#alarmMinute').selectOption('15');
  assert.equal(await $('#alarmList .alarmItem:visible').count(),2);
  p.once('dialog',d=>d.dismiss());await click(editAlarm.first());
  assert.equal(await $('#alarmMinute').inputValue(),'15');
  p.once('dialog',d=>d.accept());await click('#alarmCancel');
  assert.equal(s.sound.alarms[1].minute,420);
  await click(editAlarm.first());
  s.sound.alarm.rev++;await p.evaluate(()=>refresh());assert.ok(await $('#alarmSave').isDisabled());
  await click('#alarmCancel');await click(editAlarm.first());
  p.once('dialog',d=>d.dismiss());await click('#alarmDelete');
  assert.ok(await $('#alarmEditor').isVisible());assert.equal(s.sound.alarms.length,2);
  p.once('dialog',d=>d.accept());await click('#alarmDelete');
  assert.deepEqual(s.sound.alarms.map(a=>a.id),[1]);
  assert.equal(s.sound.alarm.enabled,1);s.sound.alarm.active=1;
  s.sound.alarm.ringing=1;await p.evaluate(()=>refresh());
  // 开启闹钟会异步校时，等本轮请求结束再检查可用状态。
  await p.waitForFunction(()=>!busy&&S.sound.alarm.ringing&&!document.getElementById('soundPlay').disabled);
  assert.ok(await $('#soundPlay').isEnabled());
  await click('#tab-interact');await click('#soundPlay');assert.equal(posts.at(-1),'sound\n7\n0');assert.equal(s.sound.alarm.ringing,0);await click('#tab-plugins');
  s.sound.alarm.ringing=1;await p.evaluate(()=>refresh());await click('#alarmStop');assert.equal(s.sound.alarm.ringing,0);
  await click('#tab-global');
  await click('#powerEnable');assert.equal(s.sound.power.enabled,0);
  await click('#tab-components');
  const load=buffer=>$('#soundFile').setInputFiles({name:'我的铃声.wav',mimeType:'audio/wav',buffer});
  await load(Buffer.from('bad'));await p.waitForFunction(()=>$('uploadState').textContent.includes('解码'));
  const wave=Buffer.alloc(32044);
  wave.write('RIFF');wave.writeUInt32LE(32036,4);wave.write('WAVEfmt ',8);wave.writeUInt32LE(16,16);wave.writeUInt16LE(1,20);
  wave.writeUInt16LE(1,22);wave.writeUInt32LE(16000,24);wave.writeUInt32LE(32000,28);wave.writeUInt16LE(2,32);
  wave.writeUInt16LE(16,34);wave.write('data',36);wave.writeUInt32LE(32000,40);
  for(let i=0;i<16000;i++)wave.writeInt16LE(Math.round(2000*Math.sin(i/7)),44+2*i);

  const priorMask=s.sound.mask;
  await load(wave);await p.waitForFunction(()=>!busy&&S.sound.names[11]);
  assert.equal(s.sound.enabled,0);assert.equal(s.sound.timer,0);
  assert.equal(s.sound.mask,priorMask);assert.equal(await $('#soundList [data-asset="11"]').count(),0);
  assert.match(await $('#uploadState').innerText(),/已保存/);
  assert.equal(s.sound.free,s.sound.total-16384);assert.equal(s.sound.names[11],'我的铃声');
  p.once('dialog',d=>d.dismiss());await click($('#clipInventory .remove[aria-label^="删除"]'));
  assert.equal(s.sound.free,s.sound.total-16384);assert.equal(s.sound.names[11],'我的铃声');
  await click('#tab-interact');await importRef('sound',11);assert.equal(s.sound.mask,2048);
  await click('#tab-plugins');await click(editAlarm.first());await addSound(11);await click('#alarmSave');assert.equal(s.sound.alarms[0].clip,11);
  await click('#tab-components');await click($('#clipInventory .remove[aria-label^="删除"]'));assert.equal(s.sound.names[11],'我的铃声');
  await click('#tab-plugins');await click(editAlarm.first());await addSound(10);await click('#alarmSave');assert.equal(s.sound.alarms[0].clip,10);
  await click('#tab-interact');await click('#soundEnable');await click(songs.last());assert.equal(s.sound.playing,11);
  await click('#soundTimer');assert.equal(s.sound.mask,2048);assert.equal(s.sound.timer,1);
  await click('#tab-components');p.once('dialog',d=>d.accept());await click($('#clipInventory .remove[aria-label^="删除"]'));assert.equal(s.sound.free,s.sound.total);assert.equal(s.sound.timer,0);
  assert.equal(s.sound.mask,0);assert.equal(s.sound.names[11],'');assert.match(await $('#uploadState').innerText(),/已删除/);
  const mp3=buffer=>$('#soundFile').setInputFiles({name:'静音测试.MP3',mimeType:'audio/mpeg',buffer});
  const uploadMessage=text=>p.waitForFunction(t=>!busy&&$('uploadState').textContent.includes(t),text);
  assert.equal(await $('#mp3Mode').inputValue(),'native');
  await mp3(frames.subarray(0,384));await uploadMessage('120 秒');
  await mp3(frames.subarray(0,-2));await uploadMessage('文件不完整');
  await mp3(Buffer.alloc(1920129));await uploadMessage('1,920,000');
  const before=Buffer.alloc(138),after=Buffer.alloc(128);
  before.set([73,68,51,4,0,0,0,0,1,0]);after.write('TAG');
  const tagged=Buffer.concat([before,frames,after]);
  // 禁用 Web Audio 验证原生路径不依赖浏览器解码。
  await p.evaluate(()=>{
   for(const k of ['OfflineAudioContext','webkitOfflineAudioContext']){
    window['_'+k]=window[k];window[k]=undefined
   }
  });
  refuseMp3=true;await mp3(tagged);await uploadMessage('盒子无法读取');
  assert.ok(!s.sound.names[11]&&await $('#soundUpload').isEnabled());
  refuseMp3=false;await mp3(tagged);await uploadMessage('已保存');
  assert.equal(s.sound.bytes[11],frames.length);assert.equal(await $('#soundList [data-asset="11"]').count(),0);
  assert.match(await $('#clipInventory').textContent(),/原生 MP3/);
  await click('#tab-plugins');await click(editAlarm.first());await click('#alarmSound .calPick');
  assert.equal(await $(alarmAsset(11)+' span').textContent(),'静音测试');
  await click('#alarmCancel');
  await click('#tab-interact');await importRef('sound',11);await click(songs.last());assert.equal(s.sound.playing,11);await click(songs.last());await click('#tab-components');
  p.once('dialog',d=>d.accept());await click($('#clipInventory .remove[aria-label^="删除"]'));
  assert.equal(s.sound.mp3,0);assert.equal(s.sound.free,s.sound.total);
  await $('#mp3Mode').selectOption('convert');await mp3(frames);await uploadMessage('浏览器不支持');
  await p.evaluate(()=>{
   for(const k of ['OfflineAudioContext','webkitOfflineAudioContext']){
    window[k]=window['_'+k];delete window['_'+k]
   }
  });
  if(!ipad){
   await mp3(frames);await uploadMessage('已保存');
   assert.equal(s.sound.mp3,0);assert.match(await $('#clipInventory').textContent(),/已转码/);
   p.once('dialog',d=>d.accept());await click($('#clipInventory .remove[aria-label^="删除"]'));
   assert.equal(s.sound.free,s.sound.total)
  }
  p.once('dialog',d=>d.accept());await click($('#clipInventory .remove').nth(4));assert.equal(s.sound.hidden,4);
  await click('#tab-interact');assert.equal(await $('#soundImportList [data-asset="2"]').count(),0);
  await click('#tab-components');await click('#soundRestore summary');await click('#soundRestore button');assert.equal(s.sound.hidden,0);
  await click('#tab-interact');await click('#soundEnable');
  await p.evaluate(()=>speaker.paint(null));assert.ok(await $('#soundBox').isHidden());
  console.log('三页折叠、资源与互动分离、闹钟、电量、WAV、MP3 原生与兼容上传、播放轮播、删除与恢复 OK')
 }
 await click('#tab-layout');
 if(ipad){
  const touch=async q=>{await p.tap(q);await p.waitForFunction(()=>!busy&&online)};
  assert.equal(await $('#nav button').count(),speaker?6:5);
  await touch('#elementsNone');assert.equal(s.game.mask,0);
  await touch('#elementsAll');assert.equal(s.game.mask,0xffffff);
  await touch('#tank .elementCard:first-child label');assert.equal(s.game.mask,0xfffffe);
  await touch('#tab-interact');await touch('#propKinds button:nth-child(7)');
  await touch('#props [data-accent="29"]');assert.equal(s.game.props[0][0],29);
  await touch('#props [data-accent="29"]');assert.equal(s.game.props.length,0);
  await touch('#feed');assert.equal(await $('#feed').getAttribute('aria-current'),'true');
  await ipad.check(p,posts);assert.deepEqual(errors,[]);await p.close();
  return await ipad.demo(b)
 }
 assert.deepEqual(await $('#nav button').allTextContents(),['布置','互动',...(speaker?['插件']:[]),'资源','全局','设置']);
 assert.match(await $('#tank').innerText(),/斑斑/);assert.equal(await $('#pets,#box,#add,#bcount').count(),0);
 assert.equal(await $('#tank .elementCard input').count(),24);
 await click($('#tank .fishInfo:visible').first());assert.match(await $('#title').textContent(),/斑斑/);await click('#close');
 await click('#tab-global');
 assert.equal(await $('#reflect').count(),prism?1:0);
 if(prism){
  for(const enabled of [true,false]){
   await click('#reflect');
   assert.equal(posts.at(-1),'reflect\n'+Number(enabled));
   assert.equal(await $('#reflect').getAttribute('aria-checked'),String(enabled));
   assert.equal(await $('#mirror').getAttribute('aria-checked'),'false');
  }
  assert.equal(await $('#prism [aria-pressed=true]').textContent(),'明亮');
  for(const level of [0,1,3,2]){
   const btn=$('#prism button').nth(level);
   await click(btn);
   assert.equal(posts.at(-1),'prism\n'+level);
   assert.equal(await btn.getAttribute('aria-pressed'),'true');
  }
 }
 await click('#auto');assert.equal(s.automatic,0);
 assert.equal(await $('#tour').getAttribute('aria-checked'),'true');
 assert.equal(await $('#tourStep').innerText(),'1 / 243 组');
 for(const id of ['cycle','styleCycle']){
  assert.ok(await $('#'+id).isDisabled());
  assert.equal(await $('#'+id).getAttribute('aria-checked'),'true')
 }
 assert.ok(await $('#sceneMinutes').isEnabled());assert.ok(await $('#styleMinutes').isEnabled());
 await click('#tour');assert.equal(posts.at(-1),'box\n11\n0\n0');
 await click('#cycle');await click('#styleCycle');assert.equal(s.cycle+s.styleCycle,0);
 await click('#tour');assert.equal(posts.at(-1),'box\n11\n1\n0');
 assert.ok(await $('#cycle').isDisabled());assert.equal(s.cycle+s.styleCycle,2);
 const checked=async()=>$('#noteGroups .refEntry').evaluateAll(a=>a.map(el=>+el.dataset.asset));
 await click('#tab-interact');
 assert.equal(await $('#noteFollow').getAttribute('aria-checked'),'false');
 await importRef('note',9);await importRef('note',16);await click('#noteBox .playMore summary');await click('#noteFollow');
 assert.equal(posts.at(-1),'notefollow\n1');
 assert.deepEqual(await checked(),[2,6,16]);assert.equal(s.notes.mask,66052);
 assert.equal(await $('#noteGroups input').count(),0);
 await click('#noteGroups [data-asset="6"] .refAction');assert.ok(await $('#noteList').isVisible());await click('#noteClose');
 await click('#noteAuto');assert.equal(s.notes.follow,1);assert.equal(s.notes.enabled,0);
 assert.ok(await p.evaluate(()=>!box.direct()&&$('noteBox').previousElementSibling.id==='decor'));
 const native=()=>p.waitForFunction(()=>box.direct()&&stream?.ready&&!stream.live&&frame.width===240);
 const aquarium=()=>p.waitForFunction(live=>!box.direct()&&stream?.ready&&stream.live===live&&frame.width===(live?480:240),high);
 await aquarium();
 assert.equal(await $('#friends #fxBox').count(),1);
 assert.ok(await $('#festBox').isVisible()&&await $('#fxBox').isHidden());
 await click($('#propKinds button').nth(5));
 assert.ok(await $('#festBox').isHidden()&&await $('#fxBox').isVisible());
 const effects=$('#fxList button.scene'),selectedFx=$('#fxList .sel[aria-pressed=true]');
 const emptyFx=async()=>{
  assert.equal(await selectedFx.count(),0);assert.equal(s.game.fx,0);
  assert.ok(await $('#fxPlay').isDisabled()&&await $('#clearFx').isDisabled())
 };
 assert.equal(await $('#fxBox [role=switch],#fxBox input').count(),0);
 assert.equal(await effects.count(),15);assert.equal(await $('#fxList .tile').count(),15);
 await emptyFx();
 await click(effects.first());await native();
 assert.equal(s.game.fx,1);assert.equal(s.game.fxMask,1);assert.equal(s.automatic,0);
 await click('#fxPlay');assert.ok(await $('#fxList').isVisible());assert.equal(posts.at(-1),'box\n14\n0\n0');
 await click(effects.first());await emptyFx();await aquarium();
 for(let i=0;i<15;i++)await click(effects.nth(i));
 assert.equal(s.game.fxMask,0x7fff);assert.equal(await selectedFx.count(),15);
 await click('#clearFx');assert.equal(posts.at(-1),'box\n13\n0\n0');await emptyFx();await aquarium();
 console.log('鱼缸恢复',high?'480px WASM':'面板');
 await click(effects.first());await click(effects.last());
 assert.equal(posts.at(-1),'box\n13\n16385\n0');assert.equal(await selectedFx.count(),2);
 await click($('#propKinds button').first());
 await click($('#props button').first());await p.waitForFunction(()=>box.direct()&&stream.ready);
 const frame=await $('#frame').boundingBox(),u=frame.width/240;
 await p.mouse.click(frame.x+120*u,frame.y+171*u);await p.waitForFunction(()=>!busy);
 assert.match(posts.at(-1),/^box\n7\n(119|120)\n(170|171)$/);
 await p.mouse.click(frame.x+37*u,frame.y+51*u);await p.waitForFunction(()=>!busy);
 assert.match(posts.at(-1),/^tap\n(36|37)$/);
 await click($('#fests button').nth(3));switchGame(5);s.game.step=2;
 await p.waitForFunction(()=>S.game.mode===5&&stream?.ready);
 assert.equal(await $('#play b').innerText(),'赛博星海');
 assert.equal(await $('#tourStep').textContent(),'2 / 3 组');
 assert.deepEqual(await checked(),[2,11,16]);
 assert.equal(await $('#fests .sel').innerText(),'中秋');
 assert.equal(await $('#props .sel').innerText(),'圣诞树');
 await click('#clearProps');
 // 群体仍使用原来的点缀坐标协议和命中框，30、31 继续分配给上传图片。
 for(const [k,group,r,h] of [[32,4,65,42],[35,2,52,38],[39,2,49,46],[40,3,104,30],[41,3,93,29],[42,3,82,37],[43,3,106,26]]){
  await click($('#propKinds button').nth(group));
  await click($('#props [data-accent="'+k+'"]'));
  assert.equal(s.game.props[0][0],k);
  const {x,y,width}=await $('#frame').boundingBox(),z=width/240;
  await p.mouse.move(x+(120+r-3)*z,y+175*z);await p.mouse.down();
  await p.mouse.move(x+z,y+z,{steps:5});await p.mouse.up();
  await p.waitForFunction(r=>S.game.props[0]?.[1]===r,r);
  assert.deepEqual(s.game.props,[[k,r,h]]);
  await click('#clearProps')
 }
 await click($('#propKinds button').first());
 for(let k=0;k<9;k++)await click($('#props [data-accent="'+k+'"]'));
 assert.equal(await $('#clearProps').innerText(),'清空 9/9');
 await click($('#propKinds button').nth(3));
 await click($('#props [data-accent="43"]'));
 assert.deepEqual(s.game.props.map(p=>p[0]),[0,1,2,3,4,5,6,7,8]);
 await click('#clearProps');await click($('#propKinds button').first());
 // 三款蛋糕追加在旧图块后，检查 ID、实际尺寸命中和边缘坐标。
 assert.deepEqual((await $('#props button').allTextContents()).slice(6,9),['小号蛋糕','中号蛋糕','大号蛋糕']);
 for(const [i,r] of [40,60,80].entries()){
  await click($('#props button').nth(i+6));
  assert.equal(posts.at(-1),'box\n8\n'+(i+6)+'\n1');
  const {x,y,width}=await $('#frame').boundingBox(),z=width/240;
  await p.mouse.move(x+(120+r-3)*z,y+185*z);await p.mouse.down();
  await p.mouse.move(x+z,y+z,{steps:5});await p.mouse.up();
  await p.waitForFunction(r=>S.game.props[0]?.[1]===r,r);
  assert.deepEqual(s.game.props,[[i+6,r,[52,61,82][i]]]);
  await click('#clearProps')
 }
 for(const n of [1,2,3,4,5,6,7,8,0]){
  await mode(n);assert.equal(await $('#auto').getAttribute('aria-checked'),'false');
  await click('#tab-layout');
  if(n===5){
   assert.equal(await $('.skyPick').count(),12);
   await click($('#skyTools button').first());await click($('.starVisit').nth(5));assert.equal(s.game.star,5);
   await click($('.skyPick').nth(4));assert.equal(s.game.mask,0xffffffff-16);
   const groups=$('#skyTools .choice');
   assert.equal(await groups.count(),6);
   for(let k=2;k<=5;k++){
    await click(groups.nth(k));assert.equal(await $('.skyPick canvas').count(),16);
    await click($('.skyPick').nth(7));
    assert.equal(posts.at(-1),'box\n15\n'+k+'\n65407');
    await click($('.skyPick').nth(8));
    assert.equal(posts.at(-1),'box\n15\n'+k+'\n65151');
    await click('.groupLink');assert.equal(posts.at(-1),'box\n15\n'+k+'\n65535')
   }
   await click('.groupLink');assert.equal(posts.at(-1),'box\n15\n5\n0');
   assert.deepEqual(s.game.skyMasks,[0xffffffff-16,0xffffffff,255]);
   await click($('.starVisit').last());assert.equal(s.game.star,87);
   await click(groups.first());await click('.skyLocate');
   assert.equal(await $('.skyPick.current').getAttribute('data-star'),'87');
   await click('#elementsAll');assert.equal(posts.at(-1),'box\n15\n6\n1');
   assert.match(await $('#tcount').innerText(),/88 \/ 88/);
   for(let i=5;i>=0;i--){await click(groups.nth(i));await click('.groupLink')}
   assert.deepEqual(s.game.skyMasks,[0,0,0]);assert.equal(await $('.skyPick.sel').count(),0);
   await click('#elementsAll')
  }else if(n){
   await click($('#tank .pet').nth(2));assert.equal(s.game.mask,7);
   if(n===1){
    const names=await $('#tank .pet b').allTextContents();
    assert.deepEqual(names, ['金柳单发','牡丹三连','星环齐射','爱心','流星雨','彩蝶','火树银花','多级礼花','锦冠压轴','十字裂星','彩虹花球','螺旋星河','幻影双环','金色瀑布','萤火星瀑']);
    assert.deepEqual(await effects.allTextContents(),names);
    for(let k=6;k<15;k++)await click($('#tank .pet').nth(k));
    assert.equal(s.game.mask,0x7fc7);assert.equal(s.game.fxMask,0x4001)
   }
  }else assert.match(await $('#tank').innerText(),/斑斑/);
  await click('#tab-layout');
  assert.deepEqual(await $('#layout h2').allTextContents(),['背景','画风','元素']);
  assert.equal(await $('#layout #friends,#layout #festBox').count(),0);
  const total=[24,15,6,18,6,88,12,8,6][n];
  await click('#elementsNone');
  assert.equal(s.game.mask,0);
  assert.equal(await $('#tank input:checked').count(),0);
  assert.equal(await $('#elementsNone').isDisabled(),true);
  if(n===5)assert.deepEqual(s.game.skyMasks,[0,0,0]);
  await click('#elementsAll');
  assert.equal(await $('#elementsAll').isDisabled(),true);
  if(n===5)assert.deepEqual(s.game.skyMasks,[0xffffffff,0xffffffff,0xffffff]);
  else{
   assert.equal(s.game.mask,(1<<total)-1);
   assert.equal(await $('#tank input:checked').count(),total)
  }
  if(n===5)assert.equal(await $('#themes button').count(),1);
  else if(n){
   if(n===8){
    assert.deepEqual(await $('#faithGroups button').allTextContents(),['红色纪念','佛教','基督教','素色']);
    await click($('#faithGroups button').nth(1));assert.equal(await $('#themes button:visible').count(),4);
    await click($('#faithGroups button').last())
   }
   await click($('#themes button').last());assert.equal(s.game.bg,[0,5,5,8,5,0,5,6,12][n]);
   await click($('#styles button').nth(2));assert.equal(s.game.style,2)
  }
  await click('#tab-interact');
  assert.ok(await $('#festBox').isVisible());assert.equal(s.game.fxMask,0x4001);assert.equal(await selectedFx.count(),2);
  await click($('#fests button').nth(n%6));assert.equal(s.game.fest,n%6);
  await click($('#props button').first());await p.waitForFunction(()=>box.direct()&&stream.ready);
  const {x,y,width}=await $('#frame').boundingBox(),z=width/240;
  await p.mouse.move(x+120*z,y+171*z);await p.mouse.down();await p.mouse.move(x+50*z,y+80*z,{steps:5});await p.mouse.up();
  await p.waitForFunction(()=>S.game.props[0][1]===72);
  await click('#clearProps');assert.equal(s.game.props.length,0);
  if(!n){
   await click($('#propKinds button').nth(5));await click('#clearFx');await emptyFx();
   await click($('#propKinds button').first());await aquarium()
  }
  assert.equal(await p.evaluate(()=>box.direct()),!!n);
  await click('#tab-interact');assert.equal(await $('.actions button').count(),8);
  for(let k=0;k<8;k++){
   await click($('.actions button').nth(k));
   if(n)assert.equal(posts.at(-1),'box\n6\n'+k+'\n0');
   assert.equal(await $('.actions button[aria-current=true]').count(),1);
   assert.equal(await $('.actions button').nth(k).getAttribute('aria-current'),'true')
  }
  // 模拟设备自动播放，确认倒计时在当前按钮上持续缩短，结束后移除。
  Object.assign(s.game,{show:3,duration:2500,remain:1200,pulse:s.game.pulse+1});
  await p.evaluate(()=>refresh());
  const start=await $('.actions button').nth(3).evaluate(b=>+b.style.getPropertyValue('--left'));
  assert.ok(start>0&&start<=.48,'自动事件应从剩余时长开始，实测进度 '+start);
  await p.waitForFunction(x=>{
   const next=+document.querySelectorAll('.actions button')[3].style.getPropertyValue('--left');
   return next>0&&next<x
  },start);
  s.game.remain=0;await p.evaluate(()=>refresh());assert.equal(await $('.actions button[aria-current=true]').count(),0);
  const before=[s.notes.mask,s.sound?.mask,shared.props.length];
  assert.ok(await $('#noteLink').isVisible());
  // 自定义玩法可复用原生渲染器，引用应保存到安装槽而非渲染器编号。
  if(n===4){Object.assign(s.game,{bundle:13,localAudio:'风声',localProp:'小木屋'});s.bundles.items[n].slot=13;await p.evaluate(()=>refresh())}
  await click('#noteLink');assert.equal(s.game.refs[0],s.notes.effective);
  await click('#noteLink');assert.equal(s.game.refs[0],0);
  if(n===4&&speaker){await importRef('sound',34);assert.equal(s.game.refs[3],1)}
  if(n===4){await click('#localProp input');assert.equal(s.game.refs[4],1)}
  assert.deepEqual([s.notes.mask,s.sound?.mask,shared.props.length],before);
  if(n===4){s.game.bundle=n;s.bundles.items[n].slot=n;await p.evaluate(()=>refresh())}
  if(n===5){await click('#tab-layout');assert.equal(await $('.skyPick.current').count(),0)}
  await click('#tab-interact');assert.ok((await $('#noteGroups').textContent()).includes(names[n+6]));
  assert.deepEqual(await checked(),[2,n+6,16]);assert.equal(s.notes.mask,66052);
  assert.equal((await checked()).length,3);
  assert.match(await $('#noteLine').innerText(),new RegExp(names[n+6]+'测试'));
  assert.equal(await $('#noteAuto').getAttribute('aria-checked'),'false');
  await click('#tab-global');
  console.log(n,'OK')
 }
 assert.ok(delta>0);await mode(5);
 await click('#tab-interact');
 // 单选通用类型不影响跟随。主动关闭跟随后，原先的手选玩法仍在。
 await importRef('note',3);assert.deepEqual(await checked(),[2,3,11,16]);assert.equal(s.notes.follow,1);
 await click('#noteFollow');assert.deepEqual(await checked(),[2,3,9,16]);
 for(const id of await checked())await unlink('noteGroups',id);
 assert.deepEqual(await checked(),[]);assert.equal(s.notes.follow,0);assert.equal(s.notes.mask,0);
 for(const id of ['notePlay','noteNext','notePrev'])assert.ok(await $('#'+id).isDisabled());
 await click('#noteFollow');assert.deepEqual(await checked(),[11]);
 await unlink('noteGroups',11);assert.deepEqual(await checked(),[]);assert.equal(s.notes.follow,0);
 await click('#noteFollow');await importRef('note',9);assert.deepEqual(await checked(),[9,11]);
 assert.equal(s.notes.follow,0);await click('#noteFollow');
 await click('#noteGroups [data-asset="11"] .refAction');assert.ok(await $('#noteList').isVisible());
 assert.ok(await $('#noteSecondary').isHidden());assert.ok(await $('#noteList [data-preview]').count());await click('#noteClose');
 await click('#tab-components');await click($('#noteInventory .inventoryItem').nth(11));
 assert.equal(await $('#noteList [data-preview]').count(),0);
 await click('#noteSecondary');assert.equal(await $('#noteRemove').isVisible(),false);await click('#noteClose');
 for(const width of [320,375,390,430,760,1440]){
  await p.setViewportSize({width,height:859});
  await click('#help');
  assert.match(await $('#slotLeft').innerText(),/22\.0% 已用 · 余 6\.20 MiB/);
  assert.match(await $('#sramLeft').innerText(),/98.0 KiB · 最低 24.0 KiB/);
  assert.match(await $('#psramLeft').innerText(),/7.00 MiB · 最低 6.50 MiB/);
  assert.ok(await $('#helpBox').evaluate(el=>el.scrollWidth<=el.clientWidth+1));
  await click('#closeHelp');
  for(const key of ['layout','interact','components','global','settings']){
   await click('#tab-'+key);
   if(key==='interact'){
    for(const state of ['展开','收起']){
     await $('#interact .refAdd [aria-controls]').evaluateAll(a=>a.forEach(b=>b.click()));
     assert.ok(await p.evaluate(()=>$('pane').scrollWidth<=$('pane').clientWidth+2),state+' '+width)
    }
   }
   const ok=await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1&&$('pane').scrollWidth<=$('pane').clientWidth+2);
   if(!ok)errors.push([key,width])
  }
 }
 await click('#tab-global');await click('#screenBox .panelFold');
 s.resources.slot=2031616;
 await p.reload();await p.waitForFunction(()=>online&&stream?.ready);
 assert.equal(await $('#slotLeft').textContent(),'89.9% 已用 · 余 199.8 KiB');
 assert.equal(await $('#play b').innerText(),'赛博星海');
 await click('#tab-global');assert.ok(await $('#bright').isHidden());
 assert.ok(await $('#auto').isVisible());
 await click('#screenBox .panelFold');assert.ok(await $('#bright').isVisible());
 await click('#tab-interact');await p.waitForFunction(()=>!!library);
 await emptyFx();
 assert.equal(await $('#noteFollow').getAttribute('aria-checked'),'true');
 assert.deepEqual(await checked(),[11]);
 await click('#tab-settings');assert.match(await $('#alias').innerText(),/^http:\/\/lagoon.*\.local\//);
 s.game=modes[0];s.game.ready=false;s.bundles.ready=0;
 await p.reload();await p.waitForFunction(()=>online&&stream?.ready);
 assert.ok(await $('#play').isDisabled());assert.match(await $('#issues').innerText(),/美术包/);
 await click('#tab-interact');assert.equal(await $('#decor').isVisible(),false);
 await click('#tab-global');assert.equal(await $('#tour').isVisible(),false);
 console.log('delta',delta,'errors',errors);assert.deepEqual(errors,[])
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
