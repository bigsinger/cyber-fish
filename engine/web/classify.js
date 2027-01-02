// 分类和引用分开存放。三个入口只看自己的名称、默认归属和手动调整记录。
const classUI=(()=>{
 const origin=[['通用','玩法','专题','自定义'],['节日庆典','自然与动物','星空','佛教禅音','代码合成','自定义音频','环境音效'],['英语','国际','新闻','音乐','故事','知识','其他']];
 const scopes=['温馨提示','语音声效','网络电台'],none='未分类';
 const catalog=[],copy=v=>JSON.parse(JSON.stringify(v));
 let data=[null,null,null],rev=-1,loading=false,retry=0,editor,saving=false;
 const hash=s=>{let h=2166136261;for(const c of s)h=Math.imul(h^c.codePointAt(0),16777619);return (h>>>0).toString(36)};
 const noteKey=(i,name=library?.names[i])=>i<16?'n'+i:'n-'+hash(name||'');
 const soundKey=(i,s=S?.sound)=>i>=11&&i<31?'s'+i+'-'+hash([s?.names[i],s?.bytes?.[i]].join('\n')):'s'+i;
 const radioKey=s=>s?.ref?'r'+s.ref:'';
 const stock=k=>[origin[k].slice(),origin[k].map((_,i)=>i),[]];
 const empty=origin.map((_,k)=>stock(k));
 const list=k=>data[k]??empty[k];
 const labels=k=>[...list(k)[0],none];
 const lookup=[];
 const own=(k,key)=>lookup[k]?.get(key);
 const locate=(k,id,base)=>own(k,id)??list(k)[1][base]??-1;
 const index=(k,id,base)=>{const n=locate(k,id,base);return n<0?list(k)[0].length:n};
 const name=(k,id,base)=>list(k)[0][locate(k,id,base)]??none;
 const node=(tag,text,cls)=>{const item=document.createElement(tag);if(text!=null)item.textContent=text;if(cls)item.className=cls;return item};
 function button(text,run,cls){const btn=node('button',text,cls);btn.type='button';btn.onclick=run;return btn}
 function select(items,cur,auto=false){
  const sel=node('select');
  if(auto)sel.append(new Option('自动识别','auto'));
  items.forEach((label,i)=>sel.append(new Option(label,i)));
  sel.append(new Option(none,-1));sel.value=cur;return sel
 }
 function choices(k,cur,auto=false){return select(list(k)[0],cur,auto)}
 function done(res){
  data=res.data;rev=res.rev;
  data.forEach((set,i)=>lookup[i]=new Map(set?.[2]||[]));
  if(S)S.classRev=rev;
  for(const c of catalog)if(c){c.open.disabled=false;c.open.textContent='管理分类';c.notify?.()}
  if(S?.game){box.refreshRefs();if(S.sound)speaker.paint(S.sound);locks()}
 }
 async function ensure(){
  if(S?.classRev==null||loading||saving||editor?.open||Date.now()<retry)return;
  const supported=S.classRev;
  for(const c of catalog)if(c)c.wrap.hidden=false;
  if(rev===supported)return;
  loading=true;
  try{const result=await get('/categories');done(result)}
  catch(e){
   retry=Date.now()+5000;
   if(e===401)authFail();
   for(const c of catalog)if(c){c.open.disabled=false;c.open.textContent='重试读取分类'}
  }finally{loading=false}
 }
 function bind(k,before,rows,notify){
  if(!before)return;
  const wrap=node('div',null,'typeTools row'),open=button('管理分类',async()=>{
   if(!online||busy||saving||loading)return;
   retry=0;await ensure();
   if(rev!==S.classRev||rev<0)return message('无法读取最新分类，请稍后重试。');
   const items=rows();
   if(!items)return message('正在加载内容，请稍后重试。');
   show(k,items)
  });
  wrap.hidden=true;open.disabled=rev<0;
  open.id=['note','sound','radio'][k]+'ClassEdit';
  open.setAttribute('aria-label',scopes[k]+' · 管理分类');
  wrap.append(node('small','分类与条目归属'),open);
  before.before(wrap);catalog[k]={wrap,open,rows,notify}
 }
 function packed(set,assign){
  set[2]=Array.from(assign).sort(([a],[b])=>a<b?-1:a>b?1:0);return set
 }
 async function save(k,set){
  if(saving||!online||rev<0)throw Error('请等待盒子连接。');
  const draft=data.slice();draft[k]=set;
  const body=JSON.stringify(draft);
  if(new TextEncoder().encode(body).length>49152)throw Error('分类空间已满，请减少手动归类的数量。');
  saving=true;
  try{done(await get('/categories',rev+'\n'+body,undefined,10000))}
  catch(e){
   if(e===401)authFail();
   if(e===409){rev=-1;throw Error('另一页面已修改分类，请关闭后重新打开。')}
   throw Error(e===507?'可用空间不足，未保存分类。':e===400?'请检查分类名称和归属。':'暂时无法保存分类，请稍后重试。')
  }finally{saving=false}
 }
 // 标题或地址发生变化时，只有确实存在手动归属才写新键。
 async function move(k,from,to,choice,expected=rev){
  if(rev<0||(!from&&!to))return;
  const before=own(k,from);
  if(choice===undefined&&before===undefined)return;
  if(expected!==rev)throw Error('分类已变更，请重新选择。');
  const set=copy(list(k)),m=new Map(set[2]);
  if(from)m.delete(from);
  if(to&&choice!=='auto')m.set(to,choice===undefined?before:Number(choice));
  if(JSON.stringify(set[2])!==JSON.stringify(packed(set,m)[2]))await save(k,set)
 }
 function show(k,rows){
  editor?.remove();
  const modal=editor=node('dialog'),set=copy(list(k)),[types,fallback]=set,ver=rev;
  modal.id='classEditor';modal.setAttribute('aria-labelledby','classTitle');
  const current=new Set(rows.map(x=>x.id)),m=new Map(set[2].filter(([id])=>current.has(id)));
  const value=row=>m.get(row.id)??fallback[row.base]??-1;
  const head=node('div',null,'classHead'),title=node('h2',scopes[k]+' · 分类管理');title.id='classTitle';
  const close=button('取消',()=>{if(!saving&&discard())modal.close()});
  head.append(title,close);
  const nav=node('div',null,'classNav'),tab=button('管理分类',()=>draw(0)),items=button(k?'条目归类':'提示组归类',()=>draw(1));
  nav.append(tab,items);
  const main=node('div',null,'classMain'),tip=node('small'),body=node('div',null,'classRows'),end=node('div',null,'classEnd');
  const status=node('small'),saveBtn=button('保存修改',submit,'primary');
  status.setAttribute('role','status');end.append(status,saveBtn);
  const filter=node('input');filter.type='search';filter.placeholder='搜索名称或分类';filter.setAttribute('aria-label',filter.placeholder);
  const input=node('input');input.maxLength=32;input.autocomplete='off';input.placeholder='新分类名称，最多 16 字';
  const apply=button('添加',update),cancel=button('放弃',reset);
  const form=node('div',null,'classForm');form.append(input,apply,cancel);
  main.append(tip,form,filter,body);modal.append(head,nav,main,end);
  let editing=-1;
  const touched=()=>JSON.stringify(packed(set,m))!==JSON.stringify(list(k));
  function discard(){return !touched()&&!input.value.trim()||confirm('放弃尚未保存的分类修改？')}
  modal.oncancel=e=>{if(saving||!discard())e.preventDefault()};
  modal.onclose=()=>{modal.remove();ensure()};
  document.body.append(modal);
  function tell(txt='',warn=false){status.textContent=txt||(touched()?'尚未保存':'只调整归属，原有引用不变');status.classList.toggle('warn',warn)}
  function reset(){input.value='';editing=-1;apply.textContent='添加';cancel.hidden=true;input.setAttribute('aria-label','新分类名称');tell()}
  function update(){
   const label=input.value.trim();
   if(!label||[...label].length>16||/[\u0000-\u001f\u007f-\u009f\ud800-\udfff]/u.test(label))return tell('请输入 1～16 个可显示字符。',true);
   if([none,'全部','当前玩法包','本玩法专用'].includes(label)||types.some((n,i)=>i!==editing&&n===label))return tell('名称重复或被系统保留。',true);
   if(editing<0&&types.length>=32)return tell('每个板块最多 32 个分类。',true);
   const added=editing<0;
   if(added)types.push(label);else types[editing]=label;
   reset();draw(0);
   if(added)body.lastChild?.scrollIntoView({block:'nearest'})
  }
  input.onkeydown=e=>{if(e.key==='Enter'&&!e.isComposing){e.preventDefault();update()}};
  function drop(i){
   const n=rows.filter(r=>value(r)===i).length;
   if(!confirm('删除分类「'+types[i]+'」？'+(n?n+' 项将归入「未分类」。':'')+'原件和引用都会保留。'))return;
   const remap=v=>v===i?-1:v>i?v-1:v;
   types.splice(i,1);
   fallback.forEach((v,j)=>fallback[j]=remap(v));
   for(const [id,v] of m)m.set(id,remap(v));
   reset();draw(0)
  }
  function groups(){
   body.replaceChildren();
   const counts=new Map();
   for(const r of rows)counts.set(value(r),(counts.get(value(r))||0)+1);
   [...types,none].forEach((label,i)=>{
    const row=node('div',null,'classLine'),n=i===types.length?-1:i;
    row.append(node('span',label),node('small',(counts.get(n)||0)+' 项'));
    if(n>=0){
     const edit=button('改名',()=>{
      editing=n;input.value=label;input.setAttribute('aria-label','修改分类名称');apply.textContent='确认';cancel.hidden=false;
      input.focus();input.select()
     });
     const remove=button('删除',()=>drop(n),'warn');
     edit.setAttribute('aria-label','改名 '+label);remove.setAttribute('aria-label','删除分类 '+label);
     row.append(edit,remove)
    }else row.append(node('small','系统保留'));
    body.append(row)
   })
  }
  function entries(){
   const key=filter.value.trim().toLowerCase(),frag=document.createDocumentFragment();
   let shown=0;
   for(const row of rows){
    const i=value(row);
    if(key&&!(row.name+' '+(types[i]??none)).toLowerCase().includes(key))continue;
    const line=node('label',null,'classLine'),control=select(types,i);
    line.append(node('span',row.name),control);control.setAttribute('aria-label',row.name+' 的分类');
    control.onchange=()=>{const v=+control.value;if(v===fallback[row.base])m.delete(row.id);else m.set(row.id,v);tell()};
    frag.append(line);shown++
   }
   body.replaceChildren(frag);if(!shown)body.textContent=key?'没有匹配的条目':'当前还没有条目'
  }
  function draw(n){
   choose(tab,!n);choose(items,!!n);
   form.hidden=!!n;filter.hidden=!n;
   tip.textContent=n?(k===0?'更改整组提示的归属。移动单条提示请在提示组中点「转组」。':'修改后统一保存，不改变播放顺序。'):'改名后保留条目，删除时只解除归类。';
   if(n)entries();else groups();tell()
  }
  filter.oninput=entries;
  async function submit(){
   if(saving)return;
   if(editing>=0||input.value.trim()){draw(0);tell('请先确认分类名称或放弃编辑。',true);input.focus();return}
   if(!touched()){modal.close();return}
   const now=catalog[k].rows();
   if(ver!==rev||!now||JSON.stringify(now)!==JSON.stringify(rows))return tell('条目已变化，请关闭后重新打开。',true);
   const fields=[...modal.querySelectorAll('button,input,select')].filter(e=>!e.disabled);
   fields.forEach(e=>e.disabled=true);tell('正在保存…');
   try{await save(k,packed(set,m));modal.close();message(scopes[k]+'分类已保存。')}
   catch(e){tell(e.message,true);fields.forEach(e=>e.disabled=false)}
  }
  reset();draw(0);modal.showModal()
 }
 return {bind,ensure,labels,choices,name,index,move,own,noteKey,soundKey,radioKey,get rev(){return rev}}
})();
