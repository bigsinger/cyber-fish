// 全局只管原件，每个玩法独立管理提示、语音与点缀的引用。
const resourceUI=(()=>{
 const {groups,custom:isCustom,kind}=window.sceneAccents;
 const audioBase=[0,0,1,1,1,1,2,0,0,3,4];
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
   const text=items.childElementCount+' 项';
   if(count.textContent!==text)count.textContent=text
  }
 }
 // 每项只有一个引用。导入后立即出现在本玩法的手动互动与轮播列表。
 const slot=()=>S?.game?.bundle,scope=()=>slot()<16?slot()+':'+S.bundles.revision:'';
 function scopeValid(owner){
  if(owner&&owner===scope())return true;
  message('玩法或资源已更新，请重新打开后再试。');return false
 }
 const owns=(k,i)=>i<31&&!!(S.bundles?.own?.[k]&(1<<i));
 const personal=(k,i)=>i<31&&!!(S.bundles?.private?.[k]&(1<<i));
 async function removeNote(i,rev,owner=''){
  const key=classUI.noteKey(i);
  const ok=await (owner?refresh(['@'+owner,'noteremove',i,rev].join('\n'),false,owner):command('noteremove',i,rev));
  if(ok&&!owner)try{await classUI.move(0,key,'')}catch(e){message(e.message)}
  return ok
 }
 function notes(lib){
  const list=$('noteInventory');list.replaceChildren();
  let total=0,names=0;
  lib?.names.forEach((name,f)=>{
   if(personal(0,f))return;
   const sub=groupFor(list,noteKind(f));
   const n=lib.lists[f].length;
   const row=button('',()=>openGroup(f),'inventoryItem');
   row.append(el('span','',name),el('small','',n+' 条'),el('span','editLabel','编辑'));
   row.setAttribute('aria-label','管理「'+name+'」共 '+n+' 条');
   sub.append(row);total+=n;names++
  });
  totals(list);
  $('noteTotal').textContent=lib?names+' 类 · '+total+' 条':'正在读取…'
 }
 const noteBase=i=>i<6?0:i<15?1:i===15?2:3;
 const noteKind=i=>classUI.name(0,classUI.noteKey(i),noteBase(i));
 const soundBase=i=>i>=31?6:audioBase[i]??5;
 const soundKind=i=>i===34?'当前玩法包':classUI.name(1,classUI.soundKey(i),soundBase(i));
 const hiddenSound=(s,i)=>i>=31?!!(s.sceneHidden&(1<<(i-31))):!!(s.hidden&(1<<i));
 const playingSound=s=>!!(s?.mask||s?.sceneMask||S.game?.refs?.[3]);
 function groupFor(container,label){
  const found=[...container.children].find(g=>g.firstElementChild.firstElementChild.textContent===label);
  return found?.lastElementChild||category(container,label)
 }
 function useSection(id,k){
  const root=$(id+'Content');
  if(!root)return;
  const prefix=k?'sound':'note',title=k?'声效':'提示',row=()=>el('div','row refControls');
  const list=$(k?'soundList':'noteGroups'),picker=el('div','refPicker'),tools=row(),status=el('small','libraryNotice');
  list.className='refItems';picker.id=prefix+'ImportList';status.id=prefix+'UseState';status.setAttribute('role','status');
  const toggle=on=>{
   picker.hidden=!on;
   chooseImport.setAttribute('aria-expanded',String(on));
   chooseImport.textContent=on?'收起全局资源':'＋ 从全局导入'
  };
  const chooseImport=button('',()=>toggle(picker.hidden));
  chooseImport.setAttribute('aria-controls',picker.id);toggle(false);
  const create=button('＋ 自定义添加',()=>{
   const owner=scope();if(!owner)return;
   if(k)speaker.upload(owner);
   else if(library?.rev===S.notes.rev)openGroup(library.names.length,true,owner)
  });
  tools.classList.add('refAdd');tools.append(chooseImport,create);
  const player=$(k?'soundPlayer':'player'),line=$(k?'soundHint':'noteLine');
  const timer=row(),gap=el('label'),minutes=el('input'),automatic=$(k?'soundTimer':'noteAuto'),timing=el('span','','自动轮播');
  const limit=k?1440:255;
  Object.assign(minutes,{id:prefix+'Minutes',type:'number',inputMode:'numeric',min:'0',max:String(limit),step:'1',required:true});
  minutes.setAttribute('aria-label',title+'轮播间隔（分钟）');
  minutes.onfocus=()=>{minutes.dataset.scope=scope()};
  minutes.onkeydown=e=>{if(e.key==='Enter'){e.preventDefault();minutes.blur()}};
  minutes.onchange=async()=>{
   const current=k?S.sound:S.notes;
   if(minutes.dataset.scope&&minutes.dataset.scope!==scope()){minutes.value=current.minutes;return}
   if(!minutes.validity.valid){
    minutes.value=current.minutes;message('间隔请输入 0～'+limit+' 的整数。');return
   }
   const value=+minutes.value;
   if(!await (k?command('sound',2,value):command('noteminutes',value)))minutes.value=current.minutes
  };
  gap.append('间隔',minutes,'分钟');
  timer.append(gap,timing,automatic);
  const link=row(),follow=k?$('soundLink'):button('',()=>{
   const g=S.game;
   command('refs',g.bundle,0,g.refs[0]?0:S.notes.effective??S.notes.mask)
  },'wSwitch');
  if(!k){
   follow.id='noteLink';follow.setAttribute('role','switch');
   follow.setAttribute('aria-label','互动时播放提示');
   $('noteFollow').onclick=()=>command('notefollow',+!S.notes.follow)
  }
  link.append(el('span','',k?'手动互动时播放音效':'互动时播放提示'),follow);
  const small=el('small','refHelp','播完后计时，0 分钟连续播放。');
  const nodes=[list,tools,picker,status,player,timer,small,link];
  if(!k){
   const more=el('details','playMore'),dir=row(),f=$('noteFollowRow');
   dir.append(el('span','','文字方向'),$('noteDir'));
   $('noteFollowHint').textContent='自动使用本玩法文案，保留通用类型。';
   more.append(el('summary','','提示样式与跟随'),dir,f);
   nodes.push(more)
  }
  line.classList.add('refStatus');nodes.push(line);
  root.replaceChildren(...nodes);
  uses[k]={k,list,picker,toggle,minutes,chooseImport,create,automatic,follow,player,status}
 }
 function scoped(owner,...parts){
  return refresh(['@'+owner,...parts].join('\n'),false,owner)
 }
 async function changeRef(k,item,add){
  const {i,owner,rev,name}=item;
  if(!scopeValid(owner)||busy||!online)return;
  if(!k&&rev!==S.notes.rev){message('提示库已更新，请重新打开。');return}
  if(!add&&owns(k,i)){
   if(!confirm('永久删除本玩法专用的「'+name+'」？删除后无法恢复。'))return;
   const ok=k?await scoped(owner,'sound',9,i):await removeNote(i,rev,owner);
   if(ok)message('已删除「'+name+'」。');
   return
  }
  const update=(mask,n=i)=>(add?mask|(1<<n):mask&~(1<<n))>>>0;
  let ok;
  if(!k){
   const n=S.notes;
   // 变更具体的玩法语录时退出自动跟随。操作通用语录时继续保留跟随。
   const explicit=n.follow&&i>=6&&i<15;
   ok=await command('notemask',update(explicit?n.effective:n.mask),rev,...(explicit?[1]:[]))
  }else if(i===34)ok=await command('refs',slot(),3,+add);
  else if(i>=31)ok=await command('sound',18,update(S.sound.sceneMask,i-31));
  else ok=await command('sound',4,update(S.sound.mask));
  if(ok)message(add?'已导入「'+name+'」。':'已解除引用，原件保留。')
 }
 function audition(i,name,owner){
  const b=button('试播',async()=>{
   if(owner&&!scopeValid(owner))return;
   const a=S?.sound;if(!a||busy||!online)return;
   if(!await command('sound',a.preview&&a.playing===i?20:19,i))
    message('暂时无法试播，请检查设备连接及语音状态。')
  },'audition');
  b.dataset.clip=i;b.dataset.name=name;b.setAttribute('aria-label','试播'+name);
  return b
 }
 function displayList(ui,entries){
  const {k,list,picker}=ui;
  list.replaceChildren();picker.replaceChildren();
  const included=entries.filter(e=>e.used),remaining=entries.filter(e=>!e.used);
  const candidates=new Map();
  for(const item of entries){
   const {i,name,used,owner,detail,group}=item;
   const row=el('div','inventoryItem refEntry'),text=el('span','',name);
   row.dataset.asset=i;
   const mine=owns(k,i),local=k&&i===34;
   const source=mine?'本玩法专用':local?'玩法包':'全局引用';
   const desc=[used?source:'',detail].filter(Boolean).join(' · ');
   if(desc)text.append(el('small','',desc));
   row.append(text);
   if(used){
    const action=button(k?'播放':mine?'编辑':'查看',()=>{
     if(!scopeValid(owner))return;
     if(k)command('sound',S.sound.playing===i?7:6,S.sound.playing===i?0:i);
     else if(library?.rev===item.rev)openGroup(i,mine,mine?owner:'')
    },'refAction');
    action.setAttribute('aria-label',action.textContent+name);
    const remove=button(mine?'删除':'移除',()=>changeRef(k,item,false),'remove');
    remove.setAttribute('aria-label',remove.textContent+name);
    row.append(action,remove);list.append(row)
   }else{
    if(!candidates.has(group))candidates.set(group,category(picker,group));
    if(k)row.append(audition(i,name,owner));
    const add=button('导入',()=>changeRef(k,item,true),'refAction');
    add.setAttribute('aria-label','导入'+name);row.append(add);
    candidates.get(group).append(row)
   }
  }
  totals(picker);
  if(!included.length)list.append(el('small','emptyList',!k&&!library?'正在读取提示语…':'暂无内容，请导入或添加。'));
  if(!remaining.length)ui.toggle(false);
  ui.available=!!remaining.length
 }
 function renderReferences(lib,g,sound){
  const owner=scope(),items=[],audioItems=[];
  lib?.names.forEach((name,i)=>{
   const mine=owns(0,i);
   if(!name||personal(0,i)&&!mine)return;
   items.push({i,name,owner,rev:lib.rev,used:!!((S.notes.effective??S.notes.mask)&(1<<i)),
    detail:lib.lists[i].length+' 条',group:mine?'本玩法专用':noteKind(i)})
  });
  displayList(uses[0],items);
  if(sound&&uses[1]){
   sound.names.forEach((name,i)=>{
    const mine=owns(1,i);
    if(!name||hiddenSound(sound,i)||personal(1,i)&&!mine)return;
    const used=i>=31?sound.sceneMask&(1<<(i-31)):sound.mask&(1<<i);
    audioItems.push({i,name,owner,used:!!used,group:mine?'本玩法专用':soundKind(i)})
   });
   if(g.localAudio)audioItems.push({i:34,name:g.localAudio,owner,used:!!g.refs[3],group:soundKind(34)});
   displayList(uses[1],audioItems)
  }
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
  useSection('notes',0);useSection('soundBox',1);
  classUI.bind(0,$('noteInventory'),()=>library?.rev===S.notes.rev?library.names.flatMap((name,i)=>personal(0,i)?[]:[{name,id:classUI.noteKey(i,name),base:noteBase(i)}]):null);
  classUI.bind(1,$('clipInventory'),()=>S.sound?.names.flatMap((name,i)=>!name||i>=34||personal(1,i)?[]:[{name,id:classUI.soundKey(i),base:soundBase(i)}]))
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
 function drawLocal(g){
  const local=$('localProp');local.replaceChildren();refs=[];
  if(!g.localProp)return;
  const row=el('label'),check=el('input'),text=el('span','',g.localProp);
  check.type='checkbox';
  check.setAttribute('aria-label','摆放'+g.localProp);
  check.onchange=async()=>{
   if(!online||busy||!row.isConnected)return;
   if(!await command('refs',g.bundle,4,+check.checked))updateLocal(S.game)
  };
  text.append(el('small','','当前玩法包'));row.append(check,text);local.append(row);
  refs.push({row,check})
 }
 function updateLocal(g){
  for(const {row,check} of refs){
   check.checked=!!g.refs[4];row.classList.toggle('sel',check.checked)
  }
 }
 let inventoryKey,lastSlot;
 function paint(title){
  classUI.ensure();
  const g=S.game,c=S.bundles,sound=S.sound,lib=library?.rev===S.notes?.rev?library:null;
  const show=!!g.refs&&(!c||c.items.some(x=>x.slot===g.bundle));
  $('references').hidden=!show;$('localProp').hidden=!show||!g.localProp;
  if($('refScope').textContent!==title)$('refScope').textContent=title;
  $('noteLibrary').hidden=!S.notes;$('propLibrary').hidden=!g.ready;
  props();
  const stock=JSON.stringify([classUI.rev,lib?.rev,c?.private?.[0]]);
  if(stock!==inventoryKey){inventoryKey=stock;notes(lib)}
  if(g.bundle!==lastSlot){
   uses.forEach(ui=>{ui.toggle(false);ui.status.textContent='';ui.minutes.blur()});
   lastSlot=g.bundle
  }
  const n=S.notes;
  const key=JSON.stringify([classUI.rev,g.bundle,g.mode,lib?.rev,n?.effective,n?.mask,sound?.names,sound?.hidden,sound?.sceneHidden,
    sound?.mask,sound?.sceneMask,g.refs?.[3],g.localAudio,g.localProp,propKey,c?.private,c?.own]);
  if(key!==refKey){
   refKey=key;
   drawLocal(g);renderReferences(lib,g,sound)
  }
  if(show)updateLocal(g);
  if(n){
   $('noteFollow').setAttribute('aria-checked',String(!!n.follow));
   $('noteLink').setAttribute('aria-checked',String(!!g.refs?.[0]))
  }
  uses.forEach(({k,list,minutes})=>{
   const s=k?sound:n;if(!s)return;
   if(document.activeElement!==minutes)minutes.value=s.minutes;
   for(const row of list.querySelectorAll('.refEntry')){
    const i=+row.dataset.asset,active=i===s.playing;
    row.classList.toggle('current',active);
    if(k){
     const play=row.querySelector('.refAction'),label=active?'停止':'播放';
     if(play.textContent!==label){
      play.textContent=label;play.setAttribute('aria-label',label+(i===34?g.localAudio:s.names[i]))
     }
    }
   }
  })
 }
 // 资源库、互动和日期提醒共用试播状态，重建一个列表时只更新该容器。
 function lockAuditions(off=busy||!online,root=document){
  const a=S?.sound;
  for(const btn of root.querySelectorAll('button.audition')){
   const active=!!a?.preview&&a.playing===+btn.dataset.clip;
   const label=active?'停止':'试播';
   if(btn.textContent!==label){
    btn.textContent=label;btn.setAttribute('aria-label',label+btn.dataset.name)
   }
   btn.classList.toggle('current',active);
   btn.disabled=off||!a||!!a.alarm?.ringing||(!active&&(!a.volume||!!S.quiet?.mute));
   btn.title=active?'停止试播':!a?.volume?'全局音量为 0':S.quiet?.mute?'免打扰静音中':a.alarm?.ringing?'闹钟提醒中':'在盒子上试播一次'
  }
 }
 function locks(off=busy||!online){
  const c=S?.bundles,blocked=off||uploading||!c?.ready;
  $('propUpload').disabled=blocked||!c?.decor?.includes('');
  all('#propStock button,#propRestore button').forEach(b=>b.disabled=blocked);
  for(const {check} of refs)check.disabled=off;
  const n=S?.notes,a=S?.sound;
  lockAuditions(off);
  uses.forEach(({k,minutes,chooseImport,create,available,follow,automatic,list})=>{
   const disabled=off||!scope()||!(k?a:n&&library?.rev===n.rev);
   chooseImport.disabled=disabled||!available;
   minutes.disabled=disabled;
   create.disabled=disabled||!c?.own||(k?$('soundUpload').disabled:$('noteAdd').disabled);
   if(k){
    follow.disabled=disabled||!a.enabled;
    for(const btn of list.querySelectorAll('.refAction')){
     btn.disabled=disabled||!a.enabled||!!S.quiet?.mute||!!a.alarm?.ringing
    }
   }else{
    automatic.disabled=disabled||(!n.count&&!n.enabled);
    follow.disabled=disabled||(!n.count&&!S.game.refs?.[0]);
    for(const b of list.querySelectorAll('.refEntry button'))b.disabled=disabled
   }
  })
 }
 return {catalog:data=>art=data,bind,thumb,paint,category,totals,soundBase,audition,lockAuditions,locks,personal,hiddenSound,playingSound,scopeValid,removeNote}
})();
