// 只访问本机目录中的网页。设备、宠物存档、城市搜索和手机定位均在内存中模拟。
const {chromium}=require('playwright-core');
const assert=require('node:assert/strict');
const {resolve}=require('node:path');
const web=resolve(process.argv[2]||process.cwd(),'web');

// 保持与固件 widgets::select 的交互一致，关闭时保留位置，重开时避开已占用的位置。
function widget(state,kind,pos){
 const slots=state.positions,bit=1<<kind;
 if(pos===6){state.widgetMask&=~bit;return}
 const owner=n=>slots.findIndex((v,i)=>i!==kind&&v===n&&(state.widgetMask&(1<<i)));
 let old=slots[kind];
 if(owner(old)>=0)for(old=0;owner(old)>=0;old++){}
 if(pos===7)pos=old;
 const swap=owner(pos);
 if(swap>=0)slots[swap]=old;
 slots[kind]=pos;
 state.widgetMask|=bit;
}

async function widgets(p,origin,posted,searches,setup,fits){
 const keys=['clock','weather','calendar'],rows=p.locator('#widgets .widgetRow');
 const select=i=>rows.nth(i).locator('select');
 const places=()=>rows.locator('select').evaluateAll(s=>s.map(el=>+el.value));
 const toggle=async(i,on)=>{
  await p.click('#'+keys[i]);
  await p.waitForFunction(([i,on])=>!busy&&!!(S.widgetMask&(1<<i))===on&&(!on||S.synced),[i,on]);
  assert.equal(await p.getAttribute('#'+keys[i],'aria-checked'),String(on));
  assert.equal(await select(i).isEnabled(),on);
  assert.equal(posted.at(-1),'widget\n'+i+'\n'+(on?7:6));
 };
 const move=async(i,pos)=>{
  await select(i).selectOption(String(pos));
  await p.waitForFunction(([i,pos])=>!busy&&S.positions[i]===pos,[i,pos]);
  assert.equal(posted.at(-1),'widget\n'+i+'\n'+pos);
 };
 assert.deepEqual(await rows.locator('h3').allTextContents(),['时间','天气','日期星期']);
 assert.equal(await p.locator('.widgetRow .wSwitch[aria-checked=true]').count(),0);
 assert.equal(await p.isVisible('#weatherOptions'),false);
 assert.deepEqual(await places(),[2,0,1]);
 for(let i=0;i<3;i++){
  assert.equal(await p.getAttribute('#'+keys[i],'aria-checked'),'false');
  assert(await select(i).isDisabled());
  assert.deepEqual(await select(i).locator('option').evaluateAll(opts=>opts.map(o=>[+o.value,o.textContent,o.disabled])),
   ['左上','上中','右上','左下','下中','右下'].map((label,k)=>[k,label,false]));
 }
 await toggle(0,true);
 for(const pos of [0,1,3,4,5,2])await move(0,pos);
 await toggle(1,true);await toggle(2,true);
 assert.equal(await p.locator('.widgetRow .wSwitch[aria-checked=true]').count(),3);
 assert(await p.isVisible('#weatherOptions'));
 for(let i=0;i<3;i++)await move(i,i+3);
 assert.deepEqual(await places(),[3,4,5]);
 await move(0,4);
 assert.deepEqual(await places(),[4,3,5]);
 assert.match(await p.innerText('#toast'),/已交换/);
 await fits('组件已开启');

 // HTTP 路径被浏览器限制。HTTPS 下先模拟定位不可用，再提供浏览器授权的虚拟地点。
 const secure=origin.startsWith('https:');
 assert.equal(await p.evaluate(()=>isSecureContext),secure);
 if(secure){
  await p.context().grantPermissions(['geolocation'],{origin});
  await p.context().setGeolocation(null);
 }
 await p.click('#locate');
 await p.waitForSelector('#cityName');
 assert.match(await p.innerText('#weatherMessage'),secure?/未获得定位/:/浏览器限制/);
 await p.fill('#cityName','杭州市');await p.click('#citySearch button');
 await p.waitForSelector('#cityResults button:nth-child(2)');
 assert.deepEqual(searches,[['杭州','zh']]);
 assert.equal(await p.isVisible('#clearPlace'),false);
 assert.equal(await p.innerText('#cityResults button:nth-child(2)'),'杭州 · 浙江省 · 中国');
 await fits('中文城市搜索');
 const overflowing=await p.locator('#widgets, .widgetRow, #weatherOptions, #cityResults button, #citySearch')
   .evaluateAll(nodes=>nodes.filter(el=>el.scrollWidth>el.clientWidth+1).map(el=>el.id||el.className));
 assert.deepEqual(overflowing,[],'组件卡片或城市搜索出现横向溢出');
 await p.click('#cityResults button:nth-child(2)');
 await p.waitForFunction(()=>!busy&&S.weather.place==='杭州'&&$('cityPanel').hidden);
 assert.equal(posted.at(-1),'place\n12027\n30016\n杭州');
 assert.equal(await p.innerText('#placeName'),'杭州');
 assert.match(await p.innerText('#weatherStatus'),setup?/未连接家庭网络.*--/:/多云.*23 °C/);
 await fits('手动选择城市');
 const clear=async()=>{
  await p.click('#clearPlace');
  await p.waitForFunction(()=>!busy&&!S.weather.place&&$('clearPlace').hidden);
  assert.equal(posted.at(-1),'forgetPlace');
  assert.equal(await p.inputValue('#cityName'),'');
  assert.equal(await p.innerText('#placeName'),'设置天气地点');
 };
 await clear();
 if(secure){
  await p.context().setGeolocation({latitude:-33.8649,longitude:151.2094,accuracy:20});
  await p.click('#locate');
  await p.waitForFunction(()=>!busy&&S.weather.place==='手机定位');
  assert.equal(posted.at(-1),'place\n5614\n33121\n手机定位');
  assert.equal(await p.innerText('#placeName'),'手机定位');
  assert.equal(searches.length,1);
  await fits('授权定位');
  await clear();
 }
 await p.click('#chooseCity');
 assert(await p.isVisible('#cityName'));
 await toggle(1,false);
 assert.equal(await p.isVisible('#weatherOptions'),false);
 await toggle(1,true);
 assert.equal(await p.isVisible('#cityName'),false);
 assert.deepEqual(await places(),[4,3,5]);
 for(let i=0;i<3;i++)await toggle(i,false);
 assert.equal(await p.locator('.widgetRow .wSwitch[aria-checked=true]').count(),0);
 await fits('组件已关闭');
}

