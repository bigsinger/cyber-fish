// 传入经过 web/pack.py 处理的 S3 工作目录。仅用路由拦截模拟设备，不访问真实网络。
const {chromium}=require('playwright-core'),assert=require('node:assert/strict');
const {resolve}=require('node:path'),{readFileSync}=require('node:fs');
const entry=resolve(process.argv[2],'web/index.html');
const html=readFileSync(entry,'utf8');
assert.ok(html.includes('function boxFrame('));
(async()=>{
 const b=await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH,args:['--disable-background-networking','--no-proxy-server']});
 try{
 const p=await b.newPage({viewport:{width:1190,height:825},offline:true});
 const errors=[],posts=[],names=['我的留言','爱人表白','为自己加油','英语单词','生活关怀','晚安好梦','鱼缸','烟花','农场','猫屋','汪队','星海','自建'];
 const lists=names.map(n=>[n+'测试']);
 const s={scene:1,style:0,brightness:100,angle:0,automatic:true,widgetMask:0,synced:1,net:2,ip:'192.168.3.22',nearby:[],saved:1,assets:1,
  resources:{app:1827072,slot:2031616,sram:{free:100352,min:24576},psram:{free:7340032,min:6815744}},
  tankLimit:9,boxLimit:20,tank:[[2,18,0,1,1,6,8,'斑斑']],box:[[3,1,0,1,1,6,9,'星星']],positions:[0,1,2],
  notes:{enabled:1,follow:0,rev:1,mask:4,effective:4,folder:2,next:0,writable:1,minutes:5,playing:-1,wait:298,count:1}};
 const modes=Array.from({length:6},(_,mode)=>({mode,ready:true,bg:0,style:0,mask:mode===5?16777215:3,extra:1,fest:0,star:12,quiz:false,props:[],pats:1,harvest:1,ripe:3}));
 s.game=modes[0];let seq=0,delta=0,festival=0;
 const lib={rev:1,names,lists,defaults:lists.map((a,i)=>i>0&&i<12?a:[]),used:2,custom:lists.map(()=>[0])};
 function post(txt){
  posts.push(txt);const [k,...v]=txt.split('\n'),[op,a,c]=v.map(Number),g=s.game;
  if(k==='auto')s.automatic=op;
  if(k==='notemask')s.notes.mask=op;
  if(k==='notefollow')s.notes.follow=op;
  if(k==='noteauto')s.notes.enabled=op;
  if(k!=='box')return;
  if(op===0){s.game=modes[a];s.game.fest=a===5?0:festival}
  if(op===1)g.bg=a;if(op===2)g.style=a;if(op===3)g.mask=a;
  if(op===4)g.extra=a;if(op===5)festival=g.fest=a;
  if(op===6&&g.mode===5&&a===7)g.quiz=!g.quiz;
  if(op===8)g.props=c===2?[]:c?g.props.concat([[a,120,171]]):g.props.filter(e=>e[0]!==a);
  if(op===9)g.props=[[a,c&255,c>>8]];
  if(op===10){g.star=a;g.mask|=1<<a;g.quiz=false}
 }
 p.on('pageerror',e=>{errors.push(e.message);console.error(e.stack.slice(0,400))});
 p.setDefaultTimeout(3600);
 await p.route('**/*',route=>{
  const req=route.request(),u=new URL(req.url()),path=u.pathname;
  if(u.origin!=='http://box.invalid')return route.abort();
  const body=(body,contentType='application/octet-stream')=>route.fulfill({body,contentType});
  if(path==='/')return body(html,'text/html; charset=utf-8');
  if(path==='/notes')return route.fulfill({json:lib});
  if(path==='/control')post(req.postData());
  if(path==='/state'||path==='/control'){
   const z=s.notes;
   z.effective=z.follow?(z.mask&~0xfc0)|(1<<(6+s.game.mode)):z.mask;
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
 const $=q=>p.locator(q),click=async q=>{await (typeof q==='string'?$(q):q).click();await p.waitForFunction(()=>!busy&&online)};
 const mode=async n=>{await click('#play');await click($('#modes button').nth(n));await p.waitForFunction(i=>S.game.mode===i,n)};
 await p.goto('http://box.invalid/');
 await p.waitForFunction(()=>online&&!!library);
 assert.deepEqual(await $('#nav button').allTextContents(),['宠物','布置','互动','全局','组件','设置']);
 assert.match(await $('#tank').innerText(),/斑斑/);assert.match(await $('#box').innerText(),/星星/);
 await click('#tab-global');await click('#auto');assert.equal(s.automatic,0);
 const groups=$('.noteGroup input');
 const checked=async()=>$('.noteGroup input:checked').evaluateAll(a=>a.map(el=>+el.value));
 await click('#tab-components');
 assert.equal(await $('#noteFollow').getAttribute('aria-checked'),'false');
 await click(groups.nth(9));await click(groups.nth(12));await click('#noteFollow');
 assert.equal(posts.at(-1),'notefollow\n1');
 assert.deepEqual(await checked(),[2,6,12]);assert.equal(s.notes.mask,4612);
 assert.equal(await $('.noteGroup input:disabled').count(),6);
 await click($('.noteGroup button').nth(9));assert.ok(await $('#noteList').isVisible());await click('#noteClose');
 await click('#noteAuto');assert.equal(s.notes.follow,1);assert.equal(s.notes.enabled,0);
 for(const n of [1,2,3,4,5,0]){
  await mode(n);assert.equal(await $('#auto').getAttribute('aria-checked'),'false');
  await click('#tab-pets');
  if(n===5){
   assert.equal(await $('.skyPick').count(),12);
   await click($('#skyTools button').first());await click($('.skyPick').nth(5));assert.equal(s.game.star,5);
   await click($('.skyItem input').nth(4));assert.equal(s.game.mask,16777215-16)
  }else if(n){
   await click($('#tank button').nth(2));assert.equal(s.game.mask,7);
   if(n===1){
    assert.deepEqual((await $('#tank button').allTextContents()).slice(6),['火树银花','多级礼花','锦冠']);
    for(let k=6;k<9;k++)await click($('#tank button').nth(k));
    assert.equal(s.game.mask,455)
   }
  }else assert.match(await $('#tank').innerText(),/斑斑/);
  await click('#tab-layout');
  if(n===5){assert.equal(await $('#themes button').count(),1);assert.equal(await $('#festBox').isVisible(),false)}
  else{
   if(n){
    await click($('#themes button').last());assert.equal(s.game.bg,5);
    await click($('#styles button').nth(2));assert.equal(s.game.style,2);
    await click($('#props button').first());
    const {x,y,width}=await $('#frame').boundingBox(),z=width/240;
    await p.mouse.move(x+120*z,y+171*z);await p.mouse.down();await p.mouse.move(x+50*z,y+80*z,{steps:5});await p.mouse.up();
    await p.waitForFunction(()=>S.game.props[0][1]<55);
    await click('#clearProps');assert.equal(s.game.props.length,0)
   }
   await click($('#fests button').nth(n));assert.equal(s.game.fest,n)
  }
  await click('#tab-interact');assert.equal(await $('.actions button').count(),8);
  for(let k=0;k<8;k++){
   await click($('.actions button').nth(k));
   if(n)assert.equal(posts.at(-1),'box\n6\n'+k+'\n0')
  }
  if(n===5){await click('#tab-pets');assert.equal(await $('.skyPick.current').count(),0)}
  await click('#tab-components');assert.equal(await $('.noteGroup.match span').innerText(),names[n+6]);
  assert.deepEqual(await checked(),[2,n+6,12]);assert.equal(s.notes.mask,4612);
  assert.equal(await $('#noteCount').innerText(),'已选 3 类 · 3 条');
  assert.match(await $('#noteLine').innerText(),new RegExp(names[n+6]+'测试'));
  assert.equal(await $('#noteAuto').getAttribute('aria-checked'),'false');
  await click('#tab-global');
  console.log(n,'OK')
 }
 assert.ok(delta>0);await mode(5);
 await click('#tab-components');await click('#noteAll');assert.equal(s.notes.mask,4671);
 assert.deepEqual(await checked(),[0,1,2,3,4,5,11,12]);await click('#noteAll');
 assert.deepEqual(await checked(),[11]);assert.equal(s.notes.mask,512);
 await click(groups.nth(3));await click('#noteFollow');assert.equal(posts.at(-1),'notefollow\n0');
 assert.deepEqual(await checked(),[3,9]);assert.equal(await $('.noteGroup input:disabled').count(),0);
 await click('#noteAll');assert.equal(s.notes.mask,8191);await click('#noteFollow');
 await click($('.noteGroup button').nth(11));assert.ok(await $('#noteList').isVisible());
 await click('#noteSecondary');assert.equal(await $('#noteRemove').isVisible(),false);await click('#noteClose');
 for(const width of [320,375,390,430,760,1440]){
  await p.setViewportSize({width,height:859});
  await click('#help');
  assert.match(await $('#slotLeft').innerText(),/89.9% 已用 · 余 199.8 KiB/);
  assert.match(await $('#sramLeft').innerText(),/98.0 KiB · 最低 24.0 KiB/);
  assert.match(await $('#psramLeft').innerText(),/7.00 MiB · 最低 6.50 MiB/);
  assert.ok(await $('#helpBox').evaluate(el=>el.scrollWidth<=el.clientWidth+1));
  await click('#closeHelp');
  for(const key of ['pets','layout','interact','global','components','settings']){
   await click('#tab-'+key);
   const ok=await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1&&$('pane').scrollWidth<=$('pane').clientWidth+2);
   if(!ok)errors.push([key,width])
  }
 }
 await p.reload();await p.waitForFunction(()=>online&&stream?.ready);
 assert.equal(await $('#play b').innerText(),'赛博星海');
 await click('#tab-components');await p.waitForFunction(()=>!!library);
 assert.equal(await $('#noteFollow').getAttribute('aria-checked'),'true');
 assert.deepEqual(await checked(),[0,1,2,3,4,5,11,12]);
 await click('#tab-settings');assert.match(await $('#alias').innerText(),/^http:\/\/lagoon.*\.local\//);
 s.game=modes[0];s.game.ready=false;
 await p.reload();await p.waitForFunction(()=>online&&stream?.ready);
 assert.ok(await $('#play').isDisabled());assert.match(await $('#issues').innerText(),/美术包/);
 await click('#tab-layout');assert.equal(await $('#festBox').isVisible(),false);
 console.log('delta',delta,'errors',errors);assert.deepEqual(errors,[])
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
