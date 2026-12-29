// 新玩法和节日发送 RGB565 像素差分。鱼缸继续使用 WASM 姿态插值。
async function boxFrame(s){
 const ref=s.baseId||0;
 const raw=await binary(s,'/screen?delta='+ref+'&p=2',5500);
 s.baseId=0;
 if(raw.byteLength<8||raw.byteLength%2)throw Error('画面长度错误');
 const packet=new Uint16Array(raw.buffer,raw.byteOffset,raw.byteLength/2);
 const id=(packet[0]|packet[1]<<16)>>>0,base=(packet[2]|packet[3]<<16)>>>0;
 if(!base){
  if(packet.length!==57604)throw Error('首帧不完整');
  s.rgb=packet.slice(4)
 }else{
  if(base!==ref||!s.rgb)throw Error('等待同步画面');
  if(packet[4]>=65532){
   const grouped=packet[4]<65534;
   const colors=s.colors||(s.colors=new Uint16Array(256));colors.fill(0);
   const end=raw.length-(packet[4]&1);
   if(end<=10)throw Error('压缩帧不完整');
   for(let i=10,p=0;i<end;){
    const token=raw[i++],count=(token&15)+1;
    let skip=token>>4;
    if(skip===15){
     if(grouped&&i>=end)throw Error('跳距缺失');
     skip=grouped?raw[i++]:0;
     if(!skip){
      if(i+2>end)throw Error('跳距缺失');
      skip=raw[i++]|(raw[i++]<<8)
     }else if(skip<15){
      if(i>=end)throw Error('跳距缺失');
      skip=(skip<<8)|raw[i++]
     }
    }
    p+=skip;
    const repeated=grouped&&count===16;
    if(repeated&&i>=end)throw Error('重复长度缺失');
    const span=repeated?raw[i++]+3:count,n=repeated?1:count;
    if(p+span>57600||i+n>end)throw Error('压缩帧超出范围');
    for(let j=0;j<n;j++){
     const slot=raw[i++];
     if(slot===255){
      if(i+2>end)throw Error('颜色缺失');
      const c=raw[i++]|(raw[i++]<<8),idx=(c*40503>>>8)&255;
      colors[idx===255?0:idx]=c;s.rgb[p++]=c
     }else{
      if(slot===undefined||i>end)throw Error('像素缺失');
      s.rgb[p++]=colors[slot]
     }
    }
    if(repeated){
     const stop=p+span-1;
     s.rgb.fill(s.rgb[p-1],p,stop);p=stop
    }
   }
  }else for(let i=4,p=0;i<packet.length;){
   p+=packet[i++];const len=packet[i++];
   if(!len||p+len>57600||i+len>packet.length)throw Error('差分超出范围');
   s.rgb.set(packet.subarray(i,i+len),p);p+=len;i+=len
  }
 }
 s.baseId=id;return s.rgb
}
