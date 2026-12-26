// 本地预览使用固件的缩略图和图集，独立模拟游姿和互动，不读设备。
(()=>{
const img=src=>{if(!src)return null;const a=new Image;a.src=src;return a};
const sheets=fishArt.atlas.map(img),plates=fishArt.scenes.map(img);
const kinds='金鱼 孔雀鱼 灯鱼 斗鱼 神仙鱼 虾 螃蟹 龟 水母 河蚌 海星 章鱼 蝾螈 螺 虾米 魔鬼鱼 鲨鱼 鲸鱼 小丑鱼 美人鱼 珊瑚 海里的鱼 比奇堡 金龙鱼'.split(' ');
const scenes='水草溪流 珊瑚礁 月光深海 赛博之夜 水草溪流 珊瑚礁 月光深海 沉船遗迹 冰晶洞穴 海底火山 棱镜黑 白沙环礁 失落神殿 沉船遗迹 冰晶洞穴 海底火山 棱镜黑 白沙环礁 失落神殿 荧光海 琥珀屏 绿磷屏 星夜蓝 樱花粉 星露谷 生态草缸 深海探照 珊瑚表盘 海底世界'.split(' ');
const palettes=['#68ebff','#ffd16c','#9dff98','#90c8ff','#ffaacf'];
const {sin,cos,PI}=Math;
function sprite(c,k,st,n=80,hue=0){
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
let fx=null,last=0,lastFish=-1;
function start(i,v,x=236,y=155){
 const swimmers=v.state.tank||[],eligible=swimmers.filter(f=>[0,1,2,3,4,15,16,18,21,23].includes(f.k));
 if(i===1&&!eligible.length)return '请先投放一条能咬钩的鱼';
 const alt=eligible.filter(f=>f.id!==lastFish),a=alt.length?alt:eligible;
 const id=a[Math.floor(Math.random()*a.length)]?.id;
 if(i===1)lastFish=id;
 fx={i,x,y,owner:v.state,born:v.t,id,win:Math.random()<.5};last=v.t;
 if(i===0||i===7){for(const f of swimmers)f.xp=(f.xp||0)+1}
}
function draw(c,v){
 const {t,state:s,style,extra,bg}=v;
 ground(c,bg);
 if(bg<19||bg>=24){
  const g=c.createLinearGradient(0,0,0,395);g.addColorStop(0,'#c0fff422');g.addColorStop(1,'#47e8f700');c.fillStyle=g;
  for(let i=0;i<6;i++){const a=60+i*96+20*sin(t*.3+i);c.beginPath();c.moveTo(a,0);c.lineTo(a+13+i*3,0);c.lineTo(a-12,385);c.lineTo(a-146,385);c.fill()}
 }
 if(fx?.owner!==s){fx={owner:s,born:-100};last=t}
 if(v.auto&&t-last>21){
  const event=Math.floor(Math.random()*7);
  if(start([0,1,2,3,5,6,7][event],v))start(2,v)
 }
 const d=fx?t-fx.born:100,m=d<5?fx.i:-1;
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
 if(m===2)for(let j=0;j<14;j++)fish(2,d*167-12*j,105+(j*41%170)+sin(t*5+j)*17,43,true);
 if(m===6)fish(17,141*d-110,164+sin(d*2)*24,161,true);
 if(m===0){for(let i=0;i<20;i++){const y=fx.y+(d-1.5)*55+i*3;if(d<3.6)oval(fx.x+sin(i*37)*32,y,3,'#ffce61')}}
 if(m===7){const y=393-10*sin(d*2);c.fillStyle='#743b17';c.fillRect(201,y,78,44);c.fillStyle='#ffbf31';c.fillRect(198,y+12,84,6);c.fillRect(213,y,5,44);c.fillRect(262,y,5,44);for(let j=0;j<24;j++)oval(240+sin(j)*33,y-((d*60+j*13)%132),3,'#ffec82')}
 const pull=Math.max(0,Math.min(1,(d-2.4)*.82)),hookY=-26+Math.min(1,d*1.6)*226-pull*(fx?.win?233:115),hookX=240+sin(d*6)*8;
 if(m===1&&d<4.2){c.strokeStyle='#f5f7eb';c.lineWidth=1.7;c.beginPath();c.moveTo(213,0);c.lineTo(hookX,hookY);c.arc(hookX-7,hookY,7,0,PI);c.stroke();oval(hookX-7,hookY+5,4,'#ff7766')}
 for(let i=0;i<s.tank.length;i++){
  const {k,id,hue}=s.tank[i],lo=[5,6,9,10,12,13,14,20,22].includes(k),n=k>=20?[145,111,163,216][k-20]:[15,16,17].includes(k)?114:k===2?62:85;
  if(k===20||k===22){
   const slot=s.tank.slice(0,i).filter(f=>f.k===20||f.k===22).length;
   fish(k,[96,384,240][slot%3],401-46*Math.floor(slot/3),n,true,style,hue);continue
  }
  const p=t*(.2+.014*(id%7))+id*4.8;
  let x=240+191*sin(p),y=(lo?397-(id%3)*19:(v.fest?136:86)+((i*113)%(v.fest?222:250)))+16*sin(t*1.12+id*3),r=cos(p)>0;
  if(k===23){x=240+126*sin(p*.68);y=103+42*sin(t*.37+id);r=cos(p*.68)>0}
  if(m===0&&!lo){const a=Math.min(1,d*1.6,(5-d)*.7);x+=(fx.x+sin(id*5)*71-x)*a;y+=(fx.y+cos(id*5)*48+(d-1)*48-y)*a;r=x<fx.x}
  if(m===3&&i<2){const a=Math.min(1,d,(5-d)*.7);x+=(198+84*i-x)*a;y+=(221-y)*a;r=!i}
  if(m===4)x+=Math.exp(-.85*d)*sin(p)*170*sin(d*6);
  if(m===1&&fx.id===id){
   const a=Math.max(0,Math.min(1,(d-.38)*1.7,(fx.win?4.4-d:3.3-d)*2));
   x+=(hookX-(k===23?80:25)+sin(d*24)*6-x)*a;y+=(hookY+8+sin(d*15)*3-y)*a;r=true;
   if(fx.win&&d>3.18)for(let h=0;h<21;h++)oval(240+sin(h)*92,8+((d-3)*85+h*7)%140,2.5,'#ffe371')
  }
  fish(k,x,y,n,r,style,hue)
 }
 for(let i=0;i<(extra?44:8);i++){
  const x=(i<8?(i*143)%475:80+sin(i*26)*13)+6*sin(t*2+i),y=480-((t*(25+(i%7)*5)+i*97)%495),r=1.5+i%5;
  oval(x,y,r,'#d4fffc80',true);oval(x-1,y-1,1.1,'#f2ffffac')
 }
 if(m===5||m===3){c.fillStyle='#ff9dbf';c.font='bold 22px sans-serif';for(let i=0;i<(m===3?3:19);i++)c.fillText('♥',230+sin(i*5+t)*(m===3?23:160),m===3?200-i*14-d*17:470-((i*123+d*111)%490))}
}
window.shoal.fish={draw,icon:sprite,ground,kinds,scenes,action:start,hit:(x,y,v)=>start(0,v,x,y)};
})();
