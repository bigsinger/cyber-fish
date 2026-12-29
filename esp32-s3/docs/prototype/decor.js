'use strict';
// 简单可摆放物件共用局部坐标。只有序号和位置属于存档，动画按当前玩法时间计算。
const propNames=['圣诞树','雪人','小企鹅','垂耳兔','小狐狸','水豚','小号蛋糕','中号蛋糕','大号蛋糕'];
// 原型为 480 像素画布。树和蛋糕按实机图包中去掉透明边距后的可见大小绘制。
const propSizes=[361.1,90,78,83,89,83,228,268,356];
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
 if(k>=6){
  // 蛋糕的局部画布为 100 × 100。图包保留火苗底色，实屏再叠加烛光脉动。
  const big=k===8,mini=k===6;
  function band(x,y,r,h,col){
   const D=r*.2;
   g.fillStyle=col;g.fillRect(x-r,y,2*r,h);
   oval(x,y+h,r,D,col);oval(x,y,r,D,col)
  }
  function tier(y,r,h,col,shadow,icing){
   const fill=g.createLinearGradient(-r,0,r,0);
   fill.addColorStop(0,shadow);fill.addColorStop(.28,col);fill.addColorStop(.65,col);fill.addColorStop(1,shadow);
   band(0,y,r,h,fill);
   oval(0,y+h,r,r*.2,shadow);
   band(0,y,r,h-3,fill);
   for(let j=-3;j<=3;++j){
    const a=j*.41,x=r*Math.sin(a),top=y+r*.19*Math.cos(a);
    oval(x,top+1,(j%2?5:3.3)*Math.cos(a),j%2?5:9,icing)
   }
   band(0,y,r+1.3,3,icing);oval(0,y,r,r*.19,'#fff7e4')
  }
  function berry(x,y){
   oval(x,y+2,5,3,'#b52b48');oval(x,y,4.9,5.9,'#ff4554');
   oval(x-1.5,y-1.6,1.5,2,'#ffb4a3');
   oval(x+1.5,y-5,4,1.8,'#31a97d',-.53);oval(x-2,y-5,3,1.6,'#067269',.63)
  }
  function heart(x,y,n){
   g.save();g.translate(x,y);g.scale(n,n);
   path('M0 5C-15-5-4-10 0-5C4-10 15-5 0 5','#bd2047');
   path('M0 3C-11-5-3-9 0-5C3-9 11-5 0 3','#ff4866');g.restore()
  }
  if(mini){
   path('M-32 8L32 8 24 37Q0 48-24 37Z','#d64a71');
   path('M-29 10L25 10 19 37Q0 44-22 36Z','#ff87a1');
   line('M-22 10L-17 35M-11 15L-9 37M0 16V38M11 15L9 37M22 10L17 35','#fff0c3',4);
   oval(0,9,34,11,'#994055');oval(0,5,35,12,'#ffd99c');
   oval(0,1,35,12,'#fff4d8');oval(-4,-7,25,10,'#ffae95',-.13);
   oval(0,-11,28,10,'#fff9ef',-.13);oval(2,-17,16,7,'#ffcbaf');
   berry(-22,-10);berry(21,-13);heart(0,25,1.4)
  }else{
   band(0,33,45,3,'#b76e37');oval(0,32,45,9,'#ffd260');oval(0,31,42,8,cream);
   if(big){
    tier(11,39,18,'#ff8cac','#be345c','#ffedcf');
    tier(-12,23,18,'#ffbf98','#f36762','#fff2df');
    for(const x of [-29,29])berry(x,7);
    for(const x of [-24,0,24])heart(x,x?24:27,1);
    for(const x of [-12,12])star(x,1,4.8);
    berry(0,-10)
   }else{
    tier(-2,38,30,'#64dcdd','#15749f','#e2ffff');
    line('M-37 14Q0 27 37 14','#2180a4',4);
    line('M-37 13Q0 26 37 13','#ffe77e',2.5);
    for(const x of [-27,-13,0,13,27])star(x,28-x*x*.006,4.6);
    for(const x of [-28,28]){
     oval(x,-4,6,6,'#483988');oval(x-2,-6,2,2,'#aeb6ff')
    }
    berry(-9,1);berry(9,1)
   }
  }
  const n=k-6,dy=mini?-34:big?-35:-29;
  for(let i=-n;i<=n;++i){
   const x=i*(big?9:16),y=dy+2*Math.abs(i),h=(mini?17:big?22:26)-2*Math.abs(i);
   g.fillStyle=i%2?'#fe597b':'#18a9a4';g.fillRect(x-2.5,y,5,h);
   for(let j=4;j<h;j+=7)line('M'+(x-2)+' '+(y+j)+' l4 -2','#fff1cf',2);
   line('M'+x+' '+y+'v-3',ink,1.6);
   const wave=Math.sin(7*t+i*4);
   g.shadowColor='#ffbe37';g.shadowBlur=6+wave;
   oval(x,y-6,3.5,5+wave,'#ff8c26',.14*wave);
   oval(x,y-5,2,3.2,'#fff8a0');g.shadowBlur=0
  }
 }else if(k===0){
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
// 以 240 点屏幕为准，和固件共用可见边界与树冠、蜡烛上方的命中规则。
const propBounds=[[72,81],[21,21],[21,21],[21,21],[21,21],[21,21],[40,52],[60,61],[80,82]].concat(window.sceneAccents?.bounds||[]);
function propHit(k,dx,dy){
 const [w,h]=propBounds[k];
 dx=Math.abs(dx);
 if(k>0&&k<6)return dx*dx+dy*dy<22*22;
 if(dx>w||Math.abs(dy)>h)return false;
 if(k>=9)return true;
 if(!k)return dx<=Math.min(72,16+Math.floor(Math.max(0,dy+65)*.46));
 if(dy<-Math.floor(h/3))return dx<=[11,30,40][k-6];
 return k!==8||dy>=6||dx<=50
}
function placeProp(p,x=p.x,y=p.y){
 const [w,h]=propBounds[p.k];
 p.x=clamp(x,w*2,480-w*2);p.y=clamp(y,h*2,480-h*2);
 return p
}
function newProp(k){
 const xs=key==='space'?[26,211,119]:[120,47,193];
 const cy=key==='farm'?63:key==='fireworks'?171:key==='space'?125:175;
 let score=Infinity,choice;
 const [w,h]=propBounds[k];
 const slots=k>=21&&k<30?[[120,239],[0,239],[239,239]]:[...xs.map(x=>[x,cy]),[0,0],[239,0],[0,239],[239,239]];
 // 四个角和原先的三个候选点不够九种使用，补足上下中线和两侧。
 slots.push([120,0],[120,239],[0,120],[239,120],[120,120]);
 for(const [x,y] of slots){
  const a=placeProp({k,x:2*x,y:2*y});
  let overlap=0;
  for(const p of model.props){
   const [u,v]=propBounds[p.k];
   overlap+=Math.max(0,w+u+4-Math.abs(a.x-p.x)/2)*Math.max(0,h+v+4-Math.abs(a.y-p.y)/2)
  }
  if(overlap<score){choice=a;score=overlap}
  if(!score)break
 }
 return choice
}
function decorMenu(){
 for(const p of model.props)if(!p.k||p.k>=6)placeProp(p);
 $('props').replaceChildren();
 propNames.concat(window.sceneAccents.names).forEach((n,i)=>{
  if(!n)return;
  const has=model.props.some(p=>p.k===i);
  const b=btn($('props'),n,()=>{
   if(has)model.props=model.props.filter(p=>p.k!==i);
   else{
    if(model.props.length>=9)return toast('最多摆放九种，点已选的可以移除');
    model.props.push(newProp(i));
   }
   persist();decorMenu()
  },'scene',has);
  b.dataset.accent=i;
  if(i>=9){b.prepend(window.sceneAccents.icon(i));return}
  const a=document.createElement('canvas');a.width=a.height=84;b.prepend(a);
  const c=a.getContext('2d');c.translate(42,43);c.scale(.77,.77);propArt(c,i,0,false)
 });
 $('clearProps').disabled=!model.props.length;
 window.sceneAccents.apply();
}
listen('clearProps',()=>{model.props=[];persist();decorMenu()});
function drawProps(c,v){
 for(const p of model.props){
  const d=propPulse?.p===p?now-propPulse.start:99,pulse=d<.9;
  const y=p.y-(p.k<21&&pulse?Math.abs(Math.sin(d*6.98))*12:0);
  const r=2*propBounds[p.k][1];
  if(p.k>=9){
   window.shoal.worlds.accent(c,p.k,p.x,clamp(y,r,480-r),v.t,pulse?1-d/.9:0);continue
  }
  const fit=propSizes[p.k]/100;
  c.save();c.translate(p.x,clamp(y,r,480-r)+(p.k===0?14:0));c.scale(fit,fit);
  propArt(c,p.k,v.t,pulse);c.restore()
 }
}
function propAt(x,y){
 return [...model.props].reverse().find(p=>propHit(p.k,(x-p.x)/2,(y-p.y)/2))
}
function touchedProp(x,y){
 if(skipTap){skipTap=false;return true}
 const p=propAt(x,y);if(!p)return false;
 propPulse={p,start:now};return true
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
  const {p,dx,dy}=propDrag,[x,y]=localPoint(e);
  if(!skipTap&&Math.hypot(p.x-x-dx,p.y-y-dy)<4)return;
  skipTap=true;placeProp(p,x+dx,y+dy)
 };
 canvas.onlostpointercapture=()=>{if(propDrag)persist();propDrag=null}
}
