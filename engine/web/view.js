// 编译器在此处注入菜单入口和可信摘要。下载内容只包含 JSON 与二进制差异，不接收脚本。
/* VIEW_CATALOG */
const nativeViews=(()=>{
 const loaded=[],ids=Object.keys(viewCatalog.menu),short=ids.map(k=>({...viewCatalog.menu[k]}));
 let pending,common,problem='';
 const modeOf=n=>n>=1&&n<=8?n:0;
 // 通用 WASM 始终使用 loaded[0]。鱼缸有自己的目录、高清渲染器和缓存键。
 const detached=s=>s.game.mode===0&&viewCatalog.externalFish;
 const unavailable=s=>!detached(s)?'':s.game.bundle>=16||!s.bundles?.items?.length?'请先安装玩法':
   s.bundles.fishApi!==1||!s.bundles.fishReady?'请先更新鱼缸玩法包':'';
 // 热点用 HTTP，部分浏览器没有 SubtleCrypto。按 SHA-256 的 64 字节分组处理相同字节。
 function localDigest(bytes){
  const h=new Uint32Array([0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19]);
  const k=new Uint32Array([
   0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
   0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
   0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
   0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
   0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
   0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
   0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
   0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2]);
  const r=(v,b)=>(v>>>b)|(v<<(32-b)),w=new Uint32Array(64);
  const data=new Uint8Array((bytes.length+72)&~63),v=new DataView(data.buffer);
  data.set(bytes);data[bytes.length]=128;v.setUint32(data.length-4,bytes.length*8);
  for(let i=0;i<data.length;i+=64){
   for(let t=0;t<16;t++)w[t]=v.getUint32(i+4*t);
   for(let t=16;t<64;t++){
    const x=w[t-15],y=w[t-2];
    w[t]=w[t-16]+(r(x,7)^r(x,18)^(x>>>3))+w[t-7]+(r(y,17)^r(y,19)^(y>>>10))
   }
   let [a,b,c,d,e,f,g,z]=h;
   for(let t=0;t<64;t++){
    const u=z+(r(e,6)^r(e,11)^r(e,25))+((e&f)^(~e&g))+k[t]+w[t];
    const q=(r(a,2)^r(a,13)^r(a,22))+((a&b)^(a&c)^(b&c));
    z=g;g=f;f=e;e=(d+u)|0;d=c;c=b;b=a;a=(u+q)|0
   }
   h[0]+=a;h[1]+=b;h[2]+=c;h[3]+=d;h[4]+=e;h[5]+=f;h[6]+=g;h[7]+=z
  }
  return Array.from(h,x=>x.toString(16).padStart(8,'0')).join('')
 }
 const hex=bytes=>Array.from(bytes,x=>x.toString(16).padStart(2,'0')).join('');
 async function digest(bytes){
  const subtle=globalThis.crypto?.subtle;
  return subtle?hex(new Uint8Array(await subtle.digest('SHA-256',bytes))):localDigest(bytes)
 }
 async function verify(bytes,expected){
  if(await digest(bytes)!==expected)throw Error('预览版本不匹配')
 }
 async function decode(mode,bytes,{key,controller}){
  if(bytes.length<16||bytes.length>262144)throw Error('预览数据长度异常');
  const hash=await digest(bytes);
  let wasm=viewCatalog.wasm[mode];
  const update=hash!==viewCatalog.hash[mode];
  if(update){
   // 只有固件验证发行签名后，才会为同一槽位、同一目录版本返回两份摘要。
   if(!key.startsWith('/bundle?slot='))throw Error('未授权的预览');
   const proof=new Uint8Array(await get(key.replace('live=view','live=proof'),null,controller,6500));
   if(proof.length!==64||hex(proof.subarray(0,32))!==hash)throw Error('预览校验失败');
   wasm=hex(proof.subarray(32));
  }
  const header=new DataView(bytes.buffer,bytes.byteOffset),start=16+header.getUint32(8,true),size=header.getUint32(12,true);
  if(header.getUint32(0,true)!==0x31585756||header.getUint32(4,true)!==mode||start>=bytes.length||!size||size>262144)throw Error('预览数据异常');
  const entry={key,wasm,size,delta:bytes.subarray(start)};
  if(update){
   // 先校验新包与本机公共模块还原出的完整 WASM，再接纳菜单。摘要不能来自玩法 ZIP 自身。
   if(!common){
    const base=new Uint8Array(await get('/world.wasm',null,controller,9000));
    await verify(base,viewCatalog.wasm[0]);common=base
   }
   await verify(rebuild(common,entry),wasm)
  }
  entry.ui=JSON.parse(new TextDecoder().decode(bytes.subarray(16,start)),(k,v)=>{
   if(k==='__proto__'||k==='constructor'||k==='prototype')throw Error('预览字段不支持');
   return v
  });
  return entry
 }
 function rebuild(base,{size,delta}){
  const out=new Uint8Array(size),v=new DataView(delta.buffer,delta.byteOffset,delta.length);
  let written=0;
  for(let i=0;i<delta.length;){
   const code=v.getUint16(i,true),n=code&32767;i+=2;
   let src=delta,pos=i;
   if(code&32768){
    src=base;pos=v.getUint16(i,true)+v.getUint8(i+2)*65536;i+=3
   }else i+=n;
   if(!n||pos+n>src.length||written+n>size)throw Error('预览分段越界');
   out.set(src.subarray(pos,pos+n),written);written+=n
  }
  if(written!==size)throw Error('预览分段不完整');
  return out
 }
 async function instance(mode,base){
  const n=mode===9&&typeof scenePatch!=='undefined'?9:modeOf(mode);
  if(n===9&&!loaded[9]){
   const bytes=Uint8Array.from(atob(scenePatch.delta),c=>c.charCodeAt(0));
   loaded[9]={size:scenePatch.size,wasm:scenePatch.wasm,delta:bytes}
  }
  const entry=loaded[n]||(n?null:(loaded[0]={}));
  if(!entry)throw Error('等待玩法数据');
  if(!entry.module){
   const bytes=n?rebuild(base,entry):base;
   await verify(bytes,n?entry.wasm:viewCatalog.wasm[0]);
   if(!n||n===9)common=base;
   entry.module=await WebAssembly.compile(bytes)
  }
  return WebAssembly.instantiate(entry.module,{})
 }
 function url(s){
  const {mode,bundle}=s.game,rev=s.bundles?.revision;
  if(s.bundles?.viewApi===1&&Number.isInteger(bundle)&&bundle>=0&&bundle<16&&rev===(rev>>>0))
   return '/bundle?slot='+bundle+'&live=view&rev='+rev;
  return '/bundle?mode='+mode+'&live=view'
 }
 // 只锁定尚未到达的玩法控件。顶部菜单、资源管理、全局和设置可以继续使用。
 function select(s){
  const n=modeOf(s.game.mode),fish=detached(s),notice=unavailable(s);
  const key=fish&&!notice?aquariumUI.url(s):n?url(s):'';
  if(pending&&pending.key!==key){pending.controller.abort();pending=null}
  if(notice){aquariumUI.current=null;problem=notice;return false}
  if(fish?aquariumUI.current?.key===key:!n||loaded[n]?.key===key)return true;
  if(fish)aquariumUI.current=null;else loaded[n]=null;
  problem='';
  if(!pending){
   const controller=new AbortController(),job={key,controller};
   pending=job;
   get(key,null,controller,12000).then(a=>fish?aquariumUI.decode(a,key):decode(n,new Uint8Array(a),job)).then(data=>{
    if(pending!==job||!online||!S||S.game.mode!==n||unavailable(S)||(fish?aquariumUI.url(S):url(S))!==key)return;
    const item=viewCatalog.menu[ids[n]];
    for(const k of Object.keys(item))delete item[k];
    if(fish)aquariumUI.install(item,short[n],data);
    else{Object.assign(item,short[n],data.ui);loaded[n]=data}
    problem='';pending=null;
    paint(S);locks()
   }).catch(e=>{
    if(pending!==job)return;
    if(e===401){authFail();return}
    problem='玩法预览加载失败，请检查兼容资源或更新玩法。';
    $('shot').textContent=problem
   }).finally(()=>{if(pending===job)pending=null})
  }
  return false
 }
 function cancel(){pending?.controller.abort();pending=null;problem=''}
 const ready=n=>n===0&&viewCatalog.externalFish?!!aquariumUI.current:!modeOf(n)||!!loaded[n];
 const verifyViewer=bytes=>verify(bytes,aquariumUI.current?.viewer);
 return {select,cancel,instance,modeOf,unavailable,verifyViewer,ready,base:()=>common,
  version:n=>n===9?scenePatch.wasm:loaded[n]?.wasm,status:()=>problem||'正在加载玩法数据'}
})();

