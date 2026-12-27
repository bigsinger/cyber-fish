// 在 S3 项目根目录执行 node docs/development/checks/hearth.cjs。
// 用同一份 RGB565 底图对照固件查表路径和网页逐像素路径。需要 Python 和 Zig。
'use strict';
const fs=require('node:fs'),a=require('node:assert/strict');
const path=require('node:path'),os=require('node:os'),{execFileSync}=require('node:child_process');
const root=path.resolve(__dirname,'../../..');
const temp=process.platform==='win32'?'E:/temp':os.tmpdir();
const dir=fs.mkdtempSync(path.join(temp,'hearth-'));
try{
 for(const name of ['src','tools','web'])fs.mkdirSync(path.join(dir,name));
 // 不同世界会引入自己的绘制头文件，和 worlddraw.h 一起复制以免漏掉依赖。
 const headers=fs.readdirSync(path.join(root,'src')).filter(name=>name.endsWith('.h')).map(name=>'src/'+name);
 for(const name of [...headers,'tools/worldview.cpp','tools/worldview.py'])
  fs.copyFileSync(path.join(root,name),path.join(dir,name));
 fs.cpSync(path.join(root,'web/viewer/include'),path.join(dir,'web/viewer/include'),{recursive:true});
 fs.writeFileSync(path.join(dir,'src/hearth.h'),'#define HEARTH_PANEL 1\n'+fs.readFileSync(path.join(root,'src/hearth.h'),'utf8'));
 execFileSync(process.env.PYTHON||'python',['tools/worldview.py','--live'],{cwd:dir,stdio:'inherit'});
 const files=[root,dir].map(d=>path.join(d,'web/worldlive.js'));
 const renderers=files.map(f=>{
  const m=new WebAssembly.Module(Buffer.from(fs.readFileSync(f,'utf8').split("'")[1],'base64'));
  const v=new WebAssembly.Instance(m,{env:{sin:Math.sin,cos:Math.cos,fmod:(a,b)=>a%b}}).exports;
  const frame=new Uint16Array(v.memory.buffer,v.frameAddress(),57600);
  const base=new Uint16Array(v.memory.buffer,v.baseAddress(),57600);
  for(let i=0;i<57600;i++)base[i]=Math.imul(i,65521)^Math.imul(i+1,2333);
  return {v,frame,base};
 });
 let cases=0;
 for(let k=21;k<=29;k++){
  const scale=2+(k-21)%3,x=scale*24,y=scale*20;
  for(const [px,py] of [[x,y],[120,120],[240-x,240-y],[120,240-y],[x,240-y]]){
   for(let n=0;n<60;n++){
    const pair=renderers.map(({v,frame,base})=>{
     v.draw(0,0,0,0,0,3.581*n,-1,90,120,70,n&1?70:100,(n>>1)&1,k|(px<<8)|(py<<16),0,0);
     if(n===0){
      let changed=0;
      for(let i=0;i<frame.length;i++){
       if(frame[i]===base[i])continue;
       const dx=i%240-px,dy=Math.floor(i/240)-py;
       a.ok(dx>=-x&&dx<x&&dy>=-y&&dy<y,'火焰越过拖动边界');
       changed++;
      }
      a.ok(changed>1000,'火焰未绘制');
     }
     return frame;
    });
    a.deepEqual(pair[0],pair[1]);
    cases++;
   }
  }
 }
 // 同尺寸、同采样时刻，旺燃的高亮焰尖应明显多于微燃。
 const {v,frame,base}=renderers[0];base.fill(0);
 function tips(k){
  let count=0;
  for(let n=0;n<24;n++){
   v.draw(0,0,0,0,0,.37*n,-1,90,120,70,100,0,k|(120<<8)|(120<<16),0,0);
   for(let i=0;i<120*240;i++)if((frame[i]>>11)>23)count++;
  }
  return count;
 }
 for(let k=24;k<27;k++)a.ok(tips(k+3)>2*tips(k),'炭火强弱未拉开');
 console.log('壁炉火逐像素对照通过',cases,'帧');
}finally{
 if(path.dirname(path.resolve(dir))===path.resolve(temp)&&path.basename(dir).startsWith('hearth-'))
  fs.rmSync(dir,{recursive:true,force:true});
}
