// 只访问本机目录中的网页。设备响应和宠物存档均在内存中模拟。
const {chromium}=require('playwright-core');
const assert=require('node:assert/strict');
const {resolve}=require('node:path');
const web=resolve(process.argv[2]||process.cwd(),'web');

async function check(browser,width,setup){
 const mobile=width<840;
 const p=await browser.newPage({viewport:{width,height:800},hasTouch:mobile,isMobile:mobile,locale:'zh-CN'});
 const problems=[],posted=[];
 p.on('pageerror',e=>problems.push(e.message));
 p.on('dialog',d=>d.accept());
 p.setDefaultTimeout(4500);
 const tank=[0,1,2,3,4,7,14,15,18].map((k,i)=>[i+1,k,i,2,1,10,55,i===8?'九号小丑鱼':'']);
 const box=Array.from({length:19},(_,i)=>[i+10,i,0,1,0,6,50,'']);
 const state={scene:16,style:0,activity:0,automatic:true,visiting:false,caught:0,escaped:0,result:0,kind:0,reply:0,demo:0,design:0,clock:0,cycle:0,whale:0,sleep:0,shake:0,synced:0,setup,net:setup?0:2,ip:setup?'':'192.168.100.101',oxygen:100,air:1,meeting:0,angle:0,mirror:0,brightness:100,locked:0,saved:1,assets:1,scan:0,nearby:[],tankLimit:9,boxLimit:20,tank,box};
 await p.route('**/*',async route=>{
   const r=route.request(),url=new URL(r.url()),path=url.pathname;
   if(url.origin!=='http://aquarium.test'){problems.push('意外外部访问 '+url.origin);return route.abort()}
   if(r.method()==='POST'){
    const body=r.postData(),[op,a,b,c,d]=body.split('\n');
    if(op!=='sync')posted.push(body);
    if(path!=='/control')problems.push('意外提交 '+path);
    if(op==='admit'){
      const old=tank.findIndex(q=>q[0]===+c);
      if(old<0||tank.length!==9||box.length>=20)return route.fulfill({json:{...state,reply:5}});
      box.push(...tank.splice(old,1));tank.push([29,+a,+b,1,0,6,40,d]);
    }else if(op==='scene')state.scene=+a;
    else if(op==='style')state.style=+a;
    else if(op==='demo')state.demo=30*(+a);
    else if(op==='sync')state.synced=1;
    else problems.push('意外指令 '+op);
    return route.fulfill({json:state});
   }
   if(path==='/state')return route.fulfill({json:state});
   if(path==='/screen')return route.fulfill({body:Buffer.alloc(115200)});
   return route.fulfill({path:resolve(web,path==='/'?'index.html':path.slice(1))});
 });
 const click=sel=>p.locator(sel).click();
 const fits=async panel=>assert.equal(await p.evaluate(()=>document.documentElement.scrollWidth),width,width+'px '+panel+' 出现横向滚动');
 await p.goto('http://aquarium.test/');await p.waitForFunction(()=>online);
 await fits('鱼缸');

 await click('[data-tab=settings]');
 assert.equal(await p.isVisible('#join'),setup);
 assert.deepEqual(await p.locator('#settings h2').allTextContents(),['家庭网络','直连鱼缸','六位访问码']);
 const cards=await p.locator('#settings .panel').evaluateAll(nodes=>nodes.map(n=>n.getBoundingClientRect().toJSON()));
 assert.equal(cards.length,3);
 cards.forEach((r,i)=>{
  assert(r.width>0&&r.height>0&&r.left>=0&&r.right<=width);
  assert.equal(r.left,cards[0].left);assert.equal(r.width,cards[0].width);
  if(i)assert(r.top>cards[i-1].bottom,'设置卡片应逐张纵向排列');
 });
 await fits('设置');

 await click('[data-tab=layout]');
 assert.equal(await p.locator('#onlyValley,#valley').count(),0);
 assert.deepEqual(await p.locator('#categories button').allTextContents(),
                  ['字符背景','像素背景','星露谷背景','仿真背景','生态草缸','深海探照','珊瑚表盘']);
 assert.deepEqual(await p.locator('#styles button').evaluateAll(bs=>bs.map(b=>[+b.dataset.style,b.lastChild.textContent])),
                  [[0,'仿真'],[1,'电子鱼'],[2,'像素'],[5,'星露谷'],[3,'Q 版'],[4,'字符'],[6,'生态草缸'],[7,'深海探照'],[8,'珊瑚表盘']]);
 await fits('布置');
 const choose=async(selector,scene,style)=>{
  await click(selector);
  await p.waitForFunction(([n,k])=>S.scene===n&&S.style===k&&!busy,[scene,style]);
  assert.equal(await p.locator('#themes .sel').getAttribute('data-scene'),String(scene));
  assert.equal(await p.locator('#styles .sel').getAttribute('data-style'),String(style));
  await p.waitForFunction(()=>document.querySelector('#themes .sel img')?.naturalWidth>0);
 };
 await choose('#meadow',24,0);
 await choose('[data-style="5"]',24,5);
 await click('#classic');await choose('[data-scene="4"]',4,5);
 for(const [name,scene,style] of [['garden',25,6],['abyss',26,7],['lagoon',27,8]]){
  await choose('#'+name,scene,style-1);
  await choose('[data-style="'+style+'"]',scene,style);
 }
 await choose('[data-style="7"]',27,7);
 await fits('背景与画风混搭');

 await click('[data-tab=pets]');
 assert.equal(await p.innerText('#tcount'),'缸中宠物 9 / 9');
 assert.equal(await p.innerText('#bcount'),'仓库 19 / 20');
 assert.equal(await p.locator('#tank .pet').count(),9);
 assert.equal(await p.locator('#arrivals button').count(),6);
 const rows=await p.locator('#arrivals i').first().evaluate(async el=>{
  const css=getComputedStyle(el),pic=new Image();
  pic.src=css.backgroundImage.match(/url\(["']?([^"')]+)/)[1];await pic.decode();
  return [pic.naturalHeight*20/pic.naturalWidth,css.backgroundPositionY];
 });
 assert.deepEqual(rows,[9,'87.5%'],'试映入口应显示当前画风的宠物');
 const before=JSON.stringify([tank,box]);
 await click('#demoAction');
 await p.waitForFunction(()=>S.demo===30&&tab==='home');
 assert.equal(await p.innerText('#caption'),'珊瑚表盘 · 深海探照');
 assert(await p.isVisible('#stopDemo'));
 await click('#stopDemo');await p.waitForFunction(()=>!S.demo);
 assert.deepEqual(posted.slice(-2),['demo\n1','demo\n0']);
 assert.equal(await p.innerText('#caption'),'珊瑚表盘 · 深海探照');
 assert.equal(await p.evaluate(()=>JSON.stringify([S.tank,S.box])),before);

 await click('[data-tab=pets]');await click('#arrivals button:last-child');
 assert.equal(await p.locator('#replace option').count(),10);
 assert(await p.isDisabled('#save'));await p.selectOption('#replace','9');assert(await p.isEnabled('#save'));
 await p.fill('#name','浪花');await click('#save');await p.waitForFunction(()=>S.box.length===20&&!$('sheet').open);
 assert.equal(posted.at(-1),'admit\n19\n0\n9\n浪花');
 assert.equal(await p.innerText('#tcount'),'缸中宠物 9 / 9');
 assert.equal(await p.innerText('#bcount'),'仓库 20 / 20');
 assert.equal(await p.locator('#tank .pet').count(),9);
 assert.equal(await p.locator('#box .pet').count(),20);
 assert.equal(await p.locator('#tank b').last().innerText(),'浪花');
 assert.equal(await p.locator('#box b').last().innerText(),'九号小丑鱼');
 await fits('满缸满仓');
 assert.match(await p.innerText('#tip'),/鱼缸和仓库都已满/);
 await click('#box button:last-child');assert.equal(await p.inputValue('#name'),'九号小丑鱼');
 assert(await p.isDisabled('#move'));assert.equal(await p.innerText('#move'),'鱼缸已满');await click('#close');
 await click('#tank button:last-child');
 assert(await p.isDisabled('#move'));assert.equal(await p.innerText('#move'),'仓库已满');await click('#close');
 await click('#add');await p.selectOption('#replace','1');
 assert(await p.isDisabled('#save'));assert.match(await p.innerText('#storeNote'),/仓库已满/);
 assert.deepEqual(problems,[]);
 console.log(width+'px '+(setup?'热点':'局域网')+' 通过设置竖排、背景与画风混搭、试映和 9+20 容量检查');
 await p.close();
}

(async()=>{
 const browser=await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH||undefined,args:['--no-proxy-server','--disable-background-networking','--disable-sync']});
 try{
  await Promise.all([check(browser,320,true),check(browser,390,false),check(browser,1200,false),check(browser,1200,true)]);
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exit(1)});
