// 风车谷。场景按 240 × 240 像素设计，地块、作物和季节装饰互相独立。
(()=>{
'use strict';
const crops=['番茄','胡萝卜','玉米','草莓','南瓜','向日葵'];
const {sin,cos,floor,round,max,min,abs}=Math, tau=2*Math.PI;
const pad=(a,b)=>Array.from({length:a},(_,i)=>b(i));
const rand=(i)=>{const n=sin(i*31.53+1.79)*20573.13;return n-floor(n)};
let g,color,back;
const ink='573938',deep='244536',light='fff4ca',leaf='69af38',butter='ffd44a';
const rect=(x,y,w,h,c)=>{
 g.fillStyle=color(c);g.fillRect(round(x),round(y),round(w),round(h));
};
function disk(x,y,r,c,h=r){
 for(let j=-h;j<=h;j++){
  const dx=round(r*Math.sqrt(1-j*j/(h*h+.1)));
  rect(x-dx,y+j,dx*2+1,1,c);
 }
}
function line(x,y,u,v,c,w=1){
 const n=max(1,round(max(abs(u-x),abs(v-y))));
 for(let j=0;j<=n;j++)rect(x+(u-x)*j/n,y+(v-y)*j/n,w,w,c);
}
function mix(a,b,f){
 let n=0;
 for(let i=0;i<3;i++)n=n*256+round(a[i]*(1-f)+b[i]*f);
 return '#'+n.toString(16).padStart(6,'0');
}
function palette(bg,style){
 const map={};
 return c=>{
  if(map[c])return map[c];
  const rgb=[0,2,4].map(i=>parseInt(c.slice(i,i+2),16));
  const l=(rgb[0]*.25+rgb[1]*.6+rgb[2]*.15)/255;
  if(style===2)return map[c]=['#18333b','#305953','#55805d','#88a361','#c1cd84','#f7edb5'][min(5,floor(l*5.95))];
  if(bg===1){rgb[0]=min(255,rgb[0]*1.04+18);rgb[1]*=.79;rgb[2]=rgb[2]*.82+23;}
  if(bg===2){rgb[0]=rgb[0]*.45+8;rgb[1]=rgb[1]*.61+10;rgb[2]=min(255,rgb[2]*.82+51);}
  return map[c]=style===1?mix(rgb,[255,203,225],.29):mix(rgb,rgb,0);
 };
}
function canvas(w=240,h=w){
 const a=document.createElement('canvas');a.width=w;a.height=h;return a.getContext('2d');
}
function cloud(x,y,k=1){
 for(const [ux,uy,r] of [[-19,2,5],[-11,0,8],[-3,-3,10],[6,-1,7],[13,1,5],[19,2,4]]){
  disk(x+ux*k,y+uy*k,round(r*k),'d0ebf6',round(r*.76*k));
 }
 for(const [ux,uy,r] of [[-19,1,4],[-12,-2,7],[-4,-5,9],[5,-2,6],[12,0,4],[17,1,3]]){
  disk(x+ux*k,y+uy*k,round(r*k),'fffce2',round(r*.67*k));
 }
 rect(x-24*k,y+4*k,46*k,2,'d0ebf6');
 rect(x+16*k,y+7*k,11*k,1,'fffce2');
}
function sky(bg,t){
 const skies=[['4fbff6','9fe6ff','ffefc1'],['947bcd','ff9a7c','ffe3a2'],['101737','21346a','977da5']][bg];
 const save=color;
 if(bg!==0&&back.style!==2)color=c=>'#'+c;
 rect(0,0,240,80,skies[0]);
 for(let y=0;y<80;y+=2){
  if(y>=40)rect(0,y,240,2,skies[1]);
  g.globalAlpha=(y%40)/40;
  rect(0,y,240,2,skies[y<40?1:2]);
  g.globalAlpha=1;
 }
 g.globalAlpha=1;
 const sy=[22,35,19][bg];
 if(bg===2){
  for(let i=0;i<60;i++){
   g.globalAlpha=.6+.35*sin(i+t*1.8);rect(rand(i)*240,rand(i+11)*50,1,1,light);
  }
 }
 g.globalAlpha=.23;disk(171,sy,18,'ffed99');
 g.globalAlpha=1;disk(171,sy,13,bg===2?'ffeac6':'fff9b0');
 if(bg===2)disk(176,sy-4,11,skies[0]);
 color=save;
 g.globalAlpha=bg===2?.38:.95;
 for(let i=0;i<6;i++)cloud(((i*54+t*(i%2?1.3:2.2)+45)%330)-40,14+rand(i+45)*32,.5+rand(i)*.73);
 g.globalAlpha=1;
}
// 一次性栅格化远山、树篱、农舍、田埂。动态素材在其上逐帧绘制。
function mountain(x,y,r){
 for(let h=0;h<48;h++){
  const q=round(h*r/48),k=round(sin(h*.8)*1.3);
  rect(x-q+k,y+h,2*q+1,1,'689ac0');
  rect(x-q+k,y+h,q+1+2*sin(h*.4),1,'84b6cd');
  if(h<17){
   for(let j=-q;j<=q;j++)if(h+sin(j*.55)*3+cos(j*.23)*2<12)rect(x+j,y+h,1,1,j<0?'f8faf1':'c4dee1');
  }
 }
}
function bush(x,y,r,apple=false){
 disk(x,y,r+1,'225538',r);disk(x,y-1,r,'428937',r-1);
 disk(x-r*.19,y-r*.4,round(.83*r),leaf,round(.59*r));
 for(let i=0;i<r*1.8;i++){
  const j=rand(i+8)*tau,d=rand(i)*r*.89;
  rect(x+d*sin(j),y+d*cos(j)-1,2,1,i%3===0?'377732':'95cf42');
 }
 if(apple)for(let i=0;i<3;i++){
  const u=x-5+i*5,v=y-3+rand(x+i)*7;
  rect(u,v,3,3,'ba3433');rect(u,v,2,2,'ff6640');rect(u,v,1,1,'ffe1a2');
 }
}
function tree(x,y,r){
 disk(x,y,r,'588f35',3);rect(x-3,y-19,6,19,ink);rect(x-2,y-16,2,16,'ab703f');
 line(x,y-5,x-r*.7,y-17,ink,2);
 bush(x+r*.46,y-19,r*.7|0,true);bush(x-r*.54,y-18,r*.7|0,true);bush(x-1,y-29,r*.82|0,true);
}
function mill(){
 const x=48;
 for(let i=0;i<42;i++){
  const r=9+i/7;
  rect(x-r,61+i,2*r+1,1,ink);rect(x-r+1,61+i,2*r-1,1,'cd8c65');
  rect(x-r+1,61+i,r*1.34,1,'ffe3a0');
 }
 for(let y=0;y<35;y++)rect(x-22+rand(y)*27,64+rand(y+28)*36,3,1,y%2?'e69c5a':'ffe1a0');
 for(let i=11;i>=0;i--){
  rect(x-i-1,50+i,2*i+3,2,ink);rect(x-i,50+i,2*i+1,1,'bf3f2c');
 }
 rect(x-4,91,9,12,ink);rect(x-3,92,6,11,'995039');rect(x-6,82,5,6,ink);rect(x-5,83,3,4,'ffce55');
 rect(x-16,85,33,2,'784638');rect(x-16,86,33,2,ink);
 for(let i=-16;i<=16;i+=4)rect(x+i,81,1,5,ink);
 rect(x-16,81,33,1,'864936');
}
function blades(t){
 for(let k=0;k<4;k++){
  const a=k*tau/4+t*.48+.4;
  const arm=(u,v,c,w)=>rect(48+u*cos(a)-v*sin(a),65+u*sin(a)+v*cos(a),w,w,c);
  for(let i=3;i<=31;i++){
   arm(i,0,ink,2);
   if(i<11)continue;
   for(let j=2;j<=8;j++)arm(i,j,j===8||i===11||i===31?ink:i%5===0?'dba664':light,2);
  }
 }
 disk(48,65,5,ink);disk(48,65,3,'dc8052');rect(47,63,2,2,light);
}
function house(bg){
 const roof='a0342c';
 rect(136,74,60,29,ink);rect(137,77,57,25,'e8a65f');
 for(let x=138;x<194;x+=5)rect(x,77,1,23,'bf6a3b');
 rect(181,44,9,20,ink);rect(182,45,6,15,'c04e31');rect(180,44,11,2,ink);
 for(let i=25;i>=0;i--){
  rect(149-.8*i,51+i,33+1.68*i,3,ink);
  rect(150-.8*i,52+i,31+1.68*i,1,i%4===3?roof:'d95632');
  for(let j=0;j<6;j++)rect(152+j*5+(i%4)*.7,52+i,3,1,i%4===0?'ff9b54':'ec7035');
 }
 rect(131,77,71,2,'ffac57');rect(131,79,71,2,ink);
 rect(144,76,27,27,ink);rect(145,76,25,26,'ffdda1');
 for(let i=18;i>=0;i--){
  rect(156-i,58+i,3+2*i,2,ink);if(i>1)rect(158-i,59+i,2*i-1,2,light);
 }
 line(139,76,156,59,roof,2);line(157,59,176,77,roof,2);
 disk(157,70,4,ink);disk(157,70,2,'6ea8ca');
 rect(151,84,12,19,ink);rect(152,85,9,16,'ad5730');rect(159,93,1,2,butter);
 for(let x of [133,178]){
  rect(x,84,10,11,ink);rect(x+1,85,8,9,bg?'ffe29a':'89c8cd');
  rect(x+5,85,1,9,light);rect(x+1,89,8,1,light);rect(x-1,95,12,2,'88432e');
  if(bg===2){
   g.fillStyle='#ffdf85';g.fillRect(x+1,85,8,9);
   rect(x+5,85,1,9,ink);rect(x+1,89,8,1,ink);
   g.globalAlpha=.16;g.fillStyle='#ffc669';g.fillRect(x-2,81,14,17);g.globalAlpha=1;
  }
 }
 rect(149,101,16,2,'ba7d48');rect(147,103,20,2,'f9b86a');
}
function terrain(bg){
 mountain(2,45,55);mountain(119,26,52);mountain(80,41,59);mountain(218,34,66);
 for(let x=0;x<240;x++){
  const y=round(65+sin(x/19)*6+cos(x/29)*4+rand(x)*2);
  rect(x,y,1,55,'48878b');
  rect(x,75+sin(x/24)*4-rand(x)*5,1,38,'51a068');
  rect(x,85+sin(x/20)*5,1,36,'a3cc50');
 }
 for(let i=0;i<44;i++)bush(i*6,88+4*sin(i/2),4+round(rand(i)*4));
 rect(0,93,240,147,'87be38');
 for(let i=0;i<3800;i++){
  const x=rand(i)*240,y=94+rand(i+1)*146;
  rect(x,y,1+rand(i)*3,1,['5ca437','bdd849','82ba37','c9e566'][i%4]);
 }
 for(let y=93;y<=240;y++){
  let x=12+3*sin(y/12),w=5+max(0,y-108)*.055;
  rect(x-w-1,y,2*w+2,1,'376243');rect(x-w,y,2*w,1,'2891b7');rect(x-w+2,y,2*w-4,1,'42c0cf');
  if(y>101&&y<121)rect(152-(y-102)*1.4,y,12,1,'dfaa56');
 }
 mill();house(bg);
 for(const a of [[8,99,15],[224,104,18],[204,107,12],[96,99,10]])tree(...a);
 for(let n=0;n<5;n++)bush(65+n*5,102,5);
 for(const [x,w] of [[22,99],[151,87],[28,59],[159,75]]){
  const y=x===22||x===151?104:224;
  for(let j=0;j<2;j++){
   rect(x,y+j*4,w,3,'7c4930');rect(x,y+j*4,w,1,'fec87a');
  }
  for(let i=0;i<=w;i+=12){
   rect(x+i,y-3,4,13,ink);rect(x+i+1,y-2,2,10,'d68b45');rect(x+i,y-3,4,2,light);
  }
 }
 for(let i=0;i<140;i++){
  const x=rand(77+i)*240,y=117+rand(171+i)*122;
  if(x>24&&x<213&&y<223||x<24)continue;
  line(x,y,x+1,y-3,'48953f');rect(x-1,y-3,3,2,[light,'ff7b52','ffe540','ffacaa'][i%4]);
 }
 for(let i=0;i<9;i++){
  const x=231+7*sin(i*4),y=125+i*11;
  disk(x,y,5,'679138',1);
  for(let j=-2;j<=2;j++)line(x,y-1,x+j*2,y-5+cos(j+i)*2,'39793a',2);
  for(let j=-2;j<=2;j++)line(x,y-1,x+j*1.5,y-5+cos(j+i)*2,'b3d53b');
  disk(x,y-6,2,['ff8fb5','fff1ab','ee5625'][i%3]);rect(x,y-7,1,2,butter);
 }
 bush(1,233,9);bush(237,226,10);bush(224,237,10);
}
function plots(solid){
 for(let i=0;i<12;i++){
  const x=30+(i%4)*46,y=125+floor(i/4)*32;
  if(!solid)rect(x-2,y,43,28,'648635');
  rect(x,y-1,39,29,'774328');
  rect(x-1,y,41,25,'774328');rect(x,y,39,24,'bc6d39');
  rect(x,y,39,2,'e49c55');rect(x+2,y+3,35,19,'a6562e');
  for(let j=0;j<20;j++)rect(x+3+rand(i+j)*31,y+4+rand(i+33+j)*16,1+rand(j)*3,1,j%3?'864525':'d9863e');
 }
}
function crop(k,s){
 function art(rows,colors,x,y,z=1){
  rows.forEach((row,i)=>[...row].forEach((c,j)=>{
   if(c!=='.')rect(x+j*z,y+i*z,z,z,colors[c]);
  }));
 }
 const green=[deep,'2d7c37',leaf,'bbd840','f7f2a0'];
 function leaves(x,y){
  art(['.000....0...','023100.0200.','012231012320','..011102110.','.0000110000.','012231122310','.0111211100.','....0100....'],green,x,y);
 }
 if(s<1){leaves(6,13);return;}
 rect(11,7,2,14,deep);
 leaves(6,11);leaves(6,15);
 if(s<2){leaves(5,7);return;}
 if(k===1){
  art(['..00..00.....','..0200210.00.','..01212100210','.00011101210.','01221221100..','.001212100...','...001100....','..00000000...','..04333320...','..04332210...','..03333310...','...0322210...','...033310....','....03210....','....0310.....','.....010.....','.....00......'],['71331e','c14d20','ed7023','ffa52b','ffe07a'],5,5);
  leaves(5,3);
 }else if(k===0||k===3){
  const a=k===0?['...00.....','.0010100..','.23111220.','0233112220','0244223220','0233222210','0122222110','0111111110','.00000000.']:['..100010..','.0111110..','..2333220.','.02422420.','.02242220.','..0222410.','..0422110.','...02110..','....010...','.....0....'];
  const colors=['7c2533','bb2835',k===0?'f44825':'f33759','ff8761','ffe8a2'];
  for(const [x,y] of [[10,2],[2,9],[12,12]]){
   art(a,colors,x,y);
   art(['..2020..','00112100','.12112..'],green,x+1,y);
  }
 }else if(k===2){
  for(const [x,y] of [[9,1],[3,6]]){
   art(['...33....','..0110...','.012220..','.022320..','01232210.','02222220.','01232210.','02222320.','01232210.','01222210.','.011110..','..0000...'],['9a5426','e69123','ffd434','fff48b'],x,y);
  }
  leaves(9,10);line(17,19,22,6,deep,2);line(16,18,21,7,leaf,2);
 }else if(k===4){
  art(['.........00........','.........010.......','........010........','....00000000000....','..002233322232200..','.03233333323233210.','0232233322213232210','0321233322213222210','0221233222213222210','0221122222113222110','0121112222112221110','.01111222111121110.','...00011110000100..','......0000.........'],['703829','d15c1e','f88a20','ffbf37'],3,6);
  art(['..00.','.0210','0110.','.00..'],green,11,5);
 }else{
  for(let i=0;i<10;i++){
   const x=12+6*cos(i/5*Math.PI),y=9+6*sin(i/5*Math.PI);
   disk(x,y,3,'a4551e');disk(x,y,2,butter);rect(x,y-1,1,1,light);
  }
  disk(12,9,5,'823e28');disk(12,9,3,'5a3329');
  rect(10,7,2,1,'c67635');rect(13,9,1,1,'c67635');
 }
}
function sprite(k,s){
 const p=g;g=canvas(25);
 crop(k,s);
 const a=g.canvas;g=p;return a;
}
function hen(x,y,t,dir){
 g.save();g.translate(round(x),round(y));g.scale(dir,1);
 const step=sin(t*12);
 if(back.bg<3)disk(0,0,7,'709538',1);
 line(1,-3,1+step,0,ink);line(-2,-3,-2-step,0,ink);
 const h=(sin(t*4)>.65?2:0);
 rect(-7,-8,3,4,ink);rect(-6,-8,2,4,light);disk(-1,-5,5,ink,4);
 disk(-1,-5,4,'fff3d4',3);rect(-4,-6,4,3,'f0c495');rect(-4,-6,3,2,light);
 rect(0,-12+h,6,9,ink);rect(1,-11+h,4,7,light);rect(1,-13+h,4,2,'d63f2a');
 rect(2,-14+h,1,1,'d63f2a');rect(4,-9+h,1,1,ink);rect(5,-8+h,3,2,'ffaf2a');
 rect(4,-6+h,1,2,'e64b33');g.restore();
}
function flower(x,y,t,c){
 const w=round(abs(sin(t*9))*3)+1;
 disk(x-w,y-1,w,'6d3164',3);disk(x+w,y-1,w,'6d3164',3);
 for(let j of [-1,1])disk(x+w*j,y-1,w-1,c,2);
 rect(x,y-1,1,4,ink);
}
function scenery(v){
 const {t,bg}=v;
 if(!back||back.bg!==bg||back.style!==v.style){
  back={bg,style:v.style};
  color=palette(bg,v.style);
  g=canvas();
  if(bg>=3){
   // 素底跳过天空、山谷与建筑物，颜色也不经过作物画风的调色板。
   g.fillStyle=window.plainColors[v.bg-3];g.fillRect(0,0,240,240);
  }else terrain(bg);
  plots(bg>=3);back.ground=g.canvas;
  back.sprites=pad(6,k=>pad(3,s=>sprite(k,s)));
  back.frame=canvas();
 }
 g=back.frame;g.imageSmoothingEnabled=false;
 if(bg>=3){g.drawImage(back.ground,0,0);return}
 sky(bg,t);
 g.drawImage(back.ground,0,0);blades(t);
 for(let i=0;i<4;i++){
  const p=(t*.3+i/4)%1;
  g.globalAlpha=.75*(1-p);
  disk(185-18*p+2*cos(p*10),42-26*p,round(2+4*p),'ffeedc');
 }
 g.globalAlpha=1;
 for(let i=0;i<28;i++){
  const y=97+(t*11+rand(i)*145)%143,x=12+3*sin(y/12)+rand(i+10)*7-4;
  rect(x,y,1+rand(i+8)*5,1,i%2?'a4fffc':'71e5ea');
 }
 if(bg===2)for(let i=0;i<19;i++){
  const x=rand(i)*240+3*sin(t*.7+i),y=88+rand(i+66)*147+4*cos(t*.6+i);
  g.fillStyle='#ffff8c';g.globalAlpha=.2*(1+sin(t*2+i));g.fillRect(round(x)-1,round(y)-1,3,3);
  g.globalAlpha=.54+.46*sin(t*2+i);g.fillRect(round(x),round(y),1,1);
 }
 g.globalAlpha=1;
 for(let i=0;i<35;i++){
  const x=rand(i)*240,y=218+rand(i+18)*22;
  if(x<26)continue;
  line(x,y,x+sin(t*3+x)*2,y-3-rand(i)*2,'448633');
 }
}
const runtime=new WeakMap();
function get(v){
 const s=v.state;
 if(!runtime.has(s))runtime.set(s,{rain:0,flock:0,bugs:0,spark:0,fx:[],next:9});
 const f=runtime.get(s),k=v.items;
 if(!s.plots){
  s.harvest=0;
  s.plots=pad(12,i=>({k:k.length?k[[0,5,2,3,4,1,3,2,1,0,5,4][i]%k.length]:-1,
    a:[1,.9,1,1,.98,.8,1,.44,1,.5,1,.8][i],w:0}));
 }
 // 种子袋只影响下一轮，田里的作物不随勾选即时替换。
 s.ripe=s.plots.filter(p=>p.k>=0&&p.a>=1).length;
 return f;
}
function col(i){return 49+(i%4)*46}
function row(i){return 138+floor(i/4)*32}
function effect(f,i,c,k){
 f.fx.push({i,k,c,t:0});
 if(f.fx.length>36)f.fx.shift();
}
function act(v,i,op){
 const s=v.state,p=s.plots[i],f=runtime.get(s);
 if(op===0){
  if(p.k>=0||!v.items.length)return false;
  p.k=v.items[(s.harvest+i)%v.items.length];p.a=0;p.w=0;
  effect(f,i,'ead537');return true;
 }
 if(p.k<0)return false;
 if(op===3){
  if(p.a<1)return false;
  effect(f,i,'fff0a1',p.k);p.k=-1;p.a=0;p.w=0;s.harvest++;s.ripe--;return true;
 }
 if(p.a>=1)return false;
 if(op===1){p.w=11;effect(f,i,'82eaff');}
 if(op===2){effect(f,i,'d2fa5c');p.a=min(1,p.a+.37);if(p.a===1)s.ripe++;}
 return true;
}
function action(i,v){
 const f=get(v),s=v.state;
 if(i<4){
  if(i===0&&!v.items.length)return '先选一种作物';
  const n=s.plots.filter((p,j)=>act(v,j,i)).length;
  if(!n)return ['地块已满，成熟后可以收获','没有需要浇水的幼苗','没有需要施肥的幼苗','作物还未成熟'][i];
  return ['播种 '+n+' 块地','已为 '+n+' 块地浇水','已为 '+n+' 块地施肥','收获 '+n+' 份作物'][i];
 }
 if(i===4){f.flock=12;return '小鸡们跑来了';}
 if(i===5){f.rain=f.rain?0:16;return f.rain?'春雨滋润作物':'雨过天晴';}
 if(i===6){f.bugs=12;return '花间蝶舞';}
 if(i===7){f.flock=10;f.bugs=11;f.spark=8;return '一起来庆祝丰收';}
}
function hit(x,y,v){
 const f=get(v),i=floor((x/2-26)/46),j=floor((y/2-119)/32);
 if(i<0||i>3||j<0||j>=3)return action(y>180?4:6,v);
 const at=i+j*4,p=v.state.plots[at],k=p.k;
 if(k<0)return act(v,at,0)?'种下了'+crops[p.k]:'请先选择作物';
 if(act(v,at,3))return '收获'+crops[k]+' × 1';
 if(p.w>0){act(v,at,2);return crops[k]+(p.a>=1?'成熟了':'正在长大');}
 act(v,at,1);
 return '已为'+crops[k]+'浇水';
}
function draw(ctx,v){
 const f=get(v),{t,state:s}=v,d=min(.15,max(0,v.dt||0));
 scenery(v);
 if(v.auto){
  f.next-=d;if(f.next<=0){action(4+floor(Math.random()*4),v);f.next=15+Math.random()*9;}
 }
 for(const key of ['rain','flock','bugs','spark'])f[key]=max(0,f[key]-d);
 s.plots.forEach((p,i)=>{
  if(p.k<0)return;
  if((v.extra||f.rain)&&p.a<1)p.w=max(1,p.w);
  if(p.w>0&&p.a<1){p.a=min(1,p.a+d*.11);if(p.a===1)s.ripe++;}
  p.w=max(0,p.w-d);
  const x=col(i),y=row(i),a=p.a;
  if(p.w>0&&a<1){
   g.globalAlpha=.38;rect(x-17,y-11,35,20,'4b231b');g.globalAlpha=1;
   for(let l=0;l<4;l++)rect(x+14*sin(l*21+i),y+8*cos(l*12+i),2,1,'9babb2');
  }
  disk(x,y+7,12,'743924',3);
  const size=a>=1?27:round(13+a*12),k=a<.24?0:a<.65?1:2;
  const sway=round(sin(t*2.6+i*.71)*.7);
  g.drawImage(back.sprites[p.k][k],x-round(size/2)+sway,y+10-size,size,size);
  if(a>=1&&sin(t*3.4+i*1.55)>.34){
   rect(x+10,y-15,1,5,'fff5b8');rect(x+8,y-13,5,1,'fff5b8');
  }
 });
 for(let i=0;i<(f.flock?7:2);i++){
  const phase=t*(i<2?.54:1.3)+i*7.6;
  const x=(i===1?124:111)+(i===1?28:72)*sin(phase);
  hen(x,i%2?232+3*cos(t+i):123+sin(t+i)*2,t+i,cos(phase)<0?-1:1);
 }
 for(const e of f.fx){
  e.t+=d*1.3;
  const x=col(e.i),y=row(e.i),q=e.t;
  g.globalAlpha=max(0,1-q);
  for(let i=0;i<9;i++){
   const a=i*tau/9;rect(x+18*q*cos(a),y+14*q*sin(a)-18*q+q*q*12,2,2,e.c);
  }
  if(e.k!=null)g.drawImage(back.sprites[e.k][2],x-12,y-12-36*q);
 }
 f.fx=f.fx.filter(e=>e.t<1);g.globalAlpha=1;
 for(let i=0;i<(f.bugs?12:2);i++){
  const a=t*.88+i*4.72;
  flower(127+72*cos(a)+22*sin(a*2.8),125+40*sin(a*1.6)+14*cos(t*2.1),t+i,['ff92bc','ffc134','fff1bf','72e7f6'][i%4]);
 }
 if(f.rain){
  if(v.bg<3){g.globalAlpha=.18;rect(0,0,240,240,'27417e')}
  g.globalAlpha=.68;
  for(let i=0;i<110;i++){
   const x=(rand(i)*240+t*37)%240,y=(rand(i+11)*240+t*125)%240;
   line(x,y,x+1,y+4,v.bg===4?'428bcc':'c0eeff');
  }
 }
 if(f.spark){
  g.globalAlpha=min(1,f.spark);
  for(let i=0;i<120;i++)rect(rand(i)*238+6*sin(t*3+i),(i*39+t*47)%240,2,3,['f53a32','ffd645','32dfce','fffceb'][i%4]);
 }
 g.globalAlpha=1;
 ctx.save();ctx.imageSmoothingEnabled=false;ctx.drawImage(g.canvas,0,0,480,480);ctx.restore();
}
const icons=[];
function icon(ctx,i){
 if(!icons[i]){
  const old=color,prev=g;
  color=palette(0,0);icons[i]=sprite(i,2);color=old;g=prev;
 }
 ctx.save();ctx.imageSmoothingEnabled=false;
 ctx.drawImage(icons[i],2,2,76,76);ctx.restore();
}
window.shoal=window.shoal||{};
window.shoal.farm={draw,hit,action,icon};
})();
