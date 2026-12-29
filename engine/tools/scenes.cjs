// 在 S3 项目目录运行 node tools/scenes.cjs。仅加载本地绘制模块，导出压缩的说明图。
const {chromium}=require('playwright-core');
const fs=require('node:fs'),path=require('node:path');
const root=path.resolve(__dirname,'..');
(async()=>{
 const b=await chromium.launch({executablePath:process.env.CHROME_PATH,headless:true});
 try{
  const p=await b.newPage({offline:true});
  for(const name of ['worldart','worlds'])
   await p.addScriptTag({path:path.join(root,'../docs/prototype/'+name+'.js')});
  const files=await p.evaluate(async()=>{
   const cv=document.createElement('canvas'),c=cv.getContext('2d');
   const save=()=>cv.toDataURL('image/webp',.89).split(',')[1];
   const list=[
    // 玩法、背景、底图、角色选择、动作、时钟、动作年龄、画风
    [3,0,20,195,0,3.8,1.9],[3,1,21,63,1,2,1.4],[3,4,24,0x3c000,7,3.8,2.8],[3,5,25,0x3fc0,3,4,3],
    [7,0,6,255,0,2.2,2.2],[7,1,7,255,2,3,2],[7,2,8,255,4,3.8,3.8],[7,3,9,255,6,1,1],
    [8,2,18,5,2,4,3],[8,3,12,9,1,4,3.7],[8,6,15,17,-1,7,90],[8,8,17,41,-1,7,90]
   ];
   cv.width=960;cv.height=720;c.scale(.5,.5);
   for(const [i,[mode,bg,id,mask,op,t,age,look=0]] of list.entries()){
    const m=new Image();m.src=worldArt[id];await m.decode();
    c.save();c.translate(i%4*480,Math.floor(i/4)*480);
    c.drawImage(m,0,0,480,480);shoal.worlds.draw(c,mode,bg,look,1,mask,t,op,age,107,186);
    c.restore()
   }
   const worlds=save();
   cv.width=600;cv.height=540;c.fillStyle='#090915';c.fillRect(0,0,600,540);c.scale(.5,.5);
   for(let i=0;i<9;i++)shoal.worlds.accent(c,21+i,200+i%3*400,180+Math.floor(i/3)*360,6.27);
   return {'city-pets-light':worlds,hearth:save()}
  });
  for(const [name,data] of Object.entries(files))
   fs.writeFileSync(path.join(root,'../docs/images/'+name+'.webp'),Buffer.from(data,'base64'))
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
