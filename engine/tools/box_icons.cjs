// S3 网页专用缩略图。原型美术变更后重新运行，需要本机 Chrome 和 playwright-core。
const {chromium}=require('playwright-core');
const {resolve}=require('node:path');
const {pathToFileURL}=require('node:url');
const {writeFileSync}=require('node:fs');
(async()=>{
 const b=await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH,args:['--no-proxy-server','--disable-background-networking']});
 try{
  const p=await b.newPage({offline:true});
  await p.goto(pathToFileURL(resolve(__dirname,'../../docs/prototype/index.html')).href);
  const data=await p.evaluate(()=>{
   const atlas=document.createElement('canvas'),n=64;
   atlas.width=atlas.height=n*10;
   const c=atlas.getContext('2d');
   c.imageSmoothingQuality='high';c.fillStyle='#132e3d';c.fillRect(0,0,n*10,n*10);c.fillStyle='#0a1e2c';c.fillRect(0,n*3,n*10,n*3);
   let tile=0;
   function put(source){
    if(tile===100)throw Error('缩略图超出图集');
    c.drawImage(source,tile%10*n,Math.floor(tile/10)*n,n,n);tile++
   }
   // 0 为鱼缸菜单图，1..59 沿用旧图集的固定槽位，新增玩法单独使用场景缩略图。
   const fish=thumb('fish',1),g=fish.getContext('2d');
   g.translate(21,18);F.icon(g,18,0,148);put(fish);
   function icon(k,i){
    const a=document.createElement('canvas');a.width=a.height=80;
    shoal[k].icon(a.getContext('2d'),i);put(a)
   }
   for(const [k,count] of Object.entries({fireworks:15,farm:6,pets:14,space:24}))
    for(let i=0;i<count;i++)icon(k,i);
   if(tile!==60)throw Error('玩法图标数异常');
   // 60..65 为原六种点缀，66..78 为场景，79..84 为节日，85 起为新点缀。
   function prop(i){
    const a=document.createElement('canvas');a.width=a.height=84;
    const g=a.getContext('2d');g.translate(42,43);g.scale(.77,.77);propArt(g,i,0,false);put(a)
   }
   for(let i=0;i<6;i++)prop(i);
   for(const [k,count] of Object.entries({fireworks:3,farm:3,pets:6,space:1}))
    for(let i=0;i<count;i++)put(thumb(k,i));
   for(let i=0;i<6;i++){
    const a=document.createElement('canvas');a.width=120;a.height=72;
    festThumb(a.getContext('2d'),i);put(a)
   }
   if(tile!==85)throw Error('保留图块位置已变化');
   for(let i=6;i<propNames.length;i++)prop(i);
   if(tile!==88)throw Error('蛋糕图块位置已变化');
   for(let i=14;i<18;i++)icon('pets',i);
   return atlas.toDataURL('image/webp',.77)
  });
  if(!data.startsWith('data:image/webp;base64,'))throw Error('无法导出 WebP');
  const buf=Buffer.from(data.split(',')[1],'base64');
  writeFileSync(resolve(__dirname,'../web/box.webp'),buf);console.log('box.webp',buf.length)
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
