// 本地预览使用固件的缩略图和图集，独立模拟游姿和互动，不读设备。
(()=>{
const img=src=>{if(!src)return null;const a=new Image;a.src=src;return a};
const sheets=fishArt.atlas.map(img),plates=fishArt.scenes.map(img);
const kinds='金鱼 孔雀鱼 灯鱼 斗鱼 神仙鱼 虾 螃蟹 龟 水母 河蚌 海星 章鱼 蝾螈 螺 虾米 魔鬼鱼 鲨鱼 鲸鱼 小丑鱼 美人鱼 珊瑚 海里的鱼 比奇堡 金龙鱼'.split(' ');
const scenes='水草溪流 珊瑚礁 月光深海 赛博之夜 水草溪流 珊瑚礁 月光深海 沉船遗迹 冰晶洞穴 海底火山 棱镜黑 白沙环礁 失落神殿 沉船遗迹 冰晶洞穴 海底火山 棱镜黑 白沙环礁 失落神殿 荧光海 琥珀屏 绿磷屏 星夜蓝 樱花粉 - 生态鱼缸 深海探照 珊瑚表盘 -'.split(' ');
const palettes=['#68ebff','#ffd16c','#9dff98','#90c8ff','#ffaacf'];
const {sin,cos,PI}=Math;
// 以鱼体纵轴为 X，Y 向下，Z 朝观察者。每一节脊椎有独立的朝向和椭圆截面。
// 金龙鱼的剖面为侧面原图中的 [X、中心 Y、半高、半宽]，鳍膜与尾端保持轻薄。
const gold=img(fishArt.gold),skins=new Map(),motion=new WeakMap();
const back=[[0,72,48,.9],[55,72,36,1.8],[74,72,19,7],[124,74,37,13],
 [195,74,46,21],[285,73,48,27],[347,71,41,29],[390,71,33,27],
 [418,68,26,23],[433,64,19,18],[445,58,11,12],[454,55,4,2],[480,51,6,.6]];
const clamp=(v,a=0,b=1)=>Math.max(a,Math.min(b,v));
function skin(k){
 if(skins.has(k))return skins.get(k);
 const big=k===23,a=big?gold:sheets[k>=14?4:0];
 if(!a?.naturalWidth)return;
 const w=big?240:64,h=big?80:64,W=Math.round(w*1.4),H=Math.round(h*1.4);
 const canvas=document.createElement('canvas');canvas.width=W;canvas.height=H;
 const b=canvas.getContext('2d');
 if(big)b.drawImage(a,0,0,w,h);else b.drawImage(a,64*k,0,w,h,0,0,w,h);
 const rgba=b.getImageData(0,0,w,h).data,depth=new Float32Array(w*h),strips=[];
 const frame=b.createImageData(W,H),zMap=new Float32Array(W*H);
 for(let x=0,j=1;x<w;x++){
  const u=x/w;
  let cy,ry,rz;
  if(big){
   while(back[j][0]<2*x)j++;
   const l=back[j-1],r=back[j],t=(2*x-l[0])/(r[0]-l[0]);
   const at=i=>(l[i]+(r[i]-l[i])*t)/2;
   cy=at(1);ry=at(2);rz=at(3)
  }else{
   let y0=h,y1=0;
   for(let y=0;y<h;y++)if(rgba[4*(y*w+x)+3]>100){y0=Math.min(y0,y);y1=y}
   cy=(y0+y1)*.5;ry=Math.max(1,(y1-y0)*.5);
   rz=Math.max(.6,Math.min(ry*.78,7)*Math.sqrt(Math.max(0,1-((u-.61)/.30)**2)))
  }
  for(let y=0;y<h;y++)depth[y*w+x]=rz*Math.sqrt(Math.max(0,1-((y-cy)/ry)**2));
  strips.push({u,x:0,z:0,dx:0,dz:0,zoom:1,lift:0})
 }
 // 左右鱼皮在鼻端和下颌合拢，半透明抗锯齿边缘不遮住后面的实体。
 for(let y=0;y<h;y++){
  let tip=big?225:w-1;
  while(tip>0&&rgba[4*(y*w+tip)+3]<180)tip--;
  for(let i=tip-5;i<w;i++)if(i>=0)depth[y*w+i]*=Math.sqrt(Math.max(0,(tip-i)/6))
 }
 const tone=(Math.round(.52*h)*w+Math.round(.61*w))*4;
 const color='rgb('+rgba[tone]+','+rgba[tone+1]+','+rgba[tone+2]+')';
 // 只扫描游鱼占用的行，留出俯仰与透视的余量。
 let rowMin=h,rowMax=0;
 for(let j=0;j<w*h;j++)if(rgba[j*4+3]>=112){rowMin=Math.min(rowMin,Math.floor(j/w));rowMax=Math.max(rowMax,Math.floor(j/w))}
 const first=Math.max(0,Math.floor(H/2+(rowMin-h/2-.014*w-1)*1.23));
 const end=Math.min(H,Math.ceil(H/2+(rowMax-h/2+.014*w+1)*1.23));
 const data={w,h,W,H,b,canvas,rgba,depth,strips,frame,zMap,first,end,color};
 skins.set(k,data);return data
}
// 减速至池边时逐渐朝前看，尾部稍后才跟随转向。互动改变游向时限制角速度。
function bearing(f,phase,time,target,weight){
 const large=f.k===23,turn=clamp(cos(phase)*(large?6:7.6),-1,1);
 const yaw=(1-turn*(1.23-.23*turn*turn))*PI/2,prev=motion.get(f);
 const dt=time-(prev?.time??0),angle=yaw+(target-yaw)*weight;
 let head=angle,speed=0;
 if(prev&&dt>0&&dt<.2){
  const step=(large?1.85+weight*2.3:4.2)*dt;
  head=prev.head+clamp(angle-prev.head,-step,step);
  speed=prev.speed+(head-prev.head-dt*prev.speed)*Math.min(1/dt,8)
 }
 motion.set(f,{head,time,speed});return [head,speed]
}
function spine(mesh,angle,speed,beat){
 const {strips:s,w}=mesh,mid=w>>1;
 for(const p of s){
  const tail=1-p.u,wave=tail*tail;
  const a=angle-speed*wave*.31+wave*(.23+.51*tail)*sin(beat-6*tail);
  p.dx=cos(a);p.dz=sin(a);p.lift=.014*w*wave*cos(beat-5*tail)
 }
 // 从躯干中心向两端积分，掉头时脊椎弧长不变。
 for(const step of [-1,1])for(let i=mid+step;i>=0&&i<w;i+=step){
  const p=s[i],a=s[i-step];
  p.x=a.x+step*(p.dx+a.dx)*.5;p.z=a.z+step*(p.dz+a.dz)*.5;
  p.zoom=1/(1-.36*p.z/w)
 }
}
// 沿截面投影左右两层鱼皮。逐行填充相邻截面的间距，深度比较保留离镜头最近的鳞片。
function project(mesh){
 const {w,h,W,H,rgba,depth,strips,frame,zMap,b}=mesh,dst=frame.data;
 dst.fill(0);zMap.fill(-1000);
 for(let y=mesh.first;y<mesh.end;y++)for(const side of [-1,1]){
  let prev=-1;
  for(let x=0;x<w;x++){
   const p=strips[x],sy=Math.floor((y-H/2)/p.zoom+h/2-p.lift);
   if(sy<0||sy>=h){prev=-1;continue}
   const j=sy*w+x,src=j*4;
   if(rgba[src+3]<112){prev=-1;continue}
   const d=side*depth[j],z=p.z+d*p.dx,xx=Math.round(W/2+(p.x-d*p.dz)*p.zoom);
   const step=prev<xx?1:-1,start=prev<0||prev===xx?xx:prev+step;
   const light=.91+.09*side*p.dx+.18*z/w;
   for(let i=start;i!==xx+step;i+=step){
    const pixel=y*W+i;
    if(i<0||i>=W||z<zMap[pixel])continue;
    zMap[pixel]=z;const k=pixel*4;
    dst[k]=rgba[src]*light;dst[k+1]=rgba[src+1]*light;dst[k+2]=rgba[src+2]*light;dst[k+3]=Math.max(dst[k+3],rgba[src+3])
   }
   prev=xx
  }
 }
 b.putImageData(frame,0,0)
}
// 胸鳍从鳃盖后方向外展开，正面可看到两片。眼睛、嘴角和触须随头部转动。
function fins(c,point,beat){
 for(const side of [-1,1]){
  const q=(x,y,z)=>point(x,y,side*z),[x,y]=q(358,92,16);
  const reach=75+12*sin(beat),end=q(273,115+14*cos(beat),reach);
  const g=c.createLinearGradient(x,y,...end);
  g.addColorStop(0,'#bb661b');g.addColorStop(.55,'#d6973bd9');g.addColorStop(1,'#fbe2a784');
  c.beginPath();c.moveTo(x,y);c.quadraticCurveTo(...q(318,87,53),...end);
  c.quadraticCurveTo(...q(304,136,46),x,y);c.fillStyle=g;c.fill();
  c.strokeStyle='#ffc579b0';c.lineWidth=1.15;
  for(let i=0;i<5;i++){
   c.beginPath();c.moveTo(x,y);c.quadraticCurveTo(...q(315,91+i*10,49),...end);c.stroke()
  }
 }
}
function face(c,point,sideView){
 c.lineCap='round';
 for(const side of [-1,1]){
  const show=clamp((side*sideView+.38)*6);if(!show)continue;
  c.save();c.globalAlpha*=show;
  const [x,y]=point(421,61,side*21),size=8+side*sideView*2;
  const eye=c.createRadialGradient(x-1,y-1,0,x,y,size);
  eye.addColorStop(0,'#131011');eye.addColorStop(.5,'#231505');eye.addColorStop(.65,'#995218');
  eye.addColorStop(.82,'#f0c269');eye.addColorStop(1,'#583113');
  c.fillStyle=eye;c.beginPath();c.ellipse(x,y,size*.82,size,0,0,PI*2);c.fill();
  c.fillStyle='#fff1cf';c.beginPath();c.arc(x-1.8,y-2,1.2,0,PI*2);c.fill();c.restore()
 }
 const q=point;
 const jaw=c.createLinearGradient(...q(451,55,0),...q(414,98,0));
 jaw.addColorStop(0,'#dca34c');jaw.addColorStop(.32,'#eac37f');jaw.addColorStop(.82,'#f0d899ee');jaw.addColorStop(1,'#aa693626');
 c.save();c.globalAlpha*=clamp((.50-Math.abs(sideView))*4);
 c.beginPath();c.moveTo(...q(429,77,-17));c.bezierCurveTo(...q(448,49,-13),...q(448,49,13),...q(429,77,17));
 c.bezierCurveTo(...q(414,104,17),...q(414,104,-17),...q(429,77,-17));
 c.fillStyle=jaw;c.fill();
 c.beginPath();c.moveTo(...q(429,77,-17));c.bezierCurveTo(...q(453,53,-11),...q(453,53,11),...q(429,77,17));
 c.strokeStyle='#713c13';c.lineWidth=2.3;c.stroke();
 c.beginPath();c.moveTo(...q(434,74,-13));c.quadraticCurveTo(...q(451,52,0),...q(434,74,13));
 c.strokeStyle='#fff1bb';c.lineWidth=1.8;c.stroke();c.restore();
 for(const side of [-1,1]){
  c.beginPath();c.moveTo(...q(448,56,side*5));
  c.quadraticCurveTo(...q(461,50,side*12),...q(476,50,side*24));
  c.strokeStyle='#ebae53';c.lineWidth=1.9;c.stroke()
 }
}
// 小鱼只有 64 像素图集。用体色和横截面大小补出正面被压在轮廓边缘的胸鳍与双眼。
function smallFace(c,mesh,k,beat,angle){
 const {strips,color}=mesh,p=strips[50],a=strips[39];
 const forward=clamp(1.6-3.4*Math.abs(cos(angle)));
 if(!forward)return;
 const heave=k===4?1.3:1,wide=k===1?4.1:k===2?4.6:6.4;
 const reach=2.5*wide+2*sin(beat),eyeY=k===17?2:-heave*2.8;
 c.globalAlpha*=forward;
 for(const side of [-1,1]){
  const root=a.x*a.zoom+side*wide*.75,end=root+side*(reach-wide);
  c.beginPath();c.moveTo(root,2);c.quadraticCurveTo(end,2,end,7+2*cos(beat));
  c.quadraticCurveTo(root,7,root,2);c.fillStyle=color;c.fill();
  c.lineWidth=.65;c.strokeStyle='#ffffee70';c.stroke();
  const x=(p.x+side*wide*.85)*p.zoom;
  c.fillStyle='#271d16';c.beginPath();c.arc(x,eyeY,1.3,0,2*PI);c.fill();c.stroke();
  c.fillStyle='#fffbea';c.beginPath();c.arc(x-.35,eyeY-.4,.4,0,2*PI);c.fill()
 }
}
function swim(c,f,t,phase,x,y,n,target,weight){
 const mesh=skin(f.k);if(!mesh)return false;
 const [angle,speed]=bearing(f,phase,t,target,weight);
 const beat=t*(f.k===23?2.22:5.3)+.23*sin(1.15*t+f.id)+f.id;
 spine(mesh,angle,speed,beat);project(mesh);
 const {canvas,w,W,H,strips}=mesh;
 c.save();c.translate(x,y);c.rotate(.038*sin(phase*3));c.scale(n/w,n/w);
 if(f.hue)c.filter='hue-rotate('+f.hue*36+'deg)';
 c.imageSmoothingEnabled=true;
 const point=(x,y,z)=>{
  const p=strips[x>>1];
  return [(2*p.x-z*p.dz)*p.zoom,(y-80+2*p.lift)*p.zoom]
 };
 const frontal=f.k===23?clamp((sin(angle)-.63)/.32):0;
 if(frontal){c.save();c.scale(.5,.5);c.globalAlpha*=frontal;fins(c,point,beat);c.restore()}
 c.drawImage(canvas,-W/2,-H/2);
 if(frontal){
  c.scale(.5,.5);c.globalAlpha*=frontal;
  c.save();c.globalAlpha*=clamp((.45-Math.abs(cos(angle)))*4);fins(c,point,beat);c.restore();
  face(c,point,cos(angle))
 }else if(f.k!==23)smallFace(c,mesh,f.k,beat,angle);
 c.restore();return true
}
function sprite(c,k,st,n=80,hue=0){
 if(k===23&&st===0&&gold?.naturalWidth){
  c.save();if(hue)c.filter='hue-rotate('+hue*36+'deg)';
  c.imageSmoothingEnabled=true;c.drawImage(gold,0,n/3,n,n/3);c.restore();return
 }
 const wide=st>=4||k>=14||k===11&&st===0,s=sheets[wide?4:st];if(!s?.naturalWidth)return;
 c.save();if(hue)c.filter='hue-rotate('+hue*36+'deg)';c.imageSmoothingEnabled=st===0;
 c.drawImage(s,64*k,wide?st*64:0,64,64,0,0,n,n);c.restore()
}
function ground(c,i){
 const a=plates[i];
 if(a?.naturalWidth){c.imageSmoothingEnabled=!(i>=4&&i<=12);c.drawImage(a,0,0,480,480);return}
 c.fillStyle='#010b13';c.fillRect(0,0,480,480);c.fillStyle=palettes[i-19]||'#459bc1';c.font='bold 16px Consolas';c.fillText('~ ~ ~ ~ ~ ~ ~ ~ ~ ~ ~ ~ ~ ~ ~ ~ ~ ~ ~ ~ ~ ~ ~',5,52);c.fillText(' ( (  )   ( (  ) ( (     ((   ) ( (    (  )',0,440);
 for(let j=0;j<86;j++)c.fillRect((j*137)%479,(j*j*37)%460,2,2)
}
const ease=t=>{t=clamp(t);return t*t*(3-2*t)};
const slots=[[0,0],[1,-1],[1,1],[2,0],[2,-2],[2,2],[3,-1],[3,1],[3,-3],[3,3],[4,-2],[4,2],[4,0],[5,1],[5,-1]];
function whale(c,d,style,bg,oval){
 const rise=ease((d-.55)/3.35)-ease((d-6.35)/3.55);
 const x=2*(283-32*d+35*ease((d-3)/4)),y=2*(132-57*rise+3.2*cos(d*2.08)),size=218+60*rise,beat=d*2.68;
 const pitch=.039*cos(d*2.3)-.31*sin(PI*clamp((d-.55)/3.35))+.36*sin(PI*clamp((d-6.35)/3.55));
 c.save();c.translate(x,y);
 if(style===4){
  c.fillStyle=palettes[bg-19]||'#a9f7ff';c.font='bold 24px monospace';c.textAlign='center';
  ['   _______   ',' /         \\ ','( O         )',' \\___  ____/ ','      \\/     '].forEach((s,i)=>c.fillText(s,-7,i*17-28));
  c.fillText('><',106,6*sin(beat))
 }else{
  c.scale(-1,1);c.rotate(pitch);c.scale(1+.016*sin(beat),1);c.translate(-size/2,-size/2);
  sprite(c,17,style,size)
 }
 c.restore();
 c.save();c.lineWidth=1.5;
 for(let i=0;i<22;i++){
  const u=(d*.81+i*.41421)%1;
  c.globalAlpha=.68*(1-u);
  oval(x+size*.48+56*u+8*sin(i*1.8+d),y+12*cos(beat-1.7*u)-pitch*size*.46-58*u*u,
       1+i%4*.8,'#c5ffff',true)
 }
 const ox=x-size*.155,oy=y-size*(style===4?.11:.158);
 for(let puff=0;puff<2;puff++){
  const t=d-3.5-1.7*puff;
  if(t<0||t>1.92)continue;
  const force=ease(t/.27)*(1-ease((t-.72)/.61));
  if(force>0)for(const sign of [-1,1]){
   const h=(puff?42:58)*force;
   c.globalAlpha=.9*force;c.beginPath();c.moveTo(ox,oy);
   c.quadraticCurveTo(ox,oy-h*.87,ox+sign*18*force,oy-h);
   c.lineWidth=5;c.strokeStyle='#338faf';c.stroke();c.lineWidth=3;c.strokeStyle='#fff';c.stroke()
  }
  for(let j=0;j<108;j++){
   const u=t-((j*47)%109)*.009;
   if(u<=0||u>=.91)continue;
   const py=oy-2*(puff?142:168)*((j%9)*.027+.79)*u+362*u*u;
   if(py>oy)continue;
   const px=ox+2*u*(((j*13)%59-29)*1.55+5);
   c.globalAlpha=(1-.72*u)*(1-.35*t);
   oval(px,py,1.4+j%4*.48,j%3?'#c8ffff':'#fff')
  }
 }
 c.restore()
}
let fx=null,last=0,lastFish=-1;
function start(i,v,x=236,y=155){
 const swimmers=v.state.tank||[],eligible=swimmers.filter(f=>[0,1,2,3,4,15,16,18,21,23].includes(f.k));
 if(i===1&&!eligible.length)return '请先投放一条能咬钩的鱼';
 const alt=eligible.filter(f=>f.id!==lastFish),a=alt.length?alt:eligible;
 const id=a[Math.floor(Math.random()*a.length)]?.id;
 if(i===1)lastFish=id;
 fx={i,x,y,owner:v.state,born:v.t,id,win:Math.random()<.5};last=v.t;
 if(i===4)fx.directions=new Map();
 if(i===2)Object.assign(fx,{dir:Math.random()<.5?1:-1,kind:Math.random()<.68?2:Math.floor(Math.random()*3),
                          count:11+Math.floor(Math.random()*5),mid:154+Math.random()*136});
 if(i===0||i===7){for(const f of swimmers)f.xp=(f.xp||0)+1}
}
function draw(c,v){
 const {t,state:s,style,extra,bg}=v;
 ground(c,bg);
 if(bg<19||bg===26||bg===27){
  const g=c.createLinearGradient(0,0,0,395);g.addColorStop(0,'#c0fff422');g.addColorStop(1,'#47e8f700');c.fillStyle=g;
  for(let i=0;i<6;i++){const a=60+i*96+20*sin(t*.3+i);c.beginPath();c.moveTo(a,0);c.lineTo(a+13+i*3,0);c.lineTo(a-12,385);c.lineTo(a-146,385);c.fill()}
 }
 if(fx?.owner!==s){fx={owner:s,born:-100};last=t}
 if(v.auto&&t-last>21){
  const event=Math.floor(Math.random()*7);
  if(start([0,1,2,3,5,6,7][event],v))start(2,v)
 }
 const d=t-fx.born,m=d<(fx.i===6?12:fx.i===2?10:fx.i===4?2.4:5)?fx.i:-1;
 const oval=(x,y,r,color,stroke=false)=>{c.beginPath();c.arc(x,y,r,0,PI*2);if(stroke){c.strokeStyle=color;c.stroke()}else{c.fillStyle=color;c.fill()}};
 const fish=(k,x,y,n,right,st=style,hue=0)=>{
  if(k===20||k===22){
   c.save();c.translate(x-n/2+(k===20?1.7*sin(t*1.6):0),y-n/2);
   if(st===4){
    c.fillStyle=palettes[bg-19]||'#a9f7ff';c.font='bold 21px monospace';c.textAlign='center';
    c.fillText(k===20?' Y Y ':' /\\  /\\ ',n/2,n/2-8);
    c.fillText(k===20?'_|||_':'|oo||oo|',n/2,n/2+12)
   }else sprite(c,k,st,n,hue);
   c.restore();return
  }
  c.save();c.translate(x,y);c.scale((right?1:-1)*(1+.028*sin(t*8+k)),1);c.rotate(.06*sin(t*3+k));
  if(st===4&&(k===21||k===23)){
   c.fillStyle=palettes[bg-19]||'#a9f7ff';c.font='bold '+(k===23?30:22)+'px Consolas';c.textAlign='center';
   c.fillText(k===21?'><(=o>':'>((((((o>',0,0)
  }else if(st===4&&(k<5||k===18)){c.fillStyle=palettes[bg-19]||'#72fff3';c.font='bold 16px Consolas';c.textAlign='center';c.fillText(s.shape||'><((o>',0,0)}
  else{c.translate(-n/2,-n/2);sprite(c,k,st,n,hue)}c.restore()
 };
 if(bg===25){
  // 来自水草顶端的小气泡。草缸底图已有自然光，不再覆盖通用光束。
  for(let i=0;i<7;i++){
   const u=(t*(.12+.011*i)+.267*i)%1;
   const x=[21,51,87,142,378,419,460][i]+6*sin(t*2.1+i+7*u);
   const y=[285,214,253,305,287,166,216][i]*(1-u);
   oval(x,y,1.8+i%4*.9,'#d6fffc99',true);oval(x-1,y-1,1,'#fff')
  }
 }
 if(m===2){
  const {count,mid,dir,kind}=fx;
  for(let j=count-1;j>=0;--j){
   const [col,row]=slots[j],sway=d*1.395-col*.72,a=d*2.43+j*2.35;
   const x=240+dir*(113*d-282-col*(style===4?86:52)-5.4*sin(a)-Math.abs(row)*3.6);
   const y=mid+row*(20.8+5*cos(sway*.7))+26*sin(sway)+6*cos(a);
   if(x< -52||x>532)continue;
   c.save();c.globalAlpha=1-.041*col;c.translate(x,y);c.rotate(dir*(.26*cos(sway)-.09*sin(a)));
   fish(kind,0,0,43*(.82+.039*((j*11)%8)),dir>0);c.restore()
  }
 }
 if(m===6)whale(c,d,style,bg,oval);
 if(m===4){
  c.save();c.lineWidth=2;
  for(let i=0;i<3;i++){
   const u=d-.16*i;
   if(u<0||u>=1.04)continue;
   c.globalAlpha=1-.94*u;oval(240,22,18+302*u,'#e3ffffbb',true)
  }
  c.restore()
 }
 if(m===0){for(let i=0;i<20;i++){const y=fx.y+(d-1.5)*55+i*3;if(d<3.6)oval(fx.x+sin(i*37)*32,y,3,'#ffce61')}}
 if(m===7){const y=393-10*sin(d*2);c.fillStyle='#743b17';c.fillRect(201,y,78,44);c.fillStyle='#ffbf31';c.fillRect(198,y+12,84,6);c.fillRect(213,y,5,44);c.fillRect(262,y,5,44);for(let j=0;j<24;j++)oval(240+sin(j)*33,y-((d*60+j*13)%132),3,'#ffec82')}
 const pull=Math.max(0,Math.min(1,(d-2.4)*.82)),hookY=-26+Math.min(1,d*1.6)*226-pull*(fx?.win?233:115),hookX=240+sin(d*6)*8;
 if(m===1&&d<4.2){c.strokeStyle='#f5f7eb';c.lineWidth=1.7;c.beginPath();c.moveTo(213,0);c.lineTo(hookX,hookY);c.arc(hookX-7,hookY,7,0,PI);c.stroke();oval(hookX-7,hookY+5,4,'#ff7766')}
 for(let i=0;i<s.tank.length;i++){
  const f=s.tank[i],{k,id,hue}=f,lo=[5,6,9,10,12,13,14,20,22].includes(k),n=k>=20?[145,111,163,216][k-20]:[15,16,17].includes(k)?114:k===2?62:85;
  if(k===20||k===22){
   const slot=s.tank.slice(0,i).filter(f=>f.k===20||f.k===22).length;
   fish(k,[96,384,240][slot%3],401-46*Math.floor(slot/3),n,true,style,hue);continue
  }
  const p=k===23?t*.153+id*3.264:t*(.2+.014*(id%7))+id*4.8;
  let target=0,weight=0;
  let x=240+191*sin(p),y=(lo?397-(id%3)*19:(v.fest?136:86)+((i*113)%(v.fest?222:250)))+16*sin(t*1.12+id*3),r=cos(p)>0;
  if(k===23){x=240+109*sin(p);y=126+16*sin(.27*t+id)+4*cos(.62*t+id);r=cos(p)>0}
  if(m===0&&!lo){const a=Math.min(1,d*1.6,(5-d)*.7);x+=(fx.x+sin(id*5)*71-x)*a;y+=(fx.y+cos(id*5)*48+(d-1)*48-y)*a;r=x<fx.x;target=Math.atan2(12,fx.x-x);weight=a}
  if(m===3&&i<2){const a=Math.min(1,d,(5-d)*.7);x+=(198+84*i-x)*a;y+=(221-y)*a;r=!i;target=i*PI;weight=a}
  if(m===4){
   const u=d-.039*(i*3%5),a=ease(u/.55)*(1-ease((u-.58)/1.79));
   if(!fx.directions.has(id))fx.directions.set(id,[x<n*.5+40?1:x>440-n*.5?-1:x<240?-1:1,y>252?-1:1]);
   const [side,dive]=fx.directions.get(id);
   const reach=lo?43:k===23?70:127;
   x+=a*(clamp(x+side*reach,n*.46,480-n*.46)-x);
   y+=a*(lo?0:dive*83+8*sin(5.3*u+i));
   target=Math.atan2(lo?0:dive*83,side*reach);weight=ease(u/.13)*(1-ease((u-.36)/.87));
   if(weight>.08){
    r=side>0;
    for(let j=0;j<8;j++){
     const v=(2.6*u+.127*j)%1;
     oval(x-side*(n*.4+v*33),y-dive*23*v+8*sin(i+8*j+t*5),1.6+j%3,'#e1ffffaf',true)
    }
   }
  }
  if(m===1&&fx.id===id){
   const a=Math.max(0,Math.min(1,(d-.38)*1.7,(fx.win?4.4-d:3.3-d)*2));
   x+=(hookX-(k===23?80:25)+sin(d*24)*6-x)*a;y+=(hookY+8+sin(d*15)*3-y)*a;r=true;weight=a;
   if(fx.win&&d>3.18)for(let h=0;h<21;h++)oval(240+sin(h)*92,8+((d-3)*85+h*7)%140,2.5,'#ffe371')
  }
  if(style===0&&(k<5||[16,17,18,21,23].includes(k))&&swim(c,f,t,p,x,y,n,target,weight))continue;
  fish(k,x,y,n,r,style,hue)
 }
 // 生态鱼缸有自己的水草气泡。
 for(let i=bg===25?8:0;i<(extra?44:8);i++){
  const x=(i<8?(i*143)%475:80+sin(i*26)*13)+6*sin(t*2+i),y=480-((t*(25+(i%7)*5)+i*97)%495),r=1.5+i%5;
  oval(x,y,r,'#d4fffc80',true);oval(x-1,y-1,1.1,'#f2ffffac')
 }
 if(m===5||m===3){c.fillStyle='#ff9dbf';c.font='bold 22px sans-serif';for(let i=0;i<(m===3?3:19);i++)c.fillText('♥',230+sin(i*5+t)*(m===3?23:160),m===3?200-i*14-d*17:470-((i*123+d*111)%490))}
}
window.shoal.fish={draw,icon:sprite,ground,kinds,scenes,action:start,hit:(x,y,v)=>start(0,v,x,y)};
})();