// 鱼缸控制数据只允许固定种类的图形和纯文字。网络路径、事件和元素名由控制台指定。
const aquariumUI={
 current:null,
 url:s=>'/bundle?slot='+s.game.bundle+'&live=fish&rev='+s.bundles.revision,
 query:()=>'?rev='+S.bundles.revision,
 icon(shape){
  const node=kind=>document.createElementNS('http://www.w3.org/2000/svg',kind);
  if(!Array.isArray(shape)||shape.length<2||shape.length>10||![24,32].includes(shape[0]))throw Error();
  const svg=node('svg'),side=shape[0];
  svg.setAttribute('viewBox','0 0 '+side+' '+side);svg.setAttribute('aria-hidden','true');
  for(const row of shape.slice(1)){
   if(!Array.isArray(row))throw Error();
   if(row.length===2&&typeof row[0]==='string'&&/^[MmLlHhVvAaCcSsQqTtZz0-9., +\-]{1,512}$/.test(row[0])&&[0,3].includes(row[1])){
    const p=node('path');p.setAttribute('d',row[0]);if(row[1])p.setAttribute('stroke-width',row[1]);svg.append(p)
   }else if(row.length===4&&row.every(k=>Number.isFinite(k)&&k>=0&&k<=side)){
    const p=node('circle');p.setAttribute('cx',row[0]);p.setAttribute('cy',row[1]);p.setAttribute('r',row[2]);
    if(row[3]){p.setAttribute('fill','currentColor');p.setAttribute('stroke','none')}svg.append(p)
   }else throw Error()
  }
  return svg
 },
 decode(bytes,key){
  if(!bytes.byteLength||bytes.byteLength>16384)throw Error();
  const {api,ui,viewer}=JSON.parse(new TextDecoder('utf-8',{fatal:true}).decode(bytes));
  if(api!==1||typeof viewer!=='string'||!/^[a-f0-9]{64}$/.test(viewer))throw Error();
  const text=v=>typeof v==='string'&&v.length<=160&&!/[\x00-\x1f]/.test(v);
  const groups={kinds:24,colors:10,names:10,looks:9,meets:6,spectra:5,inks:5,extras:4,captions:5,act:8,groups:7,activity:5};
  for(const [name,count] of Object.entries(groups)){
   if(!Array.isArray(ui[name])||ui[name].length!==count||!ui[name].every(text))throw Error()
  }
  if(![ui.hint,ui.extra,ui.catch,ui.automatic,ui.tip].every(text)||!ui.inks.every(v=>/^#[a-f0-9]{6}$/i.test(v))||
     !Array.isArray(ui.icons)||ui.icons.length!==9)throw Error();
  return {...ui,key,viewer,icons:ui.icons.map(this.icon)}
 },
 install(item,short,data){
  for(const [k,dest] of Object.entries({kinds,colors,names,looks,meets,spectra,inks,extras,captions})){
   dest.splice(0,dest.length,...data[k])
  }
  Object.assign(item,short,{act:data.act,extra:data.extra,hint:data.hint,list:kinds,look:looks,
   icons:data.icons,tip:data.tip,automatic:data.automatic});
  this.current=data;
  if(assets){assets.viewer=null;assets.plates.clear();assets.rawFish=null}
 }
};
