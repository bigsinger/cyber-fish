// node engine/tests/web_scene.cjs <S3 构建目录> [--live]。所有请求由 Playwright 拦截，不访问设备。
const assert=require('node:assert/strict'),{readFileSync}=require('node:fs');
const {resolve}=require('node:path'),{execFileSync}=require('node:child_process'),{chromium}=require('playwright-core');
const work=resolve(process.argv[2]),web=resolve(work,'web'),html=readFileSync(resolve(web,'index.html'),'utf8');
const art=readFileSync(resolve(work,'art/themes.bin')),pixels=i=>art.subarray(i*115200,(i+1)*115200);
const items=[{slot:2,mode:2,name:'赛博农场',id:'cyber.farm'},{slot:10,mode:9,name:'海底探险',id:'test.sea',custom:63},
 {slot:14,mode:9,name:'<b>探险</b>',id:'test.labels'}].map(d=>({...d,version:'1.0.0',bytes:3000}));
const game=(slot,mode=9)=>({mode,bundle:slot,ready:1,bg:0,style:0,extra:1,mask:1,refs:[0,0,0,0,0],props:[],fxMask:0,fest:0,ripe:1,harvest:0});
const scene={bg:['珊瑚礁','深海','浅滩','沉船','海底森林','海山'],style:['原色','夜光','暖色'],
 elements:'海星 水母 章鱼 海胆 海葵 珊瑚 旗鱼 虾群 贝壳 海鳗 海龟 海马 海藻 鲸鱼 螃蟹 海豚'.split(' '),
 actions:'潜水 上浮 探索 投食 点亮 寻宝 呼唤 返航'.split(' '),labels:['体力','氧气','宝藏'],values:[128,255,0],fault:0};
const next={bg:['午夜海岸'],style:['蓝调'],elements:['灯塔'],actions:scene.actions.map(s=>'新'+s),
 labels:['能量','照明','里程'],values:[200,100,1],fault:0};
const old={...game(10),scene},updated={...game(10),scene:next},inert='<i>海星</i>';
const games={2:game(2,2),10:old,14:{...game(14),scene:{...next,bg:[inert],style:[inert],elements:[inert],actions:Array(8).fill(inert),labels:Array(3).fill(inert)}}};
const c={viewApi:1,playAbi:1,scope:2,ready:1,revision:1,free:1984000,total:3000000,undo:-1,reserved:0,items};
const s={game:old,bundles:c,scene:0,style:0,locked:0,live:1,dynamic:1,automatic:0,saved:1,assets:1,
 angle:0,brightness:70,nearby:[],tank:[],quiet:{enabled:0,synced:1,periods:Array(6).fill(null)},
 notes:{enabled:1,mask:1,effective:1,follow:0,rev:1,playing:-1,folder:0,next:0,wait:30,minutes:1,count:1}};
