// 只在更改星座名称或口诀时运行。离线光栅化字幕，不把字库安装在设备上。
'use strict';
const {chromium}=require('playwright-core'),path=require('node:path'),fs=require('node:fs');
const {deflateSync}=require('node:zlib'),{createHash}=require('node:crypto');
const dir=path.resolve(__dirname,'..');
const text=fs.readFileSync(path.join(dir,'../docs/prototype/space.js'),'utf8');
const cards=[...text.matchAll(/\['([^']+座)','([^']+)','([^']+)'\]/g)].map(m=>m.slice(1));
if(cards.length!==88)throw Error('应有 88 张卡片');
const hash=createHash('sha256').update(JSON.stringify(cards)).digest();
(async()=>{
 const b=await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH,args:['--disable-background-networking']});
 try{
  const p=await b.newPage();
  const rows=await p.evaluate(async cards=>{
   await document.fonts.ready;
   const c=document.createElement('canvas');c.width=228*3;c.height=44*3;
   const g=c.getContext('2d',{willReadFrequently:true});g.scale(3,3);
   function line(str,font,y,h){
    g.font=font;g.textAlign='center';g.textBaseline='alphabetic';g.fillStyle='#fff';
    const m=g.measureText(str);
    g.fillText(str,114,y+(h+m.actualBoundingBoxAscent-m.actualBoundingBoxDescent)/2,224);
   }
   return [...cards,null].map((card,i)=>{
    g.clearRect(0,0,228,44);
    if(card){
     const alias={5:'处女座',8:'射手座',10:'水瓶座'}[i];
     line(card[0],'bold 15px "Microsoft YaHei"',0,16);
     line(card[1]+(alias?' · '+alias:''),'600 11px "Segoe UI","Microsoft YaHei"',16,13);
     line(card[2],'500 12.5px "Microsoft YaHei"',30,14);
    }else{
     line('猜猜这是哪个星座','bold 15px "Microsoft YaHei"',2,18);
     line('点击画面揭晓答案','13px "Microsoft YaHei"',23,16);
    }
    const a=g.getImageData(0,0,c.width,c.height).data,bytes=new Uint8Array(228*44/2);
    for(let j=0;j<228*44;j++){
     let sum=0,k=(Math.floor(j/228)*3*c.width+j%228*3)*4+3;
     for(let y=0;y<3;y++,k+=4*c.width)sum+=a[k]+a[k+4]+a[k+8];
     bytes[j>>1]|=Math.min(15,Math.round(sum*18/2295))<<((j&1)*4);
    }
    return btoa(String.fromCharCode(...bytes));
   });
  },cards);
  const packed=deflateSync(Buffer.concat(rows.map(s=>Buffer.from(s,'base64'))),{level:9});
  fs.writeFileSync(path.join(dir,'art/skytext.z'),Buffer.concat([hash,packed]));
  console.log(rows.length,'张字幕',packed.length,'字节');
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
