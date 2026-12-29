// 网页试玩沿用实机的 C++ 动态图元，背景和所有逻辑都在本地运行。
(()=>{
 const art=window.worldArt.map(src=>{const a=new Image();a.src=src;return a});
 function background(c,m,i){
  const tile=m.tiles?.[i];
  if(tile!=null&&art[tile].naturalWidth){c.drawImage(art[tile],0,0,480,480);return}
  c.fillStyle=plainColors[i-m.bg.length+3]||'#092334';c.fillRect(0,0,480,480)
 }
 function begin(v,op,x=120,y=90,target=-1){
  Object.assign(v.state,{op,x,y,target,start:v.t,next:v.t+7+Math.random()*6})
 }
 for(const id of ['pets','grass','market','city','faith']){
  const m=modes[id],mode=Object.keys(modes).indexOf(id);
  function action(op,v,x,y,target=-1){
   if(id==='city'){
    const pair=op&~1;
    if(!v.items.some(k=>(k&~1)===pair))v.items.push(pair);
    if(v.bg!==(op>>1)){v.bg=op>>1;resetTour();caption();if(tab==='layout')layout()}
   }
   if(id==='pets'&&op===1)v.state.pats=(v.state.pats||0)+(target<0?v.items.length:1);
   begin(v,op,x,y,target);return m.act[op]||'来这里'
  }
  function hit(x,y,v){
   const target=id==='pets'?shoal.worlds.hitPet(x/2,y/2):-1;
   const op=id==='pets'?(target>=0?1:8):
    id==='city'?(v.bg<4?v.bg*2:0)+(x>=240):Math.min(3,Math.max(0,Math.floor(x/120)))+(y>=240?4:0);
   return action(op,v,x/2,y/2,target)
  }
  function draw(c,v){
   const s=v.state,t=v.t;
   if(v.auto&&t>=(s.next??5)){
    const pair=v.bg<4?v.bg*2:0;
    if(id==='city'&&!v.items.some(k=>(k&~1)===pair))s.next=t+5;
    else begin(v,id==='city'?pair+(s.op===pair?1:0):id==='pets'?2+Math.floor(Math.random()*5):Math.floor(Math.random()*7))
   }
   background(c,m,v.bg);
   shoal.worlds.draw(c,mode,v.bg,v.style,v.extra,v.items.reduce((b,i)=>b|(1<<i),0),t,s.op,t-(s.start??-90),s.x,s.y,s.target)
  }
  function icon(c,i){
   if(id==='pets')return shoal.worlds.companion(c,i,40,40,77,77,0,false,0,0);
   c.font='46px sans-serif';c.textAlign='center';c.fillText(m.symbols[i],40,57)
  }
  shoal[id]={hit,action,draw,icon}
 }
})();
