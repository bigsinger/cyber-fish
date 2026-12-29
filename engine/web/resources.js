// S3 资源目录只管素材。每个主题分别保存常驻 / 播放列表和互动触发的选择。
const resourceUI=(()=>{
 const {groups,custom:isCustom,kind}=window.sceneAccents;
 const audio={groups:['节日庆典','自然与动物','星空','佛教禅音','代码合成','自定义音频'],group:[0,0,1,1,1,1,2,0,0,3,4]};
 const gallery=[],uses=[],images=new Map();
 let art,propKey,refKey,refs=[],uploading=false;
 function el(tag,cls='',text){
  const e=document.createElement(tag);
  if(cls)e.className=cls;
  if(text!==undefined)e.textContent=text;
  return e
 }
 function button(title,fn,cls){
  const b=el('button',cls,title);b.type='button';b.onclick=fn;return b
 }
 function nameAt(k){return isCustom(k)?S.bundles?.decor?.[k-30]||'':art.props[k]}
 // 位掩码已超过 32 位。先按位权除，再检查低位，避免 32 号误隐藏 0 号。
 function hidden(k){return !isCustom(k)&&!!(Math.floor((S.bundles?.hidden||0)/2**k)&1)}
 // 各列表分别记住折叠位置，即使素材更新后重建列表也不打断阅读。
 const expanded=new Map();
 function category(root,title){
  const key=root.id+'|'+title,group=el('details','assetGroup'),head=el('summary');
  const items=el('div','assetItems');
  head.append(el('span','',title),el('small'));
  group.open=expanded.get(key)??!root.childElementCount;
  group.ontoggle=()=>{if(group.isConnected)expanded.set(key,group.open)};
  group.append(head,items);root.append(group);
  return items
 }
 function totals(root){
  if(!root)return;
  for(const group of root.children){
   const items=group.lastElementChild,count=group.firstElementChild.lastElementChild;
   const n=items.querySelector('.sceneAuditions')?.childElementCount??items.childElementCount;
   const selected=items.querySelectorAll('input:checked').length;
   const text=selected?'已选 '+selected+' / '+n:n+' 项';
   if(count.textContent!==text)count.textContent=text
  }
 }
 function noteHeading(root,i){
  const title=i===0?'通用':i===6?'玩法':i===15?'专题':i===16?'自定义':'';
  return title?category(root,title):root.lastElementChild.lastElementChild
 }
 function notes(lib){
  const list=$('noteInventory');list.replaceChildren();
  let total=0;
  lib.names.forEach((name,f)=>{
   const sub=noteHeading(list,f);
   const n=lib.lists[f].length;
   const row=button('',()=>openGroup(f),'inventoryItem');
   row.append(el('span','',name),el('small','',n+' 条'),el('span','editLabel','编辑'));
   row.setAttribute('aria-label','管理「'+name+'」共 '+n+' 条');
   sub.append(row);total+=n
  });
  totals(list);
  $('noteTotal').textContent=lib.names.length+' 类 · '+total+' 条'
 }
 // 各分组内两个列表独立。换页签、刷新状态或换玩法时保留当前展开区域。
 function useSection(id,kind,label){
  const parent=$(id+'Content');
  if(!parent)return;
  const nav=el('div','useNav'),body=el('div','playlist'),trigger=el('div','triggerChoices');
  trigger.id='refGroup'+kind;body.id='playlist'+kind;
  const hint=el('small','refHint'),count=el('small'),list=el('div','refList');
  list.id='refList'+kind;
  const select=on=>{
   trigger.hidden=!on;body.hidden=on;
   choose(main,!on);choose(ref,on);
  };
  const main=button(label,()=>select(false)),ref=button('互动触发',()=>select(true));
  ref.append(count);nav.append(main,ref);
  main.setAttribute('aria-controls',body.id);ref.setAttribute('aria-controls',trigger.id);
  nav.setAttribute('role','group');nav.setAttribute('aria-label',$(id).querySelector('.panelFold').textContent+'使用方式');
  while(parent.firstChild)body.append(parent.firstChild);
  trigger.append(hint,list);parent.append(nav,body,trigger);
  uses[kind]={nav,select,list,trigger,hint,count};
  select(false)
 }
 // 同一套点缀分类和缩略图。资源页仅提供导入、移除和恢复，互动页直接摆放选中的点缀。
 function galleryFor(root,grid,id){
  const use=root.id==='friendsContent',festival=0,fireworks=5;
  const nav=el('div','accentTabs');
  nav.id=id;nav.setAttribute('aria-label','点缀分类');nav.setAttribute('role','group');
  grid.classList.add('accentGrid');root.append(nav,grid);
  const panel={active:0,nav,grid,show};
  function show(active=panel.active){
   panel.active=active;
   let count=0;
   const tabs=[...nav.children],used=new Set();
   for(const card of grid.children){
    const k=+card.dataset.accent,category=kind(k);
    card.hidden=category!==active||hidden(k);
    if(!card.hidden)count++;
    if(card.classList.contains('sel'))used.add(category)
   }
   tabs.forEach((b,i)=>{
    if(b.getAttribute('aria-pressed')!==String(i===active))choose(b,i===active);
    b.classList.toggle('hasProp',used.has(i));
    b.hidden=i===7&&!S?.bundles?.decor
   });
   grid.hidden=!count;
   panel.empty.hidden=!!count||active===fireworks;
   panel.empty.textContent=active===7?'暂无自定义点缀。请在「资源」中导入图片。':'该分类下暂无可用点缀。可在「资源」中恢复已移除的点缀。';
   $(use?'festBox':'festCatalog').hidden=active!==festival;
   $(use?'fxBox':'fxCatalog').hidden=active!==fireworks;
   if(use)$('clearProps').hidden=active===fireworks;
   else if(active===7)panel.empty.textContent='可导入两张图片，支持透明背景。'
  }
  panel.empty=el('small','emptyList');root.append(panel.empty);
  [...groups,'我的'].forEach((name,i)=>nav.append(button(name,()=>show(i))));
  return panel
 }
 function bind(){
  const panel=$('friendsContent'),local=el('div','refList');
  local.id='localProp';local.hidden=true;
  $('props').nextElementSibling.remove();
  gallery.push(galleryFor(panel,$('props'),'propKinds'));
  panel.append($('festBox'),$('fxBox'),local);
  const inventory=$('propInventory'),grid=el('div','grid');grid.id='propStock';
  const tools=el('div','row libraryTools'),file=el('input'),upload=button('＋ 导入图片',()=>file.click());
  file.type='file';file.hidden=true;file.accept='image/png,image/jpeg,image/webp';file.id='propFile';file.onchange=importProp;
  upload.id='propUpload';
  const capacity=el('small');capacity.id='propFree';tools.append(capacity,upload,file);
  const notice=el('small','libraryNotice');notice.id='propStatus';notice.setAttribute('role','status');
  inventory.append(tools,notice);gallery.push(galleryFor(inventory,grid,'stockKinds'));
  for(const [source,title,id] of [['fests','节日背景','festCatalog'],['fxList','烟花效果','fxCatalog']]){
   const group=el('div'),tiles=el('div','libraryTiles');
   group.id=id;group.append(el('h3','librarySub',title+' · 预置'),tiles);
   for(const b of $(source).children){
    if(source==='fests'&&b===$(source).firstChild)continue;
    const item=el('div');item.append(b.firstElementChild.cloneNode(true),b.textContent);tiles.append(item)
   }
   inventory.append(group)
  }
  const reset=el('details');reset.id='propRestore';reset.hidden=true;
  reset.append(el('summary','','恢复已移除的点缀'),el('div'));inventory.append(reset);
  useSection('notes',0,'定时与轮播');useSection('soundBox',1,'定时与轮播')
 }
 function thumb(k){
  const i=el('i','accentArt imported');
  i.dataset.picture=k;
  if(images.has(k))i.style.backgroundImage=images.get(k);
  return i
 }
 async function readImages(key){
  images.clear();
  for(const k of [30,31]){
   if(!nameAt(k))continue;
   try{
    const data=await get('/bundle?slot='+k,undefined,new AbortController(),10000);
    if(key!==propKey||!online)return;
    if(data.byteLength!==8192)throw Error();
    const pixels=new Uint16Array(data),image=convert(pixels,64,{});
    for(let i=0;i<4096;i++)if(pixels[i]===0xf81f)image.data[4*i+3]=0;
    const c=el('canvas');c.width=c.height=64;c.getContext('2d').putImageData(image,0,0);
    const url='url('+c.toDataURL()+')';
    images.set(k,url);all('[data-picture="'+k+'"]').forEach(node=>node.style.backgroundImage=url)
   }catch{if(key===propKey)$('propStatus').textContent='缩略图读取失败，请刷新页面。'}
  }
 }
 // 图片只在本机解码。保留长宽比，透明色用板端约定的 RGB565 保留值。
 async function importProp(event){
  const f=event.target.files[0];event.target.value='';
  if(!f||!online||busy||uploading)return;
  const status=$('propStatus'),rev=S.bundles.revision;
  const img=new Image();
  uploading=true;locks();
  try{
   if(!/\.(png|jpe?g|webp)$/i.test(f.name)||f.size>8*1048576)throw Error('请选择不超过 8 MiB 的 PNG、JPEG 或 WebP 图片。');
   // 使用 data:，不必为导入本机图片放宽盒子的内容安全策略。
   await new Promise((ok,fail)=>{
    const reader=new FileReader();
    reader.onerror=img.onerror=fail;img.onload=ok;
    reader.onload=()=>{img.src=reader.result};
    reader.readAsDataURL(f)
   });
   const scale=64/Math.max(img.naturalWidth,img.naturalHeight),w=img.naturalWidth*scale,h=img.naturalHeight*scale;
   const c=el('canvas');c.width=c.height=64;
   const context=c.getContext('2d');
   context.drawImage(img,(64-w)/2,(64-h)/2,w,h);
   const data=context.getImageData(0,0,64,64).data,bytes=new Uint8Array(8+46+8192),view=new DataView(bytes.buffer);
   const enc=new TextEncoder();
   let name='',visible=false;
   for(const char of f.name.replace(/\.[^.]+$/,'').replace(/[\x00-\x1f\x7f-\x9f]/g,'').trim()){
    if(enc.encode(name+char).length>45)break;
    name+=char
   }
   view.setUint32(0,256,true);view.setUint32(4,rev,true);bytes.set(enc.encode(name.trim()||'我的点缀'),8);
   for(let j=0;j<data.length;j+=4){
    const rgb=(data[j]>>3)<<11|(data[j+1]>>2)<<5|data[j+2]>>3;
    if(data[j+3]>=128)visible=true;
    view.setUint16(54+j/2,data[j+3]<128?0xf81f:rgb===0xf81f?0xf81e:rgb,true)
   }
   if(!visible)throw Error('图片完全透明，请换一张图片。');
   if(busy||!online||rev!==S.bundles.revision)throw Error('设备忙或目录已更新，请重试。');
   status.textContent='正在保存点缀…';
   if(!await refresh(bytes,'bundle'))throw Error('未写入点缀，请核对可用位置和连接。');
   gallery[1].show(7);status.textContent='已保存。在「互动 → 场景点缀 → 我的」选用。'
  }catch(e){status.textContent=e instanceof Error&&e.name==='Error'?e.message:'图片解码失败，请尝试 PNG 或 JPEG。'}
  finally{uploading=false;locks()}
 }
 async function modify(k,restore){
  const name=nameAt(k),custom=isCustom(k);
  if(!restore&&!confirm((custom?'永久删除':'移除')+'「'+name+'」？所有玩法将取消对它的引用。'+(custom?'':'可在下方恢复预置点缀。')))return;
  const rev=S.bundles.revision;
  const ok=await command('bundle',restore?5:custom?3:4,k,rev);
  $('propStatus').textContent=ok?'已'+(restore?'恢复':custom?'删除':'移除')+'「'+name+'」。':'目录可能已更新，请刷新后重试。'
 }
 function props(){
  const c=S.bundles,recycle=$('propRestore').lastElementChild;
  const key=JSON.stringify([c?.decor,c?.hidden,c?.revision]);
  if(propKey!==key){
   propKey=key;
   const writable=!!c?.decor;
   $('propUpload').parentNode.hidden=!writable;
   $('propFree').textContent='自定义 '+(c?.decor?.filter(Boolean).length||0)+' / 2 · 自动缩放至 64 × 64';
   recycle.replaceChildren();$('props').replaceChildren();$('propStock').replaceChildren();
   let count=0;
   for(let k=0;k<art.props.length;k++){
    const name=nameAt(k);
    if(!name)continue;
    const item=el('div','accentCard');
    item.dataset.accent=k;item.append(art.propIcon(k),el('span','',name));
    if(writable&&!hidden(k)){
     const remove=button(isCustom(k)?'删除':'移除',()=>modify(k,false),'remove');
     remove.setAttribute('aria-label',remove.textContent+name);item.append(remove)
    }
    $('propStock').append(item);
    const b=button(name,()=>art.place(k),'scene');
    b.dataset.accent=k;b.prepend(art.propIcon(k));$('props').append(b);
    if(hidden(k))recycle.append(button('恢复 · '+name,()=>modify(k,true)));
    else count++
   }
   $('propTotal').textContent=count+' 种';
   $('propRestore').hidden=!recycle.childElementCount;
   gallery[1].show();
   if(writable)readImages(key)
  }
  for(const b of $('props').children){
   const selected=S.game.props.some(p=>p[0]===+b.dataset.accent);
   if(b.getAttribute('aria-pressed')!==String(selected))choose(b,selected)
  }
  $('clearProps').textContent='清空 '+S.game.props.length+'/9';
  gallery[0].show()
 }
 function refRow(parent,type,i,name,extra){
  const row=el('label'),check=el('input'),text=el('span','',name);
  check.type='checkbox';check.value=i;check.dataset.type=type;
  check.setAttribute('aria-label',(type===4?'摆放':'互动时使用')+name);
  check.onchange=async()=>{
   const g=S.game;
   if(!online||busy||!g?.refs||!row.isConnected)return updateRefs();
   const next=(g.refs[type]^(1<<i))>>>0;
   if(!await command('refs',g.bundle??g.mode,type,next))updateRefs()
  };
  if(extra)text.append(el('small','',extra));
  row.append(check,text);parent.append(row);refs.push({type,i,row,check})
 }
 function drawRefs(lib,sound,g){
  const {list:notes}=uses[0],local=$('localProp');
  refs=[];notes.replaceChildren();local.replaceChildren();
  if(lib){
   lib.names.forEach((name,i)=>{
    const sub=noteHeading(notes,i);
    if(name)refRow(sub,0,i,name,lib.lists[i].length+' 条')
   })
  }
  if(sound&&uses[1]){
   const {list}=uses[1];list.replaceChildren();
   if(g.localAudio){
    refRow(category(list,'当前玩法包'),3,0,g.localAudio)
   }
   audio.groups.forEach((label,n)=>{
    let sub;
    sound.names.forEach((name,i)=>{
     if(!name||(audio.group[i]??5)!==n||sound.hidden&(1<<i))return;
     if(!sub)sub=category(list,label);
     refRow(sub,1,i,name)
    })
   })
  }
  if(g.localProp)refRow(local,4,0,g.localProp,'当前玩法包')
 }
 function updateRefs(){
  const g=S?.game;
  if(!g?.refs)return;
  const r=g.refs,counts=[0,0];
  for(const {type,i,row,check} of refs){
   const selected=!!(r[type]&(1<<i));
   if(selected&&type!==4)counts[type===3?1:type]++;
   if(check.checked!==selected)check.checked=selected;
   row.classList.toggle('sel',selected)
  }
  uses.forEach(({count,hint,list},i)=>{
   totals(list);
   count.textContent=counts[i]?' · '+counts[i]:'';
   hint.textContent=i===0&&!library?'正在读取提示语…':
    i===1&&!S.sound?.enabled?'请先开启语音声效。选中后，每次互动轮流播放一条。':
    i===1&&S.quiet?.mute?'免打扰时段已静音。':
    ['每次互动轮流播放一条提示，无需打开定时播放。','每次互动轮流播放一条。不选时按「跟随互动」设置播放。'][i]
  });
 }
 function paint(title){
  const g=S.game,c=S.bundles,sound=S.sound,lib=library?.rev===S.notes?.rev?library:null;
  const show=!!g.refs&&(!c||c.items.some(x=>x.slot===g.bundle));
  $('references').hidden=!show;$('localProp').hidden=!show||!g.localProp;
  if($('refScope').textContent!==title)$('refScope').textContent=title;
  $('noteLibrary').hidden=!S.notes;$('propLibrary').hidden=!g.ready;
  props();
  uses.forEach(({nav,select})=>{nav.hidden=!show;if(!show)select(false)});
  if(!show)return;
  const key=JSON.stringify([g.bundle,g.mode,lib?.rev,sound?.names,sound?.hidden,g.localAudio,g.localProp,propKey]);
  if(key!==refKey){refKey=key;drawRefs(lib,sound,g)}
  updateRefs()
 }
 function locks(off=busy||!online){
  const c=S?.bundles,blocked=off||uploading||!c?.ready;
  $('propUpload').disabled=blocked||!c?.decor?.includes('');
  all('#propStock button,#propRestore button').forEach(b=>b.disabled=blocked);
  for(const {check} of refs)check.disabled=off;
 }
 return {catalog:data=>art=data,bind,thumb,paint,notes,noteHeading,category,totals,audio,locks}
})();
