const {chromium}=require('playwright-core'),assert=require('node:assert/strict'),{resolve}=require('node:path'),{pathToFileURL}=require('node:url');
// 从 engine 目录执行，只访问本地原型并使用隔离的临时浏览器上下文。
const path=resolve(__dirname,'../../../docs/prototype/index.html');
(async()=>{
 const b=await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH,args:['--no-proxy-server','--disable-background-networking']});
 const errors=[];try{
 const p=await b.newPage({viewport:{width:1280,height:830},locale:'zh-CN',offline:true,acceptDownloads:false});
 p.setDefaultTimeout(8500);
 p.on('pageerror',e=>{console.error(e.stack.slice(0,440));errors.push(e.message)});
 p.on('console',m=>{if(['error','warning'].includes(m.type())){console.log(m.text().slice(0,195));errors.push(m.type())}});
 p.on('request',r=>{if(!r.url().startsWith('file:')&&!r.url().startsWith('data:'))errors.push(r.url())});
 const $=s=>p.locator(s),click=s=>$(s).click(),tab=t=>click('#tab-'+t);
 const mode=async i=>{await click('#play');await $('#modes button').nth(i).click();await p.waitForTimeout(100);assert.equal(await $('#play b').innerText(),['赛博鱼缸','赛博烟花','赛博农场','赛博萌宠','赛博草原','赛博星海','赛博夜市','赛博之城','信仰之光'][i])};
 await p.goto(pathToFileURL(path).href);await p.waitForTimeout(300);assert.match(await p.title(),/多玩法控制台/);assert.equal(await p.url(),pathToFileURL(path).href);
 assert.equal(await $('#tank .pet').count(),8);
 assert.deepEqual(await $('#nav button').allTextContents(),['宠物','布置','互动','组件','全局','设置']);
 await tab('layout');
 assert.deepEqual(await $('#categories button').allTextContents(),['字符背景','像素背景','仿真背景','生态鱼缸']);
 assert.deepEqual(await $('#categories button').evaluateAll(btn=>{
  const counts={};for(const b of btn)counts[b.offsetTop]=(counts[b.offsetTop]||0)+1;return Object.values(counts)
 }),[4]);
 await $('#categories button').nth(1).click();
 assert.deepEqual((await $('#themes button').allTextContents()).slice(-2),['深海探照','珊瑚表盘']);
 await $('#categories button').last().click();
 assert.equal(await p.evaluate(()=>V.bg),25);
 assert.equal(await $('#where').textContent(),'生态鱼缸');
 await $('#categories button').nth(2).click();await $('#themes button').first().click();
 await tab('pets');await click('#add');
 assert.deepEqual((await $('#species option').allTextContents()).slice(20),['珊瑚','海里的鱼','比奇堡','金龙鱼']);
 assert.equal(await p.evaluate(()=>fishArt.scenes.length),29);
 assert.equal(await p.evaluate(async()=>{const img=new Image();img.src=fishArt.atlas[4];await img.decode();return img.naturalWidth}),24*64);
 await $('#species').selectOption('3');await $('#name').fill('试验');await click('#save');assert.equal(await $('#tank .pet').count(),9);
 await tab('components');await click('#clock');await click('#calendar');await click('#weather');await $('#clock').evaluate(e=>e.parentNode.querySelector('select').value='3');await $('[aria-label="时间位置"]').selectOption('4');
 await $('#propKinds button').nth(5).click();
 const effects=$('#fxList button.scene'),selectedFx=$('#fxList .sel[aria-pressed=true]');
 assert.equal(await effects.count(),15);assert.equal(await $('#fxList canvas').count(),15);
 assert.equal(await $('#fxBox input,#fxBox [role=switch]').count(),0);
 assert.equal(await selectedFx.count(),0);
 assert.deepEqual(await p.evaluate(()=>[model.fxMask,lastFx]),[0,-1]);
 assert.ok(await $('#fxPlay').isDisabled()&&await $('#clearFx').isDisabled());
 await effects.last().click();assert.deepEqual(await p.evaluate(()=>[model.fxMask,lastFx]),[0x4000,14]);
 await effects.last().click();assert.equal(await selectedFx.count(),0);
 await p.reload();await tab('components');assert.equal(await selectedFx.count(),0);
 assert.ok(await $('#fxPlay').isDisabled()&&await $('#clearFx').isDisabled());
 await $('#propKinds button').nth(5).click();
 await effects.first().click();await effects.last().click();assert.equal(await selectedFx.count(),2);
 assert.equal(await p.evaluate(()=>model.fxMask),0x4001);
 await click('#noteAdd');await $('#noteName').fill('试播');await $('#noteText').fill('第一句\n第二句');await click('#notePrimary');assert.match(await $('#noteGroups').innerText(),/试播/);
 const selectedNotes=()=>$('#noteGroups input:checked').count();
 await click('#noteFollow');await click('#noteAll');assert.equal(await selectedNotes(),17);
 assert.equal(await $('#noteFollow').getAttribute('aria-checked'),'false');
 await click('#noteFollow');await click('#notePlay');await click('#noteNone');
 assert.equal(await selectedNotes(),0);
 assert.deepEqual(await p.evaluate(()=>[model.notes.follow,continuous,playing,playlist().length]),[false,false,null,0]);
 await p.reload();await tab('components');assert.equal(await selectedNotes(),0);
 for(const id of ['noteNone','notePlay','noteNext','notePrev'])assert.ok(await $('#'+id).isDisabled());
 await click('#noteFollow');assert.equal(await selectedNotes(),1);
 const quotes=$('#noteGroups input[aria-label="毛主席语录"]');
 await quotes.check();assert.equal(await selectedNotes(),2);
 assert.deepEqual(await p.evaluate(()=>[model.notes.follow,playlist().length]),[true,32]);
 await quotes.uncheck();assert.equal(await selectedNotes(),1);
 await click('#noteGroups input:checked');assert.equal(await selectedNotes(),0);
 assert.equal(await $('#noteFollow').getAttribute('aria-checked'),'false');
 await click('#noteAll');
 await click('#notePlay');await click('#noteNext');await click('#notePlay');await tab('settings');await click('#lock');
 assert.match(await $('#accessTitle').innerText(),/开启六位访问码/);
 await click('#accessCancel');assert.equal(await $('#lock').getAttribute('aria-checked'),'false');
 await click('#lock');await click('#accessConfirm');
 assert.equal(await $('#lock').getAttribute('aria-checked'),'true');
 await click('#lock');assert.match(await $('#accessTitle').innerText(),/关闭六位访问码/);
 await p.keyboard.press('Escape');assert.equal(await $('#lock').getAttribute('aria-checked'),'true');
 assert.equal(await $('#brand').innerText(),'赛博盒子');
 await tab('global');
 assert.deepEqual(await p.evaluate(()=>model.mins),[60,30]);
 assert.equal(await $('#global :not(#quietBox,#quietBox *) > [role="switch"]:not(#quietMaster)').count(),5);
 assert.equal(await $('#tour').getAttribute('aria-checked'),'true');
 assert.equal(await $('#tourStep').innerText(),'1 / 243 组');
 assert.ok(await $('#cycle').isDisabled()&&await $('#styleCycle').isDisabled());
 await click('#tour');
 assert.deepEqual(await p.evaluate(()=>model.cycles),[true,true]);
 await click('#cycle');await click('#styleCycle');
 await click('#auto');
 for(const [i,id] of ['scene','style'].entries()){
  await $('#'+id+'Minutes').fill(String(i+2));await p.keyboard.press('Tab');
  await click(i?'#styleCycle':'#cycle')
 }
 await $('#bright').press('ArrowLeft');await $('#angles button').nth(1).click();await click('#mirror');
 await tab('components');
 assert.ok(await p.evaluate(()=>model.fxMask&&!model.auto&&lastFx>=0));
 await p.evaluate(()=>{now=nextFx});
 await p.waitForFunction(()=>nextFx-now>4);
 await mode(1);
 assert.deepEqual(await p.evaluate(()=>[model.fxMask,V.items.length]),[0x4001,13]);
 assert.equal(await selectedFx.count(),2);
 await $('#propKinds button').nth(5).click();await click('#fxPlay');await tab('global');
 assert.deepEqual(await p.evaluate(()=>[V.auto,model.mins,model.cycles,model.mirror,model.angle,model.bright]),[false,[2,3],[true,true],true,90,99]);
 assert.equal(await $('#auto').getAttribute('aria-checked'),'false');
 assert.deepEqual(await p.evaluate(()=>{lastChange=[now-121,now-181];tickRotation();return [V.bg,V.style]}),[1,2]);
 await click('#auto');await click('#mirror');await $('#angles button').first().click();await $('#bright').press('ArrowRight');
 await mode(0);
 for(let i=0;i<9;i++){
  if(i)await mode(i);
  await tab('pets');console.log(await $('#play').innerText(),await $('#tcount').innerText());
  if(i===3)assert.equal(await $('#tank .pet').count(),18);
  if(i===4)assert.equal(await $('#tank .pet').count(),6);
  if(i===1){
   assert.deepEqual(await $('#tank .pet').allTextContents(),await effects.allTextContents());
   assert.equal(await $('#tank .pet').count(),15)
  }
  if(i===5){
   assert.equal(await $('#tank .skyPick').count(),12);
   assert.equal(await $('#skyTools .choice').count(),6);
   await click('#skyTools .groupLink');assert.equal(await p.evaluate(()=>V.items.length),76);
   await click('#skyTools .groupLink');assert.equal(await p.evaluate(()=>V.items.length),88);
   await $('#skyTools .choice').last().click();assert.equal(await $('.skyItem').count(),16);
   await $('.skyPick').last().click();assert.equal(await p.evaluate(()=>V.state.current),87);
   await $('#skyTools .choice').first().click();await click('.skyLocate');assert.equal(await $('.skyPick.current').getAttribute('data-star'),'87');
   await click('#skyTools .groupLink');assert.equal(await p.evaluate(()=>V.items.length),72);
   await click('.skyAll');assert.equal(await p.evaluate(()=>V.items.length),88);
   assert.equal(await p.evaluate(()=>{
    const c=document.createElement('canvas');c.width=c.height=480;const g=c.getContext('2d');
    for(const i of V.items){
     const v={...V,state:{current:i}};P.draw(g,v);P.action(6,v);v.t+=.8;P.draw(g,v)
    }
    return P.cards.length
   }),88);
   await $('#skyTools button').first().click();
   await $('#tank .skyPick').first().click();assert.equal(await p.evaluate(()=>V.state.current),0);
   await $('#tank input').first().uncheck();assert.notEqual(await p.evaluate(()=>V.state.current),0);
   await $('#tank .skyPick').first().click();assert.equal(await $('#tank input').first().isChecked(),true);
   await p.evaluate(()=>{V.t+=12.1});await p.waitForFunction(()=>V.state.current!==0);
   assert.equal(await p.evaluate(()=>V.lower),true)
  }else if(i){await $('#tank button').first().click();await $('#tank button').first().click()}
  await click('#frame');await tab('interact');assert.equal(await $('.actions button').count(),8);
  for(let j=0;j<8;j++)await $('.actions button').nth(j).click();
  if(i===2)assert.ok(await p.evaluate(()=>V.state.harvest>0),'农场没有收获');
  if(i===3)assert.ok(await p.evaluate(()=>V.state.pats>0),'萌宠未响应抚摸');
  if(i===5){
   assert.equal(await p.evaluate(()=>V.state.quiz),true);
   await click('#frame');assert.equal(await p.evaluate(()=>V.state.quiz),false)
  }
  assert.equal(await $('#auto').isVisible(),false);await click('#air');await click('#air');await tab('layout');
  assert.equal(await $('#layout #friends,#layout #festBox').count(),0);
  if(i===5){
   assert.equal(await $('#themes button').count(),1);assert.equal(await $('#themes button').innerText(),'黑色星空');
   assert.deepEqual(await p.evaluate(()=>{lastChange=[now-121,now-181];tickRotation();return [V.bg,V.style,V.fest,model.fest]}),[0,1,5,5]);
   assert.equal(await $('#skyHint').isVisible(),true)
  }else{
   if(!i){
    assert.equal(await $('#styles button').count(),9);
    for(const x of await $('#categories button').all())await x.click();
    await $('#categories button').first().click()
   }else{
    assert.deepEqual((await $('#themes button').allTextContents()).slice(-3),['空白','纯白','纯黑']);
    if(i===8){
     const tabs=$('#faithGroups button');
     assert.deepEqual(await tabs.allTextContents(),['红色纪念','佛教','基督教','素色']);
     for(const [k,n] of [3,4,3,3].entries()){
      await tabs.nth(k).click();assert.equal(await $('#themes button:visible').count(),n)
     }
    }
    for(let k=3;k>=1;k--){await $('#themes button').nth(-k).click();assert.ok(await p.evaluate(n=>V.bg===M.bg.length-n,k))}
   }
   if(i===8)await $('#faithGroups button').first().click();
   await $('#themes button').nth(1).click()
  }
  await $('#styles button').nth(1).click();
  await tab('components');assert.equal(await $('#clock').getAttribute('aria-checked'),'true');
  assert.equal(await $('#fests button').count(),6);
  await $('#propKinds button').nth(5).click();
  await click('#fxPlay');assert.ok(await p.evaluate(()=>!!(model.fxMask&(1<<lastFx))));
  assert.equal(await p.evaluate(()=>model.fxMask),0x4001);
  if(i===8){await click('#clearFx');assert.equal(await selectedFx.count(),0)}
  await $('#propKinds button').first().click();
  assert.equal(await $('#fests .sel').innerText(),i?'国庆':'原景');
  for(let j=0;j<6;j++)await $('#fests button').nth(j).click();
  assert.equal(await $('#props button').count(),42);
  assert.deepEqual((await $('#props button').allTextContents()).slice(6,9),['小号蛋糕','中号蛋糕','大号蛋糕']);
  await $('#props button').first().click();
  if(!i){
   const {x,y,width}=await $('#frame').boundingBox(),u=width/480;
   const at=await p.evaluate(()=>model.props[0]);
   await p.mouse.move(x+at.x*u,y+at.y*u);await p.mouse.down();await p.mouse.move(x+126*u,y+190*u,{steps:8});await p.mouse.up();
   await mode(5);assert.equal(await $('#props .sel').innerText(),'圣诞树');
   assert.ok(await p.evaluate(()=>Math.abs(model.props[0].x-144)<2&&Math.abs(model.props[0].y-190)<2));
   await mode(0);assert.equal(await p.evaluate(()=>model.props.length),1)
  }
  for(let k=1;k<=8;k++)await $('#props button').nth(k).click();
  assert.equal(await $('#props .sel').count(),9);await click('#clearProps');assert.equal(await $('#props .sel').count(),0);
  await tab('settings');assert.equal(await $('#lock').getAttribute('aria-checked'),'true');
  assert.ok(await p.evaluate(()=>{const a=document.createElement('canvas');a.width=a.height=480;const ctx=a.getContext('2d',{willReadFrequently:true});ctx.drawImage(document.querySelector('#frame'),0,0);let d=ctx.getImageData(0,0,480,480);return new Set(new Uint32Array(d.data.buffer)).size>140}))
 }
 await mode(0);assert.equal(await p.evaluate(()=>V.fest),5);await tab('pets');assert.equal(await $('#tank .pet').count(),9);
 await click('#expand');await p.keyboard.press('Escape');await p.waitForTimeout(200);assert.equal(await $('#stage canvas').count(),1);
 await p.reload();await p.waitForTimeout(200);
 assert.deepEqual(await p.evaluate(()=>[model.mins,model.cycles,model.auto,model.notes.groups.at(-1).name]),[[2,3],[true,true],true,'试播']);
 assert.match(await $('#tank').innerText(),/试验/);
 await tab('global');await click('#tour');
 // 模拟同周期和异周期定时，遍历所有背景和画风组合，验证最后一组完整展示且不重复。
 const rounds=await p.evaluate(()=>{
  const runs=[];
  for(const [scene,style] of [[1,1],[2,3],[5,1]]){
   model.mins=[scene,style];switchMode('fish');
   const totals=[];
   for(const id of Object.keys(modes)){
    if(key!==id)throw Error('玩法顺序错误 '+key);
    const names=new Set(),total=(id==='fish'?allowed().length:M.bg.length)*M.look.length;
    for(let n=0;n<total;n++){
     if(key!==id)throw Error('提前换玩法 '+key);
     names.add(V.bg+' '+V.style);
     if(visited.size!==n+1)throw Error('组合进度不一致 '+[key,scene,style,visited.size,n+1]);
     const wait=Math.min(key==='space'?Infinity:lastChange[0]+60*scene,lastChange[1]+60*style);
     now=wait;tickRotation()
    }
    totals.push(names.size)
   }
   if(key!=='fish')throw Error('没有回到鱼缸');
   runs.push(totals)
  }
  return runs
 });
 assert.deepEqual(rounds,Array(3).fill([243,18,18,27,18,3,18,21,39]));
 await mode(5);await p.evaluate(()=>{model.mins=[1,2];now+=60;tickRotation()});
 assert.equal(await $('#tourStep').innerText(),'1 / 3 组');
 await p.evaluate(()=>{now+=60;tickRotation()});assert.equal(await $('#tourStep').innerText(),'2 / 3 组');
 await p.reload();await tab('global');
 assert.equal(await $('#tourStep').innerText(),'2 / 3 组');
 await tab('layout');await $('#styles button').first().click();await tab('global');
 assert.equal(await $('#tourStep').innerText(),'1 / 3 组');
 await click('#tour');assert.ok(await $('#cycle').isEnabled()&&await $('#styleCycle').isEnabled());
 for(const [width,height] of [[320,680],[390,844],[430,932],[768,1024],[844,390],[1200,800],[1440,900]]){
  await p.setViewportSize({width,height});await mode(2);for(const id of ['pets','layout','interact','components','global','settings']){
   await tab(id);const dims=await p.evaluate(()=>{let d=id=>document.getElementById(id),r=d('stage').getBoundingClientRect(),s=d('rail').getBoundingClientRect();return [document.documentElement.scrollWidth-innerWidth,d('pane').scrollWidth-d('pane').clientWidth,r.left,r.width,s.top-r.bottom]});
   if(dims[0]>1||dims[1]>2||width<=430&&(dims[2]!==0||dims[3]!==width||Math.abs(dims[4])>1))errors.push([width,id,dims])
  }
  for(const i of [4,5]){
   await mode(i);await tab('pets');await click('#play');
   const dims=await p.evaluate(()=>{const b=$('modes').getBoundingClientRect();return [Math.max(0,-b.left,b.right-innerWidth),document.documentElement.scrollWidth-innerWidth,$('pane').scrollWidth-$('pane').clientWidth]});
   if(dims.some(x=>x>1))errors.push([width,i,dims]);await p.keyboard.press('Escape')
  }
  console.log(width,'ok')
 }
 for(const m of ['8266','c3','s3']){
  await click('#help');await $('#hardware').selectOption(m);await tab('components');
  if(m!=='s3'){
   await click('#noteAll');assert.equal(await selectedNotes(),6);
   await click('#noteNone');assert.equal(await selectedNotes(),0);assert.ok(await $('#notePlay').isDisabled())
  }
  assert.equal(await $('#weather').isDisabled(),m!=='s3');assert.equal(await $('#weatherUnavailable').isVisible(),m!=='s3');assert.equal(await $('#play').isDisabled(),m!=='s3');
  assert.equal(await $('#decor').isVisible(),m==='s3');await tab('global');assert.equal(await $('#tour').isVisible(),m==='s3');
  console.log(m,await $('#play').innerText(),await $('#weatherUnavailable').isVisible())
 }
 const touch=await b.newPage({viewport:{width:390,height:844},isMobile:true,hasTouch:true,offline:true});
 await touch.goto(pathToFileURL(path).href);
 await touch.tap('#play');await touch.locator('#modes button').nth(1).tap();
 assert.equal(await touch.locator('#play b').innerText(),'赛博烟花');await touch.tap('#frame');
 await touch.tap('#tab-components');
 await touch.locator('#propKinds button').nth(5).tap();
 const firstFx=touch.locator('#fxList button').first();
 await firstFx.tap();assert.equal(await firstFx.getAttribute('aria-pressed'),'true');
 await firstFx.tap();assert.equal(await firstFx.getAttribute('aria-pressed'),'false');
 assert.ok(await touch.locator('#fxPlay').isDisabled());
 await touch.locator('#propKinds button').first().tap();
 await touch.locator('#fests button').nth(2).tap();
 assert.equal(await touch.locator('#fests .sel').innerText(),'圣诞');
 await touch.locator('#props button').first().tap();assert.equal(await touch.locator('#props .sel').count(),1);
 await touch.tap('#clearProps');
 // 三款蛋糕可同时摆放。切到星空时也要留在画幅内。
 await touch.tap('#play');await touch.locator('#modes button').nth(5).tap();
 for(const k of [8,6,7])await touch.locator('#props button').nth(k).tap();
 const cakes=await touch.evaluate(()=>model.props);
 assert.deepEqual(cakes.map(p=>p.k),[8,6,7]);
 assert.equal(cakes[0].x,160);
 assert.deepEqual(await touch.evaluate(()=>[0,6,7,8].map(k=>{
  const a=placeProp({k,x:0,y:0}),b=placeProp({k,x:480,y:480});
  return [a.x,a.y,b.x,b.y]
 })),[[144,162,336,318],[80,104,400,376],[120,122,360,358],[160,164,320,316]]);
 await touch.reload();await touch.tap('#tab-components');
 assert.deepEqual(await touch.evaluate(()=>model.props),cakes);
 const pic=touch.locator('#frame');await pic.scrollIntoViewIfNeeded();
 const bounds=await pic.boundingBox(),scale=bounds.width/480;
 await touch.touchscreen.tap(bounds.x+(cakes[0].x+60)*scale,bounds.y+cakes[0].y*scale);
 assert.equal(await touch.evaluate(()=>propPulse?.p.k),8);
 await touch.close();
 // 在单独的演示存储中模拟上一版的存档。旧版按玩法保存自动化参数。
 const saved=await b.newPage({offline:true});
 saved.on('pageerror',e=>errors.push(e.message));
 await saved.goto(pathToFileURL(path).href);
 const migration=await saved.evaluate(()=>{
  const old=init();delete old.games.dogs;old.games.cats=old.games.pets;delete old.games.pets;old.key='cats';
  delete old.auto;delete old.cycles;delete old.mins;
  for(const v of Object.values(old.games)){
   delete v.props;Object.assign(v,{auto:true,cycles:[false,false],mins:[60,30],start:[0,0],fest:0})
  }
  old.games.cats.auto=false;old.games.cats.mins=[7,8];old.games.cats.cycles=[true,false];
  old.games.fish.state.tank[0].name='老朋友';old.games.space.bg=2;
  localStorage.setItem('shoal.prototype.1s3',JSON.stringify(old));
  localStorage.removeItem(storeKey+'s3');restore('s3');switchMode(model.key);
  const first=[key,V.auto,model.cycles,model.mins,model.games.fish.state.tank[0].name];
  switchMode('space');return [first,V.auto,V.bg,V.items.length,model.props.length]
 });
 assert.deepEqual(migration,[['pets',false,[true,true],[7,8],'老朋友'],false,0,88,0]);
 const moved=await saved.evaluate(()=>{
  const old=init(),n=old.notes;
  n.themes=true;
  const folder=(name,line,yes=false)=>({name,yes,lines:[line]});
  n.groups.push(...['鱼缸日记','烟花心愿','农场四季','猫屋来信','汪队出动','星海夜读','我的内容'].map((k,i)=>folder(k,'留言'+i,i===4||i===6)));
  expandNotes(n);expandNotes(n);
  return [n.groups.length,n.groups[9],n.groups[11].lines,n.groups[15].lines.length,n.groups[16]]
 });
 assert.deepEqual(moved,[17,{name:'萌宠来信',yes:true,lines:['留言3','留言4']},['留言5'],24,{name:'我的内容',yes:true,lines:['留言6']}]);
 const catalog=await saved.evaluate(()=>{
  const old=init(),sizes=[];
  for(const n of [24,9]){
   old.games.space.items=modes.space.items.slice(0,n);
   localStorage.setItem(storeKey+'s3',JSON.stringify(old));restore('s3');sizes.push(model.games.space.items.length)
  }
  return sizes
 });
 assert.deepEqual(catalog,[88,9]);
 const effectsMigration=await saved.evaluate(()=>{
  const old=init(),masks=[];
  for(const fx of [true,false]){
   localStorage.setItem(storeKey+'s3',JSON.stringify({...old,fx,fxMask:0x7fc0}));
   restore('s3');switchMode(model.key);masks.push(model.fxMask)
  }
  restore('s3');masks.push(model.fxMask);return masks
 });
 assert.deepEqual(effectsMigration,[0x7fc0,0,0]);
 await saved.close();
 await p.goto(pathToFileURL(resolve(__dirname,'../../../docs/prototype/使用说明.html')).href);
 assert.equal(await $('article section').count(),7);
 for(const width of [320,390,768,1200]){
  await p.setViewportSize({width,height:824});
  assert.ok(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1),'使用说明超出 '+width)
 }
 console.log('触屏、旧版存档迁移和使用说明通过');
 console.log('issues',errors.slice(0,20));assert.equal(errors.length,0)
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
