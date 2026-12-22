// 新玩法和节日发送 RGB565 像素差分。鱼缸继续使用 WASM 姿态插值。
async function boxFrame(s){
 const ref=s.baseId||0;
 const raw=await binary(s,'/screen?delta='+ref,5500);
 s.baseId=0;
 if(raw.byteLength<8||raw.byteLength%2)throw Error('画面长度错误');
 const packet=new Uint16Array(raw.buffer,raw.byteOffset,raw.byteLength/2);
 const id=(packet[0]|packet[1]<<16)>>>0,base=(packet[2]|packet[3]<<16)>>>0;
 if(!base){
  if(packet.length!==57604)throw Error('首帧不完整');
  s.rgb=packet.slice(4)
 }else{
  if(base!==ref||!s.rgb)throw Error('等待同步画面');
  for(let i=4,p=0;i<packet.length;){
   p+=packet[i++];const len=packet[i++];
   if(!len||p+len>57600||i+len>packet.length)throw Error('差分超出范围');
   s.rgb.set(packet.subarray(i,i+len),p);p+=len;i+=len
  }
 }
 s.baseId=id;return s.rgb
}
