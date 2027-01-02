// 导入日历只在浏览器展开为本年具体日期。手动创建的年度规则由盒子逐日匹配。原始日历、私人会议和外站请求凭据不写入设备。
const calendarFiles=(()=>{
 const unit=86400000,size=s=>new TextEncoder().encode(s).length;
 const check=(ok,msg)=>{if(!ok)throw Error(msg)};
 const compact=n=>{const d=new Date(n);return d.getUTCFullYear()*10000+(d.getUTCMonth()+1)*100+d.getUTCDate()};
 function stamp(v){
  check(/^\d{8}$/.test(v),'请使用完整的日历日期。');
  const s=Date.UTC(+v.slice(0,4),+v.slice(4,6)-1,+v.slice(6));
  check(compact(s)===+v&&+v>=10000101,'日期无效，请检查原文件。');
  return s
 }
 function title(s){
  check(typeof s==='string','日历中缺少标题。');
  const text=s.replace(/\s+/g,' ').trim();
  check(text&&!/[\x00-\x1f\x7f]/.test(text)&&size(text)<=48,'标题不能为空或超过 48 字节，中文最多 16 字。');
  return text
 }
 // 按 RFC 5545 的日期边界处理，避免用浏览器的时区和夏令时推算全天事件。
 function ics(src,year,put){
  const lines=src.replace(/\r\n?/g,'\n').replace(/\n[ \t]/g,'').trim().split('\n');
  check(/^BEGIN:VCALENDAR$/i.test(lines[0])&&/^END:VCALENDAR$/i.test(lines[lines.length-1]||''),'请选择有效的 iCalendar 文件。');
  const lo=Date.UTC(year,0,1),hi=Date.UTC(year+1,0,1);
  const stack=[],scalar=['DTSTART','DTEND','DURATION','STATUS','RRULE','RECURRENCE-ID','EXRULE'];
  let e,skip=0;
  const bad='含暂不支持的重复、例外或时区规则，请导出仅含具体日期的全年日历。';
  function event(){
   if(e.STATUS==='CANCELLED'||!e.DTSTART){skip++;return}
   if(!/^\d{8}$/.test(e.DTSTART)){
    check(/^\d{8}T\d{6}Z?$/.test(e.DTSTART),'日历起始日期格式错误。');skip++;return
   }
   const start=stamp(e.DTSTART),first=+e.DTSTART.slice(0,4);
   if(start>=hi)return;
   check(!e['RECURRENCE-ID']&&!e.EXRULE,bad);
   let days=1;
   if(e.DTEND){check(!e.DURATION,bad);days=(stamp(e.DTEND)-start)/unit}
   if(e.DURATION){
    const m=/^P(\d+)(D|W)$/.exec(e.DURATION);
    check(m,bad);days=Number(m[1])*(m[2]==='W'?7:1)
   }
   check(days>0&&days<=366,'全天事件的截止日或持续时间无效。');
   const starts=new Set([start,...e.RDATE.map(stamp)]);
   if(e.RRULE){
    const rule=Object.create(null);
    for(const part of e.RRULE.toUpperCase().split(';')){
     const p=part.split('='),key=p[0];
     check(p.length===2&&p[1]&&!rule[key]&&['FREQ','INTERVAL','UNTIL','COUNT','BYMONTH','BYMONTHDAY','BYDAY','WKST'].includes(key),bad);
     rule[key]=p[1]
    }
    check(rule.FREQ==='YEARLY'&&!(rule.UNTIL&&rule.COUNT)&&!(rule.BYDAY&&rule.BYMONTHDAY),bad);
    const period=rule.INTERVAL||'1',count=rule.COUNT||'9999';
    check(/^[1-9]\d{0,5}$/.test(period)&&/^[1-9]\d{0,5}$/.test(count),bad);
    const until=rule.UNTIL?stamp(rule.UNTIL):Infinity;
    check(until>=start,bad);
    const month=rule.BYMONTH||e.DTSTART.slice(4,6),day=rule.BYMONTHDAY||e.DTSTART.slice(6);
    check(/^\d{1,2}$/.test(month)&&+month>=1&&+month<=12&&/^-?\d{1,2}$/.test(day)&&+day&&Math.abs(+day)<=31,bad);
    const weekly=rule.BYDAY&&/^(-?[1-5])(SU|MO|TU|WE|TH|FR|SA)$/.exec(rule.BYDAY);
    check(!rule.BYDAY||weekly&&rule.BYMONTH,bad);
    // 只展开每年一次的定日、某月倒数第几日或某月第几个星期几。
    for(let y=first,hits=0;y<=year&&hits<+count;y+=+period){
     const last=new Date(Date.UTC(y,+month,0)).getUTCDate();
     let d=+day>0?+day:last+1+(+day);
     if(weekly){
      const n=+weekly[1],w=['SU','MO','TU','WE','TH','FR','SA'].indexOf(weekly[2]);
      const offset=(base)=>new Date(Date.UTC(y,+month-1,base)).getUTCDay();
      d=n>0?1+(w-offset(1)+7)%7+7*(n-1):last-(offset(last)-w+7)%7+7*(n+1)
     }
     if(d<1||d>last){check(y!==first,bad);continue}
     const s=Date.UTC(y,+month-1,d);
     check(y!==first||s===start,bad);
     if(s>until)break;
     hits++;starts.add(s)
    }
   }
   for(const ex of e.EXDATE)starts.delete(stamp(ex));
   const name=(e.SUMMARY||'').replace(/\\([\\,;Nn])/g,(_,x)=>/[Nn]/.test(x)?' ':x);
   if(!name.trim()){skip++;return}
   const work=/补班|上班|调班|工作日|make[ -]?up work|working day/i.test(name)&&!/不上班|非工作日|无需上班/.test(name);
   for(const start of starts){
    const end=Math.min(start+days*unit,hi);
    for(let s=Math.max(start,lo);s<end;s+=unit)put(compact(s),work,name)
   }
  }
  for(const line of lines){
   const p=line.indexOf(':');if(p<1)continue;
   const key=line.slice(0,p).split(';')[0].toUpperCase();
   const val=line.slice(p+1),kind=val.toUpperCase();
   if(key==='BEGIN'){
    if(kind==='VEVENT'){check(!e,bad);e=Object.create(null);e.EXDATE=[];e.RDATE=[]}
    stack.push(kind)
   }else if(key==='END'){
    check(stack.pop()===kind,'日历结构不完整。');
    if(kind==='VEVENT'){event();e=null}
   }else if(e&&stack[stack.length-1]==='VEVENT'){
    if(scalar.includes(key)){check(!e[key],bad);e[key]=val}
    if(key==='SUMMARY'&&!e.SUMMARY)e[key]=val;
    if(key==='EXDATE'||key==='RDATE')e[key].push(...val.split(','))
   }
  }
  check(!stack.length&&!e,'日历结构不完整。');
  return skip
 }
 function parse(text,year,work,official=false){
  const src=text.replace(/^\uFEFF/,'').trim(),map=new Map();
  check(Number.isInteger(year)&&year>=1970&&year<=2099,'年份不在范围内。');
  let skipped=0,total=0,shortened=0;
  const put=(date,on,n)=>{
   check(++total<=10000,'重复事件太多，请拆分后再导入。');
   // 长标题保留完整 Unicode 字符。手动导入时在保存前明示并展示最终结果。
   if(!official&&typeof n==='string'&&n.length>12&&size(n)>48){
    let short='';
    for(const c of n){if(size(short+c)>45)break;short+=c}
    n=short.trim()+'…';shortened++
   }
   const text=title(n),k=work?date:date+' '+text;
   // 明确的调休上班优先于跨日假期。仅提醒的日历保留同日不同事件。
   if(work&&map.get(k)?.[1]&&!on)return;
   map.set(k,work?[date,+on,text]:[date,text])
  };
  if(!official&&/^BEGIN:VCALENDAR/i.test(src))skipped=ics(src,year,put);
  else{
   let obj;
   try{obj=JSON.parse(src)}catch{throw Error('请选择 holiday-cn 年度 JSON 或 .ics 日历。')}
   check(obj?.year===year&&Array.isArray(obj.days),'请核对年度，JSON 需为 '+year+' 年 holiday-cn 格式。');
   for(const d of obj.days){
    check(typeof d?.isOffDay==='boolean'&&/^\d{4}-\d\d-\d\d$/.test(d.date),'调休条目格式错误。');
    const n=compact(stamp(d.date.replace(/-/g,'')));
    if(Math.floor(n/10000)===year)put(n,!d.isOffDay,d.name)
   }
   if(official)check(obj.papers?.length&&map.size>=7&&[...map.values()].some(d=>d[1]===0),'该年度安排尚不完整。')
  }
  check(map.size>0,'未找到 '+year+' 年可用的全天事件，请检查年度或文件。');
  check(map.size<=(work?366:240),'事件过多，请先精简文件。');
  return {rows:[...map.values()].sort((a,b)=>a[0]-b[0]),skipped,shortened}
 }
 async function annual(year,signal){
  const urls=['https://raw.githubusercontent.com/NateScarlet/holiday-cn/master/','https://cdn.jsdelivr.net/gh/NateScarlet/holiday-cn@master/'];
  for(const url of urls){
   if(signal.aborted)return;
   const c=new AbortController(),abort=()=>c.abort(),id=setTimeout(abort,8000);
   signal.addEventListener('abort',abort);
   try{
    // 不能复用设备请求 get()，避免将访问码附入外站请求。
    const r=await fetch(url+year+'.json',{credentials:'omit',referrerPolicy:'no-referrer',redirect:'error',cache:'no-store',signal:c.signal});
    if(r.ok&&Number(r.headers.get('content-length'))<=131072){
     const src=await r.text();if(src.length<131072)return parse(src,year,true,true).rows
    }
   }catch{}finally{clearTimeout(id);signal.removeEventListener('abort',abort)}
  }
  if(!signal.aborted)throw Error('未能取得完整的 '+year+' 年调休表。请检查浏览器网络或手动导入，已保存的日历未修改。')
 }
 return {parse,annual,title,size,stamp,compact,check}
})();
const calendarUI=(()=>{
 const {parse,annual,title,size,stamp,compact,check}=calendarFiles;
 const panel=$('calendarBox'),editor=$('calEditor'),preview=$('calPreview'),file=$('calFile');
 const toggles={enabled:'calEnabled',holiday:'calHoliday',terms:'calTerms',lunar:'calMoon',events:'calCustom'};
 const pad=x=>String(x).padStart(2,'0'),hm=m=>pad(Math.floor(m/60))+':'+pad(m%60),part=d=>Math.floor(d/10000);
 const date=d=>part(d)+'-'+pad(Math.floor(d/100)%100)+'-'+pad(d%100);
 // 设备日期是唯一的年份来源。尚未校时或跨年时禁止改写旧年度的内容。
 const current=()=>data?.today?part(data.today):0;
 const byYear=()=>data.years.find(r=>r.year===current());
 const singleYear=e=>!e[2]&&part(e[0])===current();
 const visibleEvent=e=>!!e[2]||singleYear(e);
 const events=()=>data.events.filter(visibleEvent);
 const repeat=$('calRepeat'),month=$('calMonth'),day=$('calDay'),when=$('calWhen');
 const monthName=(m,lunar)=>lunar?'正二三四五六七八九十冬腊'[m-1]+'月':m+' 月';
 function dayName(d,lunar){
  if(!lunar)return d+' 日';
  const prefix=d<=10?'初':d<20?'十':d===20?'二':d<30?'廿':'三';
  return prefix+'十一二三四五六七八九'[d%10]
 }
 function eventDate([d,,mode]){
  if(!mode)return date(d).slice(5);
  if(mode==='month')return '每月 '+d+' 日';
  const lunar=mode==='lunar';
  return lunar?'每年农历 '+monthName(Math.floor(d/100),true)+dayName(d%100,true):'每年公历 '+pad(Math.floor(d/100))+'-'+pad(d%100)
 }
 let editing=-1;
 function yearReady(){
  const clock=S?.sound?.alarm;
  return !!current()&&(!clock?.synced||!clock.year||clock.year===current())
 }
 const msg=(s='',bad=false,id='calNotice')=>{
  const node=$(id);node.textContent=s;node.classList.toggle('warn',!!bad)
 };
 let data=null,shown=false,wait=false,hold=false,staged=null,request=null,importWork=false,dirty=false,again=false,stale=false;
 // 闹钟沿用声音服务的编辑器。分页只切换可见性，不重建表单或轮询设备。
 const tabs=[...$('calTabs').children],ring=$('calRing'),stop=$('alarmStop');
 let page='calAlarms';
 function showRing(){ring.hidden=!stop||stop.hidden||page==='calAlarms'}
 if(stop){
  new MutationObserver(showRing).observe(stop,{attributes:true,attributeFilter:['hidden']});
  ring.onclick=()=>stop.click()
 }
 function renderPage(){
  for(const b of tabs){
   const id=b.getAttribute('aria-controls'),active=page===id;
   b.setAttribute('aria-selected',String(active));b.classList.toggle('sel',active);b.tabIndex=active?0:-1;
   $(id).hidden=!active
  }
  $('calTools').hidden=page==='calAlarms';
  showRing()
 }
 function closePreview(){
  if(!staged)return;
  staged=null;preview.hidden=true;
  preview.parentElement.classList.remove('importing');
  renderPage()
 }
 function changePage(b,focus=false){
  const next=b.getAttribute('aria-controls');
  if(page!==next){
   if(staged&&!confirm('离开将取消本次导入预览。继续吗？')){
    tabs.find(t=>t.tabIndex===0).focus({preventScroll:true});return
   }
   closePreview();closeLibrary();
   if(data&&!wait&&!stale)msg();
   page=next;renderPage();locks()
  }
  if(focus)b.focus({preventScroll:true})
 }
 tabs.forEach((b,i)=>{
  b.onclick=()=>changePage(b);
  b.onkeydown=e=>{
   const n={ArrowLeft:(i+tabs.length-1)%tabs.length,ArrowRight:(i+1)%tabs.length,Home:0,End:tabs.length-1}[e.key];
   if(Number.isInteger(n)){e.preventDefault();changePage(tabs[n],true)}
  }
 });
 const changed=()=>{
  dirty=true;$('calAlertState').textContent='未保存';
  msg('设置有改动，记得保存。',false,'calAlertNotice');locks()
 };
 function closeEditor(){
  editing=-1;editor.hidden=true;$('calBrowse').hidden=false;renderPage()
 }
 renderPage();
 function locks(blocked=hold){
  hold=!!blocked;
  if(!shown)return;
  if(again&&online&&!busy&&!wait&&!hold&&!staged){again=false;read();return}
  const off=hold||busy||wait||!online;
  if(data&&page==='calAlerts'&&!$('calOptions').hidden)syncSounds();
  const validYear=yearReady();
  if(data&&!validYear&&!stale&&!wait)msg(current()?'设备已跨年，请刷新日历后再操作。':'请等待盒子校时，然后刷新日历。',true);
  for(const el of panel.querySelectorAll('#calTools button,#calTools input,#calTools select')){
   if(el.classList.contains('audition'))continue;
   const blockedDate=!validYear&&!el.closest('#calAlerts')&&el.id!=='calBack'&&el.id!=='calCancel';
   const disabled=off||!data||blockedDate||!!staged&&!preview.contains(el)||el.id==='calSave'&&!dirty;
   if(el.disabled!==disabled)el.disabled=disabled
  }
  if(page==='calAlerts')resourceUI.lockAuditions(off,panel);
  $('calReload').disabled=off||!!staged;
  ring.disabled=hold||busy||!online;
  $('calTabAlerts').classList.toggle('calDraft',dirty);
  $('calTabEvents').classList.toggle('calDraft',!editor.hidden);
  $('calTabAlarms').classList.toggle('calDraft',$('alarmEditor')?.hidden===false);
 }
 const items=Object.fromEntries([...$('calSounds').children].map(el=>[el.dataset.kind,el]));
 const picker=soundPicker({items,libraryId:'calLibrary',changed,locks});
 const {refs,missing,close:closeLibrary,sync:syncSounds}=picker;
 function settings(){
  const c=data.cfg;
  for(const [k,id] of Object.entries(toggles))$(id).setAttribute('aria-checked',String(!!c[k]));
  $('calOptions').hidden=!c.enabled;
  $('calTime').value=hm(c.minute);
  picker.reset(c.clips,c.clip,c.radios,c.tts);
  $('calAlertState').textContent=c.enabled?hm(c.minute):'未开启';
  dirty=false;msg('',false,'calAlertNotice')
 }
 function list(root,rows,work,remove=false){
  const frag=document.createDocumentFragment();
  for(const row of rows){
   const el=document.createElement('div'),label=document.createElement('span');
   el.className='row';
   if(work)label.textContent=date(row[0]).slice(5)+'　'+(row[1]?'班 · ':'休 · ')+row[2];
   else{
    const moment=document.createElement('small');
    moment.textContent=eventDate(row);
    label.append(row[1]+' ',moment)
   }
   el.append(label);
   if(remove){
    const edit=document.createElement('button'),del=document.createElement('button');
    edit.type='button';edit.textContent='编辑';edit.className='calEdit';
    edit.setAttribute('aria-label','编辑 '+label.textContent);
    edit.onclick=()=>editEvent(row);
    del.className='calDanger';del.type='button';del.textContent='删除';
    del.setAttribute('aria-label','删除 '+label.textContent);
    del.onclick=()=>{if(confirm('删除「'+row[1]+'」的提醒（'+eventDate(row)+'）？'))save({events:data.events.filter(r=>r!==row)},'已删除该日期。')};
    el.append(edit,del)
   }
   frag.append(el)
  }
  root.replaceChildren(frag)
 }
 function showYear(){
  const y=current(),table=byYear(),built=data.builtIn.includes(y),ev=events();
  $('calDays').open=false;
  $('calEmpty').hidden=!!ev.length;
  const count=table?.days.length||0;
  $('calSource').textContent=!y?'等待校时':table?'已导入 · '+count+' 天':built?'内置':'周一至周五';
  $('calCoverage').textContent=!y?'校时后可更新本年调休表。':table?y+' 年按「'+table.label+'」执行，其他日期按周一至周五。':built?y+' 年使用内置中国大陆日历。':y+' 年没有调休记录，暂按周一至周五。';
  if(y)$('calDownload').href='https://raw.githubusercontent.com/NateScarlet/holiday-cn/master/'+y+'.json';
  else $('calDownload').removeAttribute('href');
  $('calDays').hidden=$('calClearDays').hidden=!table;
  $('calClearDays').textContent=built?'移除导入表，恢复内置':'移除导入表';
  $('calClearEvents').hidden=!ev.some(singleYear);
  $('calTotal').textContent=ev.length+' 条';
  list($('calDates'),table?.days||[],true);
  list($('calEventList'),ev,false,true);
  if(y&&editor.hidden){
   const lo=y+'-01-01';
   $('calWhen').min=lo;$('calWhen').max=y+'-12-31';
   $('calWhen').value=date(data.today)
  }
  msg()
 }
 function paint(next,resetCfg){
  check(next?.cfg&&Array.isArray(next.events)&&Array.isArray(next.years)&&Array.isArray(next.builtIn),'日历数据异常。');
  const prior=current();data=next;stale=false;
  if(prior!==current())closeEditor();
  const day=data.today;
  $('calendarState').textContent=day?'已校时':'等待校时';
  $('calDate').textContent=day?date(day)+'　星期'+'日一二三四五六'[new Date(stamp(String(day))).getUTCDay()]:'尚未取得本地时间';
  $('calLunar').textContent=[data.lunar,data.term].filter(Boolean).join(' · ');
  const work=data.years.find(r=>r.year===part(day))?.days.find(d=>d[0]===day);
  $('calSpecial').textContent=[data.holiday||(work&&(work[1]?'补班 · ':'放假 · ')+work[2]),...data.events.filter((d,i)=>data.due?.includes(i)||d[0]===day).map(d=>d[1])].filter(Boolean).join(' · ');
  showYear();
  if(!dirty||resetCfg)settings()
 }
 function error(e,id){
  if(e===401){authFail();return}
  const code=e?.status||e;
  if(code===409){stale=true;closePreview()}
  const value=e instanceof Error&&!['AbortError','TypeError'].includes(e.name)?e.message:'';
  msg(({400:'日历或提醒格式有误，请核对后重试。',409:'日历或全局音频已变化，请刷新后再操作。',413:'日历容量不足，请减少条目。',507:'日历未能写入，请先检查可用空间。'})[code]||value||'设备未确认，请检查连接并刷新。',true,id)
 }
 async function read(force=false){
  if(wait){again=true;return}
  if(!shown||staged)return;
  if(!online||busy||hold){again=true;return}
  if(force&&(dirty||!editor.hidden)&&!confirm('刷新将放弃未保存的提醒设置或日程，继续吗？'))return;
  wait=true;locks();
  try{
   const next=await get('/calendar',undefined,undefined,12000);
   if(!shown)return;
   if(force)closeEditor();
   paint(next,force)
  }catch(e){error(e)}
  finally{finish()}
 }
 function finish(){
  wait=false;locks();
 }
 function visible(on){
  if(shown===!!on)return;
  shown=!!on;
  if(!shown){
   request?.abort();request=null;again=false;closeLibrary();
   return
  }
  if(!staged&&!dirty&&editor.hidden)read();
  else locks()
 }
 async function save(diff,done){
  if(!shown||wait||busy||!online||!data)return;
  const notice=diff.cfg?'calAlertNotice':'calNotice';
  if(!diff.cfg&&!yearReady())return msg('请校时并刷新日历后再操作。',true);
  if(stale)return msg('请先点击顶部的刷新按钮，再重新设置。',true,notice);
  wait=true;locks();msg('正在保存…',false,notice);
  try{
   const {rev,cfg,years,events}=data;
   const payload={rev,cfg,years,events,...diff};
   if(events.some(e=>e[2])||payload.events.some(e=>e[2]))payload.annual=1;
   if(data.schedule===1)payload.schedule=1;
   if(Number.isInteger(data.soundRev))payload.soundRev=data.soundRev;
   check(payload.years.length<=8,'最多保留 8 年导入表，请先移除不再使用的年份。');
   check(payload.years.reduce((n,r)=>n+r.days.length,0)<=1500,'调休记录累计超过 1,500 天，请先移除较早的年份。');
   check(payload.events.length<=240,'最多保留 240 条提醒，请先删除部分日期。');
   check(size(JSON.stringify(payload))<=24192,'日历超过 24,192 字节，请精简后再保存。');
   const body=JSON.stringify(window.calendarInk?.(payload)||payload);
   check(size(body)<=24192,'日历字模过大，请减少条目后重试。');
   const result=await get('/calendar',body,undefined,16000);
   closePreview();
   if(diff.events)closeEditor();
   paint(result,!!diff.cfg);
   msg(done,false,notice)
  }catch(e){error(e,notice)}
  finally{finish()}
 }
 function applyDays(days,label){
  const y=current();
  const years=data.years.filter(r=>r.year!==y);
  years.push({year:y,label,days});years.sort((a,b)=>a.year-b.year);
  return save({years},y+' 年已更新，共 '+days.length+' 天。')
 }
 function applyEvents(rows,replace,edit=-1){
  const next=data.events.filter((r,i)=>i!==edit&&(!replace||!singleYear(r)));
  const seen=new Set(next.map(r=>JSON.stringify(r)));
  for(const row of rows){
   const key=JSON.stringify(row);
   if(!seen.has(key)){seen.add(key);next.push(row)}
  }
  next.sort((a,b)=>a[0]-b[0]);
  return save({events:next},'已保存，本年共 '+next.filter(visibleEvent).length+' 条日程。')
 }
 $('calReload').onclick=()=>read(true);
 $('calUpdate').onclick=async()=>{
  if(wait||!data||busy||!yearReady())return;
  const y=current();
  if(byYear()&&!confirm('用中国大陆 '+y+' 年安排替换该年已导入的调休表？其他年份与提醒不变。'))return;
  wait=true;locks();msg('正在获取 '+y+' 年调休表，需手机或电脑联网…');
  request=new AbortController();
  let rows;
  try{rows=await annual(y,request.signal)}
  catch(e){error(e)}
  finally{request=null;finish()}
  if(rows&&shown&&y===current())await applyDays(rows,'中国大陆')
 };
 function pick(work){
  importWork=work;file.value='';file.click()
 }
 $('calImport').onclick=()=>pick(true);
 $('calEventImport').onclick=()=>pick(false);
 file.onchange=async()=>{
  const f=file.files[0],work=importWork,y=current();
  if(!f||!shown||wait||!data)return;
  wait=true;locks();msg();
  try{
   check(f.size<=2097152,'文件超过 2 MiB，请导出较小的全年日历。');
   const raw=new TextDecoder('utf-8',{fatal:true}).decode(await f.arrayBuffer());
   const {rows,skipped,shortened}=parse(raw,y,work);
   if(!shown||y!==current()||page!==(work?'calWork':'calEvents'))return;
   const on=rows.filter(r=>r[1]===1).length;
   staged={rows,work,label:/^\s*\{/.test(raw)?'年度 JSON':'导入日历'};
   $('calPreviewTitle').textContent=y+' 年 · '+(work?'放假 '+(rows.length-on)+' 天 · 上班 '+on+' 天':rows.length+' 条提醒');
   $('calPreviewHint').textContent=(work?'将整年替换。含「补班」「上班」等字样按工作日，其余全天事件按放假。请确认完整、准确再写入。':'合并会去重，替换只清空本年单次提醒。每月及每年重复的日程均会保留。')+(skipped?' 已忽略 '+skipped+' 条非全天、取消或无标题的事件。':'')+(shortened?' 已缩短 '+shortened+' 个超长标题，请检查。':'');
   $('calMerge').hidden=work;
   $('calReplace').textContent=work?'确认替换全年':'替换';
   list($('calPreviewList'),rows,work);
   $(page).append(preview);$(page).classList.add('importing');preview.hidden=false;
   renderPage();$('calPreviewTitle').focus({preventScroll:true});
   preview.scrollIntoView({block:'nearest'})
  }catch(e){error(e instanceof TypeError?Error('请提供 UTF-8 编码的日历文件。'):e)}
  finally{finish()}
 };
 $('calReplace').onclick=()=>staged.work?applyDays(staged.rows,staged.label):applyEvents(staged.rows,true);
 $('calMerge').onclick=()=>applyEvents(staged.rows,false);
 $('calBack').onclick=()=>{closePreview();msg();locks();$(page==='calWork'?'calImport':'calEventImport').focus({preventScroll:true})};
 $('calClearDays').onclick=()=>{
  if(confirm('移除 '+current()+' 年导入表？如无内置日历，法定工作日将按周一至周五。'))
   save({years:data.years.filter(r=>r.year!==current())},'已移除该年度导入表。')
 };
 $('calClearEvents').onclick=()=>{
  if(confirm('删除 '+current()+' 年全部单次提醒？每月及每年重复的日程、其他年份及闹钟不变。'))applyEvents([],true)
 };
 function choices(node,count,label,value){
  const lunar=repeat.value==='lunar';
  node.replaceChildren(...Array.from({length:count},(_,i)=>new Option(label(i+1,lunar),i+1)));
  node.value=Math.min(count,value)
 }
 function drawDays(n){
  const lunar=repeat.value==='lunar',last=lunar?30:repeat.value==='month'?31:new Date(Date.UTC(2000,+month.value,0)).getUTCDate();
  choices(day,last,dayName,n);
  dateHint()
 }
 function dateHint(){
  $('calRule').textContent=repeat.value==='month'?(+day.value>28?'没有这一天的月份改在当月最后一天提醒，下个月仍按原日期。':'每月这一天提醒，时间在「提醒」里设置。'):repeat.value==='lunar'?'按普通月提醒一次，闰月不重复。小月的三十改在廿九提醒。支持 2020–2050 年。':+month.value===2&&+day.value===29?'非闰年在 2 月 28 日提醒。':''
 }
 function drawDate(md){
  const recurring=repeat.value!=='once';
  $('calOnce').hidden=recurring;$('calAnnual').hidden=!recurring;
  if(recurring){
   const monthly=repeat.value==='month';
   month.hidden=monthly;
   $('calDateLabel').textContent=monthly?'每月几日':'每年日期';
   $('calDateLabel').htmlFor=monthly?'calDay':'calMonth';
   choices(month,12,monthName,Math.floor(md/100)||Math.floor(data.today/100)%100);
   drawDays(md%100)
  }
 }
 repeat.onchange=()=>{
  const prior=+when.value.replace(/-/g,'')||data.today;
  drawDate($('calAnnual').hidden?prior%10000:+month.value*100+(+day.value))
 };
 month.onchange=()=>drawDays(+day.value);
 day.onchange=dateHint;
 function editEvent(row){
  editing=row?data.events.indexOf(row):-1;
  editor.hidden=false;$('calBrowse').hidden=true;
  $('calName').value=row?.[1]||'';
  repeat.value=row?.[2]||'once';
  when.value=date(row&&!row[2]?row[0]:data.today);
  drawDate((row?.[0]||data.today)%10000);
  msg();renderPage();locks();repeat.focus()
 }
 $('calNew').onclick=()=>editEvent();
 $('calCancel').onclick=()=>{closeEditor();msg();locks();$('calNew').focus({preventScroll:true})};
 editor.onkeydown=e=>{
  if(e.isComposing)return;
  if(e.key==='Escape')$('calCancel').click();
  if(e.key==='Enter'&&e.target===$('calName'))$('calAdd').click()
 };
 $('calAdd').onclick=()=>{
  try{
   const name=title($('calName').value),mode=repeat.value;
   let row;
   if(mode==='once'){
    check(when.checkValidity(),'请选择 '+current()+' 年的日期。');
    const n=compact(stamp(when.value.replace(/-/g,'')));check(part(n)===current(),'请核对年份。');
    row=[n,name]
   }else{
    check(mode!=='lunar'||current()>=2020&&current()<=2050,'农历仅支持 2020–2050 年。');
    row=[mode==='month'?+day.value:+month.value*100+(+day.value),name,mode]
   }
   check(!data.events.some((r,i)=>i!==editing&&JSON.stringify(r)===JSON.stringify(row)),'这一天已有同名日程。');
   applyEvents([row],false,editing)
  }catch(e){error(e)}
 };
 for(const id of Object.values(toggles))$(id).onclick=()=>{
  const next=$(id).getAttribute('aria-checked')!=='true';$(id).setAttribute('aria-checked',String(next));
  if(id==='calEnabled'){$('calOptions').hidden=!next;if(!next)closeLibrary()}
  changed()
 };
 $('calTime').oninput=changed;
 $('calSave').onclick=()=>{
  const cfg={},time=$('calTime');
  for(const [k,id] of Object.entries(toggles))cfg[k]=$(id).getAttribute('aria-checked')==='true';
  if(cfg.enabled&&!Object.keys(cfg).some(k=>k!=='enabled'&&cfg[k]))return msg('请至少开启一个提醒类别。',true,'calAlertNotice');
  if(!time.checkValidity()||!Number.isInteger(time.valueAsNumber/60000))return msg('请选择有效的提醒时间。',true,'calAlertNotice');
  const gone=Object.keys(items).find(missing);
  if(gone)return msg('「'+$(toggles[gone]).getAttribute('aria-label')+'」的音效已变化，请更换或移除。',true,'calAlertNotice');
  cfg.minute=time.valueAsNumber/60000;
  const warning=picker.speechError();
  if(warning)return msg(warning,true,'calAlertNotice');
  cfg.clips={...refs};cfg.radios={...picker.radios};
  if(picker.voiced())cfg.tts=picker.values();
  save({cfg},'提醒设置已保存。')
 };
 return {visible,locks,refresh:()=>read(true),covered:y=>data?.years.some(r=>r.year===y)}
})();