async function check(browser,width,setup,secure=false){
 const origin=(secure?'https':'http')+'://aquarium.test';
 const mobile=width<840;
 const p=await browser.newPage({viewport:{width,height:800},hasTouch:mobile,isMobile:mobile,locale:'zh-CN',timezoneId:'Asia/Shanghai'});
 const problems=[],posted=[],searches=[],sync=[];
 p.on('pageerror',e=>problems.push(e.message));
 p.on('dialog',d=>d.accept());
 p.setDefaultTimeout(4500);
 const tank=[0,1,2,3,4,7,14,15,18].map((k,i)=>[i+1,k,i,2,1,10,55,i===8?'九号小丑鱼':'']);
 const box=Array.from({length:19},(_,i)=>[i+10,i,0,1,0,6,50,'']);
 const state={scene:16,style:0,activity:0,automatic:true,visiting:false,caught:0,escaped:0,result:0,kind:0,reply:0,demo:0,design:0,clock:0,cycle:0,whale:0,sleep:0,shake:0,synced:0,
  styleCycle:0,sceneMinutes:60,styleMinutes:30,notes:{mask:4,minutes:5,shuffle:0,rev:1,enabled:0,folder:2,direction:4,count:8,wait:300,next:0,playing:-1,index:-1,heading:-1,writable:1},
  widgetMask:0,positions:[2,0,1],weather:{place:'',status:0,code:-1,temp:0,age:-1},
  setup,net:setup?0:2,ip:setup?'':'192.168.100.101',oxygen:100,air:1,meeting:0,angle:0,mirror:0,brightness:100,locked:0,saved:1,assets:1,scan:0,nearby:[],tankLimit:9,boxLimit:20,tank,box};
 await p.route('**/*',async route=>{
   const r=route.request(),url=new URL(r.url()),path=url.pathname;
   if(url.origin==='https://geocoding-api.open-meteo.com'&&path==='/v1/search'&&r.method()==='GET'){
    searches.push([url.searchParams.get('name'),url.searchParams.get('language')]);
    if(r.headers().referer||r.headers()['x-pin'])problems.push('城市检索不应包含设备地址或访问码');
    return route.fulfill({headers:{'Access-Control-Allow-Origin':origin},json:{results:[
     {name:'杭州街道',admin2:'一条用于检查换行的较长行政区划名称',country:'中国',latitude:32.2,longitude:120.4},
     {name:'杭州',admin1:'浙江省',country:'中国',latitude:30.2741,longitude:120.1551}
    ]}});
   }
   if(url.origin!==origin){problems.push('意外外部访问 '+url.origin);return route.abort()}
   if(r.method()==='POST'){
    const body=r.postData(),[op,a,b,c,d]=body.split('\n');
    if(op!=='sync'&&op!=='settime')posted.push(body);
    if(path!=='/control')problems.push('意外提交 '+path);
    if(op==='admit'){
      const old=tank.findIndex(q=>q[0]===+c);
      if(old<0||tank.length!==9||box.length>=20)return route.fulfill({json:{...state,reply:5}});
      box.push(...tank.splice(old,1));tank.push([29,+a,+b,1,0,6,40,d]);
    }else if(op==='scene')state.scene=+a;
    else if(op==='style')state.style=+a;
    else if(['cycle','styleCycle','sceneMinutes','styleMinutes','air'].includes(op))state[op]=+a;
    else if(op==='auto')state.automatic=+a;
    else if(['feed','cast','visit','meet','scare','whale','hearts','treasure'].includes(op))state.activity=0;
    else if(op==='sync')state.synced=1;
    else if(op==='settime'){
     sync.push(body);
     if(!Number.isInteger(+a)||Math.abs(Date.now()/1000-a)>60||b!=='1200')problems.push('校时参数错误');
     state.synced=1;
    }else if(op==='widget'){
     if(!/^[0-2]$/.test(a)||!/^[0-7]$/.test(b))problems.push('组件参数错误');
     else widget(state,+a,+b);
    }else if(op==='place'){
     if(!(state.widgetMask&2))problems.push('天气未开启时提交地点');
     state.weather=setup?{place:c,status:2,code:-1,temp:0,age:-1}:{place:c,status:5,code:2,temp:23,age:0};
    }else if(op==='forgetPlace')state.weather={place:'',status:1,code:-1,temp:0,age:-1};
    else problems.push('意外指令 '+op);
    return route.fulfill({json:state});
   }
   if(path==='/notes')return route.fulfill({json:{rev:1,used:0,names:['我的留言','爱人表白','为自己加油','英语单词','生活关怀','晚安好梦'],lists:[[],...Array.from({length:5},()=>Array(8).fill("每天游远一点。"))]}});
   if(path==='/state')return route.fulfill({json:state});
   if(path==='/screen')return route.fulfill({body:Buffer.alloc(115200)});
   return route.fulfill({path:resolve(web,path==='/'?'index.html':path.slice(1))});
 });
 const click=sel=>p.locator(sel).click();
 const fits=async panel=>assert.equal(await p.evaluate(()=>document.documentElement.scrollWidth),width,width+'px '+panel+' 出现横向滚动');
 await p.goto(origin+'/');await p.waitForFunction(()=>online);
 await fits('鱼缸');

 await click('[data-tab=settings]');
 assert.equal(await p.isVisible('#join'),setup);
 assert.deepEqual(await p.locator('#settings h2').allTextContents(),['家庭网络','直连鱼缸','六位访问码']);
 const cards=await p.locator('#settings .panel').evaluateAll(nodes=>nodes.map(n=>n.getBoundingClientRect().toJSON()));
 assert.equal(cards.length,3);
 cards.forEach((r,i)=>{
  assert(r.width>0&&r.height>0&&r.left>=0&&r.right<=width);
  assert.equal(r.left,cards[0].left);assert.equal(r.width,cards[0].width);
  if(i)assert(r.top>=cards[i-1].bottom,'设置卡片应逐张纵向排列');
 });
 await fits('设置');

 await click('[data-tab=layout]');
 assert.equal(await p.locator('#onlyValley,#valley').count(),0);
 assert.deepEqual(await p.locator('#categories button').allTextContents(),
                  ['字符背景','像素背景','仿真背景','生态鱼缸']);
 assert.deepEqual(await p.locator('#styles button').evaluateAll(bs=>bs.map(b=>[+b.dataset.style,b.lastChild.textContent])),
                  [[0,'仿真'],[1,'电子鱼'],[2,'像素'],[5,'星露谷'],[3,'Q 版'],[4,'字符'],[6,'生态草缸'],[7,'深海探照'],[8,'珊瑚表盘']]);
 await fits('布置');
 for(const [field,id,initial,value] of [['sceneMinutes','cycle',60,77],['styleMinutes','styleCycle',30,9]]){
  assert.equal(await p.inputValue('#'+field),String(initial));
  await p.fill('#'+field,'0');await p.press('#'+field,'Enter');
  assert.equal(await p.inputValue('#'+field),String(initial));
  await p.fill('#'+field,String(value));await p.press('#'+field,'Enter');
  await p.waitForFunction(([f,v])=>S[f]===v&&!busy,[field,value]);
  assert.equal(posted.at(-1),field+'\n'+value);
  await click('#'+id);await p.waitForFunction(k=>S[k]===1&&!busy,id);
 }
 assert.equal(state.sceneMinutes,77);assert.equal(state.styleMinutes,9);
 await click('[data-tab=components]');
 await widgets(p,origin,posted,searches,setup,fits);
 await click('[data-tab=layout]');
 assert(sync.length>0,'开启时间后没有提交 settime');
 const choose=async(selector,scene,style)=>{
  await click(selector);
  await p.waitForFunction(([n,k])=>S.scene===n&&S.style===k&&!busy,[scene,style]);
  assert.equal(await p.locator('#themes .sel').getAttribute('data-scene'),String(scene));
  assert.equal(await p.locator('#styles .sel').getAttribute('data-style'),String(style));
  await p.waitForFunction(()=>document.querySelector('#themes .sel img')?.naturalWidth>0);
 };
 await choose('#garden',25,0);
 await choose('[data-style="5"]',25,5);
 await click('#classic');await choose('[data-scene="4"]',4,5);
 await choose('#garden',25,5);
 await choose('[data-style="6"]',25,6);
 await click('#classic');
 for(const [scene,style] of [[26,7],[27,8]]){
  await choose('[data-scene="'+scene+'"]',scene,style-1);
  await choose('[data-style="'+style+'"]',scene,style);
 }
 await choose('[data-style="7"]',27,7);
 await fits('背景与画风混搭');

 await click('[data-tab=pets]');
 assert.equal(await p.innerText('#tcount'),'缸中宠物 9 / 9');
 assert.equal(await p.innerText('#bcount'),'仓库 19 / 20');
 assert.equal(await p.locator('#tank .pet').count(),9);
 assert.equal(await p.locator('#arrivals,#guests,#demoAction,#stopDemo,#last,#caught,#nap').count(),0);
 assert.deepEqual(await p.locator('#nav button').allTextContents(),['宠物','布置','组件','互动','设置']);
 await click('[data-tab=interact]');
 const acts=p.locator('#interact .actions button');
 assert.deepEqual(await acts.allTextContents(),['喂食','钓鱼','鱼群','相遇','惊鱼','爱心泡泡','鲸鱼','寻宝']);
 const rects=await acts.evaluateAll(nodes=>nodes.map(b=>b.getBoundingClientRect().toJSON()));
 assert(rects[4].y>rects[0].y);
 for(let i=0;i<8;i++){
  assert.equal(rects[i].y,rects[i<4?0:4].y);assert.equal(rects[i].x,rects[i%4].x);
  await acts.nth(i).click();await p.waitForFunction(()=>!busy);
  assert.equal(posted.at(-1),['feed','cast','visit','meet','scare','hearts','whale','treasure'][i]);
 }
 assert.equal(await p.locator('#interact [role=switch]').count(),2);
 for(const key of ['air','auto']){
  await click('#'+key);await p.waitForFunction(()=>!busy);
  assert.equal(posted.at(-1),key+'\n0');
 }
 await click('[data-tab=pets]');await click('#add');await p.selectOption('#species','19');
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
 console.log(width+'px '+(setup?'热点':'局域网')+' 通过设置竖排、组件开关与位置交换、中文城市检索'+(secure?'和授权定位':'')+'、背景与画风混搭、独立分钟计时、八项互动和 9+20 容量检查');
 await p.close();
}

(async()=>{
 const browser=await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH||undefined,args:['--no-proxy-server','--disable-background-networking','--disable-sync']});
 try{
  await Promise.all([check(browser,320,true),check(browser,390,false,true),check(browser,1200,false),check(browser,1200,true)]);
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exit(1)});
