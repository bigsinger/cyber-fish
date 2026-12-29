// node engine/tests/web_fish.cjs <S3 模块版构建目录>。所有网络请求由 Playwright 离线拦截。
'use strict';
const assert=require('node:assert/strict'),{readFileSync}=require('node:fs'),{resolve}=require('node:path'),{chromium}=require('playwright-core');
const work=resolve(process.argv[2]),web=resolve(work,'web'),html=readFileSync(resolve(web,'index.html'),'utf8');
const fishMenu=readFileSync(resolve(work,'viewer/fish-ui.json')),sprites=require('node:zlib').gunzipSync(readFileSync(resolve(work,'viewer/sprites.gz')));
const wasm=readFileSync(resolve(work,'viewer/viewer.wasm')),ui=JSON.parse(fishMenu).ui;
assert.equal(ui.kinds.length,24);
for(const text of [ui.kinds[23],ui.hint,ui.icons[0][1][0]])assert.ok(!html.includes(text));
const game=(slot,mode=0)=>({mode,bundle:slot,ready:1,bg:0,style:0,extra:1,mask:1,refs:[0,0,0,0,0],props:[],fxMask:0,fest:0,ripe:1,harvest:0});
const fish={slot:0,mode:0,id:'cyber.aquarium',name:'赛博鱼缸',version:'3.4.0',bytes:302222},farm={slot:2,mode:2,name:'赛博农场',id:'cyber.farm',version:'3.2.0',bytes:200000};
const c={fishApi:1,fishReady:0,viewApi:1,playAbi:1,scope:2,ready:1,revision:1,free:1984000,total:3000000,undo:-1,reserved:0,items:[]};
const s={game:game(255),bundles:c,scene:21,style:4,locked:0,live:1,dynamic:1,automatic:0,saved:1,assets:1,oxygen:80,angle:0,brightness:70,nearby:[],tank:[[1,0,0,4,100,1000,23,'']],quiet:{enabled:0,synced:1,periods:Array(6).fill(null)},
 notes:{enabled:1,mask:1,effective:1,follow:0,rev:1,playing:-1,folder:0,next:0,wait:30,minutes:1,count:1}};
