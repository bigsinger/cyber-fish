// node engine/tests/web_scene.cjs <S3 构建目录>。所有请求由 Playwright 拦截，不访问设备。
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
const c={scope:2,ready:1,revision:1,free:1984000,total:3000000,undo:-1,reserved:0,items};
const s={game:old,bundles:c,scene:0,style:0,locked:0,live:1,dynamic:1,automatic:0,saved:1,assets:1,
 angle:0,brightness:70,nearby:[],tank:[],quiet:{enabled:0,synced:1,periods:Array(6).fill(null)},
 notes:{enabled:1,mask:1,effective:1,follow:0,rev:1,playing:-1,folder:0,next:0,wait:30,minutes:1,count:1}};
const names=Array.from({length:17},(_,i)=>'分类'+i),lists=names.map(n=>[n]);
const sound=html.includes('id="soundBox"');
if(sound)s.sound={names:['泡泡'],free:3000000,total:3000000,enabled:1,volume:30,minutes:5,mask:1,playing:-1,wait:0};
// 使用标准打包器制作更新包，检查网页上传字节原样保留，不运行包内脚本。
const zip=execFileSync(process.env.PYTHON||'python',['-B','-X','utf8','-c',[
 'from scene_pack import build,Image,sys',
 'import json',
 'd=json.load(sys.stdin)',
 'scene=dict(backgrounds=d["bg"],styles=d["style"],elements=d["elements"],actions=d["actions"],labels=d["labels"],sprites=[dict(sx=0,sy=0,x=0,y=0,w=1,h=1)])',
 'meta=dict(renderer="scene",api=3,width=240,height=240,id="test.sea",name="海底探险",version="1.0.1",elements=1,durations=",".join(["1200"]*8))',
 'sys.stdout.buffer.write(build(meta,scene,[Image.new("RGB",(240,240))],Image.new("RGBA",(512,512)),b"function on() end"))'
].join('\n')],{cwd:resolve(__dirname,'../tools'),input:JSON.stringify(next)});
const posts=[],errors=[],requests=[];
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
 if(op==='bundle'){
  assert.equal(v,c.revision);
  if(code===2){assert.equal(i,10);change(old)}
  else{assert.equal(code,0);s.game=games[i];s.dynamic=+(s.game.mode===9)}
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
   if(path==='/control')post(req.postData());
   if(path==='/bundle'){
    if(req.method()==='GET'){
     const i=+u.searchParams.get('bg');assert.equal(+u.searchParams.get('slot'),10);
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
  const go=async n=>{await click('#play');await click('#modes button[data-slot="'+n+'"]');await page.waitForFunction(n=>S.game.bundle===n,n)};
  const refresh=()=>page.evaluate(()=>refresh());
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
  await click('#themes button:last-child');await click('#styles button:last-child');
  assert.equal(await $('#caption').textContent(),'海山 · 暖色');
  await click('#elementsNone');await click('#tank .elementCard:last-child input');assert.equal(old.mask,32768);
  await click('#elementsAll');assert.equal(old.mask,65535);
  await click('#tab-interact');assert.deepEqual(await $('.actions button').allTextContents(),scene.actions);
  assert.ok(await $('#noteFollowRow').isHidden());assert.equal(await $('#noteGroups .match').count(),0);
  assert.deepEqual(await $('#sceneMeters meter').evaluateAll(a=>a.map(b=>[b.max,b.value])),[[255,128],[255,255],[255,0]]);
  await shot('interact');
  const meter=await $('#sceneMeters meter').first().elementHandle();
  scene.values[0]=99;await refresh();assert.equal(await meter.evaluate(el=>el.isConnected&&el.value),99);
  await click('#air');assert.equal(old.extra,0);
  await click('.actions button:last-child');assert.equal(posts.at(-1),'@10:'+c.revision+'\nbox\n6\n7\n0');assert.match(await $('#care').textContent(),/返航/);
  await click('#frame');assert.match(posts.at(-1),/^@10:\d+\nbox\n7\n(119|120)\n(119|120)$/);
  const download=page.waitForEvent('download');await click('#capture');assert.match((await download).suggestedFilename(),/\.png$/);assert.equal(shots,1);
  await click('[aria-controls="refGroup0"]');await click('#refGroup0 input[value="0"]');
  if(sound){await click('[aria-controls="refGroup1"]');await click('#refGroup1 input[value="0"]')}
  assert.deepEqual(old.refs,[1,+sound,0,0,0]);
  await go(14);
  for(const selector of ['#play b','#themes button','#styles button','#tank b','.actions button','#sceneMeters span']){
   assert.equal(await $(selector).first().textContent(),selector==='#play b'?items[2].name:inert);
   assert.equal(await $(selector+' > i:not([aria-hidden]),'+selector+' > b').count(),0)
  }
  assert.equal(await $('.triggerChoices input:checked').count(),0);
  await go(2);assert.ok(await $('#sceneMeters').isHidden());assert.equal(await $('#noteGroups .match').count(),1);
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
  await go(10);assert.equal(await $('.triggerChoices input:checked').count(),1+Number(sound));
  old.remain=0;scene.fault=1;await refresh();
  assert.match(await $('#sceneWarning').textContent(),/已暂停/);assert.ok(await $('#feed').isEnabled());
  await click('#feed');assert.equal(old.show,0);
  scene.fault=2;await refresh();assert.equal(await $('.actions button:disabled').count(),8);
  const count=posts.length;await click('#frame');assert.equal(posts.length,count);
  delete old.scene;await refresh();assert.equal(await $('#caption').textContent(),'场景加载失败');
  old.scene=scene;scene.fault=0;old.remain=0;await refresh();
  await click('#tab-global');await click('#bundleBox summary.packHead');
  assert.match(await $('#packHelp').textContent(),/3\.0.*2\.0/);
  await click('[data-id="test.sea"] summary');
  const chooser=page.waitForEvent('filechooser');await click('[data-id="test.sea"] .packActions button:nth-child(2)');
  await (await chooser).setFiles({name:'海底探险.zip',mimeType:'application/zip',buffer:zip});
  await page.waitForFunction(()=>!busy&&S.bundles.undo===10);
  assert.deepEqual(await $('#themes button').allTextContents(),next.bg);assert.deepEqual(await $('#sceneMeters span').allTextContents(),next.labels);
  assert.deepEqual(await $('.actions button').allTextContents(),next.actions);
  await click('.packUndo button:first-of-type');assert.deepEqual(await $('#tank b').allTextContents(),scene.elements);
  assert.deepEqual(await $('.actions button').allTextContents(),scene.actions);
  for(const width of [320,390]){
   await page.setViewportSize({width,height:800});await click('#tab-layout');await shot('layout'+width);
   await click('#tab-interact');await shot('interact'+width)
  }
  assert.deepEqual(requests,[]);assert.deepEqual(errors,[]);
  console.log('3.0 控制台通过 · 布置、八动作、状态、引用、实屏差分、截图、同名升级、回滚和手机布局')
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
