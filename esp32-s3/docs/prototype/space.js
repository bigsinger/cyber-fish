// 仅用于辨认星形，所展示的星座依次放大到可读尺寸，与当地实时天象无关。
// 依据 Yale Bright Star Catalogue 第 5 修订版 J2000 赤经、赤纬选星，
// 用星群中心切平面投影、转向和等比缩放得到相对位置，按相对视星等分档。
// 数据来源 https://github.com/brettonw/YaleBrightStarCatalog 中的 bsc5-orig.json
// 线段为本项目的记忆辅助图，部分只画代表星群，不表示 IAU 星座边界。
(()=>{
'use strict';
const raw=[
 ['白羊座','Aries','三颗较亮的星在一端弯成小钩'],
 ['金牛座','Taurus','从 V 形牛脸向外找两根长角'],
 ['双子座','Gemini','北河二与北河三并排，像双子的头'],
 ['巨蟹座','Cancer','找倒 Y 形交点附近的蜂巢星团'],
 ['狮子座','Leo','镰刀形的狮头，三角形的后身'],
 ['室女座','Virgo','从麦穗上的亮星角宿一认起'],
 ['天秤座','Libra','先找三角形，再看两侧垂下的秤盘'],
 ['天蝎座','Scorpius','红色心宿二下方，蝎尾卷成钩'],
 ['人马座','Sagittarius','像一把茶壶，试着找壶嘴和壶盖'],
 ['摩羯座','Capricornus','连起几颗主星，像倒悬的宽三角'],
 ['宝瓶座','Aquarius','一小组 Y 形星点，标出水瓶口'],
 ['双鱼座','Pisces','从小环出发，沿两条星链找交点'],
 ['猎户座','Orion','腰带上的三颗星，几乎排成一线'],
 ['大熊座','Ursa Major','北斗七星勾出大熊的后身和尾巴'],
 ['小熊座','Ursa Minor','小北斗的勺柄末端就是北极星'],
 ['仙后座','Cassiopeia','五颗亮星连起来像字母 W'],
 ['天鹅座','Cygnus','长颈和展开的双翼组成北十字'],
 ['天琴座','Lyra','织女星旁边，有个小平行四边形'],
 ['天鹰座','Aquila','牛郎星两侧各有一颗较暗的星'],
 ['仙王座','Cepheus','像一座有尖屋顶的小房子'],
 ['飞马座','Pegasus','秋季四边形有一角属于仙女座'],
 ['大犬座','Canis Major','天狼星是夜空中最亮的恒星'],
 ['御夫座','Auriga','从五车二出发，沿星点找五边形'],
 ['北冕座','Corona Borealis','弧形的小皇冠，最亮的星是贯索四']
];
// 坐标按 x、y、亮度保存。a、b 等对应点序，空格分隔不相连的笔画。
const figures=[[[[0,44,3],[209,0,5],[250,35,4],[254,56,2]],"abcd"],[[[44,0,4],[224,135,2],[243,157,2],[254,183,2],[224,181,3],[200,172,5],[0,102,3]],"abcdefg"],[[[33,0,4],[94,23,2],[169,85,3],[230,114,3],[254,112,3],[1,46,5],[0,91,3],[68,124,3],[113,142,2],[192,192,4],[54,52,2],[26,62,2],[215,143,2]],"abcde fghij kbgl dm"],[[[39,0,5],[49,96,4],[44,138,5],[135,254,5],[0,219,4]],"abcd ce"],[[[254,18,3],[239,0,3],[193,25,3],[187,55,4],[214,81,3],[213,122,5],[76,91,3],[0,93,4],[79,47,4]],"abcdefghid ig"],[[[254,28,2],[245,60,3],[195,77,2],[160,82,2],[88,147,5],[114,109,2],[0,114,2],[137,50,3],[126,0,3],[73,76,3]],"abcdefg dhi hj"],[[[95,198,4],[137,85,5],[60,0,5],[4,68,4],[4,233,4],[0,254,4]],"abcdb def"],[[[237,0,3],[247,33,4],[245,72,3],[191,62,3],[170,70,5],[153,89,3],[119,154,4],[116,194,3],[110,241,2],[76,252,3],[25,254,4],[0,226,3],[9,212,4],[26,189,4],[32,190,3]],"abc bdefghijklmno"],[[[254,99,4],[192,85,4],[165,0,4],[90,30,4],[48,17,5],[0,46,4],[20,87,4],[176,171,5]],"abcdefghbdg ah fd"],[[[254,0,4],[244,26,5],[169,146,4],[154,165,4],[61,114,4],[20,48,4],[0,43,5],[116,52,4]],"abcdefgha bh"],[[[254,78,4],[174,47,5],[117,11,5],[90,18,4],[78,9,4],[67,10,4],[84,0,3],[39,60,4],[2,50,4],[0,71,4],[36,116,5]],"abcdef eg fhijk"],[[[215,148,5],[235,143,4],[254,162,5],[238,175,4],[213,172,4],[185,141,5],[112,138,4],[91,136,4],[51,146,4],[34,150,4],[14,163,4],[0,166,4],[28,127,4],[51,91,5],[78,36,4],[70,18,4],[81,0,4]],"abcdeafghijklmnopqn"],[[[0,33,5],[96,47,4],[74,132,3],[131,235,5],[24,254,3],[46,153,3],[61,144,3],[64,0,2]],"abcdefa fgc bha"],[[[0,20,5],[64,0,5],[104,15,5],[155,30,4],[171,71,4],[249,62,4],[254,9,5]],"abcdefgd"],[[[254,9,5],[198,0,3],[133,4,3],[76,45,3],[45,21,2],[0,84,4],[41,102,5]],"abcdefgd"],[[[254,0,5],[206,81,5],[139,23,5],[76,52,5],[0,0,4]],"abcde"],[[[85,73,5],[120,128,4],[174,182,2],[239,254,3],[190,75,3],[66,192,4],[0,225,3],[210,0,3]],"abcd ebfg he"],[[[185,0,5],[122,50,1],[41,80,1],[0,254,2],[78,227,2]],"abcdeb ac"],[[[85,46,3],[70,69,5],[55,102,2],[154,146,3],[220,254,2],[219,0,3],[0,198,3]],"abc bde fdg"],[[[98,237,5],[120,138,4],[80,0,4],[11,138,4],[0,254,4]],"abcdea bd"],[[[119,17,5],[116,104,5],[0,98,4],[20,0,5],[140,41,4],[146,48,3],[207,33,3],[155,134,4],[210,165,4],[254,137,5]],"abcda aefg bhij"],[[[212,38,2],[132,17,5],[68,123,1],[51,162,2],[84,200,2],[112,254,1],[64,0,1],[0,208,1]],"abcdef bg dh"],[[[119,0,5],[9,13,3],[0,125,3],[98,254,4],[186,183,3]],"abcdea"],[[[231,0,3],[254,89,4],[182,163,5],[115,164,3],[58,159,3],[2,115,3],[0,2,2]],"abcdefg"]];
const familiar={5:'处女座',8:'射手座',10:'水瓶座'};
const cards=raw.map(([name,en,tip],i)=>({name,en,tip,alias:familiar[i]||''})),names=cards.map(o=>o.name);
const {min,max,sin,cos,PI}=Math,T=2*PI;
const tones=['#91cbff','#ffc269','#74efcb'],clamp=x=>max(0,min(x,1));
const maps=figures.map(([dots,paths])=>{
 const width=max(...dots.map(p=>p[0])),height=max(...dots.map(p=>p[1]));
 const edges=[];
 for(const line of paths.split(' ')){
  for(let j=1;j<line.length;j++)edges.push([line.charCodeAt(j-1)-97,line.charCodeAt(j)-97])
 }
 return {dots,width,height,edges}
});
function circle(c,x,y,r,col){c.fillStyle=col;c.beginPath();c.arc(x,y,r,0,T);c.fill()}
function line(c,x,y,u,w,col,size){
 c.strokeStyle=col;c.lineWidth=size;c.beginPath();c.moveTo(x,y);c.lineTo(u,w);c.stroke()
}
const flares={};
function glint(c,x,y,r,col){
 let a=flares[col];
 if(!a){
  a=flares[col]=document.createElement('canvas');a.width=a.height=100;
  const g=a.getContext('2d'),light=g.createRadialGradient(50,50,0,50,50,50);
  for(const [k,z] of [[0,'ff'],[.09,'c9'],[.25,'50'],[.52,'17'],[1,'00']])light.addColorStop(k,col+z);
  g.fillStyle=light;g.fillRect(0,0,100,100)
 }
 c.drawImage(a,x-r,y-r,2*r,2*r)
}
function star(c,x,y,r,col,spike,halo=7.2){
 glint(c,x,y,r*halo,col);
 if(spike){
  c.beginPath();
  for(let i=0;i<8;i++){
   const z=r*(i%2?.51:i%4===0?2.85:4.2);
   c.lineTo(x+cos(i*PI/4)*z,y+sin(i*PI/4)*z)
  }
  c.closePath();c.fillStyle='#eff9ffda';c.fill()
 }
 circle(c,x,y,r,'#ffffff')
}
const blank=()=>document.createElement('canvas');
let still;
const flicker=[];
function field(c,t){
 if(!still){
  still=blank();still.width=still.height=480;
  const g=still.getContext('2d');
  g.fillStyle='#000';g.fillRect(0,0,480,480);
  let seed=7381;
  const rnd=()=>((seed=Math.imul(1664525,seed)+1013904223>>>0)/4294967296);
  for(let i=0;i<2070;i++){
   const x=rnd()*480, y=i<1150?rnd()*480:315-.42*x+(rnd()+rnd()+rnd()-1.5)*109;
   const r=.27+rnd()**4*.69, shade=['#fff7ea','#9fc3f7','#aac8fd','#cee8ff','#f3eeff'][i%5];
   g.globalAlpha=(.3+rnd()*.69)*(y>294&&y<367?.38:1);
   if(i%14===0)flicker.push([x,y,r,shade,rnd()*T]);
   else circle(g,x,y,r,shade)
  }
 }
 c.drawImage(still,0,0);
 for(const [x,y,r,shade,p] of flicker){
  const k=.55+.42*sin(t*(.6+p*.26)+p);
  c.globalAlpha=k;
  if(r>.88)star(c,x,y,1.26,shade,true);
  else circle(c,x,y,r*1.52,shade)
 }
 c.globalAlpha=1
}

// 自动轮播采用不重复的洗牌轮次。计时和流星只在当前活动玩法中推进。
const runtime=new WeakMap(),rand=(a,b)=>a+(b-a)*Math.random();
function meteor(s,t,x,y,direction=-1,fire=false,angle=rand(.31,1.02)){
 const vx=direction*cos(angle),vy=sin(angle),len=rand(94,166)*(fire?1.4:1);
 s.rocks.push({x,y,vx,vy,len,t,dur:rand(1,1.5),fire});
 if(s.rocks.length>42)s.rocks.shift()
}
function rain(s,t,count,fire=false){
 const dir=Math.random()<.5?-1:1,angle=rand(.42,.91);
 for(let i=0;i<count;i++)meteor(s,t+i*rand(.072,.134),rand(38,442),rand(44,319),dir,fire,angle+rand(-.13,.13))
}
function trails(c,s,now,col){
 c.save();c.globalCompositeOperation='lighter';
 for(let i=s.rocks.length-1;i>=0;i--){
  const {x,y,vx,vy,len,t,dur,fire}=s.rocks[i],a=(now-t)/dur;
  if(a>=1){s.rocks.splice(i,1);continue}
  if(a<0)continue;
  const px=x+vx*740*(a-.46),py=y+vy*740*(a-.46);
  const tail=clamp(a*5)*len,tx=px-vx*tail,ty=py-vy*tail,ink=fire?'#ff9959':col;
  c.globalAlpha=min(1,sin(a*PI)*1.5);
  const beam=c.createLinearGradient(tx,ty,px,py);
  beam.addColorStop(0,ink+'00');beam.addColorStop(.75,ink+'8a');beam.addColorStop(1,'white');
  line(c,tx,ty,px,py,beam,fire?3:1.45);
  glint(c,px,py,fire?29:13,ink);circle(c,px,py,fire?2.8:1.4,'white');
  if(fire)for(let j=1;j<28;j++){
   const l=tail*(j/29),drift=sin(j*11+l*.16)*j*.4;
   c.globalAlpha=1-j/28;circle(c,px-vx*l+drift,py-vy*l-drift*.4,1.3,ink)
  }
 }
 c.restore()
}
function get(v){
 let s=runtime.get(v.state),o=v.state;
 if(!s){
  const i=v.items.includes(o.current)?o.current:v.items.includes(12)?12:v.items[0]??12;
  o.current=i;o.quiz=false;
  s={reveal:0,seq:v.items.join(),pool:[],rocks:[],next:v.t+12,shoot:v.t+1.42,traced:-10,start:-10};
  if(v.auto){meteor(s,v.t-.43,398,70,-1);meteor(s,v.t-.38,58,155,1)}
  runtime.set(o,s)
 }
 if(s.seq!==v.items.join()){
  s.seq=v.items.join();s.pool=[];
  if(!v.items.includes(o.current)&&v.items.length){o.current=v.items[0];s.next=v.t+12;o.quiz=false;s.reveal=0}
 }
 return s
}
function select(i,v){
 if(!maps[i])return;
 const s=get(v);
 v.state.current=i;v.state.quiz=false;s.reveal=0;s.next=v.t+12;
 s.traced=-10;s.start=v.t
}
function choose(v,s){
 if(!s.pool.length){
  s.pool=[...v.items];
  for(let n=s.pool.length-1;n>0;n--){
   let j=Math.floor(rand(0,n+1));[s.pool[n],s.pool[j]]=[s.pool[j],s.pool[n]]
  }
 }
 if(s.pool.length>1&&s.pool[0]===v.state.current)s.pool.push(s.pool.shift());
 const next=s.pool.shift();
 if(next===v.state.current&&v.items.length>1)return choose(v,s);
 return next??12
}
function action(i,v){
 const s=get(v),o=v.state,t=v.t,p=v.items,a=p.indexOf(o.current);
 if(i<3){
  if(!p.length)return;
  const id=i===2?choose(v,s):p[(a+(i===1?1:-1)+p.length)%p.length];select(id,v);
  return
 }
 if(i===3)rain(s,t,21);
 if(i===4)meteor(s,t,238,195,Math.random()<.5?1:-1,true);
 if(i===5){meteor(s,t,224,139,-1,false,.51);meteor(s,t+.16,285,220,-1,false,.51)}
 if(i===6)s.traced=t;
 if(i===7){
  if(o.quiz){o.quiz=false;s.reveal=t+8;s.next=t+12}
  else{select(choose(v,s),v);o.quiz=true}
 }
}
function hit(x,y,v){
 if(v.state.quiz)return action(7,v);
 const map=maps[v.state.current]||maps[12],dy=v.lower?-45:0;
 const hasText=v.extra||get(v).reveal>v.t,h=hasText?214+dy:258;
 const scale=min(348/map.width,h/map.height);
 if(Math.abs(x-240)<=map.width*scale/2+20 &&
    Math.abs(y-(hasText?177+dy*.5:224))<=map.height*scale/2+20)return action(6,v);
 meteor(get(v),v.t,x,y,x>240?-1:1)
}
function constellation(c,id,x,y,w,h,col,t,progress=1,small=false){
 const {dots,edges,width,height}=maps[id];
 const k=min(w/width,h/height),pts=dots.map(([a,b,r])=>[x+k*(a-width/2),y+k*(b-height/2),r]);
 let tip;
 c.lineCap='round';
 for(let j=0;j<edges.length;j++){
  const [u,v]=edges[j],[x1,y1]=pts[u],[x2,y2]=pts[v],q=clamp(progress*edges.length-j);
  if(q===0)continue;
  const px=x1+(x2-x1)*q,py=y1+(y2-y1)*q;
  // 原型按实屏的两倍绘制。主线在 240 像素屏上宽 1.15 像素，淡光只衬边。
  if(!small)line(c,x1,y1,px,py,col+'0b',4.5);
  line(c,x1,y1,px,py,col+(small?'ca':'d0'),small?1.8:2.3);
  if(q<1)tip=[px,py]
 }
 for(const [a,b,r] of pts){
  const pulse=t===null?1:1+.06*sin(t*3+a/2+b);
  const size=(small?1.06+.22*r:2.2+.42*r)*pulse;
  star(c,a,b,size,col,r>=4&&!small,4.3)
 }
 if(tip)star(c,tip[0],tip[1],4.8,'#ffdf98',true)
}
function icon(c,i){
 c.save();const color=tones[i%3];const n=maps[i];if(n)constellation(c,i,40,40,64,58,color,0,1,true);c.restore()
}
function draw(c,v){
 const o=v.state,s=get(v),t=v.t,col=tones[v.style]||tones[0];
 if(!v.auto){s.next=t+12;s.shoot=t+1.4}
 if(v.auto&&t>=s.shoot){
  const f=Math.random();
  if(f<.12)rain(s,t,6);else if(f<.36)action(5,v);else if(f<.46)action(4,v);else rain(s,t,1);
  s.shoot=t+rand(1.15,2.95)
 }
 const rotating=v.auto&&!o.quiz&&v.items.length>1;
 if(rotating&&t>=s.next)select(choose(v,s),v);
 c.save();field(c,t);trails(c,s,t,col);
 const alpha=clamp((t-s.start)*3.8+.32)*(rotating?clamp((s.next-t)*2.2):1),info=v.extra||o.quiz||s.reveal>t;
 c.globalAlpha=alpha;
 const id=o.current,card=cards[id],at=(t-s.traced)/2.75;
 const dy=v.lower?-45:0,y=info?177+dy*.5:224,h=info?214+dy:258;
 constellation(c,id,240,y,348,h,col,t,clamp(at));
 if(info){
  if(v.mirror){c.translate(480,0);c.scale(-1,1)}
  c.translate(0,dy);c.textAlign='center';c.textBaseline='middle';
  const title=o.quiz?'猜猜这是哪个星座':card.name,sub=o.quiz?'点击画面揭晓答案':card.tip;
  c.font='bold 26px "Microsoft YaHei",sans-serif';c.fillStyle='#f7fcff';
  c.fillText(title,240,321);
  const dx=c.measureText(title).width/2+20;
  for(const z of [-1,1]){
   const x=240+z*dx;star(c,x,321,1.7,col,true);line(c,x+z*10,321,x+z*54,321,col+'70',1)
  }
  if(!o.quiz){
   c.fillStyle=col;c.font='600 16px "Segoe UI",sans-serif';
   c.fillText(card.alias?card.en+'  ·  '+card.alias:card.en,240,349);
  }
  c.font='500 18px "Microsoft YaHei",sans-serif';c.fillStyle='#dce7f4';
  c.fillText(sub,240,o.quiz?357:379,428)
 }
 c.restore()
}
window.shoal.space={draw,action,hit,icon,names,cards,select};
})();