const names=Array.from({length:17},(_,i)=>'分类'+i),lists=names.map(n=>[n]);
if(html.includes('id="soundBox"'))s.sound={names:['泡泡'],free:3000000,total:3000000,enabled:1,volume:30,minutes:5,mask:1,playing:-1,wait:0};
let motion=0,seq=0,corrupt=false,corruptViewer=false;
const errors=[],requests=[],posts=[];
(async()=>{
 const browser=await chromium.launch({executablePath:process.env.CHROME_PATH,args:['--disable-background-networking','--no-proxy-server']});
 const page=await browser.newPage({viewport:{width:440,height:920},offline:true});
 page.setDefaultTimeout(8000);
 page.on('pageerror',e=>errors.push(e.message));
 try{
  await page.route('**/*',route=>{;
   const req=route.request(),u=new URL(req.url()),path=u.pathname;
   const binary=(body,contentType='application/octet-stream')=>route.fulfill({body,contentType});
   assert.equal(u.origin,'http://box.invalid');
   if(path==='/')return binary(html,'text/html; charset=utf-8');
   if(path==='/notes')return route.fulfill({json:{rev:1,names,lists,defaults:lists}});
   if(path==='/control'){
     const p=req.postData();posts.push(p);
     const [op,a,b]=p.replace(/^@\d+:\d+\n/,'').split('\n');
     if(op==='bundle'){s.game=game(+b,+b===2?2:0);s.dynamic=+(!s.game.mode)}
     if(op==='style')s.style=+a;
     if(op==='scene')s.scene=+a;
   }
   if(['/state','/control'].includes(path))return route.fulfill({json:s});
   if(path==='/world.wasm')return binary(readFileSync(resolve(web,'world.wasm')),'application/wasm');
   if(path==='/world'){
    const packet=Buffer.alloc(64);
    new Int32Array(packet.buffer,packet.byteOffset,16).set([0,0,0,1,1,motion*65,-1,0,120,120,70,0,0,0,0,-4]);
    return binary(packet)
   }
   if(path==='/motion'){
    // motion::Sample v1 保留前九个位姿槽，仅放入一条游鱼。
    const f=Buffer.alloc(819);
    f.set([s.scene,s.style,1,1]);f.writeUInt32LE(++motion*65,4);f.writeInt32LE(-1,12);
    f.writeInt32LE(129,16);f.writeFloatLE(123+motion*.065,24);f[89]=80;
    f.writeUInt32LE(1,116);f.writeFloatLE(120,120);f.writeFloatLE(117,124);f.writeFloatLE(27,128);
    return binary(f)
   }
   if(path==='/screen'){
    const b=Buffer.alloc(u.search?115208:115200);
    if(u.search)b.writeUInt32LE(++seq,0);
    return binary(b)
   }
   requests.push(u.pathname+u.search);
   if(path==='/viewer'){
     const bytes=Buffer.from(wasm);if(corruptViewer)bytes[235]^=1;
     return binary(bytes,'application/wasm')
   }
   if(path==='/sprites')return binary(sprites);
   if(path==='/plate')return binary(Buffer.alloc(115200));
   if(path==='/bundle'&&u.searchParams.get('live')==='view')return binary(require('./web_views.cjs')(u,s));
   if(path==='/bundle'&&u.searchParams.get('live')==='fish'){
    assert.equal(u.search,'?slot=0&live=fish&rev='+c.revision);
    if(corrupt)return binary(Buffer.from('{"api":1}'));
    return binary(fishMenu)
   }
   if(/^\/[\w/-]+\.(webp|png)$/.test(path))return binary(readFileSync(resolve(web,path.slice(1))),'image/'+path.split('.').pop());
   errors.push(path);return route.abort()
  });
  const $=q=>page.locator(q),click=async q=>{await $(q).click();await page.waitForFunction(()=>!busy&&online)};
  const refresh=async()=>{await page.evaluate(()=>refresh());await page.waitForFunction(()=>online&&!busy)};
  const go=async n=>{await click('#play');await click('#modes button[data-slot="'+n+'"]');await page.waitForFunction(n=>S.game.bundle===n,n)};
  // 未安装时保留添加入口，旧鱼缸允许更新，其他玩法无需鱼缸数据。
  await page.goto('http://box.invalid/');
  await page.waitForFunction(()=>online&&library);
  assert.equal(await $('#play b').textContent(),'请先安装玩法');
  assert.ok(await $('#installHint').isVisible());
  await click('#installHint button');assert.ok(await $('#packAdd').isVisible());
  c.revision++;c.items=[fish,farm];s.game=game(0);await refresh();
  assert.equal(await $('#packList .packRow').count(),2);
  await click('#packList .packRow:first-child summary');assert.ok(await $('#packList .packRow:first-child .packActions button:nth-child(2)').isEnabled());
  assert.ok(!requests.some(url=>url.includes('live=fish')||url.includes('/viewer')||url.includes('/pets')));
  await go(2);await page.waitForFunction(()=>nativeViews.ready(2));
  await click('#tab-layout');assert.equal(await $('#tank b').count(),6);
  c.fishReady=1;c.revision++;await refresh();await go(0);await page.waitForFunction(()=>nativeViews.ready(0)&&stream?.ready&&frame.width===480);
  assert.deepEqual(await $('#tank b').allTextContents(),ui.kinds);
  assert.equal(await $('#styles button').count(),9);
  assert.equal(await $('#categories button').count(),4);
  assert.equal(await $('.actions svg').count(),8);
  assert.deepEqual(await $('.actions button').allTextContents(),ui.act);
  assert.equal(await $('#currentStyle').textContent(),'字符');
  assert.ok(!await $('#installHint').isVisible());
  await click('#tab-interact');await click('#feed');assert.ok(posts.includes('@0:'+c.revision+'\nfeed'));
  await click('#tab-layout');await click('#styles button:first-child');await click('#photo');await click('#themes button:first-child');
  await page.waitForFunction(()=>stream?.scene===0&&stream?.ready);
  // 带点缀的 240 像素合成路径与高清预览复用相同的模块和图集。
  s.game.fx=1;await refresh();await page.waitForFunction(()=>stream?.world?.p[0]===0&&stream.ready&&frame.width===240);
  s.game.fx=0;await refresh();await page.waitForFunction(()=>stream?.ready&&frame.width===480);
  await go(2);await page.waitForFunction(()=>nativeViews.ready(2));await go(0);await page.waitForFunction(()=>stream?.ready&&frame.width===480);
  assert.equal(requests.filter(url=>url.includes('live=fish')).length,1);
  assert.equal(requests.filter(url=>url.includes('/viewer')).length,1);
  assert.equal(requests.filter(url=>url.includes('/sprites')).length,1);
  // 同槽更新时拒绝错误目录和不匹配的模块，再恢复到有效版本。
  corrupt=true;c.revision++;await refresh();await page.waitForFunction(()=>nativeViews.status().includes('失败'));
  assert.ok(!await page.evaluate(()=>nativeViews.ready(0)));
  corrupt=false;corruptViewer=true;c.revision++;await refresh();await page.waitForFunction(()=>nativeViews.ready(0)&&stream?.retry>0);
  assert.ok(!await page.evaluate(()=>!!assets.viewer));
  corruptViewer=false;c.revision++;await refresh();await page.waitForFunction(()=>nativeViews.ready(0)&&stream?.ready&&frame.width===480);
  assert.ok(requests.some(url=>url.startsWith('/viewer?rev='+c.revision)));
  assert.deepEqual(errors,[]);
  console.log('独立鱼缸通过 · 空目录、旧包更新、农场切换、互动、高清与合成、缓存、拒绝错误数据和恢复')
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
