
// 只连隔离的浏览器路由，模拟板端存储与另一台浏览器的并发编辑。
const assert=require('node:assert/strict'),{resolve}=require('node:path'),{chromium,webkit}=require('playwright-core');
const web=resolve(process.argv.slice(2).find(v=>!v.startsWith('--'))||process.cwd(),'web'),origin='http://aquarium.test';
const utf=new TextDecoder('utf-8',{fatal:true});
function unpack(packet,lib){
 const f=packet[0]-128,rev=packet.readUInt32LE(1),name=utf.decode(packet.subarray(6,6+packet[5]));
 assert(f>=0&&f<12&&f<=lib.names.length&&name.length&&[...name].length<=16);
 let pos=6+packet[5],lines=[],refs=0;
 while(pos<packet.length){
  const len=packet.readUInt16LE(pos);pos+=2;
  if(len&0x8000){
   const text=lib.lists[f][len-0x8000];
   assert(text);refs++;lines.push(text);continue;
  }
  const raw=packet.subarray(pos,pos+len),count=raw[0],end=raw.indexOf(0,1);
  assert(count>=1&&count<=64&&end>1&&len===end+1+51*count);
  const text=utf.decode(raw.subarray(1,end));
  assert.equal([...text].length,count);
  for(const [i,ch] of [...text].entries()){
   const start=end+1+i*51,w=raw[start];
   assert(w>=1&&w<=20);
   let ink=false;
   for(let k=0;k<400;k++)if(raw[start+1+(k>>3)]&(128>>(k&7))){
    assert(k%20<w,'点阵像素超出字宽');ink=true;
   }
   assert.equal(ink,![' ','　'].includes(ch));
  }
  lines.push(text);pos+=len;
 }
 assert.equal(pos,packet.length);
 return {f,rev,name,lines,refs};
}
async function check(browser,width){
 const mobile=width<840;
 const p=await browser.newPage({viewport:{width,height:800},isMobile:mobile,hasTouch:mobile,locale:'zh-CN'});
 const n={enabled:0,folder:2,direction:4,playing:-1,index:-1,heading:-1,rev:123,count:8,next:0,wait:300,writable:1,mask:4,shuffle:0,minutes:5,running:0};
 const state={game:{mode:0,ready:true,star:0,props:[],fx:0,fxMask:0,fest:0,tour:0,quiz:0},scene:16,style:0,activity:0,automatic:true,visiting:false,caught:0,escaped:0,result:0,kind:0,reply:0,demo:0,design:0,clock:0,cycle:0,whale:0,sleep:0,shake:0,synced:1,
  widgetMask:0,positions:[2,0,1],weather:{place:'',status:0,code:-1,temp:0,age:-1},
  setup:false,net:2,ip:'192.168.1.100',oxygen:100,air:1,meeting:0,angle:0,mirror:0,brightness:100,locked:0,saved:1,assets:1,scan:0,nearby:[],tankLimit:9,boxLimit:20,tank:[],box:[],notes:n};
 const defaults=[[],...Array.from({length:5},(_,f)=>Array.from({length:8},(_,i)=>'内置文案 '+(f+1)+' · '+(i+1)))];
 defaults[2][1]='慢慢来，每一步都算数。';
 const lib={names:['我的留言','爱人表白','为自己加油','英语单词','生活关怀','晚安好梦'],defaults,lists:defaults.map(l=>l.slice())};
 const errors=[],posted=[];
 let polls=0,loads=0,race=false;
 function update(edit=false){
  if(edit)n.rev++;
  n.effective=n.mask;n.follow=0;lib.rev=n.rev;
  lib.used=0;lib.custom=lib.lists.map((l,i)=>{
   const free=new Set(lib.defaults[i]||[]);
   return l.map(s=>{if(free.delete(s))return 0;lib.used++;return 1});
  });
  assert(lib.used<=32);
  n.count=0;n.folder=0;n.next=0;
  lib.lists.forEach((l,i)=>{if(n.mask&(1<<i)){if(!n.count)n.folder=i;n.count+=l.length}});
 }
 update();
 function control(body){
  const [op,...args]=body.split('\n'),[a,b,c]=args.map(Number);
  switch(op){
   case 'auto':state.automatic=!!a;break;
   case 'noteauto':n.enabled=a;break;
   case 'notedir':n.direction=a;break;
   case 'noteminutes':n.minutes=a;n.wait=60*a;break;
   case 'noteshuffle':n.shuffle=a;break;
   case 'notemask':assert.equal(b,n.rev);n.mask=a;update();break;
   case 'noteplay':
    assert.equal(c,n.rev);assert(lib.lists[a][b]);
    n.playing=a;n.index=b;n.heading=n.direction===4?1:n.direction;break;
   case 'noterun':n.running=1;n.playing=n.folder;n.index=n.next;break;
   case 'notestep':n.index=(n.index+(a?1:7))%8;break;
   case 'notestop':n.running=0;n.playing=n.index=n.heading=-1;break;
   case 'noteremove':assert.equal(b,n.rev);assert(a>=6);lib.names.splice(a,1);lib.lists.splice(a,1);n.mask&=~(1<<a);update(true);break;
   default:throw Error('意外控制指令 '+op);
  }
 }
 p.on('pageerror',e=>errors.push(e.message));
 p.on('dialog',d=>d.accept());
 p.setDefaultTimeout(7000);
 await p.route('**/*',async route=>{
  const r=route.request(),url=new URL(r.url()),path=url.pathname;
  try{
   assert.equal(url.origin,origin);
   if(r.method()==='POST'){
    assert.equal(r.headers()['x-lagoon'],'1');
    if(path==='/notes'){
     assert.equal(r.headers()['content-type'],'application/octet-stream');
     const item=unpack(r.postDataBuffer(),lib);posted.push(item);
     if(race){race=false;lib.lists[0][0]='另一台设备刚保存的留言';update(true)}
     if(item.rev!==n.rev)return route.fulfill({json:{...state,reply:9}});
     assert(n.writable);
     if(item.f===lib.names.length)n.mask|=1<<item.f;
     lib.names[item.f]=item.name;lib.lists[item.f]=item.lines;update(true);
    }else{
     assert.equal(path,'/control');
     const body=r.postData();posted.push(body);control(body);
    }
    return route.fulfill({json:state});
   }
   if(path==='/state'){polls++;return route.fulfill({json:state})}
   if(path==='/notes'){loads++;return route.fulfill({json:lib})}
   if(path==='/screen')return route.fulfill({body:Buffer.alloc(115200)});
   // 源码目录和装配后的单页均可独立测试，不依赖固件压缩后的缩略图。
   if(r.resourceType()==='image')return route.fulfill({contentType:'image/gif',body:Buffer.from('R0lGODlhAQABAIAAAAAAAP///ywAAAAAAQABAAACAUwAOw==','base64')});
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
 const group=f=>'#noteGroups .noteGroup:nth-child('+(f+1)+') button';
 const check=f=>'#noteGroups input[value="'+f+'"]';
 const open=f=>p.click(group(f)),edit=()=>p.click('#noteSecondary');
 const close=()=>p.click('#noteClose');
 const save=(f,name,lines,refs=0)=>click('#notePrimary',{f,name,lines,refs,rev:n.rev});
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
 await p.goto(origin+'/');
 await p.getByRole('button',{name:'组件',exact:true}).or(p.getByRole('tab',{name:'组件',exact:true})).click();
 await ready();
 assert.equal(loads,1);
 assert.deepEqual(await p.locator('.noteGroup span').allTextContents(),lib.names);
 assert.deepEqual(await p.locator('.noteGroup small').allTextContents(),['0 条',...Array(5).fill('8 条')]);
 assert(await p.isChecked(check(2)));
 assert.equal(await p.inputValue('#noteDir'),'4');
 assert.equal(await p.getAttribute('#noteAuto','aria-checked'),'false');
 assert.match(await p.innerText('#noteLine'),/内置文案 2/);
 await fits('html,#notes,#noteGroups,#noteSelection,#noteSample,#player');
 for(const id of ['noteAuto','noteDir','noteMinutes','noteAdd','noteAll','noteNone','notePlay','notePrev','noteNext'])await unobstructed('#'+id);
 await click('#noteAuto','noteauto\n1');
 assert.equal(await p.getAttribute('#noteAuto','aria-checked'),'true');
 const before=polls;
 n.wait=278;n.next=1;
 await p.waitForFunction(()=>$('noteState').textContent.includes('4:38'));
 assert(polls>before);assert.equal(loads,1,'无变更时轮询不应重复下载文案');
 assert((await p.innerText('#noteLine')).includes(lib.lists[2][1]));
 await choose('#noteDir',3,'notedir\n3');
 await choose('#noteMinutes',10,'noteminutes\n10');
 await choose('#noteMode',1,'noteshuffle\n1');
 await click(check(1),'notemask\n6\n123');
 assert.match(await p.innerText('#noteCount'),/2 类 · 16 条/);
 await click('#notePlay','noterun\n1');
 await click('#noteNext','notestep\n1');
 await click('#notePrev','notestep\n0');
 await click('#notePlay','notestop');
 await click('#noteAll','notemask\n63\n123');
 assert(await p.isDisabled('#noteAll'));
 await click('#noteNone','notemask\n0\n123');
 assert(await p.isDisabled('#noteNone'));
 assert.equal(await p.locator('#noteGroups input:checked').count(),0);
 assert.equal(await p.innerText('#noteCount'),'已选 0 类 · 0 条');
 assert(await p.isDisabled('#notePrev')&&await p.isDisabled('#noteNext'));
 await click(check(2),'notemask\n4\n123');
 await click(check(2),'notemask\n0\n123');
 assert(await p.isDisabled('#notePlay'));
 await click(check(2),'notemask\n4\n123');
 await open(2);
 assert.deepEqual(await rows(),lib.lists[2]);
 await fits('#noteEditor,#noteBody,.noteItem');
 await unobstructed(btn(8,'试播'));await unobstructed('#noteClose');
 await click(btn(3,'试播'),'noteplay\n2\n2\n123');
 assert.equal(await p.isVisible('#noteEditor'),false);
 assert.match(await p.innerText('#noteLine'),/正在播放/);
 await click('#notePlay','notestop');
 await open(2);await p.click(btn(2,'更多'));await p.click(btn(2,'复制到我的留言'));
 assert.equal(await p.inputValue('#noteText'),lib.lists[2][1]);
 await save(0,lib.names[0],[lib.lists[2][1]]);
 const text='愿你每天开心自在'.repeat(8);
 await open(2);await p.click(btn(1,'编辑'));
 assert.equal(await p.inputValue('#noteText'),lib.lists[2].join('\n'));
 await p.fill('#noteText',text+'啊');
 assert(await p.isDisabled('#notePrimary'));
 assert.match(await p.innerText('#noteReadout'),/65 字/);
 const replacement=[text,...defaults[2].slice(1)];
 await p.fill('#noteText',replacement.join('\n'));
 await p.fill('#noteName','为自己加油呀');
 await save(2,'为自己加油呀',replacement,7);
 await open(2);
 assert.deepEqual(await rows(),replacement);
 await p.click(btn(1,'更多'));await p.click(btn(1,'下移'));
 await save(2,lib.names[2],[replacement[1],text,...replacement.slice(2)],8);
 await open(2);await edit();await p.click('#noteRestore');
 await save(2,lib.names[2],defaults[2],7);
 assert.equal(lib.used,1);
 // 重复预设时首条免费。删除原句后不能让自编副本继续占用额度。
 const refs=await p.evaluate(()=>{
  const d={f:1,rev:1,lines:['晴天','晴天'],lib:{custom:[[],[1,0]],defaults:[[],['晴天']]}};
  const first=notePacket(d,'A',['晴天']);
  d.lines.pop();
  const second=notePacket(d,'A',['晴天']);
  return [first[7],first[8],second.length>9];
 });
 assert.deepEqual(refs,[1,128,true]);
 await p.click('#noteAdd');await p.fill('#noteName',lib.names[2]);
 assert(await p.isDisabled('#notePrimary'));
 await p.fill('#noteName','纸条与问候');
 const entries=['早安呀','别忘了喝水','遇见春天','<b>纯文本</b>'];
 await p.fill('#noteText','  早安呀  \n\n');
 await p.setInputFiles('#noteFile',{name:'批量留言.txt',mimeType:'text/plain',buffer:Buffer.from('\uFEFF'+entries.slice(1).join('\r\n\r\n'))});
 await p.waitForFunction(()=>$('noteText').value.includes('喝水'));
 await fits('#noteEditor,#noteForm,#noteText,.noteFoot');
 await save(6,'纸条与问候',entries);
 assert(await p.isChecked(check(6)));
 await open(6);assert.deepEqual(await rows(),entries);
 assert.equal(await p.locator('#noteList b').count(),0);
 await p.click(btn(2,'更多'));
 await click(btn(2,'删除'),{f:6,rev:n.rev,name:lib.names[6],lines:[entries[0],...entries.slice(2)],refs:3});
 await open(6);await edit();
 await p.fill('#noteText',Array(32).fill('新句子').join('\n'));
 assert(await p.isDisabled('#notePrimary'));
 assert.match(await p.innerText('#noteReadout'),/超出/);
 await p.fill('#noteText',lib.lists[6].join('\n'));
 await click('#noteRemove','noteremove\n6\n'+n.rev);
 assert.equal(lib.names.length,6);
 // 编辑与导入保留反斜杠和 n 两个原始字形。仅展示时解析换行，并裁掉首尾空行。
 await click('#noteNone','notemask\n0\n'+n.rev);
 await p.click('#noteAdd');await p.fill('#noteName','换行演示');
 await fits('#noteEditor,#noteExample,#noteForm');
 assert.match(await p.textContent('#noteGuide'),/\\n.*计 2 字.*7 行/);
 for(const invalid of [' \\n　\\n',' \n   ','测试\n\\n\\n']){
  await p.fill('#noteText',invalid);
  assert(await p.isDisabled('#notePrimary'));
  assert.match(await p.innerText('#noteReadout'),/空白/);
 }
 const escaped64='甲'.repeat(61)+'\\n乙';
 await p.fill('#noteText',escaped64+'丙');
 assert(await p.isDisabled('#notePrimary'));
 assert.match(await p.innerText('#noteReadout'),/65 字/);
 const raw=['\\n早安\\n\\n加油\\n',escaped64,Array.from({length:8},(_,i)=>String(i+1)).join('\\n')];
 const shown=['早安\n\n加油','甲'.repeat(61)+'\n乙','1\n2\n3\n4\n5\n6\n7\n8'];
 await p.fill('#noteText',raw[0]);
 await p.setInputFiles('#noteFile',{name:'换行.txt',mimeType:'text/plain',buffer:Buffer.from(raw.slice(1).join('\r\n'))});
 await p.waitForFunction(()=>!noteDraft.importing&&$('noteSize').textContent==='3 条');
 assert.equal(await p.inputValue('#noteText'),raw.join('\n'));
 await save(6,'换行演示',raw);
 assert.equal(await p.textContent('#noteLine'),'下一条 · '+shown[0]);
 assert.equal(await p.locator('#noteLine').evaluate(el=>getComputedStyle(el).whiteSpace),'pre-wrap');
 await open(6);assert.deepEqual(await rows(),shown);await fits('#noteEditor,#noteBody,.noteItem');
 await click(btn(3,'试播'),'noteplay\n6\n2\n'+n.rev);
 assert.equal(await p.textContent('#noteLine'),'正在播放 · '+shown[2]);
 await click('#notePlay','notestop');
 await open(6);await edit();assert.equal(await p.inputValue('#noteText'),raw.join('\n'));
 await click('#noteRemove','noteremove\n6\n'+n.rev);
 // 空类型允许按名称先建立，再追加新句。
 await p.click('#noteAdd');await p.fill('#noteName','空白');
 await save(6,'空白',[]);
 await open(6);await p.click('#notePrimary');await p.fill('#noteText','新词');
 await save(6,'空白',['新词']);

 // 另一浏览器先保存，以及提交时服务端拒绝过期修订号，两者都不能覆盖草稿。
 const draft='保留这段草稿';
 await open(0);await edit();await p.fill('#noteText',draft);
 lib.lists[0][0]='从另一台设备同步的文案';update(true);
 await p.waitForFunction(rev=>library?.rev===rev,n.rev);
 assert.equal(await p.inputValue('#noteText'),draft);assert(await p.isDisabled('#notePrimary'));
 assert.match(await p.innerText('#noteFeedback'),/变化|改变/);
 await close();await open(0);await edit();await p.fill('#noteText',draft);
 race=true;await save(0,lib.names[0],[draft]);
 assert.equal(lib.lists[0][0],'另一台设备刚保存的留言');
 assert.equal(await p.inputValue('#noteText'),draft);assert(await p.isDisabled('#notePrimary'));
 assert.match(await p.innerText('#noteFeedback'),/变化|改变/);
 await close();await click('#noteAuto','noteauto\n0');
 assert.equal(await p.getAttribute('#noteAuto','aria-checked'),'false');
 assert.deepEqual(errors,[]);
 console.log(width+'px 温馨提示通过分类勾选、多类轮播、试播、64 字点阵、转义换行、空行与多页文案、导入、恢复预设、编辑调序、删除和版本冲突检查');
 await p.close();
}

(async()=>{
 const browser=process.argv.includes('--webkit')?await webkit.launch():await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH||undefined,args:['--no-proxy-server','--disable-background-networking','--disable-sync']});
 try{await Promise.all([320,390,1200].map(width=>check(browser,width)))}
 finally{await browser.close()}
})().catch(err=>{console.error(err);process.exit(1)});
