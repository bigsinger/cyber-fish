// 只在保存日历时运行。按出现频率保存 16 像素字形，用户自定义节日无需内置完整字库。
window.calendarInk=payload=>{
 const counts=new Map();
 const add=text=>{for(const ch of text)counts.set(ch,(counts.get(ch)||0)+1)};
 for(const row of payload.events)add(row[1]);
 for(const y of payload.years)for(const row of y.days)add(row[2]);
 const left=24192-new TextEncoder().encode(JSON.stringify({...payload,ink:''})).length;
 const count=Math.min(440,Math.floor(left/48));
 if(!counts.size||count<=0)return payload;
 try{
  const canvas=document.createElement('canvas');canvas.width=canvas.height=16;
  const ctx=canvas.getContext('2d',{willReadFrequently:true});
  ctx.fillStyle='#fff';ctx.font='bold 14px system-ui, sans-serif';ctx.textAlign='center';ctx.textBaseline='middle';
  let ink='';
  for(const [ch] of [...counts].sort((a,b)=>b[1]-a[1]).slice(0,count)){
   const n=ch.codePointAt(0);
   ctx.clearRect(0,0,16,16);ctx.fillText(ch,8,8,16);
   const bits=ctx.getImageData(0,0,16,16).data;
   ink+=String.fromCharCode(n&255,n>>8&255,n>>16&255,0);
   for(let p=0;p<256;p+=8){
    let byte=0;
    for(let i=0;i<8;i++)if(bits[4*(p+i)+3]>78)byte|=128>>i;
    ink+=String.fromCharCode(byte)
   }
  }
  return {...payload,ink:btoa(ink)}
 }catch(e){return payload}
};
