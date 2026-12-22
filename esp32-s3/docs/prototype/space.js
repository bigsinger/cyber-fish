// 星海的夜空与地平线缓存为一张底图，移动对象复用行星纹理。
(()=>{
const {sin,cos,PI}=Math,tau=PI*2;
const disc=(c,x,y,r,f)=>{c.beginPath();c.arc(x,y,r,0,tau);c.fillStyle=f;c.fill()};
const canvas=n=>Object.assign(document.createElement('canvas'),{width:n,height:n});
function noise(seed){return ()=>((seed=Math.imul(seed,1664525)+1013904223>>>0)/4294967296)}
const stars=Array.from({length:165},(_,i)=>[i*277%481,Math.floor((sin(i*137)+1)*173),.35+i%8*.14]);
const paints=['#66c1f0','#f4b671','#fc7163','#6df4dd','#af91ff','#e9efed'];
const worlds=paints.map((t,i)=>{
 const a=canvas(240),c=a.getContext('2d'),r=noise(786+i);
 c.translate(120,120);c.rotate([.14,-.32,.31,-.22,.45,.08][i]);
 function ring(start){c.lineWidth=12;c.strokeStyle='#ffd898';c.beginPath();c.ellipse(0,0,113,20,0,start,start+PI);c.stroke();c.strokeStyle='#c69b72';c.lineWidth=3;c.beginPath();c.ellipse(0,0,103,17,0,start,start+PI);c.stroke()}
 if(i===1)ring(PI);
 c.save();disc(c,0,0,74,t);c.clip();
 for(let j=0;j<140;j++){let y=r()*148-74;c.fillStyle=j%3?'#fff2db35':'#280d4333';
  if([1,3,4].includes(i)){c.beginPath();c.ellipse(0,y,104,r()*6,0,0,tau);c.fill()}else{c.beginPath();c.ellipse(r()*150-75,y,r()*22,r()*13,0,0,tau);c.fill()}
 }
 const g=c.createRadialGradient(-45,-52,2,-32,-28,120);['#fffff5c4','#ffffff00','#2413454d','#171539e7','#0b1b39ea'].forEach((k,i)=>g.addColorStop(i/4,k));disc(c,0,0,76,g);
 c.restore();if(i===1)ring(0);return a
});
let base,key,burst,last=0;
function backdrop(c,bg,st){
 let r=noise(5921+bg);
 const g=c.createLinearGradient(0,0,0,445);
 [['#050722','#1a235f','#b06da3','#ffb580'],['#021827','#0a3464','#277c92','#94ffdd'],['#220d3b','#5d286b','#d5497b','#ffae66']][bg].forEach((f,i)=>g.addColorStop([0,.42,.8,1][i],f));
 c.fillStyle=g;c.fillRect(0,0,480,480);c.globalCompositeOperation='lighter';
 for(let j=0;j<370;j++){
  let x=r()*475,y=277-x*.45+(r()+r()+r()-1.5)*80,rad=r()*32+6;
  const g=c.createRadialGradient(x,y,0,x,y,rad);g.addColorStop(0,j%2?'#2b8fff23':'#df72ff10');g.addColorStop(1,'#6625ae00');disc(c,x,y,rad,g)
 }
 for(let j=0;j<880;j++)disc(c,r()*480,r()*402,.24+r()*.64,'#ffdfff68');
 c.globalCompositeOperation='source-over';
 for(let k=0;k<4;k++){
  c.fillStyle=['#573e78','#373560','#171f44','#0a1630'][k];c.beginPath();c.moveTo(0,480);
  for(let i=0;i<=480;i+=3){let y=370+27*k+sin(i*.012+k)*25+sin(i*.042+5*k)*8+r()*5;c.lineTo(i,y);
   if(k===3&&i%9===0){let h=r()*52+12;for(let a=0;a<3;a++){c.lineTo(i-3-a*1.8,y-h*(.5-a*.24));c.lineTo(i,y-h*(1-a*.26));c.lineTo(i+3+a*1.8,y-h*(.5-a*.24))}}
  }
  c.lineTo(480,480);c.fill()
 }
}
function action(i,v,x=240,y=200){
 last=v.t;burst={i,x,y,t:v.t};
 if(i===7){v.state.found=(v.state.found||0)+1;return '已收集星尘 × '+v.state.found}
}
function draw(c,v){
 const {bg,style:st,t,items}=v;
 const tag=bg+':'+st;
 if(!base||tag!==key){key=tag;base=canvas(480);backdrop(base.getContext('2d'),bg,st)}
 c.drawImage(base,0,0);
 if(v.auto&&t-last>10)action(Math.floor(Math.random()*7),v);
 const d=t-(burst?.t??-50),act=d<6?burst.i:-1;
 c.save();c.globalCompositeOperation='lighter';
 if(bg===1||act===2){
  for(let i=0;i<480;i+=3){let h=208+sin(i*.017+t*.8)*24+sin(i*.04+t)*16;let g=c.createLinearGradient(0,h-130,0,h);g.addColorStop(0,'#00f9ec00');g.addColorStop(1,'rgba(32,255,177,'+(.19+.15*cos(t+i*.026))+')');c.fillStyle=g;c.fillRect(i,h-130,3,135)}
 }
 for(const [x,y,r] of stars){
  const a=sin(t*2+x)*.4+.57;c.globalAlpha=a;disc(c,x,y,r,'#dfe6ff');
  if(r>1.25){c.fillStyle='#ffeebf88';c.fillRect(x-4,y-.5,8,1);c.fillRect(x-.5,y-5,1,10)}
  if(act===3){const k=Math.max(0,sin(d*.58))*1.5;c.strokeStyle='#8eceff8c';c.beginPath();c.moveTo(x,y);c.lineTo(x+(x-240)*k,y+(y-180)*k);c.stroke()}
 }
 c.globalAlpha=1;
 if(act===0||act===1||act===6||act===7||act===-1&&v.auto&&t%8<1.8){
  for(let j=0;j<(act===1?26:act===6?6:1);j++){
   let h=act===0?d:(act>=0?d:t%8)-j*.17;
   if(h<0||h>1.8)continue;
   let x=(act===0?burst.x:110+(j*197)%340)+(h-.92)*-340,y=(act===0?burst.y:72+j*29%234)+(h-.92)*231;
   let g=c.createLinearGradient(x,y,x+110,y-75);g.addColorStop(0,'#ffdf89');g.addColorStop(1,'#ffaa7300');c.strokeStyle=g;c.lineWidth=2;c.beginPath();c.moveTo(x,y);c.lineTo(x+110,y-75);c.stroke();disc(c,x,y,2.5,'white')
  }
 }
 c.restore();
 const pts=v.fest?[[102,243,133],[273,213,216],[393,315,104],[99,150,72],[209,316,82],[228,102,48]]:[[111,223,140],[308,142,238],[392,295,104],[65,74,72],[214,284,88],[244,50,51]],loc=items.map(k=>{let [x,y,n]=pts[k];return [x+14*sin(t*.24+k),y+10*cos(t*.35+k*7),n,k]});
 if(v.extra||act===4){
  c.save();c.strokeStyle='#b9eafa99';c.lineWidth=1.2;c.setLineDash([4,5]);c.beginPath();loc.forEach(([x,y])=>c.lineTo(x,y));c.stroke();c.restore()
 }
 for(const [x,y,n,k] of loc){
  c.save();c.translate(x,y);c.rotate(sin(t*.1+k)*.13);
  if(st===1){c.strokeStyle=paints[k];c.lineWidth=1.4;for(let j=0;j<4;j++){c.beginPath();c.ellipse(0,0,n*.3,n*(.3-.07*j),j===3?PI/2:0,0,tau);c.stroke()}if(k===1){c.beginPath();c.ellipse(0,0,n*.46,n*.09,-.4,0,tau);c.stroke()}}
  else{c.rotate(.04*sin(t));if(st===2)c.filter='grayscale(.9) sepia(.65)';c.drawImage(worlds[k],-n/2,-n/2,n,n)}
  c.restore()
 }
 if(act===5){c.save();c.translate(580-d*122,248+38*sin(d*1.8));c.rotate(-.3);c.fillStyle='#91bdf0';c.fillRect(-40,-7,80,14);c.fillStyle='#15295b';for(let i=0;i<8;i++)c.fillRect(-39+10*i,-6,8,12);c.fillStyle='#eee';c.fillRect(-9,-13,18,26);c.restore()}
 if(act===6||act===7){for(let j=0;j<64;j++)disc(c,240+sin(j*47)*d*48,217+cos(j*47)*d*48,1.6,'#ffdfa7')}
}
window.shoal.space={draw,action,icon:(c,i)=>c.drawImage(worlds[i],0,0,80,80),hit:(x,y,v)=>action(0,v,x,y)}
})();
