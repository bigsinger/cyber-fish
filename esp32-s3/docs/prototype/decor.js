'use strict';
// 简单可摆放物件共用局部坐标。只有序号和位置属于存档，动画按当前玩法时间计算。
const propNames=['圣诞树','雪人','小企鹅','垂耳兔','小狐狸','水豚'];
const propSizes=[156,90,78,83,89,83];
let propDrag=null,propPulse=null,skipTap=false;
function propArt(g,k,t,accent){
 const tau=Math.PI*2,s=Math.sin(t*2.8+k),ink='#35283c',red='#ec4943',cream='#fff1d9';
 function oval(x,y,w,h,f,r=0){
  g.beginPath();g.ellipse(x,y,w,h,r,0,tau);g.fillStyle=f;g.fill()
 }
 function path(d,f){g.fillStyle=f;g.fill(new Path2D(d))}
 function line(d,f,w=2){g.lineWidth=w;g.strokeStyle=f;g.stroke(new Path2D(d))}
 function star(x,y,n,angle=0){
  g.save();g.translate(x,y);g.rotate(angle);g.beginPath();
  for(let i=0;i<10;i++){const a=i*Math.PI/5,r=i%2?n*.48:n;g.lineTo(r*Math.sin(a),-r*Math.cos(a))}
  g.fillStyle='#fff09b';g.fill();g.restore()
 }
 g.save();g.lineCap='round';g.lineJoin='round';
 oval(0,39,34,5,'#23354c30');
 if(k===0){
  g.fillStyle='#945638';g.fillRect(-6,23,12,17);
  for(let i=0;i<4;i++){
   g.save();g.translate(0,31-i*16);g.scale(1-.145*i,.98-.08*i);
   path('M-39 0Q-15-17 0-43Q14-17 39 0Q22 5 18 3Q3 11-5 6Q-23 4-39 0','#104e4c');
   path('M-39-3Q-18-18 0-43L24-14 35-5Q20-1 7-4Q3 3-10-1Q-25 1-39-3',i%2?'#16875d':'#126a53');
   path('M-38-4L-17-23-23-9-1-18-11-7 8-10Q-1-1-13-3L-11-6Q-24-2-38-4','#41b77b');
   line('M-30-9Q-4 6 31-13','#f7c85b',1.25);g.restore()
  }
  for(let i=0;i<26;i++){
   let y=-24+i*2.15,x=(10+(y+20)*.42)*Math.sin(43*i);
   let q=1.5+.58*Math.sin(t*4+i);
   g.shadowColor=['#ffb42b','#ff3244','#71fbe0'][i%3];g.shadowBlur=5;
   oval(x,y,q,q,['#fff9ac','#ff6565','#69e9ff'][i%3]);g.shadowBlur=0;
   if(i%5===2){oval(x,y,3,3,red);oval(x-1,y-1,.93,.93,'#fff1c7')}
  }
  g.shadowColor='#ffcf38';g.shadowBlur=9;star(0,-39,9,s*.085);g.shadowBlur=0;
  for(const x of [-21,20]){g.fillStyle=x>0?'#f4b03c':red;g.fillRect(x-7,29,14,11);g.fillStyle=x>0?red:cream;g.fillRect(x-1,29,2,11);g.fillRect(x-8,31,16,2)}
 }else if(k===1){
  line('M-17 12L-37-6M-32-1L-33-10M17 12L37-7M32-2L34-12','#ad6337',4);
  oval(0,16,28,25,'#c5dced');oval(-3,14,24,23,'#f4fcff');oval(0,-12,22,21,'#dbeaff');oval(-2,-14,20,18,'#fffdfb');
  for(let x of [-8,8])oval(x,-14,2.3,3,ink);
  for(let y of [17,29])oval(0,y,2.3,2.3,ink);
  path('M-1-11L17-6-2-5','#ff8e24');line('M-20 3Q0 11 20 3M10 6L16 24',red,8);
  path('M-19-25Q-8-57 21-31L26-21Q5-28-19-25',red);oval(24,-23,5,5,cream);line('M-19-25Q0-31 19-25',cream,6)
 }else{
  const fur=['','','#233451','#fff0e4','#e87532','#c28a5e'][k];
  for(const x of [-1,1]){
   oval(12*x,36,11,5,k===2?'#ffab46':fur,-x*.16);
   if(k===4){g.save();g.scale(x,1);path('M8-9L28-31Q33-14 25-2',fur);path('M16-9L26-24 24-8','#62333c');g.restore()}
   if(k===5)oval(20*x,-11,6,7,'#81523f');
  }
  oval(0,12,25,26,fur);oval(0,16,18,20,k===5?'#e0b18a':cream);
  oval(0,-4,26,22,fur);
  for(const x of [-1,1]){
   if(k===3){oval(23*x,-4,9,28,'#f8dcda',x*(.19+.05*s));oval(25*x,-4,5,21,'#ffafba',x*.19)}
   if(k===2||k===4)oval(9*x,0,13,14,cream,k===4?x*.5:0);
   if(k===5)oval(0,5,12,9,'#8c5846');
   oval(x*10,-3,2.5,s>.96?.5:3.5,ink);
   if(s<.96)oval(x*10-1,-4,.94,.94,'white');
   oval(x*15,4,4,2.4,'#ff928c99');
   oval(21*x,16,6,10,fur,.23*x+x*(accent?.89:.09*s))
  }
  if(k===2)path('M-6 3Q0 0 6 3L0 9Z','#ff9438');
  else{oval(0,3,3.3,2.2,k===3?'#e49197':ink);line('M0 5q-2 6-6 3M0 5q2 6 6 3',ink,1.35)}
  if(k===5){oval(0,-26,10,8,'#ff9223');oval(6,-34,7,3,'#549455',-.43)}
  else{line('M-20 14Q0 23 20 14',k===4?'#359b8a':red,5);oval(7,19,3,3,'#faca5a')}
 }
 if(accent){star(-31,-27,6,t);star(33,-21,4,-t);star(14,-34,5,t)}
 g.restore()
}
function decorMenu(){
 $('props').replaceChildren();
 propNames.forEach((n,i)=>{
  const has=V.props.some(p=>p.k===i);
  const b=btn($('props'),n,()=>{
   if(has)V.props=V.props.filter(p=>p.k!==i);
   else{
    if(V.props.length>=3)return toast('最多摆放三种，点已选的可以移除');
    const points=key==='farm'?[[85,120],[386,119],[239,123]]:key==='fireworks'?[[240,342],[95,370],[378,370]]:[[93,366],[386,367],[245,157]];
    const [x,y]=points.find(([x,y])=>V.props.every(p=>Math.hypot(p.x-x,p.y-y)>88))||points[0];
    V.props.push({k:i,x,y});
   }
   persist();decorMenu()
  },'scene',has);
  const a=document.createElement('canvas');a.width=a.height=84;b.prepend(a);
  const c=a.getContext('2d');c.translate(42,43);c.scale(.77,.77);propArt(c,i,0,false)
 });
 $('clearProps').disabled=!V.props.length;
}
listen('clearProps',()=>{V.props=[];persist();decorMenu()});
function drawProps(c,v){
 for(const p of v.props){
  const d=propPulse?.p===p?v.t-propPulse.start:99,fit=propSizes[p.k]/100,pulse=d<.9;
  c.save();c.translate(p.x,p.y-(pulse?Math.abs(Math.sin(d*6.98))*12:0));c.scale(fit,fit);
  propArt(c,p.k,v.t,pulse);c.restore()
 }
}
function propAt(x,y){return [...V.props].reverse().find(p=>Math.abs(p.x-x)<.4*propSizes[p.k]&&Math.abs(p.y-y)<.47*propSizes[p.k])}
function touchedProp(x,y){
 if(skipTap){skipTap=false;return true}
 const p=propAt(x,y);if(!p)return false;
 propPulse={p,start:V.t};return true
}
function wireProps(canvas){
 canvas.onpointerdown=e=>{
  skipTap=false;
  const [x,y]=localPoint(e),p=propAt(x,y);
  if(!p||!e.isPrimary)return;
  propDrag={p,id:e.pointerId,dx:p.x-x,dy:p.y-y};
  canvas.setPointerCapture(e.pointerId);
 };
 canvas.onpointermove=e=>{
  if(!propDrag||propDrag.id!==e.pointerId)return;
  const {p,dx,dy}=propDrag,[x,y]=localPoint(e),r=propSizes[p.k]/2;
  if(!skipTap&&Math.hypot(p.x-x-dx,p.y-y-dy)<4)return;
  skipTap=true;p.x=clamp(x+dx,r,480-r);p.y=clamp(y+dy,r,480-r)
 };
 canvas.onlostpointercapture=()=>{if(propDrag)persist();propDrag=null}
}
