// 网页试玩沿用实机的 C++ 动态图元，背景和所有逻辑都在本地运行。
(()=>{
 const art=window.worldArt.map(src=>{const a=new Image();a.src=src;return a});
 function background(c,m,i){
  const tile=m.tiles?.[i];
  if(tile!=null&&art[tile].naturalWidth){c.drawImage(art[tile],0,0,480,480);return}
  c.fillStyle=plainColors[i-m.bg.length+3]||'#092334';c.fillRect(0,0,480,480)
 }
 function begin(v,op,x=120,y=90){
  Object.assign(v.state,{op,x,y,start:v.t,next:v.t+7+Math.random()*6})
 }
 function place(c,k,x,y,size,style,angle,t){
  if(k>=14)return shoal.worlds.companion(c,k,x,y,size,size,style,false,angle*57.3,t);
  c.save();c.translate(x,y);c.rotate(angle);c.scale(size/80,size/80);c.translate(-40,-40);
  if(style===2)c.globalAlpha=.86;
  (k<6?shoal.cats:shoal.dogs).icon(c,k<6?k:k-6);c.restore()
 }
 function companions(c,v){
  const {bg,items,t,style,state:s}=v,n=items.length;
  if(bg<3)shoal.cats.backdrop(c,bg,t);
  else if(bg<6)shoal.dogs.backdrop(c,bg-3,t);
  else background(c,modes.pets,bg);
  const a=t-s.start,op=a<5?s.op:-1,q=op<0?0:Math.min(1,a*2,5-a),phase=Math.sin(a*4)||0;
  const cols=Math.min(5,Math.ceil(Math.sqrt(n*1.5))),rows=Math.ceil(n/cols),size=Math.min(148,434/cols,292/rows);
  const tx=op===8?2*s.x:240+Math.sin(t*2)*126,ty=op===8?2*s.y:215+Math.cos(t*4)*39;
  s.pos=[];
  for(let j=0;j<n;j++){
   const k=items[j],row=Math.floor(j/cols),col=j%cols,r=Math.min(cols,n-row*cols);
   let x=240+(col-(r-1)/2)*size+Math.cos(t*.65+j)*18,y=402-(rows-1-row)*size+Math.sin(t+j)*6;
   if(op===0||op===8||op===2||op===3||op===6){x+=(tx-x)*q*.53;y+=(ty-y)*q*.48}
   if(op===7)y+=(350-(rows-1-row)*size-y)*q;
   if(op===1||op===3||op===2)y-=q*28*Math.abs(phase);
   s.pos.push([x,y]);
   c.fillStyle='rgba(10,23,31,.24)';c.beginPath();c.ellipse(x,y+.34*size,size*.38,size*.08,0,0,2*Math.PI);c.fill();
   place(c,k,x,y,size,style,op===5?Math.min(1,a/1.45)*Math.PI*2:op===4?q*1.4:.045*Math.sin(t*2+j),t)
  }
  c.textAlign='center';c.font='37px sans-serif';
  if(op>=0&&op<8)c.fillText(['🥣','💕','🪶','🥎','💤','⭐','🔴','📸'][op],tx,ty);
  if(v.extra)c.fillText(bg<3?'🎐':'🦋',390+22*Math.sin(t),75+12*Math.sin(t*2))
 }
 for(const id of ['pets','grass','market','city','faith']){
  const m=modes[id],mode=Object.keys(modes).indexOf(id);
  function action(op,v,x,y){
   if(id==='city'){
    const pair=op&~1;
    if(!v.items.some(k=>(k&~1)===pair))v.items.push(pair);
    if(v.bg!==(op>>1)){v.bg=op>>1;resetTour();caption();if(tab==='layout')layout()}
   }
   if(id==='pets'&&op===1)v.state.pats=(v.state.pats||0)+1;
   begin(v,op,x,y);return m.act[op]||'来这里'
  }
  function hit(x,y,v){
   const op=id==='pets'?(v.state.pos?.some(([a,b])=>Math.hypot(a-x,b-y)<57)?1:8):
    id==='city'?(v.bg<4?v.bg*2:0)+(x>=240):Math.min(3,Math.max(0,Math.floor(x/120)))+(y>=240?4:0);
   return action(op,v,x/2,y/2)
  }
  function draw(c,v){
   const s=v.state,t=v.t;
   if(v.auto&&t>=(s.next??5)){
    const pair=v.bg<4?v.bg*2:0;
    if(id==='city'&&!v.items.some(k=>(k&~1)===pair))s.next=t+5;
    else begin(v,id==='city'?pair+(s.op===pair?1:0):id==='pets'?2+Math.floor(Math.random()*5):Math.floor(Math.random()*7))
   }
   if(id==='pets')return companions(c,v);
   background(c,m,v.bg);
   shoal.worlds.draw(c,mode,v.bg,v.style,v.extra,v.items.reduce((b,i)=>b|(1<<i),0),t,s.op,t-(s.start??-90),s.x,s.y)
  }
  function icon(c,i){
   if(id==='pets')return place(c,i,40,40,77,0,0,0);
   c.font='46px sans-serif';c.textAlign='center';c.fillText(m.symbols[i],40,57)
  }
  shoal[id]={hit,action,draw,icon}
 }
})();
