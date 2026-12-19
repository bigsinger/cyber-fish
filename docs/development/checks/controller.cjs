// 用构建输出和一份内存存档验证满缸换入、试映及田园主题。不会连接开发板。
const {chromium}=require('playwright-core'),assert=require('assert').strict;
(async()=>{
const browser=await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH||undefined,args:['--no-proxy-server','--disable-background-networking','--disable-sync']});
try{
 const p=await browser.newPage({viewport:{width:360,height:800},hasTouch:true,isMobile:true,locale:'zh-CN'});
 const problems=[],posted=[];
 p.on('pageerror',e=>problems.push(e.message));
 const tank=[0,1,2,3,4,7].map((k,i)=>[i+1,k,i,2,1,10,55,'']),box=[];
 let state={scene:16,style:0,activity:0,automatic:true,visiting:false,caught:0,escaped:0,result:0,kind:0,reply:0,demo:0,design:0,clock:0,cycle:0,whale:0,sleep:0,shake:0,synced:0,setup:false,net:2,ip:'',oxygen:100,air:1,meeting:0,angle:0,mirror:0,brightness:100,locked:0,saved:1,assets:1,scan:0,nearby:[],tank,box};
 await p.route('**/*',async route=>{
   const r=route.request(),url=new URL(r.url()),path=url.pathname;
   if(url.hostname!=='aquarium.test'){problems.push('unexpected URL');return route.abort()}
   if(r.method()==='POST'){
    const body=r.postData(),[op,a,b,c,d]=body.split('\n');
    posted.push(body);
    if(op==='admit'){
      const old=tank.findIndex(q=>q[0]===+c);assert(old>=0);box.push(...tank.splice(old,1));tank.push([7,+a,+b,1,0,6,40,d]);
    }else if(op==='scene')state.scene=+a;
    else if(op==='style')state.style=+a;
    else if(op==='valley'){state.scene=24;state.style=5}
    else if(op==='demo')state.demo=30*(+a);
    return route.fulfill({json:state})
   }
   if(path==='/state')return route.fulfill({json:state});
   if(path==='/screen')return route.fulfill({body:Buffer.alloc(115200)});
   return route.fulfill({path:require('node:path').resolve(process.argv[2],'web',path==='/'?'index.html':path.slice(1))});
 });
 p.on('dialog',async d=>d.accept());p.setDefaultTimeout(4500);
 await p.goto('http://aquarium.test/');await p.waitForFunction(()=>online);
 const click=sel=>p.locator(sel).click();
 await click('[data-tab=layout]');
 await click('#onlyValley');await p.waitForFunction(()=>S.scene===24&&S.style===0);
 await click('#styles button:last-child');await p.waitForFunction(()=>S.style===5);
 await click('[data-scene="4"]');await p.waitForFunction(()=>S.scene===4&&S.style===5);
 await click('#valley');await p.waitForFunction(()=>S.scene===24&&S.style===5&&tab==='home');
 await click('#demoAction');await p.waitForFunction(()=>S.demo===30);await click('#demoAction');await p.waitForFunction(()=>!S.demo);
 await click('[data-tab=pets]');await click('#arrivals button:last-child');
 assert(await p.isDisabled('#save'));await p.selectOption('#replace',{value:'3'});assert(await p.isEnabled('#save'));
 await p.fill('#name','浪花');await click('#save');await p.waitForFunction(()=>S.box.length===1);
 assert.equal(await p.locator('#tank b').last().innerText(),'浪花');assert.equal(await p.locator('#box b').first().innerText(),'灯鱼');
 assert.equal(posted.at(-1),'admit\n19\n0\n3\n浪花');
 assert.equal(await p.evaluate(()=>document.documentElement.scrollWidth-window.innerWidth),0);
 console.log('isolated page checks',posted,problems);assert(!problems.length)
}finally{await browser.close()}
})().catch(e=>{console.error(e);process.exit(1)});
