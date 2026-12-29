// 仅使用随试玩发布的图集和绘图代码，离线复现一次完整的左、右掉头。
const assert=require('node:assert/strict'),fs=require('node:fs'),{resolve}=require('node:path');
const {chromium,webkit}=require('playwright-core');
const root=resolve(__dirname,'../../../docs/prototype'),apple=process.argv.includes('--webkit');
(async()=>{
 const browser=apple?await webkit.launch():await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH,args:['--disable-background-networking','--no-proxy-server']});
 try{
  const p=await browser.newPage({offline:true,serviceWorkers:'block'}),errors=[];
  p.on('pageerror',e=>errors.push(e.message));
  for(const name of ['art.js','fish.js'])await p.addScriptTag({path:resolve(root,name)});
  const source=fs.readFileSync(resolve(root,'../../engine/art/arowana.webp')).toString('base64');
  assert.equal(await p.evaluate(src=>fishArt.gold==='data:image/webp;base64,'+src,source),true);
  const turns=await p.evaluate(async()=>{
   const img=new Image();img.src=fishArt.gold;await img.decode();
   if(img.width!==480||img.height!==160)throw Error('请检查金龙鱼图集尺寸');
   const cv=document.createElement('canvas');cv.width=cv.height=480;
   const c=cv.getContext('2d',{willReadFrequently:true}),eyes=[],fins=[];
   // 记录实际绘制的左右眼和鳍尖位置，再检查相应像素。
   for(const name of ['ellipse','quadraticCurveTo']){
    const draw=c[name].bind(c);c[name]=(...args)=>{
     const [x,y]=name==='ellipse'?args:args.slice(2),m=c.getTransform();
     (name==='ellipse'?eyes:fins).push([m.a*x+m.c*y+m.e,m.b*x+m.d*y+m.f]);
     draw(...args)
    }
   }
   function capture(dir){
    const state={tank:[{id:1,k:23,hue:0}]},center=((dir?1.5:2.5)*Math.PI-3.264)/.153;
    const widths=[],colors=[];let face=false;
    for(let i=-36;i<=36;i++){
     eyes.length=fins.length=0;
     const t=center+i/20;
     shoal.fish.draw(c,{state,t,style:0,bg:19,extra:0,auto:false});
     const frame=c.getImageData(0,0,480,200).data;
     let a=480,b=0,total=0;
     const prior=new Set();
     for(let j=0;j<frame.length;j+=4){
      if(frame[j]<85||frame[j]<frame[j+2])continue;
      const x=(j>>2)%480;
      a=Math.min(a,x);b=Math.max(b,x);total++;
      if(i===-36||i===36)prior.add((frame[j]>>3)*1024+(frame[j+1]>>3)*32+(frame[j+2]>>3))
     }
     widths.push(b-a+1);if(prior.size)colors.push(prior.size);
     if(i===0){
      const xs=eyes.map(e=>e[0]),wings=fins.map(e=>e[0]);
      const dark=eyes.every(([x,y])=>frame[4*(Math.floor(y)*480+Math.floor(x))]<120);
      face=eyes.length===2&&Math.abs(xs[0]-xs[1])>14&&dark&&total>800&&
       Math.min(...wings)<Math.min(...xs)-10&&Math.max(...wings)>Math.max(...xs)+10
     }
    }
    return {face,colors,side:[widths[0],widths.at(-1)],narrow:Math.min(...widths),
     forward:widths.filter(w=>w<115).length/20,step:Math.max(...widths.slice(1).map((w,i)=>Math.abs(w-widths[i])))}
   }
   return [capture(0),capture(1)]
  });
  console.log(apple?'WebKit':'Chromium',turns);
  for(const t of turns){
   assert.ok(t.face&&t.colors.every(n=>n>140));
   assert.ok(t.side.every(n=>n>185)&&t.narrow>=45&&t.narrow<110);
   assert.ok(t.forward>=.3&&t.forward<1.2&&t.step<40);
  }
  assert.deepEqual(errors,[]);
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
