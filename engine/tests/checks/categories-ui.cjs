// node engine/tests/checks/categories-ui.cjs <小智有声版构建目录>
// 运行真正的构建页面。网络断开，设备端点全由本进程模拟。
'use strict';
const assert=require('node:assert/strict'),fs=require('node:fs'),{resolve}=require('node:path');
const {chromium}=require('playwright-core');
const html=fs.readFileSync(resolve(process.argv[2],'web/index.html'),'utf8');
assert.ok(html.includes('id="tab-plugins"')&&html.includes('classUI')&&html.includes('#classEditor[open]'),'需要构建后的有声版控制台');
const game={bundle:10,mode:9,ready:1,bg:0,style:0,extra:1,mask:1,refs:[0,0,0,0,0],props:[],fxMask:0,fest:0,
 scene:{bg:['花园'],style:['晨光'],elements:['兰花'],actions:'浇水 施肥 修剪 换盆 播种 晒太阳 喷雾 收集'.split(' '),
 labels:['水分','阳光','能量'],values:[100,100,100],fault:0}};
const state={game,classRev:0,scene:0,style:0,locked:1,live:0,dynamic:1,automatic:0,saved:1,assets:1,
 angle:0,brightness:70,nearby:[],tank:[],quiet:{enabled:0,synced:1,periods:Array(6).fill(null)},
 bundles:{viewApi:1,playAbi:1,scope:2,ready:1,revision:1,free:1984000,total:3000000,undo:-1,reserved:0,
 private:[1<<17,1<<12],items:[{slot:10,mode:9,name:'花园',id:'demo.garden',version:'1.0.0',bytes:3000,custom:1}]},
 notes:{enabled:1,mask:1,effective:1,follow:0,rev:1,playing:-1,folder:0,next:0,wait:30,minutes:1,count:1,writable:true},
 sound:{names:['泡泡','烟花',,,,,,,,,,'自录','私有声音'],free:3000000,total:3000000,enabled:1,volume:30,minutes:5,mask:1,playing:-1,wait:0,
 alarm:{enabled:0,minute:360,seconds:30,clip:0,ringing:0,synced:true,active:-1,limit:8,rev:1,year:2026,firstYear:2025,lastYear:2027},alarms:[]}};
const stream={phase:'idle',station:-1,rate:44100,kbps:128,error:'',retries:0,minutes:0,remaining:0,radioRev:1,
 stations:[{id:15,ref:12345,name:'英语·测试台',url:'https://radio.invalid/test',pinned:false,plays:9}]};
const services={abi:1,free:4096,heap:60000,psram:4194304,items:['voice','radio','calendar','tts'].map(id=>({
 id,name:id,installed:true,running:id==='radio',auto:false,bytes:1024,capacity:4096,version:'4.0.0',error:''}))};
