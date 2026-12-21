// 隔离访问构建目录中的 web，模拟板端留言、轮播、轮询和另一台设备的修改。
const assert=require('node:assert/strict');
const {resolve}=require('node:path');
const {chromium}=require('playwright-core');
const web=resolve(process.argv[2]||process.cwd(),'web'),origin='http://aquarium.test';

function decode(body){
 assert(body.length>=59&&body.length<=3527);
 const slot=body[0],rev=body.readUInt32LE(1),count=body[5],end=body.indexOf(0,6);
 assert(slot<=32&&count>=1&&count<=64&&end>6);
 const text=new TextDecoder('utf-8',{fatal:true}).decode(body.subarray(6,end));
 assert.equal([...text].length,count);
 assert.equal(body.length,end+1+count*51);
 for(const [i,ch] of [...text].entries()){
  const start=end+1+i*51,w=body[start];
  assert(w>=1&&w<=20);
  let ink=false;
  for(let k=0;k<400;k++)if(body[start+1+(k>>3)]&(128>>(k&7))){
   assert(k%20<w,'点阵像素超出字宽');ink=true;
  }
  assert.equal(ink,![' ','　'].includes(ch));
 }
 return {slot,rev,text};
}

async function check(browser,width){
 const mobile=width<840;
 const p=await browser.newPage({viewport:{width,height:800},isMobile:mobile,hasTouch:mobile,locale:'zh-CN'});
 const n={enabled:0,folder:2,direction:4,playing:-1,index:-1,heading:-1,rev:123,count:8,next:0,wait:300,writable:1};
 const state={scene:16,style:0,activity:0,automatic:true,visiting:false,caught:0,escaped:0,result:0,kind:0,reply:0,demo:0,design:0,clock:0,cycle:0,whale:0,sleep:0,shake:0,synced:1,
  widgetMask:0,positions:[2,0,1],weather:{place:'',status:0,code:-1,temp:0,age:-1},
  setup:false,net:2,ip:'192.168.1.100',oxygen:100,air:1,meeting:0,angle:0,mirror:0,brightness:100,locked:0,saved:1,assets:1,scan:0,nearby:[],tankLimit:9,boxLimit:20,tank:[],box:[],notes:n};
 const mine=[],lists=[mine,...Array.from({length:5},(_,f)=>Array.from({length:8},(_,i)=>'内置文案 '+(f+1)+' · '+(i+1)))];
 lists[2][1]='慢慢来，每一步都算数。';
 const errors=[],posted=[],dialogs=[];
 let polls=0,loads=0,race=false;
 function change(){n.rev++;n.count=lists[n.folder].length;if(n.next>=n.count)n.next=0}
 function control(body){
  const [op,...args]=body.split('\n'),[a,b,c]=args.map(Number);
  switch(op){
   case 'auto':state.automatic=!!a;break;
   case 'noteauto':n.enabled=a;break;
   case 'notedir':n.direction=a;break;
   case 'notefolder':n.folder=a;n.count=lists[a].length;n.next=0;n.wait=300;break;
   case 'noteplay':
    assert.equal(c,n.rev);assert(lists[a][b]);
    n.playing=a;n.index=b;n.heading=n.direction===4?1:n.direction;break;
   case 'notestop':n.playing=n.index=n.heading=-1;break;
   case 'notemove':
    assert.equal(c,n.rev);assert(mine[a]&&mine[b]);
    mine.splice(b,0,mine.splice(a,1)[0]);n.next=0;change();break;
   case 'notedelete':
    assert.equal(b,n.rev);assert(mine[a]);mine.splice(a,1);change();break;
   default:throw Error('意外控制指令 '+op);
  }
 }
 p.on('pageerror',e=>errors.push(e.message));
 p.on('dialog',d=>{dialogs.push(d.message());return d.accept()});
 p.setDefaultTimeout(7500);
 await p.route('**/*',async route=>{
  const r=route.request(),url=new URL(r.url()),path=url.pathname;
  try{
   assert.equal(url.origin,origin);
   if(r.method()==='POST'){
    assert.equal(r.headers()['x-lagoon'],'1');
    if(path==='/notes'){
     assert.equal(r.headers()['content-type'],'application/octet-stream');
     const item=decode(r.postDataBuffer());posted.push(item);
     if(race){race=false;mine[0]='另一台设备刚保存的留言';change()}
     if(item.rev!==n.rev)return route.fulfill({json:{...state,reply:9}});
     assert(n.writable);
     if(item.slot===32){assert(mine.length<32);mine.push(item.text)}
     else{assert(mine[item.slot]);mine[item.slot]=item.text}
     change();
    }else{
     assert.equal(path,'/control');
     const body=r.postData();posted.push(body);control(body);
    }
    return route.fulfill({json:state});
   }
   if(path==='/state'){polls++;return route.fulfill({json:state})}
   if(path==='/notes'){loads++;return route.fulfill({json:{rev:n.rev,lists}})}
   if(path==='/screen')return route.fulfill({body:Buffer.alloc(115200)});
   return route.fulfill({path:resolve(web,path==='/'?'index.html':path.slice(1))});
  }catch(err){errors.push(err.message);return route.abort()}
 });
 const ready=()=>p.waitForFunction(()=>online&&!busy&&!loadingNotes&&library?.rev===S.notes.rev);
 const action=async(expected,run)=>{
  const path=typeof expected==='string'?'/control':'/notes';
  const before=posted.length;
  await Promise.all([p.waitForResponse(r=>r.url()===origin+path&&r.request().method()==='POST'),run()]);
  await ready();
  assert.deepEqual(posted.slice(before),[expected]);
 };
 const click=(selector,cmd)=>action(cmd,()=>p.click(selector));
 const choose=(id,value,cmd)=>action(cmd,()=>p.selectOption(id,String(value)));
 const btn=(i,label)=>'#noteList button[aria-label="'+label+'第 '+i+' 条"]';
 const save=(slot,text)=>click('#saveNote',{slot,text,rev:n.rev});
 const rows=()=>p.locator('#noteList .noteItem p').allTextContents();
 const fits=async selectors=>{
  const bad=await p.locator(selectors).evaluateAll(nodes=>nodes.filter(el=>{
   const rect=el.getBoundingClientRect();
   return rect.left<0||rect.right>innerWidth||el.scrollWidth>el.clientWidth+1;
  }).map(el=>el.id||el.className));
  assert.deepEqual(bad,[],width+'px 出现横向溢出');
 };
 const unobstructed=async selector=>{
  const visible=await p.locator(selector).evaluate(el=>{
   el.scrollIntoView({block:'center',behavior:'instant'});
   const r=el.getBoundingClientRect();
   return !!r.width&&!!r.height&&el.contains(document.elementFromPoint(r.left+r.width/2,r.top+r.height/2));
  });
  assert(visible,width+'px 控件被遮挡 '+selector);
 };
 await p.goto(origin+'/');await ready();
 assert.equal(loads,1);
 assert.equal(await p.inputValue('#noteFolder'),'2');
 assert.equal(await p.inputValue('#noteDir'),'4');
 assert.equal(await p.getAttribute('#noteAuto','aria-checked'),'false');
 assert.deepEqual(await p.locator('#noteFolder option').allTextContents(),['我的留言','爱人表白','为自己加油','英语单词','生活关怀','晚安好梦']);
 assert.deepEqual(await p.locator('#noteDir option').allTextContents(),['从左到右','从右到左','从上到下','从下到上','随机']);
 assert.equal(await p.innerText('#noteLine'),lists[2][0]);
 const [top,card,bottom]=await Promise.all(['#auto','#notes','#caught'].map(id=>p.locator(id).boundingBox()));
 assert(top.y+top.height<card.y&&card.y+card.height<bottom.y,'提示区应位于自动事件与钓鱼记录之间');
 await fits('html,#notes,#notes .grid,#noteSample');
 for(const id of ['noteAuto','noteDir','noteFolder','noteManage','notePlay'])await unobstructed('#'+id);
 await click('#noteAuto','noteauto\n1');
 assert.equal(await p.getAttribute('#noteAuto','aria-checked'),'true');
 await click('#auto','auto\n0');
 assert.match(await p.innerText('#noteState'),/已暂停/);
 assert.match(await p.innerText('#noteHelp'),/自动事件/);
 assert.equal(await p.getAttribute('#noteAuto','aria-checked'),'true');
 await click('#auto','auto\n1');
 assert.match(await p.innerText('#noteState'),/5 分 00 秒/);
 const before=polls;
 n.wait=278;n.next=1;
 await p.waitForFunction(()=>$('noteState').textContent.includes('4 分 38 秒'));
 assert(polls>before);assert.equal(loads,1,'无变更时轮询不应重复下载文案');
 assert.equal(await p.innerText('#noteLine'),lists[2][1]);
 await choose('#noteDir',3,'notedir\n3');
 await p.click('#noteManage');
 assert.equal(await p.inputValue('#libraryFolder'),'2');
 assert.deepEqual(await rows(),lists[2]);
 assert(await p.isHidden('#noteForm'));
 await fits('#noteEditor,#noteEditor .pad,.noteItem,.noteTools');
 await unobstructed(btn(8,'复制到我的留言'));
 await unobstructed('#noteClose');
 await click(btn(3,'试播'),'noteplay\n2\n2\n123');
 await p.waitForFunction(()=>!$('noteEditor').open&&$('frame').getBoundingClientRect().top>=0);
 assert.match(await p.innerText('#noteIndex'),/正在播放.*从下到上.*3 \/ 8/);
 assert.equal(await p.innerText('#noteLine'),lists[2][2]);
 assert.equal(await p.innerText('#notePlay'),'停止播放');
 await click('#notePlay','notestop');
 assert.equal(await p.innerText('#noteLine'),lists[2][1],'试播不应改动轮播位置');

 await choose('#noteFolder',0,'notefolder\n0');
 assert(await p.isDisabled('#notePlay'));
 assert.match(await p.innerText('#noteState'),/等待添加留言/);
 await p.click('#noteManage');
 await p.selectOption('#libraryFolder','2');
 await p.click(btn(2,'复制到我的留言'));
 assert.equal(await p.inputValue('#libraryFolder'),'0');
 assert.equal(await p.inputValue('#noteText'),lists[2][1]);
 await save(32,lists[2][1]);
 assert.deepEqual(await rows(),[lists[2][1]]);
 const text='愿你每天开心自在'.repeat(8);
 await p.fill('#noteText',text+'啊');
 assert(await p.isDisabled('#saveNote'));
 assert.equal(await p.innerText('#noteReadout'),'65 / 64');
 await p.fill('#noteText',text);
 assert.equal(await p.innerText('#noteReadout'),'64 / 64');
 await save(32,text);
 assert.deepEqual(await rows(),[lists[2][1],text]);
 assert(await p.isDisabled(btn(1,'上移'))&&await p.isDisabled(btn(2,'下移')));
 await fits('#noteEditor,#noteEditor .pad,.noteItem,.noteItem p,.noteTools');
 for(const id of [btn(2,'编辑'),btn(2,'删除'),'#saveNote','#noteText'])await unobstructed(id);
 await click(btn(2,'上移'),'notemove\n1\n0\n125');
 assert.deepEqual(await rows(),[text,lists[2][1]]);
 await click(btn(1,'下移'),'notemove\n0\n1\n126');
 await p.click(btn(2,'编辑'));
 assert.equal(await p.inputValue('#noteText'),text);
 const replacement='午后 喝杯温水';
 await p.fill('#noteText','  午后\n喝杯温水  ');await save(1,replacement);
 assert.deepEqual(await rows(),[lists[2][1],replacement]);
 await click(btn(1,'删除'),'notedelete\n0\n128');
 assert.equal(dialogs.length,1);assert(dialogs[0].includes(lists[2][1]));
 assert.deepEqual(await rows(),[replacement]);
 assert.equal(lists[2][1],'慢慢来，每一步都算数。');
 await p.click('#noteClose');
 await click('#notePlay','noteplay\n0\n0\n129');
 assert.equal(await p.innerText('#noteLine'),replacement);
 await click('#notePlay','notestop');

 // 正在编辑时另一台设备先保存。通过真实轮询接收新版本，不应丢草稿或覆盖新内容。
 await p.click('#noteManage');await p.click(btn(1,'编辑'));
 const draft='仍在编辑，请保留这段草稿';
 await p.fill('#noteText',draft);
 mine[0]='从另一台设备同步的文案';change();
 await p.waitForFunction(rev=>library?.rev===rev,n.rev);
 assert.equal(await p.inputValue('#noteText'),draft);assert(await p.isDisabled('#saveNote'));
 assert.match(await p.innerText('#noteFeedback'),/变化|改变/);
 assert.deepEqual(await rows(),mine);
 await p.click('#clearNote');await p.click(btn(1,'编辑'));
 await p.fill('#noteText',draft);
 // 请求与板端更新恰好交错，由板端以 reply=9 拒绝过期版本。
 race=true;await save(0,draft);
 assert.equal(mine[0],'另一台设备刚保存的留言');
 assert.equal(await p.inputValue('#noteText'),draft);assert(await p.isDisabled('#saveNote'));
 assert.match(await p.innerText('#noteFeedback'),/变化|改变/);
 await p.click('#clearNote');await p.selectOption('#libraryFolder','5');
 await click('#useNotes','notefolder\n5');
 assert.equal(await p.inputValue('#noteFolder'),'5');assert.deepEqual(await rows(),lists[5]);
 await p.click('#noteClose');
 await click('#noteAuto','noteauto\n0');
 assert.equal(await p.getAttribute('#noteAuto','aria-checked'),'false');
 assert.deepEqual(errors,[]);
 console.log(width+'px 温馨提示通过布局、方向、轮播暂停、试播、64 字点阵、复制、编辑、调序、删除和版本冲突检查');
 await p.close();
}

(async()=>{
 const browser=await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH||undefined,args:['--no-proxy-server','--disable-background-networking','--disable-sync']});
 try{await Promise.all([320,390,1200].map(width=>check(browser,width)))}
 finally{await browser.close()}
})().catch(err=>{console.error(err);process.exit(1)});