const names=Array.from({length:17},(_,i)=>'分类'+i),lists=names.map(n=>[n]);
const sound=html.includes('id="soundBox"');
if(sound)s.sound={names:['泡泡'],free:3000000,total:3000000,enabled:1,volume:30,minutes:5,mask:1,playing:-1,wait:0};
// 使用标准打包器制作更新包，检查网页上传字节原样保留，不运行包内脚本。
const live=process.argv.includes('--live'),wasm=live&&readFileSync(resolve(web,'world.wasm'));
function fixture(d,lua){
 const data=execFileSync(process.env.PYTHON||'python',['-B','-X','utf8','-c',[
  'from scene_pack import build,Image,sys',
  'from io import BytesIO',
  'from zipfile import ZipFile',
  'import json,base64',
  'd,lua=json.load(sys.stdin)',
  'scene=dict(backgrounds=d["bg"],styles=d["style"],elements=d["elements"],actions=d["actions"],labels=d["labels"],sprites=[dict(sx=0,sy=0,x=12,y=12,w=6,h=6),dict(sx=0,sy=0,x=120,y=80,w=6,h=6,motion=1,dx=50)])',
  'meta=dict(renderer="scene",api=3,width=240,height=240,id="test.sea",name="海底探险",version="1.0.1" if lua else "1.0.0",elements=1,durations=",".join(["1200"]*8))',
  'z=build(meta,scene,[Image.new("RGB",(240,240))]*len(d["bg"]),Image.new("RGBA",(512,512),"blue" if lua else "lime"),b"function on() end" if lua else None)',
  'f=ZipFile(BytesIO(z))',
  'assert ("main.lua" in f.namelist())==lua',
  'print(json.dumps([base64.b64encode(a).decode() for a in (z,f.read("scene.bin"),f.read("atlas.rgbz"))]))'
 ].join('\n')],{cwd:resolve(__dirname,'../tools'),input:JSON.stringify([d,lua])});
 const [zip,program,encoded]=JSON.parse(data).map(v=>Buffer.from(v,'base64'));
 return {zip,program,atlas:require('node:zlib').inflateSync(encoded)}
}
const scripted=fixture(next,true),plain=live&&fixture(scene,false),zip=scripted.zip;
const assetsRead=[];
let badFrame=false,frames=0;
function worldPacket(){
 const g=s.game,b=Buffer.alloc(96),ms=++frames*95,op=g.remain?g.show:-1;
 const p=new Int32Array(b.buffer,b.byteOffset,20);
 p.set([9,g.bg,g.style,g.extra,g.mask,ms,op,0,120,120,100,0,0,0,0,g.bg,
  0x31564c53,c.revision+(badFrame?1:0),g.bundle,ms]);
 if(op>=0)b.writeUInt16LE(1200,82);
 return b
}
const posts=[],errors=[],requests=[];
const voice={official:true,paired:false,pairing:false,code:'',enabled:false,wake:false,control:false,say:false,barge:true,interruptions:0,idle:60,theme:'',url:'',hasToken:false,
 powerOff:false,wakeAvailable:true,state:'off',level:0,peak:0,error:'',online:true,wakes:0,follow:6,remaining:0,turns:0,recognized:0,switched:0};
