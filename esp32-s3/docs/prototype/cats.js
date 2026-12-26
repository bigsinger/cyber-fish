// 赛博猫屋。所有坐标以 480 方画布为准，背景只在切景时重绘。
(()=>{
'use strict';
const {sin,cos,PI,min,max,abs}=Math, tau=2*PI;
const clamp=(v,a,b)=>min(b,max(a,v)),mix=(x,y,z)=>x+(y-x)*z;
let g,seed=5;
function rnd(){return (seed=seed*16807%2147483647)/2147483647}
function start(x,y,s=1,r=0,h=s){g.save();g.translate(x,y);g.rotate(r);g.scale(s,h)}
function end(){g.restore()}
function paint(p,c,l,w=1.5){
 if(c){g.fillStyle=c;g.fill(p)}
 if(l){g.strokeStyle=l;g.lineWidth=w;g.stroke(p)}
}
function oval(x,y,a,b,c,l,w,r=0){let p=new Path2D();p.ellipse(x,y,a,b,r,0,tau);paint(p,c,l,w)}
function dot(x,y,a,c){oval(x,y,a,a,c)}
function box(x,y,w,h,c,r,l,d){
 if(!r){g.fillStyle=c;g.fillRect(x,y,w,h);return}
 const p=new Path2D();
 if(p.roundRect)p.roundRect(x,y,w,h,r);else roundedPath(p,x,y,w,h,r);
 paint(p,c,l,d)
}
function shape(d,c,l,w){paint(new Path2D(d),c,l,w)}
function line(d,c,w){shape(d,null,c,w)}
function grad(y,z,...colors){let a=g.createLinearGradient(0,y,0,z);colors.forEach((c,i)=>a.addColorStop(i/(colors.length-1),c));return a}
function halo(x,y,r,c){
 let a=g.createRadialGradient(x,y,0,x,y,r);a.addColorStop(0,c);a.addColorStop(1,c.slice(0,7)+'00');dot(x,y,r,a)
}
function star(x,y,r,c){start(x,y,r/8);shape('M0-10Q1-1 7 0Q1 1 0 10Q-1 1-7 0Q-1-1 0-10',c);end()}
const ink='#563338',milk='#fff4da';
function leaf(x,y,s,a,c){
 start(x,y,s,a);shape('M0 0Q-17-17 1-31Q17-12 0 0',c);line('M0 1L0-20','#fffac74a',1.5);end()
}
function flower(x,y,s,c){
 start(x,y,s);for(let j=0;j<5;j++){g.rotate(tau/5);oval(0,-3.4,2.5,3.6,c)}dot(0,0,2.5,'#ffb43e');end()
}
function pot(x,y,s){
 start(x,y,s);oval(1,1,26,5,'#5024384d');
 for(let j=0;j<11;j++){
  let f=sin(3.83*j),u=38*f,b=-54-32*rnd();
  line('M0-20 Q'+u+' -37 '+u+' '+b,'#457463',2.3);
  leaf(u,b,.8+rnd()*.57,f*.92,['#457463','#76ac70','#98be76','#35887e'][j%4]);
  leaf(.73*u,b+21,.82,-f*1.13,j%2?'#609663':'#8cb766');
 }
 shape('M-24-37L-19-5Q-17 3 15 0Q19 0 20-7L24-37Z',grad(-35,2,'#e3b894',milk,'#f3be98'),ink);
 box(-27,-41,54,10,'#fff3cf',4,ink);
 for(let j=-1;j<=1;j++){start(j*13,-17,.82);shape('M0-10L5 0L0 9L-5 0Z','#49a4a0');end()}
 end()
}
function outside(b){
 const dark=b===2;
 box(0,0,480,208,[grad(0,200,'#6ebedb','#a4e0ea','#fff5c1'),grad(0,200,'#8d7dbd','#fa9d97','#ffdb80'),grad(0,200,'#273763','#4366a6','#979cce')][b]);
 const sun=b?315:181;halo(sun,66,98,dark?'#b3dfff87':'#fff0b1ee');dot(sun,66,b===1?34:22,dark?'#f6fbff':'#fffad3');
 for(let j=0;j<45;j++){
  let x=480*rnd(),y=128*rnd();
  if(dark)dot(x,y,.4+1.1*rnd(),'#fffde2');
  else oval(x,y,7+29*rnd(),.8+2*rnd(),'#fff3e763');
 }
 for(let k=0;k<2;k++){
  g.fillStyle=dark?['#55578d','#414570'][k]:b?['#b17a9f','#8e6690'][k]:['#82bbbd','#65aca6'][k];
  g.beginPath();g.moveTo(0,200);
  for(let x=0;x<=480;x+=4)g.lineTo(x,118+21*k+19*sin(x*.019+2*k)+4*sin(x*.08));
  g.lineTo(480,200);g.fill();
 }
 for(let j=0;j<15;j++){
  let x=j*33,y=116+43*rnd(),roof=dark?'#30355f':b?'#985a76':'#cb7860';
  box(x,y,32,210-y,dark?'#484979':b?'#e5967e':'#fff0c1');box(x+6,y-10,5,15,roof);
  start(x,y);shape('M-4 0L15-16L35 0Z',roof);
  for(let u=0;u<6;u++)box(5+12*(u%2),5+13*(u>>1),6,8,dark?'#ffe295':'#648e95',2);end();
 }
 for(let j=0;j<90;j++){
  let x=480*rnd(),y=164+35*rnd()+14*cos(x*.044);
  dot(x,y,5+14*rnd(),(dark?['#273854','#30446a','#425883']:b?['#91496c','#be6778','#f08a81']:['#4b9978','#7cb96b','#9fca76'])[j%3]);
  if(b===1)flower(x,y-9,.75,'#ffceb1')
 }
}
function books(x,y,n){
 let pal=['#db805f','#88b292','#457989','#ecd599','#ab5c58'];
 for(let i=0;i<n;i++){
  let h=26+rnd()*18,w=7+5*rnd();
  start(x,y,1,i===n-1?.24:0);box(0,-h,w,h,pal[i%5],1,'#653d38',1);
  box(2,-h+4,w-4,2,'#fff7bc');box(2,-8,w-4,1.7,'#fff7bc');end();x+=w+1
 }
}
function backdrop(b){
 seed=624;
 const night=b===2;
 const wood=night?'#65465a':'#aa5c43',bark=night?'#402d48':'#8c4939';
 box(0,0,480,480,grad(0,300,'#eba269','#ffe1ab','#efbf88'));
 outside(b);
 for(let x of [92,196,309,414]){
  box(x-2,0,12,203,bark);box(x,0,8,203,'#f3bf83');box(x,0,2,203,milk)
 }
 box(0,78,480,10,bark);box(0,79,480,7,'#f4c084');box(0,79,480,2,milk);
 // 木窗、书架与墙裙
 box(0,198,480,87,wood);
 for(let x=0;x<480;x+=32){box(x,212,31,70,grad(212,267,'#905143','#cf8157'));box(x,212,2,70,'#ffc57960')}
 box(0,183,480,21,grad(183,204,'#fff7c4','#f4b780'),4,bark);
 box(0,204,480,6,wood);
 box(0,265,480,15,'#fdbb77',2,bark,2);
 for(let j=0;j<6;j++){
  let y=280+j*36;
  box(0,y,480,36,grad(y,y+36,'#eea96f','#e8a270','#d17c54'));box(0,y,480,1.6,'#9b5645');
  for(let x=(j*131)%198;x<480;x+=198)box(x,y,1.4,36,'#a15d45ab');
  for(let i=0;i<42;i++)box(rnd()*480,y+5+rnd()*26,rnd()*40,1.3,i%3?'#aa5b3b33':'#ffd99261')
 }
 box(-9,0,114,288,wood,5,bark,3);
 for(let i=0;i<4;i++){
  let y=60+i*67;
  box(-10,y-58,103,58,grad(y-58,y,'#60343a','#9a5b44'));
  if(i===1){pot(44,y,.5)}else books(-4,y,7);
  box(-12,y,120,9,'#edaa6c',2,bark);box(0,y+1,102,1.8,'#ffdf97')
 }
 shape('M409 0Q412 83 444 134L406 234L480 244V0Z',grad(0,238,'#e7906c','#ffd493','#f18f6f'),bark,2);
 line('M425 0Q426 75 451 134L429 233M449 0Q445 88 459 135L450 237','#fff3c38a',6);
 box(437,131,49,12,'#bd5c50',4,bark);dot(441,144,6,'#ffd66a');
 // 一串垂叶
 for(let k=0;k<4;k++){
  let x=107+k*11;
  for(let j=0;j<11-k*2;j++){
   let y=j*10,u=x+6*sin(j*.7);
   leaf(u,y,.56,(j%2?1:-1)*1.96,j%3?'#397663':'#80af65')
  }
 }
 box(0,0,480,10,wood);box(0,9,480,4,bark);
 line('M121 6Q242 81 421 7','#8e6452',1.8);
 for(let i=1;i<11;i++){
  let t=i/11,x=121+242*t+58*t*t,y=6+150*t-149*t*t;
  line('M'+x+' '+y+'v8','#80553f',2);
  halo(x,y+8,17,'#ffdd5dd1');dot(x,y+8,4.2,i%2?'#ffdd79':'#fffcd1')
 }
 // 织毯
 oval(239,371,224,89,'#934b3c88');oval(239,367,224,89,'#dc7764',ink,2);
 oval(239,367,217,85,null,'#ffcca0',3);oval(239,367,190,73,'#f1987d','#ffddac',2);
 for(let j=0;j<60;j++){
  let a=j*tau/60;start(239+204*cos(a),367+79*sin(a),1,a,.54);
  shape('M-9 0L0-5L9 0L0 5Z',j%2?'#ffe3aa':'#aa4a54');end()
 }
 for(let i=0;i<40;i++){let x=rnd()*2-1,y=rnd()*2-1;if(x*x+y*y<.96)flower(239+178*x,367+68*y,.66,'#ffd4aa87')}
 pot(438,297,1.18);
 for(let i=0;i<3;i++){start(28+i%2*9,323-i*11,.82,-.04);box(-42,-6,88,13,['#9e525f','#427d7f','#d88f57'][i],3,ink);box(-39,-3,70,7,milk);end()}
 if(night)box(0,0,480,480,'#1810396e');
 else if(b===1)box(0,0,480,480,'#9f264e33');
 shape('M290 0L419 0L250 480L0 480V425Z',night?'#b4bbff1c':'#fff9c82d');
 shape('M250 0L274 0L0 390V357Z','#fffff628');
 halo(244,155,223,night?'#ffbc7157':'#fff4ad38');
}

// 主色、条纹、耳尖、胸口、眼瞳、项圈。
const fur=[
 ['#ffb14e','#d96229','#f79238','#fff2cd','#8a572e','#d3484a'],
 ['#fff5df','#414052','#3b3a50','#fffcef','#719d7b','#38aaa9'],
 ['#fff1ce','#e48b38','#454054','#fffae9','#938342','#e37358'],
 ['#9eabc2','#62738d','#7e91ac','#e7edf3','#59a3b1','#c66c82'],
 ['#f4debb','#966856','#755049','#fff4df','#57a3d9','#7289cb'],
 ['#434055','#262639','#363248','#626072','#e9af43','#d24450']
];
// 素底粉彩只调整猫咪毛色，保证背景不被蒙层染色。
const pastel=fur.map(row=>row.map(hex=>'#'+[1,3,5].map((off,i)=>{
 const channel=parseInt(hex.slice(off,off+2),16);
 return Math.round(channel*.77+[255,193,220][i]*.23).toString(16).padStart(2,'0')
}).join('')));
const patch='M-12-40Q6-7-20-3Q-39 2-47 14V-44Z';
const face='M-39-15Q-41-45-36-46Q-32-48-15-32Q-2-36 15-32Q31-48 36-46Q41-44 39-15Q53 9 33 22Q22 30 0 30Q-27 30-37 19Q-51 8-39-15Z';
function cat(i,t,look,blink,sit,stretch,salute,jump,cheer,colors=fur){
 const [base,stripe,ear,chest,iris,ribbon]=colors[i], dark=i===5;
 const breath=sin(t*2.1+i),outline=dark?'#282335':ink;
 // 尾巴与身形
 start(0,-9,1+sit*.32+stretch*.25,0,1-sit*.42-stretch*.38);
 const wag=sin(t*2+i)*8;
 start(0,0,i%2?-1:1,0,1);
 const tail='M24-4C65 5 56-17 60-26Q65-36 '+(58+wag)+' '+(-46+wag*.36);
 line(tail,outline,19);line(tail,base,14);
 line('M58-20L62-29',stripe,13.8);dot(58+wag,-46+wag*.36,7.3,i===2?ear:stripe);
 end();
 shape('M-21-45Q-23-30-31-23Q-43 3-20 5H21Q41 2 33-17Q24-32 24-45Z',base,outline,2.5);
 for(let s of [-1,1]){
  start(0,0,s,0,1);shape('M32-16Q19-16 23-11L34-10Z',stripe);end();
 }
 oval(0,-17,19,21,chest);
 // 领圈
 let hh=-27+sit*17+stretch*19-1.6*breath;
 start(0,hh);shape('M-22-14Q0-8 22-14V-4Q21 0 0 0Q-21-1-22-5Z',ribbon,outline,1.8);
 dot(0,3,6.6,ink);dot(0,3,5.2,'#ffc343');dot(-2,1,1.6,milk);line('M-3 4H3M0 4V7',ink,1.2);end();
 end();
 let turn=clamp(look,-1,1);
 for(let s of [-1,1]){
  let up=s===1?salute:jump;
  start(s*(14+8*stretch+20*up),-3-31*up,1,s*up*.3);
  oval(0,-3,10,8,i===5?base:chest,outline,2);
  if(up>.25){dot(0,-1,3,'#ef987b');for(let p=-1;p<=1;p++)dot(p*4,-5-2*!p,1.6,'#ef987b')}
  else line('M-3 1L-3 4M2 1L2 4',outline,1.25);
  end()
 }
 // 头部：同一张轮廓内裁剪不同品种的面罩和额纹
 start(turn*4,-67+sit*25+stretch*31+breath*1.6,1,turn*.095+sin(t*.85+i)*.049+sit*.09,1-.04*stretch);
 const head=new Path2D(face);paint(head,base);
 g.save();g.clip(head);
 if(i===1||i===2){
  shape(patch,stripe);start(0,0,-1,0,1);shape(patch,ear);end()
 }else if(i===4){
  for(let s of [-1,1]){start(0,0,s,0,1);shape('M14-34L47-54V-13L34-19Z',ear);oval(15,-3,16,12,stripe,null,0,-.22);end()}
 }else{
  for(let s of [-1,0,1]){
   start(10*s,-35,1,-s*.23);
   shape('M-4 0Q0 29 4 0Z',stripe);end()
  }
  for(let s of [-1,1]){
   start(0,0,s,0,1);
   shape('M46-10Q14-4 46-3M44 0Q19 3 44 7',stripe);end()
  }
 }
 shape('M-42 8Q-16 35 41 12V37H-43Z','#8c422018');
 g.restore();paint(head,null,outline,2.55);
 for(let s of [-1,1]){
  start(0,0,s,0,1);
  shape('M34-18L34-39Q24-33 22-29Z','#f58b84',outline,1.45);
  line('M25-27L32-24M26-26L27-22','#ffe1b8',1.6);
  line('M31 9L47 6 M30 12L46 15',dark?'#ffd9bc':outline,1.65);
  end()
 }
 start(turn*3,0);
 let lips=dark?'#ffb9a8':outline;
 oval(-7,10,10,8,chest);oval(7,10,10,8,chest);
 for(let s of [-1,1]){
  oval(s*26,8,6.7,3.6,'#f99281b6');
  start(s*18,-1);
  if(cheer>.6||sit>.65||blink>.8){
   line(cheer>.6?'M-7 2Q0-6 7 2':'M-7 0Q0 7 7 0',dark?milk:'#382535',2.9)
  }else{
   g.scale(1,1-blink);
   oval(0,0,7.9,9.4,iris,'#37232d',1.8);oval(turn*1.7,-1,5.4,7.5,'#382636');
   dot(-2.2,-4.8,2.55,'#fffdf3');dot(2.1,.35,1,'#fffad9')
  }end()
 }
 if(cheer>.5)oval(0,14,3.5,4,'#f68581',lips,1.5);
 line('M0 7V10Q-4 16-8 11M0 10Q4 16 8 11',lips,1.9);
 shape('M-3 6Q-3 4 0 4T3 6L0 9Z','#db706b',lips,1.2);
 end();end()
}
function yarn(x,y,r,spin){
 start(x,y,r/16,spin);
 oval(0,0,16,16,'#ce4e63','#873442',1.7);
 for(let j=0;j<4;j++){
  line('M-14-6Q1 3 9 12 M-10-11Q-2-6 13 5',j%2?'#ec6980':'#ffaba3',1.9);
  g.rotate(1.55)
 }
 end()
}
function heart(x,y,s){
 start(x,y,s);shape('M0 7C-19-5-5-13 0-6C5-13 19-5 0 7','#ff6684','#fff1cc',1.65);end()
}
function bowl(x,y,s){
 start(x,y,s);oval(0,8,28,6,'#8c333964');
 shape('M-20-6L-25 6Q-24 11 0 11Q23 11 25 6L20-6Z','#65c4be',ink,1.6);
 oval(0,-6,20,6,milk,ink,1.6);
 for(let j=0;j<9;j++)dot(14*sin(j*1.5),-7+3*cos(j),3,j%2?'#cf824c':'#8c4731');
 heart(0,5,.46);end()
}
function chime(t){
 start(361,9,1,.075*sin(2*t));line('M0 0V97','#66413c',1.7);
 shape('M-14 80C-20 46 20 46 14 80Z','#b9f6efc4','#5b7375');
 oval(0,80,14,3,'#8fddd5','#5b7375');dot(0,82,4,'#e37e61');
 flower(1,69,1,'#f17a6d');line('M-10 72Q-10 66-7 63','#fffefa',2.2);
 start(0,96,1,.33*sin(t*2+.3));box(-6,0,12,39,'#e36c5c',2,ink,1);
 star(0,16,5,milk);end();end()
}

// 切换玩法时保留互动进度，只有本玩法计时走动时才更新。
const seats=[[239,373,1.35],[101,304,.94],[354,294,.92],[177,201,.72],[277,201,.72],[85,399,.77]];
const names=['橘猫','奶牛猫','三花猫','蓝猫','布偶猫','黑猫'];
const times=[4,2.2,5,5,8,3.8,5,4.5,4];
let room,buf,last=-1,poses=[];
const canvas=n=>{let a=document.createElement('canvas');a.width=a.height=n;return a};
function place(v){return v.items.map((id,i)=>({id,x:seats[i][0],y:seats[i][1],s:seats[i][2]}))}
function play(v,op,id=-1,x=0,y=0){v.state.move={op,id,x,y,start:v.t}}
function action(i,v){
 if(!v.items.length)return '先请一只猫咪回家吧';
 play(v,i);
 if(i===1)v.state.pats=(v.state.pats||0)+v.items.length;
 return ['开饭啦','呼噜呼噜','谁能捉住羽毛？','追逐毛线球','猫咪睡着了','舒展一下','追逐窗边的光点','看镜头！'][i]
}
function hit(x,y,v){
 if(!v.items.length)return '先请一只猫咪回家吧';
 let a=poses.slice().reverse().filter(k=>v.items.includes(k.id));
 if(!a.length)a=place(v);
 let h=a.find(k=>((x-k.x)/(51*k.s))**2+((y-k.y+56*k.s)/(66*k.s))**2<1);
 if(h){play(v,1,h.id);v.state.pats=(v.state.pats||0)+1;return names[h.id]+'蹭了蹭你的手'}
 h=a.reduce((l,k)=>abs(x-k.x)+abs(y-k.y)<abs(x-l.x)+abs(y-l.y)?k:l);
 play(v,8,h.id,clamp(x,62,410),clamp(y,262,423));return names[h.id]+'跑过来啦'
}
function interior(v){
 if(v.bg>=3){box(0,0,480,480,window.plainColors[v.bg-3]);return}
 if(v.bg!==last||!room){
  const c=g;
  room=canvas(480);g=room.getContext('2d');g.lineJoin=g.lineCap='round';
  backdrop(v.bg);g=c;last=v.bg
 }
 g.drawImage(room,0,0);
 const t=v.t;
 // 漂浮微尘与窗外雨点、飘花
 for(let i=0;i<34;i++){
  let x=(64+i*117+10*cos(t*.7+i))%436,y=(t*7+i*71)%370;
  dot(x,y,1.1+sin(i+t)*.65,'#fffaddb5');
  if(v.bg===2){
   let u=119+(i*39)%283,w=(i*73+230*t)%173;
   if(!(u>190&&u<208||u>301&&u<321||abs(w-76)<12))line('M'+u+' '+(w+10)+'l-3 8','#e4f5ff7a',1.3)
  }else if(v.bg===1&&i<13){
   oval(130+((i*41+9*t)%260),20+(t*24+i*59)%151,4,2,'#ffe2d3',null,1,i+t)
  }
 }
}
function scene(v){
 g.lineJoin=g.lineCap='round';
 const t=v.t;
 interior(v);
 if(v.extra)chime(t);
 let {op=-1,id=-1,start:since=0,x:px=0,y:py=0}=v.state.move||{};
 let age=t-since;
 if(age<0||age>=times[op]||op<0){
  op=-1;id=-1;
  if(v.auto&&v.items.length){
   const turn=Math.floor(t/14);
   age=t%14-7;
   let move=[5,3,2,6,4,7][turn%6];
   if(age>=0&&age<times[move]){op=move;if(move===4||move===5)id=v.items[turn%v.items.length]}
  }
 }
 const ease=op<0?0:clamp(min(age*3.8,(times[op]-age)*2),0,1);
 const focusX=op===8?px:240+180*sin(age*(op===6?3.8:op===3?2.5:2.1));
 const focusY=op===8?py:op===2?154+65*sin(age*4.4):op===6?331+94*sin(age*4):412-38*abs(sin(age*5));
 const moving=op===2||op===3||op===6||op===8;
 poses=place(v);
 for(let j=0;j<poses.length;j++){
  let k=poses[j],key=k.id,phase=key*2.32+.2;
  let active=key===id||id===-1,fx=active?ease:0;
  const chase=moving?fx:0,which=(n)=>op===n?fx:0;
  let rest=which(4),stretch=which(5)*abs(sin(age*1.05)),jump=which(2)*max(0,cos(age*5+phase));
  let gaze=clamp((focusX-k.x)/88,-1,1);
  let look=mix(sin(t*.91+phase)*.72,gaze,chase);
  k.x+=clamp(focusX-k.x,-39,36)*chase*.68;
  if(op===8){
   k.x=mix(k.x,px,fx);k.y=mix(k.y,py,fx)-6*abs(sin(age*12))*fx;
  }
  if(op===7){
   const row=poses.length>3&&j>=3?1:0,n=row?poses.length-3:min(3,poses.length);
   k.x=mix(k.x,240+118*(j%3-(n-1)*.5),fx);
   k.y=mix(k.y,360-127*row,fx);k.s=mix(k.s,.99,fx);look*=1-fx
  }
  let paw=which(1)+which(7)+chase*max(0,sin(age*7+key));
  let chew=which(0)*(.58+sin(t*7)*.19);
  let blink=clamp(1-abs((t+phase)%4.1-2)*9,0,1);
  k.pose=[key,t+phase,look,blink,rest,stretch+chew,paw,jump,which(1)+which(7)];
  k.lift=jump*35;
  k.fx=fx;
 }
 poses.sort((a,b)=>a.y-b.y);
 for(const k of poses){
  const {id:key,x,y,s,pose,lift,fx}=k;
  oval(x,y-1,41*s,8*s,'#53233c47');start(x,y-lift,s);
  cat(...pose,v.bg>=3&&v.style===2?pastel:fur);end();
  if(op===1&&fx){
   for(let j=-1;j<=1;j++)heart(x+j*23*s,y-(116+age*17-j*j*10)*s,(j?.83:1.2)*fx*s)
  }
  if(op===4&&fx){
   for(let j of [0,1]){let u=(age*12+j*17)%34;oval(x+39*s+sin(age*3)*5,y-(52+u)*s,(4+u*.15)*fx*s,(4+u*.15)*fx*s,'#d3f2ff58','#fff8ec',1.4)}
  }
  if(op===0&&fx)bowl(x,y+9,s*fx);
  if(op===7&&fx)for(let j of [-1,1])star(x+39*s*j,y-101*s,fx*(6+4*sin(t*7+j)),'#fff8ce')
 }
 if(op===2){
  start(focusX,focusY,ease,.3*sin(t*6));
  line('M0-50Q10-154 30-260',ink,2);
  shape('M0 0Q-35-22 1-58Q25-33 0 0','#42bfc5',ink,2);line('M0-5L1-53M0-21L11-39M0-28L-8-37',milk,2.4);
  dot(0,-56,5,'#f8b744');end()
 }
 if(op===6){halo(focusX,focusY,33,'#ff5555ed');star(focusX,focusY,10*ease,'#fff5a7')}
 if(op===7&&age>.74&&age<1)box(0,0,480,480,'rgba(255,255,255,'+(1-age)*2.8+')');
 if(op===8)halo(px,py,23*max(.01,ease),'#fff499c9');
 const bx=op===3?mix(378,focusX,ease):378,by=op===3?mix(391,focusY,ease):391;
 line('M414 435C352 418 469 410 '+bx+' '+by,'#9c354e',2.3);
 yarn(bx,by,20,op===3?age*5:.33);
 if(v.style===2&&v.bg<3){box(0,0,480,480,'#ffbddd22');for(let j=0;j<15;j++)star((j*133+20)%480,70+(j*81+t*9)%355,3+2*sin(t*2+j),milk)}
}
function draw(ctx,v){
 if(v.style===1){
  buf=buf||canvas(240);g=buf.getContext('2d');g.save();g.scale(.5,.5);scene(v);g.restore();
  ctx.save();ctx.imageSmoothingEnabled=false;ctx.drawImage(buf,0,0,480,480);ctx.restore()
 }else{
  g=ctx;g.save();scene(v);g.restore()
 }
}
function icon(ctx,i){
 g=ctx;start(40,74,.54);g.lineJoin=g.lineCap='round';cat(i,0,0,0,0,0,0,0,0);end()
}
window.shoal=window.shoal||{};
window.shoal.cats={backdrop(ctx,bg,t){g=ctx;interior({bg,t})},draw,hit,action,icon}
})();
