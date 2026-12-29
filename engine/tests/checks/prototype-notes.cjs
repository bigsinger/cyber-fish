// 只读取本地试玩，覆盖真实的 TXT 导入、编辑、存档、画面和分页逻辑。
const {chromium,webkit}=require('playwright-core'),assert=require('node:assert/strict');
const {resolve}=require('node:path');
(async()=>{
 const apple=process.argv.includes('--webkit');
 const browser=apple?await webkit.launch():await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH,args:['--disable-background-networking','--no-proxy-server']});
 try{
  const p=await browser.newPage({serviceWorkers:'block',viewport:{width:320,height:750}}),errors=[];
  p.on('pageerror',e=>errors.push(e.message));
  p.setDefaultTimeout(15000);
  await p.route('**/*',route=>{
   const u=new URL(route.request().url());
   if(u.origin!=='https://demo.invalid'||!/^\/[\w.-]*$/.test(u.pathname))return route.abort();
   return route.fulfill({path:resolve(__dirname,'../../../docs/prototype',u.pathname.slice(1)||'index.html')})
  });
  const $=s=>p.locator(s),tab=()=>p.click('#tab-components');
  await p.goto('https://demo.invalid/');await tab();
  await p.click('#noteNone');await p.click('#noteAdd');await p.fill('#noteName','换行测试');
  const text=$('#noteText'),save=()=>p.click('#notePrimary');
  await text.fill('\\n  \\n');await save();
  assert.match(await $('#noteFeedback').innerText(),/只有空白/);
  const long='鱼'.repeat(59)+'\\n🐈早安';
  await text.fill(long+'X');await save();
  assert.match(await $('#noteFeedback').innerText(),/64/);
  const first='早安\\n\\n新的一天',plain='普通单行';
  const multi=Array.from({length:9},(_,i)=>'行'+(i+1)).join('\\n');
  await text.fill(first);
  assert.equal(await $('#noteReadout').textContent(),'早安\n\n新的一天');
  await $('#noteFile').setInputFiles({name:'notes.txt',mimeType:'text/plain',buffer:Buffer.from([multi,long,'',plain].join('\r\n'))});
  await p.waitForFunction(()=>$('noteSize').textContent==='4 条');
  await save();await p.waitForSelector('#noteEditor',{state:'hidden'});
  assert.equal(await $('#noteLine').textContent(),'早安\n\n新的一天');
  assert.equal(await $('#noteLine').evaluate(el=>getComputedStyle(el).whiteSpace),'pre-wrap');
  await p.reload();await tab();
  assert.deepEqual(await p.evaluate(()=>playlist()),[first,multi,long,plain]);
  await $('#noteGroups button').last().click();
  assert.equal(await text.inputValue(),[first,multi,long,plain].join('\n'));
  await text.fill([multi,long,first,plain].join('\n'));await save();
  await p.click('#notePlay');
  const result=await p.evaluate(()=>{
   // 只记录实际画上去的文本和坐标，无需等待完整的播放周期。
   const c=document.createElement('canvas').getContext('2d');
   const out=[];c.fillText=(str,x,y)=>out.push([str,x,y]);
   const at=t=>{now=playing.start+t;out.length=0;overlay(c);return out.slice()};
   const a=at(1),length=playing.pages[0].seconds;
   const b=at(length+1),title=playing.line;
   at(length+playing.pages[1].seconds+.01);
   const item=playing.line;
   at(1);
   const lines=playing.pages.flatMap(page=>page.lines);
   c.font='bold 22px "Microsoft YaHei",sans-serif';
   const fits=lines.every(line=>c.measureText(line).width<=408);
   const moves=[];
   for(let dir=0;dir<4;dir++){
    playing.dir=dir;const from=at(.2)[0],to=at(1)[0];
    moves.push(Math.sign(to[dir<2?1:2]-from[dir<2?1:2]))
   }
   playNext(1);const gaps=at(1);
   playNext(1);playing.dir=1;const single=at(1);
   return {a,b,title,item,lines,fits,moves,gaps,single}
  });
  assert.deepEqual(await p.evaluate(()=>notePages(document.createElement('canvas').getContext('2d'),'甲'+'\\n'.repeat(17)+'乙').map(p=>p.lines.filter(Boolean))),[['甲'],['乙']]);
  assert.deepEqual(result.a.map(r=>r[0]),multi.split('\\n').slice(0,7));
  assert.deepEqual(result.b.map(r=>r[0]),['行8','行9']);
  assert.equal(result.title,multi);assert.equal(result.item,long);
  assert.equal(result.lines.join(''),long.replace('\\n',''));assert.ok(result.fits&&result.lines.length>2);
  assert.deepEqual(result.moves,[1,-1,1,-1]);
  assert.deepEqual(result.gaps.map(r=>r[0]),['早安','新的一天']);
  assert.equal(result.gaps[1][2]-result.gaps[0][2],62);
  assert.deepEqual(result.single.map(r=>r[0]),[plain]);assert.equal(result.single[0][2],236);
  assert.ok(await p.evaluate(()=>$('pane').scrollWidth<=$('pane').clientWidth+1));
  assert.deepEqual(errors,[]);
  console.log(apple?'WebKit':'Chromium','OK note escapes, TXT, persistence, four directions, 7+2 rows, 64 characters');
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
