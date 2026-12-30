/* 原创十字架底图。240 像素屏幕按 2× 采样，色阶和剪影保持易压缩。 */
const { chromium }=require('playwright'),fs=require('node:fs'),path=require('node:path');
(async()=>{
 const browser=await chromium.launch({executablePath:process.env.CHROME_PATH});
 try {
 const page=await browser.newPage();
 const data=await page.evaluate(()=>{
 const c=document.createElement('canvas');c.width=c.height=480;
 const g=c.getContext('2d');g.scale(2,2);
 function fill(stops,brush){stops.forEach(([t,s])=>brush.addColorStop(t,s));g.fillStyle=brush;g.fillRect(0,0,240,240)}
 function path(coords){g.beginPath();coords.forEach(([x,y],i)=>i?g.lineTo(x,y):g.moveTo(x,y));g.closePath()}
 fill([[0,'#091939'],[.35,'#243b66'],[.61,'#907591'],[.77,'#f0ab72'],[.86,'#ffc16e'],[1,'#442c47']],g.createLinearGradient(0,0,0,240));
 fill([[0,'#fffde4'],[.2,'#ffc559a0'],[1,'#ffc55900']],g.createRadialGradient(120,178,0,120,178,110));
 g.save();g.translate(120,77);
 for(let i=0;i<32;i++){
   g.rotate(Math.PI/16);
   g.fillStyle=i%4?'#fff8d411':'#ffdf8d26';
   path([[0,0],[145,-(i%2?5:9)],[152,2]]);g.fill()
 }
 g.restore();
 fill([[0,'#fffeec'],[.12,'#fff3cc'],[.38,'#ffc67c8c'],[1,'#ffc37000']],g.createRadialGradient(120,77,0,120,77,85));
 for(const r of [39,41,73]){
   g.lineWidth=r===41?1:.45;g.strokeStyle=r===73?'#ffe8b558':'#ffe8b5ba';
   g.beginPath();g.arc(120,77,r,0,Math.PI*2);g.stroke()
 }
 let seed=314;
 function rand(){return (seed=seed*16807%2147483647)/2147483647}
 for(let i=0;i<65;i++){
   const x=rand()*240,y=rand()*140,d=rand()*.89+.22;g.fillStyle='#fffbe2c0';
   g.fillRect(x,y,d,d);if(i%12===1){g.fillRect(x-1,y,3,.4);g.fillRect(x,y-1,.4,3)}
 }
 for(let i=0;i<3;i++){
   const p=[[0,240]];
   for(let x=0;x<=240;x+=4)p.push([x,194+i*12-Math.abs(120-x)*.27+6*Math.sin(x*.062+i)+rand()*3]);
   path([...p,[240,240]]);g.fillStyle=['#906178','#523f62','#212743'][i];g.fill()
 }
 const cross=[[-10,19],[10,19],[10,67],[63,67],[63,87],[10,87],[10,197],[-10,197],[-10,87],[-63,87],[-63,67],[-10,67]];
 path(cross.map(([x,y])=>[x+120,y]));
 g.lineJoin='miter';g.strokeStyle='#fff6c8';g.lineWidth=4;g.stroke();
 g.strokeStyle='#744117';g.lineWidth=1.6;g.stroke();
 const gold=g.createLinearGradient(0,19,0,198);
 ['#fffce3','#f4bb59','#ffe5a1','#ad581d','#6c321b'].forEach((s,i)=>gold.addColorStop(i/4,s));
 g.fillStyle=gold;g.fill();
 g.fillStyle='#fffbde';g.fillRect(111,20,2.5,47);g.fillRect(58,68,124,2.5);g.fillRect(111,86,2.5,105);
 g.fillStyle='#733615a0';g.fillRect(126.5,20,2.5,47);g.fillRect(58,83.5,124,2.5);g.fillRect(126.5,86,2.5,109);
 g.fillStyle='#ffedbc';g.fillRect(119,25,2,164);g.fillRect(64,76,112,2);
 path([[120,64],[123,74],[133,77],[123,80],[120,90],[117,80],[107,77],[117,74]]);
 g.fillStyle='#fffce7';g.fill();
 g.beginPath();g.moveTo(0,214);g.bezierCurveTo(60,220,79,185,120,185);g.bezierCurveTo(173,185,209,236,240,218);
 g.lineTo(240,240);g.lineTo(0,240);g.fillStyle='#10152d';g.fill();
 return c.toDataURL('image/webp',.94).split(',')[1];
 });
 fs.writeFileSync(path.join(__dirname,'../art/worlds/16.webp'),Buffer.from(data,'base64'));
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