const voiceDefaults='# 默认\n主题/赛博鱼缸 = 水族箱|渔缸\n互动/赛博鱼缸/1 = 喂食|投喂\n音量/0 = 关声音|静音';
let voiceReads=0,voiceCustom='',failFirstRead=true;
const voicePosts=[];
async function talk(route,req){
 if(req.method()==='GET')voiceReads++;
 else{
  assert.equal(req.headers()['x-lagoon'],'1');
  const op=req.postData();voicePosts.push(op);
  if(op==='rules'||op==='rules-default'){
   if(failFirstRead){failFirstRead=false;return route.fulfill({json:{error:'读取失败'}})}
   const custom=op==='rules'&&!!voiceCustom;
   return route.fulfill({json:{custom,rules:custom?voiceCustom:voiceDefaults}})
  }
  if(op.startsWith('rules-save\n')){
   const text=op.slice('rules-save\n'.length);
   assert.ok(Buffer.byteLength(text)<=12288);
   if(text.includes('错误行'))return route.fulfill({json:{ok:false,line:2,error:'未识别的动作'}});
   voiceCustom=text;
   return route.fulfill({json:{ok:true}})
  }
  if(op.startsWith('rules-test\n')){
   const query=op.slice('rules-test\n'.length);
   return route.fulfill({json:{result:(voiceCustom||voiceDefaults).includes(query)?'匹配到赛博鱼缸':'未匹配'}})
  }
  if(op==='power-on'){assert.ok(voice.powerOff);voice.powerOff=false}
  else if(op==='pair')voice.code='014521';
  else if(op==='sample'||op==='read'){
   if(op==='read')assert.ok(!voice.official&&voice.say);
   voice.state='speaking'
  }
  else if(op==='test')Object.assign(voice,{state:'test',level:43,peak:72});
  else if(op==='start'){
   voice.state='listening';
   // 即使用户很快松手，也要在开始请求确认后补发停止。
   await new Promise(r=>setTimeout(r,140))
  }else if(op==='stop')voice.state='speaking';
  else if(op==='abort')Object.assign(voice,{state:voice.enabled?'idle':'off',remaining:0});
  else{
   const {token,clearToken,...data}=JSON.parse(op);
   Object.assign(voice,data,{state:data.enabled?'idle':'off',hasToken:!!token||voice.hasToken&&!clearToken})
  }
 }
 return route.fulfill({json:voice})
}
function change(pack){
 c.revision++;c.undo=10;c.reserved=items[1].bytes;
 Object.assign(items[1],{version:pack===old?'1.0.0':'1.0.1',custom:pack===old?63:1,bytes:pack===old?3000:zip.length});
 s.game=games[10]=pack
}
function post(body){
 posts.push(body);
 const args=body.split('\n'),g=s.game;
 if(args[0][0]==='@')assert.equal(args.shift(),'@'+g.bundle+':'+c.revision);
 const [op,a,b,k]=args,[code,i,v]=[a,b,k].map(Number);
 if(op==='settime'){
  assert.ok(Math.abs(code-Date.now()/1000)<30);assert.ok(i>=0&&i<=1560);
  s.synced=1
 }else if(op==='bundle'){
  assert.equal(v,c.revision);
  if(code===2){assert.equal(i,10);change(old)}
  else{assert.equal(code,0);s.game=games[i];s.dynamic=+(s.game.mode===9)}
 }else if(op==='sound'){assert.equal(code,8);g.linked=i;s.sound.linked=i
 }else if(op==='refs'){
  assert.equal(code,g.bundle);g.refs[i]=v
 }else{
  assert.equal(op,'box');assert.ok(body.startsWith('@'+g.bundle+':'+c.revision+'\n'));
  if(code===6){g.show=i;g.duration=g.remain=1800;g.pulse=(g.pulse||0)+1}
  else if(code!==7){assert.ok(code>=1&&code<=4);g[['','bg','style','mask','extra'][code]]=i}
 }
}
(async()=>{
 const browser=await chromium.launch({executablePath:process.env.CHROME_PATH,args:['--disable-background-networking','--no-proxy-server']});
 try{
  const page=await browser.newPage({viewport:{width:1190,height:825},offline:true});
  page.setDefaultTimeout(7000);
  page.on('pageerror',e=>errors.push(e.message));
  page.on('console',m=>{if(['warning','error'].includes(m.type()))errors.push(m.text())});
  page.on('dialog',d=>d.accept());
  let seq=0,delta=0,shots=0,lastImage;
  await page.route('**/*',route=>{
   const req=route.request(),u=new URL(req.url()),path=u.pathname;
   const binary=(body,contentType='application/octet-stream')=>route.fulfill({body,contentType});
   assert.equal(u.origin,'http://box.invalid');
   if(path==='/')return binary(html,'text/html; charset=utf-8');
   if(path==='/notes')return route.fulfill({json:{rev:1,names,lists,defaults:lists}});
   if(path==='/plugins')return route.fulfill({json:{abi:1,free:4096,items:[
    {id:'voice',name:'智能语音',version:'4.0.0',bytes:1024,capacity:5120,installed:true,running:true,auto:true}]}});
   if(path==='/voice')return talk(route,req);
   if(live&&path==='/world.wasm')return binary(wasm,'application/wasm');
   if(live&&path==='/world'&&!u.search)return binary(worldPacket());
   if(path==='/control')post(req.postData());
   if(path==='/bundle'&&u.searchParams.get('live')==='view')return binary(require('./web_views.cjs')(u,s));
   if(path==='/bundle'){
    if(req.method()==='GET'){
     const i=+u.searchParams.get('bg'),slot=+u.searchParams.get('slot');
     if(live&&u.searchParams.has('rev')){
      const part=u.searchParams.get('live');
      assert.equal(+u.searchParams.get('rev'),c.revision);
      assert.equal(slot,s.game.bundle);
      assetsRead.push([c.revision,slot,part||'bg='+i]);
      if(part){
       assert.ok(['program','atlas'].includes(part));
       return binary((s.game===old?plain:scripted)[part])
      }
     }else assert.equal(slot,10);
     return binary(pixels(s.game===updated?9:i))
    }
    const bytes=req.postDataBuffer();assert.equal(bytes.readUInt32LE(0),10);assert.equal(bytes.readUInt32LE(4),c.revision);
    assert.deepEqual(bytes.subarray(8),zip);change(updated)
   }
   if(['/state','/control','/bundle'].includes(path))return route.fulfill({json:s});
   if(path==='/screen'){
    const image=pixels(s.game.bg);
    if(!u.search){shots++;return binary(image)}
    assert.equal(u.searchParams.get('p'),'2');
    const base=lastImage===s.game.bg?+u.searchParams.get('delta'):0,b=Buffer.alloc(base?14:115208);
    lastImage=s.game.bg;
    b.writeUInt32LE(++seq,0);b.writeUInt32LE(base,4);
    if(!base)image.copy(b,8);
    else{delta++;b.writeUInt16LE(1,10);b.writeUInt16LE(seq&65535,12)}
    return binary(b)
   }
   if(/^\/[\w/-]+\.webp$/.test(path))return binary(readFileSync(resolve(web,path.slice(1))),'image/webp');
   requests.push(path);return route.abort()
  });
  const $=q=>page.locator(q),click=async q=>{await $(q).click();await page.waitForFunction(()=>!busy&&online)};
  const go=async n=>{await click('#play');await click('#modes button[data-slot="'+n+'"]');await page.waitForFunction(n=>S.game.bundle===n&&(typeof nativeViews==='undefined'||nativeViews.ready(S.game.mode)),n)};
  // 状态已下发时，当前修订的原生预览仍可能在加载。等控件就绪再检查文案。
  const refresh=async()=>{
   await page.evaluate(()=>refresh());
   await page.waitForFunction(rev=>S.bundles.revision===rev&&(typeof nativeViews==='undefined'||nativeViews.ready(S.game.mode)),c.revision)
  };
  const shot=async name=>{
   assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1&&$('pane').scrollWidth<=$('pane').clientWidth+2));
   if(name.startsWith('layout'))await page.waitForFunction(()=>[...document.querySelectorAll('#themes i')].every(i=>i.style.backgroundImage.includes('image/png')));
   if(process.env.WEB_SCENE_QA)await page.screenshot({path:resolve(process.env.WEB_SCENE_QA,name+'.png')})
  };
  await page.goto('http://box.invalid/');
  await page.waitForFunction(()=>online&&library&&stream?.ready&&stream.baseId>1&&document.querySelector('#themes i')?.style.backgroundImage.includes('image/png'));
  assert.equal(page.url(),'http://box.invalid/');assert.equal(await page.title(),'赛博盒子 · 海底探险');
  assert.equal(await $('#modes button').count(),3);assert.ok(delta>0);
  assert.deepEqual(await $('#themes button').allTextContents(),scene.bg);
  assert.deepEqual(await $('#styles button').allTextContents(),scene.style);
  assert.deepEqual(await $('#tank b').allTextContents(),scene.elements);
  await shot('layout');
  const ready=async()=>{
   if(!live)return;
   // 旧包不含 Lua，左上角标记为绿色。切槽或更新后图集变蓝，回滚后再恢复绿色。
   await page.waitForFunction(color=>stream?.ready&&stream.world?.p[0]===9&&stream.world.p[17]===S.bundles.revision&&
    stream.world.p[18]===S.game.bundle&&assets.world.rgb[12*240+12]===color,s.game===old?0x07e0:0x001f);
  };
  const fallback=()=>page.waitForFunction(()=>stream?.ready&&!stream.world&&stream.baseId>0);
  if(live){
   assert.equal(frames,0,'旧版设备没有 sceneLive 时只请求实屏');
   s.dynamic=0;c.sceneLive=1;await refresh();await fallback();assert.equal(frames,0);
   s.dynamic=1;await refresh();await ready();
   old.localActive=1;await refresh();await fallback();old.localActive=0;await refresh();await ready();
   badFrame=true;await fallback();badFrame=false;await ready();
   assert.deepEqual(assetsRead,[[1,10,'program'],[1,10,'atlas'],[1,10,'bg=0']]);
  }
  await click('#themes button:last-child');await click('#styles button:last-child');
  assert.equal(await $('#caption').textContent(),'海山 · 暖色');
  await click('#elementsNone');await click('#tank .elementCard:last-child input');assert.equal(old.mask,32768);
  await click('#elementsAll');assert.equal(old.mask,65535);
  await click('#tab-interact');assert.deepEqual(await $('.actions button').allTextContents(),scene.actions);
  assert.ok(await $('#noteFollowRow').isHidden());assert.equal(await $('#noteGroups .refEntry').count(),1);
  assert.deepEqual(await $('#sceneMeters meter').evaluateAll(a=>a.map(b=>[b.max,b.value])),[[255,128],[255,255],[255,0]]);
  await shot('interact');
  // 同一包版本的 SCX1 能力固定。这里只在纯控件测试中模拟尚未校时的状态。
  if(!live){
   scene.features=1;scene.values=[255,255,255];await refresh();
   assert.deepEqual(await $('#sceneMeters b').allTextContents(),['--','--','--']);
   assert.equal(await $('#sceneMeters meter:visible').count(),0);
   await page.waitForFunction(()=>S.synced&&!busy);
   scene.features=0;scene.values=[128,255,0];await refresh();
   assert.equal(await $('#sceneMeters meter:visible').count(),3);
  }
  const meter=await $('#sceneMeters meter').first().elementHandle();
  scene.values[0]=99;await refresh();assert.equal(await meter.evaluate(el=>el.isConnected&&el.value),99);
  await click('#air');assert.equal(old.extra,0);
  await click('.actions button:last-child');assert.equal(posts.at(-1),'@10:'+c.revision+'\nbox\n6\n7\n0');assert.match(await $('#care').textContent(),/返航/);
  await click('#frame');assert.match(posts.at(-1),/^@10:\d+\nbox\n7\n(119|120)\n(119|120)$/);
  await ready();
  const download=page.waitForEvent('download');await click('#capture');assert.match((await download).suggestedFilename(),/\.png$/);assert.equal(shots,1);
  await click('#noteLink');
  if(sound){await click('#soundLink');assert.equal(old.linked,1)}
  assert.deepEqual(old.refs,[1,0,0,0,0]);
  await go(14);await ready();
  for(const selector of ['#play b','#themes button','#styles button','#tank b','.actions button','#sceneMeters span']){
   assert.equal(await $(selector).first().textContent(),selector==='#play b'?items[2].name:inert);
   assert.equal(await $(selector+' > i:not([aria-hidden]),'+selector+' > b').count(),0)
  }
  assert.equal(await $('#noteLink').getAttribute('aria-checked'),'false');
  await go(2);assert.ok(await $('#sceneMeters').isHidden());assert.equal(await $('#noteGroups .refEntry').count(),1);
  assert.ok(!await $('#noteFollowRow').evaluate(el=>el.hidden));assert.equal(await $('.actions svg').count(),8);
  // 原生包可单独更新文案。原图标、操作编号与 2.0 模板均保留。
  const original=await $('.actions button').allTextContents();
  games[2].policy={actions:Array(8).fill(inert),hint:inert,extra:inert};
  c.revision++;await refresh();
  assert.deepEqual(await $('.actions button').allTextContents(),games[2].policy.actions);
  assert.equal(await $('#gameHint').textContent(),inert);assert.equal(await $('#air').getAttribute('aria-label'),inert);
  assert.equal(await $('#gameHint i,.actions button i,.separate h3 i').count(),0);
  assert.equal(await $('.actions svg').count(),8);
  games[2].policy={actions:next.actions,hint:'点击试播',extra:'新开关'};c.revision++;await refresh();
  await click('#cast');assert.equal(posts.at(-1),'@2:'+c.revision+'\nbox\n6\n1\n0');assert.match(await $('#care').textContent(),/新上浮/);
  delete games[2].policy;games[2].remain=0;c.revision++;await refresh();
  assert.deepEqual(await $('.actions button').allTextContents(),original);assert.equal(await $('#air').getAttribute('aria-label'),'自动浇水');
  await go(10);assert.equal(await $('#noteLink').getAttribute('aria-checked'),'true');
  await ready();old.remain=0;scene.fault=1;s.dynamic=0;await refresh();
  assert.match(await $('#sceneWarning').textContent(),/已暂停/);assert.ok(await $('#feed').isEnabled());
  await click('#feed');assert.equal(old.show,0);
  scene.fault=2;await refresh();assert.equal(await $('.actions button:disabled').count(),8);
  const count=posts.length;await click('#frame');assert.equal(posts.length,count);
  delete old.scene;await refresh();assert.equal(await $('#caption').textContent(),'场景加载失败');
  old.scene=scene;scene.fault=0;old.remain=0;s.dynamic=1;await refresh();await ready();
  await click('#tab-global');await click('#bundleBox summary.packHead');
  assert.match(await $('#packHelp').textContent(),/3\.2 模块包.*3\.0 场景包/);
  await click('[data-id="test.sea"] summary');
  const chooser=page.waitForEvent('filechooser');await click('[data-id="test.sea"] .packActions button:nth-child(2)');
  await (await chooser).setFiles({name:'海底探险.zip',mimeType:'application/zip',buffer:zip});
  await page.waitForFunction(()=>!busy&&S.bundles.undo===10);await ready();
  assert.deepEqual(await $('#themes button').allTextContents(),next.bg);assert.deepEqual(await $('#sceneMeters span').allTextContents(),next.labels);
  assert.deepEqual(await $('.actions button').allTextContents(),next.actions);
  await click('.packUndo button:first-of-type');await ready();assert.deepEqual(await $('#tank b').allTextContents(),scene.elements);
  assert.deepEqual(await $('.actions button').allTextContents(),scene.actions);
  for(const width of [320,390]){
   await page.setViewportSize({width,height:800});await click('#tab-layout');await shot('layout'+width);
   await click('#tab-interact');await shot('interact'+width)
  }
  assert.equal(voiceReads,0);
  if(await $('#voiceBox').count()){
   await click('#tab-plugins');await click('#voiceBox .panelFold');
   const ready=()=>page.waitForFunction(()=>!document.querySelector('#voiceTest').disabled);
   await ready();await shot('voice390');
   assert.equal(await $('#voiceBarge').getAttribute('aria-checked'),'true');
   assert.equal(await $('#voiceBarge').getAttribute('aria-label'),'唤醒词打断');
   assert.match(await $('#voiceBargeHint').textContent(),/你好小智.*请说话/);
   assert.equal(await $('#voiceBox input[type=range]').count(),0);
   assert.match(await $('#voiceVolumeHint').textContent(),/全局.*扬声器音量.*0%.*100%/);
   await click('#voiceBarge');
   assert.equal(await $('#voiceFollow').inputValue(),'6');
   assert.deepEqual(await $('#voiceFollow option').evaluateAll(a=>a.map(e=>+e.value)),[0,3,6,10,15]);
   assert.equal(await $('#voiceTheme option').count(),c.items.length+1);
   assert.equal(await $('#voiceTheme b').count(),0);
   await click('#voiceTest');await page.waitForFunction(()=>document.querySelector('#voiceMeter').value===43);
   await click('#voiceAbort');await ready();
   await $('#voiceTheme').selectOption('test.sea');await $('#voiceIdle').fill('42');await $('#voiceFollow').selectOption('10');
   await click('#voiceSave');await ready();
   assert.equal(voice.theme,'test.sea');assert.equal(voice.idle,42);assert.equal(voice.enabled,false);
   assert.equal(voice.follow,10);assert.equal(voice.barge,false);
   assert.equal(await $('#voiceBarge').getAttribute('aria-checked'),'false');
   await click('#voiceBarge');
   await click('#voiceEnabled');await click('#voiceWake');await click('#voiceControl');
   await click('#voiceSave');await ready();await click('#voicePair');await ready();
   assert.equal(voice.official,true);assert.ok(await $('#voiceUrl').isHidden());
   assert.ok(await $('#voiceSay').isHidden()&&await $('#voiceRead').isHidden());
   assert.ok(await $('#voiceRead').isDisabled());
   assert.equal(JSON.parse(voicePosts.at(-2)).say,false);assert.equal(voice.barge,true);
   assert.ok(await $('#voiceSample').isEnabled());assert.ok(await $('#voiceTalk').isEnabled());
   assert.equal(await $('#voiceControl').getAttribute('aria-label'),'语音控制');
   assert.match(await $('#voiceControlHint').textContent(),/鱼缸.*音量.*亮度.*喂食.*立即软关机.*BOOT/);
   assert.ok(!voicePosts.includes('rules'));
   const fold='#voiceRules summary',editor=$('#voiceRuleText'),apply=$('#voiceRuleSave'),kind=$('#voiceRuleKind');
   const preview=async text=>{
    await $('#voiceRuleQuery').fill(text);await click('#voiceRuleTest');await ready();
    assert.equal(voicePosts.at(-1),'rules-test\n'+text);
    return $('#voiceRuleResult').textContent()
   };
   await click(fold);await $('#voiceRuleRetry').waitFor();
   assert.ok(await editor.isDisabled());await click('#voiceRuleRetry');await ready();
   assert.equal(await editor.inputValue(),voiceDefaults);assert.ok(await apply.isDisabled());
   await page.setViewportSize({width:320,height:800});await shot('voiceRules320');
   await page.setViewportSize({width:390,height:800});
   await editor.fill('#'+ '鱼'.repeat(4096));assert.ok(await apply.isDisabled());
   assert.match(await $('#voiceRuleSize').textContent(),/12289.*12288/);
   await editor.fill('# 草稿\n错误行');await click('#voiceRuleSave');await ready();
   assert.match(await $('#voiceRuleNotice').textContent(),/第 2 行.*未识别的动作/);
   assert.equal(voiceCustom,'');assert.equal(await kind.textContent(),'待保存');
   const draft=voiceDefaults+'|静一静\n主题/赛博鱼缸 = 海洋馆';
   await editor.fill(draft);await click(fold);await click(fold);
   assert.equal(await editor.inputValue(),draft);
   await $('#voiceRuleQuery').fill('鱼'.repeat(64));
   assert.ok(await $('#voiceRuleTest').isDisabled());assert.match(await $('#voiceRuleResult').textContent(),/191/);
   assert.equal(await preview('海洋馆'),'未匹配');assert.equal(voiceCustom,'');
   await click('#voiceRuleSave');await ready();assert.equal(voiceCustom,draft);
   assert.equal(await kind.textContent(),'自定义');
   assert.equal(await preview('海洋馆'),'匹配到赛博鱼缸');
   const [download]=await Promise.all([page.waitForEvent('download'),click('#voiceRuleExport')]);
   assert.equal(download.suggestedFilename(),'voice-commands.txt');
   const stream=await download.createReadStream(),chunks=[];
   for await(const part of stream)chunks.push(part);
   assert.equal(Buffer.concat(chunks).toString('utf8'),draft);
   const upload=buffer=>$('#voiceRuleFile').setInputFiles({name:'voice-commands.txt',mimeType:'text/plain',buffer});
   await upload(Buffer.alloc(12289));assert.match(await $('#voiceRuleNotice').textContent(),/文件过大/);
   await upload(Buffer.from([255,254]));
   await page.waitForFunction(()=>document.querySelector('#voiceRuleNotice').textContent.includes('无法导入'));
   assert.equal(await editor.inputValue(),draft);
   const imported='# 中文\n音量/0 = 静音';
   await upload(Buffer.from('\ufeff'+imported.replace('\n','\r\n')));
   await page.waitForFunction(text=>document.querySelector('#voiceRuleText').value===text,imported);
   assert.equal(voiceCustom,draft);await click('#voiceRuleSave');await ready();assert.equal(voiceCustom,imported);
   await click('#voiceRuleReset');await ready();assert.equal(voicePosts.at(-1),'rules-default');
   assert.equal(await editor.inputValue(),voiceDefaults);assert.equal(voiceCustom,imported);
   await click('#voiceRuleSave');await ready();assert.equal(voicePosts.at(-1),'rules-save\n');
   assert.equal(voiceCustom,'');assert.equal(await kind.textContent(),'默认');
   await click(fold);
   await click('#voiceSample');await page.waitForFunction(()=>document.querySelector('#voiceState').textContent==='正在回答');
   assert.equal(voicePosts.at(-1),'sample');await click('#voiceAbort');await ready();
   assert.equal(await $('#voiceCode').textContent(),'激活码 014521');
   assert.ok(await $('#voiceTalk').isEnabled());
   await click('#voiceCustom');
   assert.ok(await $('#voiceSay').isVisible()&&await $('#voiceRead').isHidden());
   await click('#voiceSay');assert.ok(await $('#voiceRead').isVisible()&&await $('#voiceRead').isDisabled());
   await $('#voiceUrl').fill('ws://192.168.1.2:8000/v1/');await $('#voiceToken').fill('test-only');
   await click('#voiceSave');
   assert.match(await $('#voiceNotice').textContent(),/wss/);
   await $('#voiceUrl').fill('wss://voice.invalid/v1/');await $('#voiceToken').fill('test-only');
   await click('#voiceSave');await ready();
   assert.ok(voice.enabled&&voice.wake&&voice.control&&voice.say&&voice.hasToken);
   await click('#voiceRead');await page.waitForFunction(()=>document.querySelector('#voiceState').textContent==='正在回答');
   assert.equal(voicePosts.at(-1),'read');await click('#voiceAbort');await ready();
   await click('#voiceSay');await click('#voiceOfficial');
   assert.ok(await $('#voiceSay').isHidden()&&await $('#voiceRead').isHidden());
   await click('#voiceSave');await ready();
   assert.ok(voice.official&&voice.say&&voice.hasToken);
   await click('#voiceCustom');assert.equal(await $('#voiceSay').getAttribute('aria-checked'),'true');
   await click('#voiceSay');await click('#voiceSave');await ready();
   assert.equal(voice.say,false);assert.ok(voice.enabled&&voice.wake&&voice.control);
   assert.equal(await $('#voiceToken').inputValue(),'');
   assert.ok(!await page.evaluate(()=>JSON.stringify(localStorage).includes('test-only')));
   await click('#voiceTalk');
   await page.waitForFunction(()=>document.querySelector('#voiceState').textContent==='正在回答');
   assert.deepEqual(voicePosts.slice(-2),['start','stop']);
   Object.assign(voice,{state:'listening',remaining:9,turns:2,recognized:3,switched:1,interruptions:1});
   await page.waitForFunction(()=>document.querySelector('#voiceState').textContent==='请说话 · 9 秒');
   assert.match(await $('#voiceCounts').textContent(),/回答 2 次.*识别 3 次.*切换玩法 1 次.*唤醒词打断 1 次/);
   assert.ok(await $('#voiceBarge').isDisabled());assert.ok(await editor.isDisabled());
   assert.ok(await $('#voiceAbort').isEnabled());assert.ok(await $('#voiceFollow').isDisabled());
   await click('#voiceAbort');await ready();
   assert.equal(voice.remaining,0);
   await $('#voiceFollow').selectOption('0');await click('#voiceSave');await ready();
   assert.equal(voice.follow,0);assert.equal(await $('#voiceFollow').inputValue(),'0');
   await $('#voiceUrl').fill('wss://second.invalid/v1/');await click('#voiceSave');await ready();
   assert.equal(voice.hasToken,false);
   voice.powerOff=true;await $('#voicePowerOn').waitFor();
   assert.ok(await $('#voiceTalk').isDisabled()&&await $('#voiceSample').isDisabled());
   await click('#voicePowerOn');await ready();
   assert.equal(voicePosts.at(-1),'power-on');assert.ok(await $('#voicePower').isHidden()&&!voice.powerOff);
   await click('#voiceBox .panelFold');
   console.log('智能语音控制台通过 · 本地自检、独立待机、按住与松手、唤醒词打断、指令导入导出与预览、恢复开机、自定义朗读、换址清除令牌')
  }
  assert.deepEqual(requests,[]);assert.deepEqual(errors,[]);
  if(live){
   for(const part of ['program','atlas']){
    // 第 4 版读两次，第一次从农场切回，第二次从缺失场景信息的故障中恢复。
    const reads=assetsRead.filter(([, ,k])=>k===part);
    assert.deepEqual(reads.map(([rev,slot])=>[rev,slot]),[[1,10],[1,14],[4,10],[4,10],[5,10],[6,10]]);
   }
   console.log('SCN3 动作同步通过 · 无脚本、实屏回退与恢复、截图、缩略图、切换、同槽更新与回滚')
  }
  console.log('3.0 控制台通过 · 布置、八动作、状态、引用、实屏差分、截图、同名升级、回滚和手机布局')
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
