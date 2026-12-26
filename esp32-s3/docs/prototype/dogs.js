// 赛博汪队 · 本地互动原型。480 × 480，犬种共用骨架，场景按需重绘。
(()=>{
'use strict';
const {sin,cos,abs,PI,min,max,floor}=Math,tau=2*PI;
const clamp=(n,a=0,b=1)=>max(a,min(b,n)),lerp=(a,b,k)=>a+(b-a)*k;
const canvas=n=>Object.assign(document.createElement('canvas'),{width:n,height:n});
const names=['柴犬','金毛','边牧','柯基','哈士奇','贵宾犬','斑点狗','萨摩耶'];
const cream='#fff5d8',milk='#fffdfa',ink='#4a2a2c',nose='#251e29',edge='#874837';
let c,seed,layer,pixel,pastel,prior=-1,poses=[];
const random=()=>(seed=seed*16807%2147483647)/2147483647;
function push(x,y,s=1,r=0,sy=s){c.save();c.translate(x,y);c.rotate(r);c.scale(s,sy)}
function pop(){c.restore()}
function grad(y1,y2,...shades){
 const g=c.createLinearGradient(0,y1,0,y2);
 shades.forEach((v,i)=>g.addColorStop(i/(shades.length-1),v));return g
}
function paint(p,col,stroke,w=1.6){
 if(col){c.fillStyle=col;c.fill(p)}
 if(stroke){c.lineWidth=w;c.strokeStyle=stroke;c.stroke(p)}
}
const path=(d,...pen)=>paint(new Path2D(d),...pen),line=(d,s,w)=>path(d,null,s,w);
function oval(x,y,rx,ry,...a){const p=new Path2D;p.ellipse(x,y,rx,ry,0,0,tau);paint(p,...a)}
function dot(x,y,r,...a){oval(x,y,r,r,...a)}
function box(x,y,w,h,col,r=0,s,l){
 const p=new Path2D();
 if(p.roundRect)p.roundRect(x,y,w,h,r);else roundedPath(p,x,y,w,h,r);
 paint(p,col,s,l)
}
function light(x,y,r,h){
 const g=c.createRadialGradient(x,y,0,x,y,r);g.addColorStop(0,h);g.addColorStop(1,h.slice(0,7)+'00');dot(x,y,r,g)
}
function shine(x,y,r,h){push(x,y,r/7);path('M0 -9Q.5 -.5 7 0Q.5 .5 0 9Q-.5 .5 -7 0Q-.5 -.5 0 -9',h);pop()}
function bone(x,y,s,r){
 push(x,y,s,r);
 path('M-13-4C-25-18-33-6-25 0C-33 7-23 17-13 4H13C24 17 33 7 25 0C32-7 25-17 13-4Z',grad(-8,8,milk,cream,'#ffcf92'),edge,2.5);
 line('M-25-6Q-23-12-19-7M13 1H9',milk,2);pop()
}
function petal(x,y,s,col){
 push(x,y,s);for(let i=0;i<5;i++){c.rotate(tau/5);oval(0,-4,2.6,4,col)}dot(0,0,2.3,'#ffc944');pop()
}
function pine(x,y,s,color){
 push(x,y,s);box(-2,-10,4,15,'#433544');
 path('M0-83L17-49L8-52L23-26L13-29L30-4Q0 4-29-4L-13-29L-22-26L-9-51L-16-49Z',color);pop()
}
function tree(x,y,s){
 push(x,y,s);
 path('M-9 1Q-3-20-5-50L-26-68L-2-56L6-95L7-55L26-70Q7-49 8-40T15 3Z','#9b5940',edge);
 for(let i=0;i<30;i++){
  let a=i*2.4,u=cos(a)*random()*49,v=sin(a)*random()*47-100;
  dot(u,v,20+random()*15,['#70ab5b','#579e5f','#50a16b','#97c949'][i%4])
 }
 for(let i=0;i<80;i++)oval(random()*100-50,random()*80-149,2+random()*5,3,['#a3d24a','#e0ed7a','#7abe4e'][i%3]);
 pop()
}
function flagline(night){
 const color=['#ed6e45','#ffe05b','#30c6b5','#fff2cf','#eb7281'];
 line('M-5 18Q235 143 486 18',night?'#221c35':'#b16f43',2);
 for(let i=0;i<18;i++){
  let u=(i+.5)/18;
  push(-5+480*u+11*u*u,18+250*u*(1-u),1,.46-.92*u);
  if(night){box(-2,-1,4,7,'#5a3840');light(0,10,25,'#ff9b3ecc');dot(0,10,4,cream)}
  else{path('M-10 0L0 20L10 0Z',color[i%5],'#83353352',1);line('M-7 4H7','#ffffff9e',1.7)}
  pop()
 }
}
function house(){
 push(382,197,.82);
 oval(0,0,83,10,'#3d693e5e');
 box(-54,-72,108,72,'#f4a544',3,edge,2);
 for(let i=-60;i<0;i+=13)box(-53,i,106,1.8,'#cc713d');
 path('M-54-65L0-110L54-65Z','#ffdc81');
 path('M-69-68L-1-124L69-68L61-58L0-107L-61-58Z','#e76240',edge,3);
 line('M-63-69L-1-120L64-67','#fda570',3);
 path('M-28 1V-27a28 28 0 0 1 56 0V1Z','#563139',cream,5);
 box(-59,-4,118,7,'#fff1b7',2,edge,2);bone(0,-76,.73,0);
 pop()
}
function coast(){
 box(0,139,480,85,grad(139,220,'#725c9a','#c9788b','#ffbd8b'));
 for(let j=0;j<235;j++){
  const y=random()*78;box((j%3?480*random():264+(random()-.5)*(85+y))-17,139+y,6+random()*27,1+random()*2,j%3?'#ffe7bd7a':'#ffe581',1.1)
 }
 line('M0 212Q125 221 201 211T480 213','#fff4d3',5);
 for(const [x,y,s] of [[362,158,.86],[181,174,.57],[429,148,.48]]){
  push(x,y,s);
  path('M-26-8H26L17 0H-18Z','#77385b');
  path('M0-49V-11H-21Z',cream);path('M3-43L18-11H3Z','#fe7553');
  line('M1-54V-5','#833a4b',1.5);pop()
 }
 push(65,232,.91,-.15);
 box(-3,-110,6,110,'#c0603a',2);
 path('M-83-80Q0-175 83-80Q67-66 51-80Q28-64 0-80Q-29-65-49-80Q-66-66-83-80Z','#f76158','#9b5055',1.7);
 path('M0-127Q32-118 51-80Q27-64 0-80ZM0-127Q-49-122-83-80Q-65-66-49-80Q-32-117 0-127',cream);
 dot(0,-128,4,'#b05149');pop()
}
function camp(){
 for(let i=0;i<17;i++)pine(i*32,194+random()*14,.4+.9*random(),i%2?'#12253c':'#182842');
 push(358,204);
 path('M-67 0L-9-79L48-80L87-2Z','#d58543','#682f48',2.3);
 path('M-67 0L-9-79L35 0Z',grad(-80,0,'#ffce53','#ffe999','#ffad41'),'#753145',1.7);
 path('M-49 0L-11-61L17 0Z','#813447');
 line('M-80 4L-10-81L38 1M-8-81L51-81L103 2','#f7dca8',1.7);
 line('M49-22H75M49-19H75','#824649',2);light(-14,-14,90,'#ffaa4ea8');pop()
}
function background(b){
 seed=173;
 const sky=[['#3aaee2','#ade6f1','#fff8c6'],['#9672b5','#ff9270','#ffd578'],['#0b1230','#284185','#b27497']][b];
 const ground=[['#a9dd60','#d2e373','#64b85f'],['#ffc274','#ffdc8d','#e2985a'],['#425680','#304263','#13273f']][b];
 const x=b===1?270:196,y=b===1?114:60;
 box(0,0,480,225,grad(0,163,...sky));
 light(x,y,114,b===2?'#99cbfd77':'#fff7afd9');dot(x,y,b===1?39:26,b===2?'#ffeccd':'#fffbce');
 if(b===2){
  for(let i=0;i<115;i++)dot(480*random(),133*random(),random()*1.52+.25,'#ffeccbb9')
 }else{
  for(let i=0;i<12;i++){
   push(random()*480,21+random()*86,.32+random()*.93);
   path('M-59 0Q-56-14-32-10C-34-31-8-32 0-22C10-41 36-36 33-14Q52-13 57 0Z','#fffbebba');
   box(-36,5,69,2.7,'#fff7e97c',1);pop()
  }
 }
 for(let j=0;j<3;j++){
  const p=new Path2D;p.moveTo(-3,210);
  for(let u=-3;u<490;u+=5){
   const height=sin((u+j*37)*.021)*24+6*sin(u*.07+2*j);
   p.lineTo(u,126+22*j-height+(b===2?random()*4:0))
  }
  p.lineTo(490,210);paint(p,[['#8cbead','#7ebf7b','#639c49'],['#d9837f','#b46383','#854e73'],['#544581','#2c3b69','#203052']][b][j])
 }
 box(0,186,480,294,grad(186,480,...ground));
 if(!b){
  for(let h of [155,172])box(0,h,480,8,'#ffeac1',0);
  for(let i=0;i<=10;i++){
   push(i*52+10,185);path('M-8 0V-38L0-45L8-38V0Z','#fff3dc','#d5985c',1.35);dot(0,-25,2,'#e39c62');pop()
  }
  tree(45,194,1.1);tree(482,159,1.18);house();
  for(let i=0;i<10;i++)oval(random()*480,208+random()*264,40+random()*53,9+random()*14,'#ffff982e')
 }else if(b===1)coast();
 else camp();
 if(b!==1)flagline(b===2);
 for(let i=0;i<940;i++){
  const u=random()*480,v=224+random()*260,r=random()*7;
  oval(u,v,r,.6+random(),i%2?'#ffffef38':'#643c3516')
 }
 for(let j=0;j<108;j++){
  const u=random()*480,v=j<36?212+random()*90:420+random()*67,s=.26+random();
  push(u,v,s);
  if(b===1){
   if(j%6===0){
    path('M-9 0Q-14-7-4-11Q6-14 10-4L5 0Z','#ffd9b9',edge,1);
    line('M0 0L-5-7M1 0L1-9M2 0L6-6','#cc7262',1);
   }
  }else{
   path('M-7 0L-13-10L-4-6L-5-15L1-7L7-13L5-4L14-7L8 0Z',b===2?'#072737':j%3?'#68b147':'#438548');
   if(j%3===0)petal(0,-9,.72,['#ffcc50','#fffdef','#ff9660'][j%5%3])
  }
  pop()
 }
 for(const [u,v,r] of [[36,405,-.35],[51,436,-.28],[448,288,.3],[427,317,.48]]){
  push(u,v,.8,r);oval(0,3,8,6,'#4e30322f');for(let k=-1;k<=1;k++)dot(k*8,-8+k*k*3,3.4,'#4e30322f');pop()
 }
}
function meadow(b,t){
 if(b>=3){box(0,0,480,480,['#092334','#ffffff','#000000'][b-3]);return}
 if(prior!==b){
  let out=c;layer=canvas(480);c=layer.getContext('2d');c.lineJoin=c.lineCap='round';
  background(b);c=out;prior=b
 }
 c.drawImage(layer,0,0);
 for(let i=0;i<24;i++){
  const u=(29+137*i+11*sin(i+t))%480,v=(t*9+i*51)%256+63;
  if(b===1)oval(u,146+2.8*i,5+3*sin(i+3*t),1,'#fffacb8e');
  else if(b===2){if(i%2)shine(u,v*.31,2.3+2*sin(i+t),milk);else light(u,v,9+sin(i+t)*5,'#ffc259bd')}
  else dot(u,v,1.35+.64*sin(t+i),'#fffeddbe')
 }
}
const coats=[
 // 基色、阴影、耳朵、口鼻、围巾、瞳色
 ['#e98138','#b8532e','#f19142','#fff2d2','#129694','#874630'],
 ['#ffcd68','#d38740','#dd8736','#fff0b8','#dc4942','#6f482a'],
 ['#363749','#232338','#202031',milk,'#ed6352','#975c39'],
 ['#f89842','#c76632','#e48136','#fff2d7','#6185e2','#76452b'],
 ['#8193ad','#40516c','#52617b','#f7fbff','#d93144','#57c2dc'],
 ['#c47b4b','#955232','#9e5735','#efae72','#ff7c8d','#723e27'],
 ['#fffcf3','#c6bebe','#292531',milk,'#338def','#b07643'],
 ['#fffdf7','#d5dbea',milk,'#f9f7f6','#50bada','#7a5234']
];
const head='M-42-4Q-39-39-1-38Q37-38 42-4Q51 24 23 31Q1 36-21 31Q-51 26-42-4Z';
const shaggy='M-42-7Q-42-30-23-36Q-15-41-3-38L3-43L6-38L13-41L16-37Q41-31 42-4L48 8L44 9L48 19L40 19Q37 29 24 32L16 31L13 34Q1 38-12 33L-14 35L-21 31Q-36 31-41 20L-47 20L-43 11L-47 11Z';
const curly='M-45-8Q-50-20-40-24Q-42-35-29-35Q-24-47-10-42Q0-52 13-42Q28-46 30-36Q47-34 43-20Q53-15 46-2Q52 11 43 16Q42 28 26 29Q15 38 0 33Q-15 39-22 31Q-40 32-43 18Q-53 13-45-8Z';
function ear(id,side,look,shake){
 const [,shade,earColor]=coats[id];
 push(0,0,side,shake*side,.99);
 const floppy=[1,5,6].includes(id)||id===2&&side===-1;
 const big=id===3;
 if(floppy){
  push(36,-21,1,.05+shake*.75);
  path(id===5?'M-13 1C-18-21 11-23 16-11Q27-11 26 4Q34 12 27 19Q32 35 16 35Q10 44-5 39Z':'M-15 4Q-7-21 10-13Q23-8 23 14Q25 41 7 38Q-13 36-14 17Z',grad(-10,39,earColor,shade),ink,2.4);
  if(id===6){oval(16,9,4,6,'#fffce1');dot(12,21,2.7,cream)}
  else line('M11-8Q19 0 17 17','#ffe6af66',3);
  pop()
 }else{
  if(big)push(26,-20,1.3,.29);
  else push(24,-20,1,0);
  path('M-16-8C-11-17 10-43 16-33Q24-17 12 11Z',grad(-30,8,earColor,shade),ink,2.4);
  path('M-7-9Q10-37 12-26Q16-16 9 4Z','#f7a6a1',ink,1.6);
  path('M1-4L9-14L8-6L13-9L11 0Z','#ffe5c5');pop()
 }
 pop()
}
function eyes(x,turn,blink,tone,joy){
 push(x,0);
 if(blink>.78||joy>.58){
  line(joy>.58?'M-7 1Q0-9 7 1':'M-7-2Q0 6 7-2',nose,3.2);
  if(joy>.58)line('M-6 .9Q-.2-6 6 .9','#fff5ca85',.7)
 }else{
  c.scale(1,1-blink*.85);
  oval(0,0,8.9,10.6,'#fffcec',nose,1.5);
  oval(turn*1.3,0,7.6,10,tone,nose,1);
  oval(turn*1.3,-.9,6.45,8.3,nose);
  oval(turn*1.3-2.3,-4.8,3.05,2.72,milk);
  dot(turn*1.4+3,1.9,1.5,'#fff7dc');
  line('M-4 7Q0 10 4 7','#ffce987d',1.3)
 }
 pop()
}
function face(id,t,turn,blink,joy,sleep,carry){
 const [coat,shade,ears,snout,,iris]=coats[id],fluffy=[2,4,7].includes(id),poodle=id===5,white=id===6||id===7;
 const rim=new Path2D(poodle?curly:fluffy?shaggy:head);
 const wag=.045*sin(t*2.7)+.09*joy;
 ear(id,-1,turn,wag);ear(id,1,turn,wag);
 paint(rim,grad(-33,40,coat,coat,shade));
 c.save();c.clip(rim);
 if(id===6){
  oval(-23,-10,16,19,'#3a3341');
  oval(13,-33,5,7,'#272235');dot(-1,-20,3,'#282436');oval(34,15,7,5,'#312934')
 }else if(id===3||id===2){
  path('M-11-39Q-1-22-9-8L-15 9L0 13L16 9L7-8Q-1-17 8-40Z',snout)
 }else if(id===4){
  for(const side of [-1,1]){
   push(0,0,side,0,1);
   path('M1-42L39-42L50 5L33-4Q7-20 4-12Z',shade);
   path('M2 13Q14-22 25-20Q37-20 44 15L27 32H0Z',snout);
   pop()
  }
 }else if(poodle){
  for(let j=0;j<5;j++)line('M'+(j*12-29)+' '+(-24+5*cos(j*1.6))+'q6-5 11 0','#f2b77e',2)
 }else if(id===7){
  line('M-21-25L-10-19L-12-25L-6-23M12-21L25-24',shade,2)
 }
 if(id===0||id===3||id===4||id===2)
  path('M-47-1Q-27 11-15 8Q0-4 15 8Q31 12 47-1V35H-48Z',snout);
 if(id===1)path('M-34 13Q-13 17-11 7Q0-4 11 7Q20 19 34 13Q30 36 0 36Q-30 36-34 13Z','#ffe3a8');
 path('M-47 8Q-24 37 15 28Q38 26 49 9V40H-47Z','#99584826');
 c.restore();
 paint(rim,null,ink,2.5);
 push(turn*3,1);
 for(let k of [-1,1]){
  const x=k*19;
  oval(k*29,10,7,3.4,'#ef88858f');
  if(id===0||id===2||id===4){push(x,-16,1,k*.24);oval(0,0,5.8,3.7,id===2?'#d7955c':snout);pop()}
  else line('M'+(x-5)+'-16q4-3.8 10-.2',white?'#7e6972':id===1?'#be6933':ink,1.8);
  eyes(x,turn,blink,iris,joy)
 }
 push(turn*2,11,1,0,1-.13*sleep);
 if(!carry&&sleep<.55){
  path('M-12 4Q0-2 12 4Q9 16 0 17Q-9 16-12 4Z','#5d2931',nose,1.8);
  push(0,10,1,.04*sin(5*t),.75+joy*.29+sin(t*7)*.18);
  path('M-6 0Q0-4 6 0V6Q6 12 0 12Q-6 12-6 6Z','#ff858c','#913244',1.45);
  line('M0-.5V5','#cc445c',1.4);pop()
 }
 const lip='M0-7C-20-11-23 12-12 9Q-3 11 0 5Q4 11 13 9C24 7 19-10 0-7Z';
 path(lip,snout);
 line('M-14 7Q-6 13 0 5Q7 13 14 7M0 5V1','#583737',1.9);
 for(let k of [-1,1]){
  dot(k*12,0,.9,'#af7b64');dot(k*9,3,1,'#af7b64')
 }
 path('M-7-4C-10-10 10-10 7-4Q0 7-7-4',nose,nose,1.4);
 oval(-1.6,-6.1,3.7,1.25,'#84737c');
 pop();pop()
}
function paw(x,y,tone,up){
 push(x,y,1,-.33*up);
 oval(0,-2,10.8,8.7,tone,ink,2);
 if(up>.4){
  dot(0,-.1,4,'#f78a7e');
  for(let j=-1;j<=1;j++)dot(j*5,-5+j*j*2,1.9,'#f78a7e')
 }else line('M-3 1V5M3 1V5','#925951',1.15);
 pop()
}
function dog(id,t,turn=0,blink=0,joy=0,sleep=0,reach=0,run=0,chew=0,carry=0){
 const [coat,shade,,belly,collar]=coats[id];
 const breath=sin(t*2.3);
 // 身体，犬尾从髋部摇摆。不同品种有独立轮廓。
 push(0,-6,1+sleep*.19,0,1-sleep*.58);
 push(22,-10,1,.44*sin(t*(joy>0?11:6)+id)+.42*sleep);
 if(id===0||id===7){
  path('M-9 8Q27 17 36-10C50-52-10-48 7-18C12-10 23-16 20-21Q29-6-5-6Z',coat,ink,2.5);
  line('M25-31Q7-34 13-22',belly,9)
 }else if(id===5){
  line('M0 0Q23-5 25-18',ink,12);line('M0 0Q23-5 25-18',coat,8);dot(24,-25,10,shade,ink,2)
 }else if(id===3)dot(12,-4,9,cream,ink,1.7);
 else{
  const tail='M-8 4Q27 6 35-27';
  line(tail,ink,18);line(tail,coat,13);line('M32-20L35-27',belly,13)
 }
 pop();
 for(let i of [-1,1])oval(i*24,-4,11,10,shade,ink,1.8);
 path('M-31 2Q-29-52-18-52H18Q32-31 31 2Q0 11-31 2Z',grad(-30,6,shade,coat),ink,2.3);
 path('M-18-32Q-12-16-18-3Q0 9 17-4Q13-22 18-32Z',belly);
 for(let i of [-1,1]){
  const lift=reach*(i>0?1:.12)+run*max(0,sin(t*13+i*1.4)),px=i*(14+21*lift),py=4-32*lift;
  const arm='M'+i*17+'-18L'+px+' '+py;
  line(arm,ink,17);line(arm,coat,14);paw(px,py,id===5?coat:belly,lift)
 }
 // 小领巾
 push(0,-33+breath);
 path('M-23-9L-22 4L-3 18Q0 21 3 18L23 3L24-9Q0-4-23-9Z',collar,ink,1.95);
 line('M-19 2L0 14L19 2','#fff8ca',1.3);
 dot(0,6,4,'#ffcb33',edge,1);dot(-1,5,1.2,milk);pop();
 pop();
 const ty=-72+sleep*43+breath*1.25+chew*14;
 push(turn*4,ty,1,turn*.12+.038*sin(2*t)+sleep*.26);
 face(id,t,turn,max(blink,sleep),joy,sleep,carry);
 if(carry===2)disc(0,26,.92,.04);
 if(carry===3)ball(0,26,.92,.14);
 if(carry===1)bone(0,24,.69,.08);
 pop()
}
function disc(x,y,s,r){
 push(x,y,s,r);oval(0,2,32,7,'#b62a3f',ink,1.7);
 oval(0,-1,32,6,'#ff6754',ink,1.5);oval(0,-2,23,3,'#ef5752','#ffdda0',1.5);
 line('M-29-2Q-16-9 12-6',milk,1.4);pop()
}
function ball(x,y,s,r){
 push(x,y,s,r);dot(0,0,13,'#9ec32d',ink,1.8);
 oval(0,-2,12.2,10.6,'#dcee44');line('M-8-9Q2 0-7 10M9-8Q0 0 9 9',milk,2);
 oval(-3,-7,3,1.5,'#fcfdc6');pop()
}
function heart(x,y,s){
 push(x,y,s);path('M0 7C-24-11-4-17 0-8C6-17 26-11 0 7Z','#f75070','#ffeaca',1.9);pop()
}
function butterfly(x,y,a,s,k){
 push(x,y,s,a);for(let i of [-1,1]){
  push(0,0,i*(.7+.27*sin(k)),0,1);
  path('M0 0C14-23 20 1 7 1Q16 10 5 9Z','#ffbb34','#7d4232',1.6);
  dot(9,-4,1.9,cream);pop()
 }
 line('M0 4V-4M-4-9L0-4L4-9',ink,1.4);pop()
}
// 场景坐标以脚底为锚。队伍增大时分行，纵深按脚底排序。
function layout(v,picture=false){
 const n=v.items.length;
 let a=n<4?[[240,382,n===1?1.73:1.45],[83,308,1.02],[394,313,1.02]]:
 n<7?[[234,405,1.18],[97,344,.96],[383,337,.98],[179,229,.84],[284,219,.83],[77,215,.76]]:
 [[240,409,1.05],[76,398,1.01],[402,399,1.01],[155,300,.95],[320,298,.96],[54,198,.8],[240,202,.83],[419,198,.8]];
 return v.items.map((id,i)=>{
  let [x,y,s]=a[i];
  if(picture){
   const back=n>4&&i>=4,row=back?n-4:min(n,4);
   s=min(1.22,3.62/row);
   x=240+(i%4-(row-1)/2)*(row===4?112:133);y=back?234:n>4?365:339
  }
  return {id,x,y,s}
 })
}
const durations=[3.5,2.8,4.6,4.6,3.5,2.7,9,4.5,3.5];
function play(v,op,id=-1,x=0,y=0){v.state.motion={op,id,x,y,when:v.t}}
function action(i,v){
 if(!v.items.length)return '先选一只小狗吧';
 play(v,i);
 if(i===1)v.state.pats=(v.state.pats||0)+v.items.length;
 return ['开饭啦','摇摇尾巴','飞盘来啦','快捡回来','伸出小爪','打个滚','午睡时间','看镜头啦'][i]
}
function hit(x,y,v){
 const a=poses.slice().reverse().filter(p=>v.items.includes(p.id));
 if(!a.length)a.push(...layout(v));
 if(!a.length)return '先选一只小狗吧';
 const h=a.find(p=>((p.x-x)/(49*p.s))**2+((p.y-64*p.s-y)/(70*p.s))**2<1);
 if(h){
  v.state.pats=(v.state.pats||0)+1;play(v,1,h.id);return names[h.id]+'开心地摇起尾巴'
 }
 const k=a.reduce((l,r)=>abs(l.x-x)+abs(l.y-y)<abs(r.x-x)+abs(r.y-y)?l:r);
 play(v,8,k.id,clamp(x,58*k.s,480-58*k.s),clamp(y,133*k.s+30,414));
 return names[k.id]+'跑过来啦'
}
function scene(v){
 const {t,bg,items}=v;
 c.lineJoin=c.lineCap='round';
 meadow(bg,t);
 const bx=240+158*sin(t*1.08),by=157+55*cos(t*1.51)+13*sin(t*4.02);
 let {op=-1,id=-1,x=0,y=0,when=0}=v.state.motion||{},age=t-when;
 if(age<0||op<0||age>=durations[op]){
  id=-1;op=-1;
  if(v.auto&&items.length){
   const index=floor(t/13),a=[2,4,5,3,7,0,6][index%7];
   age=t%13-4;
   if(age>=0&&age<durations[a]){op=a;if(a===6||a===5)id=items[index%items.length]}
  }
 }
 const ease=op<0?0:clamp(min(age*2.2,(durations[op]-age)*1.85));
 const fetch=op===2||op===3,catchAt=1.34,fly=clamp(age/catchAt);
 const targetX=fetch?lerp(-28,274,fly):op===8?x:bx;
 const lookAt=v.extra||fetch||op===8;
 const lineUp=layout(v,true);
 poses=layout(v);
 for(const [j,p] of poses.entries()){
  let k=p.id,f=2.8*k,z=t+f,active=id===-1||k===id;
  const q=a=>active&&op===a?ease:0;
  let gaze=clamp((targetX-p.x)/132,-1,1),turn=lookAt?gaze*.92:sin(z*1.21)*.72;
  const run=q(8)*abs(cos(age*1.24))+(fetch&&j===0?ease*.92:0);
  const rest=q(6),jump=fetch&&j===0?(op===2?77:14)*max(0,1-((age-catchAt)/.38)**2):0;
  p.x+=sin(z*.88)*3.5;
  if(op===7){
   const dest=lineUp[j];p.x=lerp(p.x,dest.x,ease);p.y=lerp(p.y,dest.y,ease);
   p.s=lerp(p.s,dest.s,ease);turn*=1-ease
  }else if(q(8)){p.x=lerp(p.x,x,ease);p.y=lerp(p.y,y,ease)}
  else if(fetch&&j===0){
   const chase=clamp((age-.6)/.74,0,1)*clamp((3.4-age)/1.2);
   p.x=lerp(p.x,274,chase);turn=lerp(turn,0,clamp(age-.34));
  }else if(v.extra&&op===-1){p.x+=14*sin(t*1.08)*min(1,3/poses.length);p.y+=cos(t*1.51)*4}
  const joy=q(1)+q(7)*max(0,sin(age*4+f));
  const reach=q(4)*(.85+.15*sin(age*7+f));
  const chew=q(0)*(.6+.4*sin(age*9+f));
  const blink=clamp(1-abs((z%4.3)-2.15)*12);
  const roll=q(5)?clamp((age-.3)/1.68):0;
  p.spin=tau*(.5-.5*cos(PI*roll));
  p.mark=p.y;p.y-=jump+run*9*abs(sin(11*z))+q(1)*3*abs(sin(7*z));
  const caught=fetch&&j===0&&age>=catchAt&&age<3.6;
  p.pose=[k,z,turn,blink,joy,max(rest,sin(roll*PI)*.45),reach,run,chew,caught?op:q(0)&&age>.5&&age<2.6?1:0];
  p.primary=j===0;p.active=active?ease:0
 }
 poses.sort((a,b)=>a.mark-b.mark);
 for(const p of poses){
  const {id:k,x,y,s,spin,mark,active:f}=p;
  oval(x,mark-1,42*s,8*s,bg===5?'#77859a47':'#4b303a43');
  push(x,y-58*s,s,spin);c.translate(0,58);dog(...p.pose);pop();
  if(op===1&&f)for(let i=-1;i<=1;i++)heart(x+i*23*s,y-(135+12*age-i*i*12)*s,f*s*(.8+.2*cos(i*3+age*5)));
  if(op===6&&f)for(let i=0;i<3;i++){
   let d=(i*17+age*16)%46;oval(x+37*s,y-(68+d)*s,f*(4+.11*d),f*(4+.11*d),'#b6f5ff70','#fffef4',1.4)
  }
  if(op===7&&f)for(let i of [-1,1])shine(x+i*53*s,y-102*s,(6+3*cos(t*5))*f,cream);
  if(fetch&&p.primary&&age<catchAt){
   const to=p.mark-48*s-(op===2?77:14);
   const py=lerp(292,to,fly)-(op===2?81:74)*4*fly*(1-fly);
   if(op===2)disc(targetX,py,1+fly*.2,.2-.44*fly);
   else ball(targetX,py,1+fly*.25,t*8)
  }
 }
 if(op===7&&age>.72&&age<1.11)box(0,0,480,480,'rgba(255,255,255,'+(.5*(1.11-age)/.39)+')');
 if(v.extra)butterfly(bx,by,-.3*sin(t*4),1+sin(t*1.1)*.19,t*14);
 if(!fetch&&bg<3){bone(118,411,.9,-.26);ball(350,393,1.33,t*.23)}
 if(v.style===2&&bg<3)box(0,0,480,480,'#ffd9d22b')
}
function draw(ctx,v){
 if(v.style===1){
  if(!pixel)pixel=canvas(240);
  c=pixel.getContext('2d');push(0,0,.5);scene(v);pop();
  ctx.save();ctx.imageSmoothingEnabled=false;ctx.drawImage(pixel,0,0,480,480);ctx.restore()
 }else if(v.style===2){
  if(!pastel)pastel=canvas(480);
  c=pastel.getContext('2d');scene(v);
  ctx.save();ctx.filter='saturate(.78) brightness(1.07)';ctx.drawImage(pastel,0,0);ctx.restore()
 }else{
  c=ctx;c.save();scene(v);c.restore()
 }
}
function icon(ctx,i){
 c=ctx;c.lineCap=c.lineJoin='round';push(38,74,.53);dog(i,0);pop()
}
window.shoal.dogs={backdrop(ctx,bg,t){c=ctx;meadow(bg,t)},draw,action,hit,icon};
})();
