// node docs/development/checks/box-ui.cjs <S3 构建目录> --bundles [--ipad]
// 复用原生包测试的 ZIP、WAV 与点缀样本。HTTP 全部拦截，模拟目录与命令，不接触设备。
const assert=require('node:assert/strict'),{execFileSync}=require('node:child_process');
function fixtures(){
 const data=execFileSync(process.env.PYTHON||'python',['-B','-c',[
  'from bundles import fixtures',
  'from pathlib import Path',
  'from tempfile import TemporaryDirectory',
  'import json,base64',
  'with TemporaryDirectory() as tmp:',
  ' d=Path(tmp);fixtures(d,None)',
  ' print(json.dumps({p.stem:base64.b64encode(p.read_bytes()).decode() for p in [*(d/"bundles").glob("*.zip"),d/"garden.zip",d/"upgrade.zip",d/"wrong.zip"]}))'
 ].join('\n')],{cwd:__dirname,maxBuffer:8*1024*1024});
 const raw=JSON.parse(data);
 return Object.fromEntries(Object.entries(raw).map(([key,encoded])=>[key,Buffer.from(encoded,'base64')]))
}
module.exports=(s,modes,switchGame,fishApi=false)=>{
 const files=fixtures();
 const bank=process.argv.includes('--bank');
 // 模块版鱼缸包含签名的 play.bin、预览和界面数据。按工作目录中的独立包逐字节校验上传。
 if(fishApi)files.aquarium=require('node:fs').readFileSync(require('node:path').resolve(process.argv[2],'bundles/aquarium.zip'));
 if(bank){
  const read=n=>require('node:fs').readFileSync(require('node:path').resolve(process.argv[2],'resources',n));
  const {layout}=JSON.parse(read('plan.json'));
  s.bank={layout,bytes:2256602,capacity:4194304};
  files.bankCommon=read('common.zip');
  files.bankRaw=read('aquarium.zip');
  files.bankMismatch=Buffer.from(files.bankRaw);
  // 多布局鱼缸包可能在 layout 和 layouts 中同时列出当前布局。
  const end=files.bankMismatch.indexOf('play.zip');
  let pos=files.bankMismatch.indexOf(layout);
  assert.ok(pos>0&&pos<end);
  while(pos>0&&pos<end){files.bankMismatch[pos]^=1;pos=files.bankMismatch.indexOf(layout,pos+layout.length)}
 }
 const names=['aquarium','fireworks','farm','pets','grassland','space','market','city','faith'];
 const manifest=(key,slot)=>{
  // 打包程序固定以 ZIP_STORED 的 manifest.json 开头。
  const buf=files[key],start=30+buf.readUInt16LE(26)+buf.readUInt16LE(28);
  assert.equal(buf.readUInt16LE(8),0);
  const {name,id,version,renderer}=JSON.parse(buf.subarray(start,start+buf.readUInt32LE(18)));
  return {slot,name,id,version,mode:names.indexOf(renderer),bytes:buf.length}
 };
 const decor=[null,null];
 const list=s.bundles={viewApi:1,scope:1,decor:['',''],hidden:0,format:'CBP2-S3',ready:1,revision:0,total:766*4096,free:0,undo:-1,reserved:0,items:[]};
 let installed=names.slice(),backup=null,uploads=0,downloaded=0,hold=null,reject=0;
 const custom=9;
 modes[custom]={...modes[2],refs:[0,0,0,0,0]};
 function select(slot){
  if(slot===255){switchGame(0);s.game.bundle=slot;return}
  const key=installed[slot],art=key==='garden';
  switchGame(slot);
  Object.assign(s.game,{localAudio:art?'主题音效':'',localProp:art?'主题点缀':'',bundle:slot});
  if(!art)s.game.refs[3]=s.game.refs[4]=0
 }
 function rebuild(){
  list.revision++;
  if(fishApi)Object.assign(list,{fishApi:1,fishReady:+!!installed[0],playAbi:1});
  list.items=installed.map((name,i)=>name&&manifest(name,i)).filter(Boolean);
  list.undo=backup?.slot??-1;list.reserved=backup?files[backup.name].length:0;
  const size=n=>4096*Math.ceil(n/4096);
  list.free=list.total-list.items.reduce((n,i)=>n+size(i.bytes),size(list.reserved));
  const slot=s.game.bundle??0;
  select(installed[slot]?slot:list.items[0]?.slot??255)
 }
 rebuild();
 function manage(action,slot,revision){
  assert.equal(revision,list.revision);
  if(!action){assert.ok(installed[slot]);return select(slot)}
  if(action>=3){
   if(action===3){decor[slot-30]=null;list.decor[slot-30]=''}
   else if(action===4)list.hidden+=2**slot;
   else{assert.equal(action,5);list.hidden-=2**slot}
   for(const g of modes){if(slot<32)g.refs[2]=(g.refs[2]&~(1<<slot))>>>0;g.props=g.props.filter(x=>x[0]!==slot)}
   list.revision++;return
  }
  if(action===1){
   if(slot===16||slot===list.undo)backup=null;
   if(slot!==16)installed[slot]=null
  }else{
   assert.equal(action,2);assert.equal(slot,list.undo);
   [installed[slot],backup.name]=[backup.name,installed[slot]]
  }
  rebuild()
 }
 async function transfer(route,url){
  const req=route.request();
  if(req.method()==='GET'){
   const slot=+url.searchParams.get('slot');
   if(slot===30||slot===31)return route.fulfill({body:decor[slot-30],contentType:'application/octet-stream'});
   assert.ok(installed[slot]);
   if(url.searchParams.has('bg')){
    assert.ok(slot===3||slot===4);assert.equal(url.searchParams.get('bg'),slot===3?'5':'0');
    return route.fulfill({body:Buffer.alloc(115200),contentType:'application/octet-stream'})
   }
   downloaded++;
   return route.fulfill({body:files[installed[slot]],contentType:'application/zip'})
  }
  const buf=req.postDataBuffer(),slot=buf.readUInt32LE(0);
  assert.equal(req.headers()['x-lagoon'],'1');assert.equal(req.headers()['content-type'],'application/octet-stream');
  assert.equal(buf.readUInt32LE(4),list.revision);
  if(slot===256){
   const index=list.decor.indexOf('');assert.ok(index>=0);
   assert.equal(buf.length,8246);assert.equal(buf.readUInt16LE(54),0xf81f);
   assert.equal(buf.readUInt16LE(54+4096),0xf800);
   list.decor[index]=buf.toString('utf8',8,buf.indexOf(0,8));
   decor[index]=buf.subarray(54);list.revision++;
   return route.fulfill({json:s})
  }
  const key=Object.keys(files).find(k=>files[k].equals(buf.subarray(8)));
  assert.ok(key);uploads++;
  if(hold)await new Promise(done=>hold=done);
  if(reject){const status=reject;reject=0;return route.fulfill({status})}
  if(slot===255){
   if(bank&&key==='aquarium'){assert(!installed[0]);installed[0]=key}
   else{assert.equal(key,'garden');assert(!installed[custom]);installed[custom]=key}
  }else{
   assert.equal(slot,custom);
   if(key==='wrong')return route.fulfill({json:{...s,reply:4}});
   assert.equal(key,'upgrade');backup={slot,name:installed[slot]};installed[slot]=key
  }
  rebuild();return route.fulfill({json:s})
 }
 async function run(p,touch){
  p.setDefaultTimeout(7500);
  const $=q=>typeof q==='string'?p.locator(q):q;
  const hit=async q=>{if(touch)await $(q).tap();else await $(q).click();await p.waitForFunction(()=>online&&!busy)};
  const go=async slot=>{
   await hit('#play');await hit('#modes button[data-slot="'+slot+'"]');
   await p.waitForFunction(slot=>S.game.bundle===slot&&nativeViews.ready(S.game.mode),slot);
   assert.equal(s.game.bundle,slot);assert.equal(await $('#modes').isVisible(),false);
   assert.equal(await $('#play b').textContent(),list.items.find(i=>i.slot===slot).name);
   assert.equal(await $('#modes [aria-selected=true]').getAttribute('data-slot'),String(slot))
  };
  const expectText=async text=>{await p.waitForFunction(t=>!busy&&document.querySelector('.packNotice').textContent.includes(t),text)};
  const card='#packList .packRow[data-id="test.garden"]';
  const option=i=>$(card+' .packActions button').nth(i);
  const ok=()=>p.once('dialog',d=>d.accept());
  async function upload(key,add=true){
   const picker=p.waitForEvent('filechooser');await hit(add?'#packAdd':option(1));
   if(!add)ok();
   await (await picker).setFiles({name:key+'.zip',mimeType:'application/zip',buffer:files[key]||Buffer.alloc(bank?4194305:1048577)})
  }
  await hit('#previewFold');
  assert.equal(await $('#modes button').count(),9);
  assert.equal(await $('#nav button').count(),5);
  assert.equal(await $('#pets,#box,#add,#tab-pets').count(),0);
  assert.doesNotMatch(await $('#pane').textContent(),/投放生物|缸中宠物|仓库/);
  await hit('#tab-components');
  const art=Buffer.from(await p.evaluate(()=>{
   const c=document.createElement('canvas');c.width=128;c.height=64;
   const ctx=c.getContext('2d');ctx.fillStyle='#f00';ctx.fillRect(0,0,128,64);
   return c.toDataURL().split(',')[1]
  }),'base64');
  for(let n=0;n<2;n++){
   await $('#propFile').setInputFiles({name:'我的点缀'+n+'.png',mimeType:'image/png',buffer:art});
   await p.waitForFunction(n=>!busy&&S.bundles.decor[n]&&document.querySelector('#propStock [data-picture="'+(30+n)+'"]').style.backgroundImage,n);
   assert.equal(list.decor[n],'我的点缀'+n);
   assert.equal(s.game.refs[2],0);assert.equal(s.game.props.length,0)
  }
  assert.ok(await $('#propUpload').isDisabled());
  await hit('#tab-interact');await hit('#propKinds button:last-child');
  await hit('#props [data-accent="31"]');assert.equal(s.game.props[0][0],31);
  assert.equal(await $('#props [data-accent="31"]').getAttribute('aria-pressed'),'true');
  await hit('#tab-components');ok();await hit('#propStock [data-accent="31"] button');
  assert.equal(list.decor[1],'');assert.equal(s.game.props.length,0);
  ok();await hit('#propStock [data-accent="30"] button');
  await hit('#stockKinds button:first-child');ok();await hit('#propStock [data-accent="2"] button');
  assert.equal(list.hidden,4);assert.ok(await $('#props [data-accent="2"]').evaluate(b=>b.hidden));
  // 位 34 和 2 的低五位都等于 2。高位不能误删低位，恢复时也要独立。
  await hit('#stockKinds button:nth-child(5)');ok();await hit('#propStock [data-accent="34"] button');
  assert.equal(list.hidden,4+2**34);
  await hit('#propRestore summary');await hit('#propRestore button:first-child');
  assert.equal(list.hidden,2**34);
  await hit('#stockKinds button:first-child');assert.ok(await $('#propStock [data-accent="2"]').isVisible());
  await hit('#stockKinds button:nth-child(5)');assert.ok(await $('#propStock [data-accent="34"]').isHidden());
  await hit('#propRestore button');assert.equal(list.hidden,0);
  await hit('#stockKinds button:first-child');
  await hit('#tab-layout');
  const scenes=()=>$('#themes button').evaluateAll(nodes=>nodes.map(b=>+b.dataset.bg));
  for(const slot of [1,2,3,4,5,6,7,8,0]){
   const item=list.items[slot];
   if(slot===3)Object.assign(item,{artMask:0b101001,custom:0b100010});
   if(slot===4)item.custom=1;
   if(slot===8)item.artMask=0b110011101;
   await go(slot);
   if(slot===3){
    assert.deepEqual(await scenes(),[0,3,5,6,7,8]);
    assert.deepEqual(await $('#themes button').allTextContents(),['晨光书房','阳光草坪','星夜营地','空白','纯白','纯黑']);
    // 包内第 5 号图在页面上排第三，缺失的第 1 号即使标记为自定义也不得请求。
    await $('#themes .worldThumb').nth(2).scrollIntoViewIfNeeded();
    await p.waitForFunction(()=>document.querySelector('#themes [data-bg="5"] i')?.style.backgroundImage.includes('image/png'));
    assert.ok(await $('#themes .worldThumb').nth(1).evaluate(b=>b.style.backgroundImage.includes('image/webp')));
    await hit($('#themes button').nth(2));assert.equal(s.game.bg,5);
    assert.equal(await $('#themes .sel').textContent(),'星夜营地');
    // 同目录版本恢复全图、重新精简与回滚，保证自定义缩略图和选中态都按原号复原。
    item.artMask=0;item.custom=0;await p.evaluate(()=>refresh());
    assert.deepEqual(await scenes(),[0,1,2,3,4,5,6,7,8]);
    assert.ok(await $('#themes .worldThumb').nth(5).evaluate(b=>b.style.backgroundImage.includes('image/webp')));
    item.artMask=32;await p.evaluate(()=>refresh());
    assert.deepEqual(await scenes(),[5,6,7,8]);assert.equal(await $('#themes .sel').textContent(),'星夜营地');
    delete item.artMask;await p.evaluate(()=>refresh());assert.equal((await scenes()).length,9)
   }
   if(slot===8){
    assert.deepEqual(await scenes(),[0,2,3,4,7,8,10,11,12]);
    const groups=[['天安门','万里长城'],['阿弥陀佛','观音菩萨'],['耶稣','彩窗圣堂'],['空白','纯白','纯黑']];
    for(const [i,labels] of groups.entries()){
     await hit($('#faithGroups button').nth(i));
     assert.deepEqual(await $('#themes button:visible').allTextContents(),labels);
     await hit($('#themes button:visible').last());assert.equal(s.game.bg,[2,4,8,12][i]);
     assert.equal(await $('#themes .sel:visible').textContent(),labels.at(-1))
    }
    item.artMask=1;await p.evaluate(()=>refresh());
    assert.deepEqual(await $('#faithGroups button:visible').allTextContents(),['红色纪念','素色'])
   }
   if(slot===4){
    const node=$('#themes .worldThumb').first();await node.scrollIntoViewIfNeeded();
    await p.waitForFunction(()=>document.querySelector('#themes .worldThumb')?.style.backgroundImage.includes('image/png'));
    assert.equal(await $('#themes .worldThumb').nth(1).evaluate(b=>b.style.backgroundImage.includes('image/webp')),true)
   }
  }
  await hit('#tab-global');await hit('#bundleBox .packHead');
  assert.equal(await $('#packList .packRow').count(),9);
  assert.equal(await $('.packSwitch:disabled').count(),1);
  await hit('#screenBox .panelFold');assert.ok(await $('#packAdd').isEnabled());
  await upload('too-big');await expectText('不超过');assert.equal(uploads,0);
  if(bank){
   assert.match(await $('#bankInfo').textContent(),new RegExp(s.bank.layout));
   await upload('bankCommon');await expectText('公共资源需在电脑');
   await upload('bankMismatch');await expectText('固件布局不同');assert.equal(uploads,0)
  }
  reject=409;await upload('garden');await expectText('目录或剩余空间');assert.equal(list.items.length,9);
  hold=true;await upload('garden');
  await p.waitForFunction(()=>busy);assert.ok(await $('#packAdd').isDisabled());assert.ok(await $('#play').isDisabled());
  for(let i=0;i<250&&typeof hold!=='function';i++)await p.waitForTimeout(20);
  assert.equal(typeof hold,'function','浏览器没有发出包上传请求');
  hold();hold=null;await expectText('安装完成');
  assert.equal(await $('#modes button').count(),10);
  assert.equal(await $('#packList .packRow').count(),10);
  assert.equal(await $('#packSpace').evaluate(b=>b.value),list.total-list.free);
  assert.ok(await $('#play').isEnabled());
  await hit(card+' summary');await hit(option(0));
  assert.equal(await $('#play b').textContent(),'测试小花园');
  assert.ok(await option(0).isDisabled());assert.equal(s.game.mode,2);
  await hit('#tab-interact');
  const sound=!!s.sound;
  for(const [id,type,index] of [[0,0,8],[0,0,1],[1,1,0],[1,3,0]]){
   if(id===1&&!sound)continue;
   const selector='#refGroup'+id;
   if(!await $(selector).isVisible())await hit('[aria-controls="refGroup'+id+'"]');
   const section=$(selector+' input[data-type="'+type+'"][value="'+index+'"]').locator('xpath=ancestor::details[not(@open)]');
   if(await section.count())await hit(section.locator('summary'));
   await hit(selector+' input[data-type="'+type+'"][value="'+index+'"]')
  }
  await hit('#localProp input');assert.deepEqual(s.game.refs,[258,+sound,0,+sound,1]);
  await go(2);assert.deepEqual(s.game.refs,[0,0,0,0,0]);assert.equal(await $('.triggerChoices input:checked').count(),0);
  await go(custom);assert.equal(await $('.triggerChoices input:checked').count(),sound?4:2);assert.ok(await $('#localProp input').isChecked());
  await hit('#tab-global');
  if(!touch){
   const download=p.waitForEvent('download');await hit(option(2));
   assert.equal((await download).suggestedFilename(),'test.garden-1.0.0.zip');assert.equal(downloaded,1)
  }
  await upload('wrong',false);await expectText('包无效');assert.equal(list.undo,-1);
  await upload('upgrade',false);await expectText('更新完成');assert.equal(list.undo,custom);
  assert.match(await $(card).textContent(),/1\.0\.1/);
  assert.equal(await $('#localProp input[data-type="4"]').count(),0);
  assert.equal(await $('#modes button').count(),10);
  ok();await hit($('.packUndo button').first());assert.match(await $(card).textContent(),/1\.0\.0/);
  assert.equal(await $('#localProp input[data-type="4"]').count(),1);
  for(const [width,height] of (touch?[[834,1194],[1194,834]]:[[320,640],[360,720],[430,860],[1440,880]])){
   await p.setViewportSize({width,height});
   assert.ok(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1&&$('pane').scrollWidth<=$('pane').clientWidth+2),String(width));
   await go(3);await go(custom)
  }
  ok();await hit($('.packUndo button').last());assert.equal(list.undo,-1);
  p.once('dialog',d=>d.dismiss());await hit(option(3));assert.equal(list.items.length,10);
  ok();await hit(option(3));assert.equal(list.items.length,9);assert.equal(await $('#modes button').count(),9);
  assert.equal(await $('#play b').textContent(),'赛博鱼缸');
  await hit('#packList .packRow:first-child summary');
  ok();await hit('#packList .packRow:first-child .packRemove');
  assert.equal(await $('#play b').textContent(),'赛博烟花');assert.equal(await $('#modes button').count(),8);
  if(bank){
   const before=uploads;
   ok();await upload('bankRaw');await expectText('安装完成');
   assert.equal(uploads,before+1);assert.equal(installed[0],'aquarium');
   assert.equal(await $('#modes button').count(),9)
  }
  installed=[];rebuild();await p.evaluate(()=>refresh());assert.ok(await $('#play').isDisabled());
  assert.ok(await $('#references').evaluate(el=>el.hidden));assert.equal(await $('#play b').textContent(),fishApi?'请先安装玩法':'基础鱼缸');
  await upload('garden');await expectText('安装完成');assert.equal(await $('#play b').textContent(),'测试小花园');
  assert.equal(await $('#modes button').count(),1);assert.ok(await $('#play').isEnabled());
  list.ready=0;list.items=[];s.game.bundle=255;await p.evaluate(()=>refresh());
  assert.ok(await $('#packAdd').isDisabled());assert.ok(await $('#play').isDisabled());
  assert.match(await $('.packNotice').textContent(),/只读/);
  console.log(touch?'WebKit iPad':'Chromium 手机及桌面','9 个原生主题 + 自定义 ZIP，目录同步、互动引用、更新、回滚、删除与重装 OK')
 }
 return {manage,transfer,run}
}