const names=Array.from({length:18},(_,i)=>'提示组'+i),lists=names.map(n=>['第一条'+n]);
const errors=[],db={rev:0,data:[null,null,null]};
(async()=>{
 const browser=await chromium.launch({executablePath:process.env.CHROME_PATH,args:['--disable-background-networking','--no-proxy-server']});
 try{
  const p=await browser.newPage({viewport:{width:320,height:710},offline:true,hasTouch:true});
  p.setDefaultTimeout(5000);p.on('pageerror',e=>{errors.push(e.message);console.error(e.stack)});
  p.on('dialog',d=>d.accept());
  let moved=false,conflict=false;
  await p.route('**/*',async route=>{
   const req=route.request(),u=new URL(req.url()),post=req.method()==='POST';
   assert.equal(u.origin,'http://box.invalid');
   const reply=json=>route.fulfill({json});
   switch(u.pathname){
    case '/':return route.fulfill({body:html,contentType:'text/html; charset=utf-8'});
    case '/state':return req.headers()['x-pin']==='012345'?reply(state):route.fulfill({status:401});
    case '/notes':
     if(post){
      assert.deepEqual([...req.postDataBuffer()],[128,1,0,0,0,0,0,1]);
      lists[1].push(lists[0].shift());state.notes.rev++;moved=true;return reply(state)
     }
     return reply({rev:state.notes.rev,names,lists,defaults:lists,custom:lists.map(n=>n.map(()=>0))});
    case '/categories':
     assert.equal(req.headers()['x-pin'],'012345');
     if(post){
      if(conflict)return route.fulfill({status:409});
      assert.equal(req.headers()['x-lagoon'],'1');
      const [rev,text]=req.postData().split('\n');assert.equal(+rev,db.rev);
      db.data=JSON.parse(text);state.classRev=++db.rev
     }
     return reply(db);
    case '/plugins':return reply(services);
    case '/addons':return reply({api:1,capacity:8,maxZip:98304,free:1237600,items:[]});
    case '/radio':
     if(post){assert.match(req.postData(),/^save\n15\n/);stream.radioRev++}
     return reply(stream);
    default:return route.fulfill({body:Buffer.alloc(115200),contentType:'application/octet-stream'})
   }
  });
  const $=q=>p.locator(q),tap=q=>$(q).tap(),title=q=>$(q).textContent();
  const saved=async()=>{await tap('#classEditor .primary');await $('#classEditor').waitFor({state:'detached'})};
  const open=async id=>{await tap('#'+id+'ClassEdit');await $('#classEditor').waitFor()};
  const add=async label=>{await $('.classForm input').fill(label);await tap('.classForm button:first-of-type')};
  async function load(){
   await p.goto('http://box.invalid/');
   await $('#pin').fill('012345');await $('#pin').press('Enter');
   await p.waitForFunction(()=>!busy&&online&&classUI.rev>=0&&library);
   await tap('#tab-components')
  }
  await load();
  await open('sound');await add('星空');
  assert.match(await title('.classEnd small'),/重复/);
  await add('我的声音');await tap('.classNav button:last-child');
  assert.ok(!(await title('.classRows')).includes('私有声音'));
  await $('.classLine select').first().selectOption({label:'我的声音'});
  assert.ok(await $('#classEditor').evaluate(e=>[e,...e.querySelectorAll('.classLine,.classMain')].every(r=>r.scrollWidth<=r.clientWidth+2)));
  await saved();assert.equal(db.data[1][0].at(-1),'我的声音');
  assert.deepEqual(db.data[1][2],[['s0',7]]);
  assert.match(await title('#clipInventory'),/我的声音/);
  await open('note');await add('我的声音');await tap('.classNav button:last-child');
  assert.ok(!(await title('.classRows')).includes('提示组17'));
  await $('.classLine select').first().selectOption({label:'我的声音'});
  await saved();assert.deepEqual(db.data[0][2],[['n0',4]]);
  assert.match(await title('#noteInventory'),/我的声音/);
  await open('sound');await tap('[aria-label="改名 我的声音"]');await add('晚安');await saved();
  assert.equal(db.data[0][0].at(-1),'我的声音');assert.equal(db.data[1][0].at(-1),'晚安');
  await open('sound');await tap('[aria-label="删除分类 晚安"]');await saved();
  assert.match(await title('#clipInventory'),/未分类/);assert.match(await title('#clipInventory'),/泡泡/);
  await p.evaluate(()=>openGroup(0));await tap('.noteMore');
  await $('.moveNote').selectOption('1');await $('#noteEditor').waitFor({state:'hidden'});
  assert.ok(moved);assert.deepEqual(lists[1],['第一条提示组1','第一条提示组0']);
  await tap('#tab-plugins');await $('#station15').waitFor();await open('radio');
  await add('晨间');await tap('.classNav button:last-child');
  await $('.classLine select').first().selectOption({label:'晨间'});await saved();
  assert.deepEqual(db.data[2][2],[['r12345',7]]);assert.match(await title('#station15'),/晨间/);
  await tap('#station15 button:nth-child(4)');assert.equal(await $('#stationClass').inputValue(),'7');
  await $('#stationClass').selectOption({label:'知识'});await tap('#radioSave');await $('#radioEditor').waitFor({state:'hidden'});
  assert.match(await title('#station15'),/知识/);
  assert.equal(stream.stations[0].plays,9);assert.equal(state.sound.mask,1);assert.equal(state.notes.mask,1);
  await load();assert.match(await title('#clipInventory'),/未分类/);assert.match(await title('#noteInventory'),/我的声音/);
  await open('note');await add('临时');conflict=true;
  await tap('#classEditor .primary');await p.waitForFunction(()=>document.querySelector('.classEnd small')?.textContent.includes('另一页面'));
  assert.ok(!db.data[0][0].includes('临时'));assert.deepEqual(errors,[]);
  console.log('categories: mobile UI, three scopes, private filtering, note transfer, radio edit, conflict, reload OK')
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
