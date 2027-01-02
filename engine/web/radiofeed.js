// 电台目录是数据。解析时只读文本，不执行标签、不访问台站地址。
window.radioFeed=(()=>{
 const limit=256*1024,encoder=new TextEncoder();
 const categories=['新闻','音乐','交通','故事','戏曲','财经','英语','国际','少儿','知识','体育','生活','电视伴音','综合','其他'];
 const chars=new Map('國国 聲声 廣广 電电 樂乐 臺台 灣湾 聞闻 華华 語语 綜综 經经 濟济 財财 資资 訊讯 網网 體体 環环 際际 東东 門门 鄉乡 陽阳 風风 頻频 區区 亞亚 兒儿 學学 時时 氣气 視视 說说 書书 頭头 愛爱 話话 歷历 劇剧 藝艺 講讲 評评 歡欢 懷怀 粵粤 縣县 廈厦 雲云 漢汉 戲戏 動动 態态 聯联 龍龙 濤涛 師师 夢梦 車车 療疗 會会 頌颂 轉转 讀读 輕轻 張张 臨临 瀋沈 報报 鎮镇 慶庆 飛飞 聽听 長长 蘇苏 馬马 隴陇 寧宁 瀾澜 賽赛 韻韵 簡简 與与 錄录 錢钱 務务 曉晓 島岛 遊游 調调 總总 費费 點点 霧雾 對对 維维 發发 證证 歲岁 運运 閱阅 專专 帶带'.split(' ').map(p=>[p[0],p[1]]));
 const fold=s=>s.normalize('NFKC').toLowerCase().replace(/[\u3400-\u9fff]/g,c=>chars.get(c)||c);
 const rules=[
  ['英语',/英语|英文|听力|english|bbc world service|china plus/],
  ['少儿',/少儿|青少|儿童|亲子|宝宝|童话|kids|junior/],
  ['新闻',/中国之声|新闻|快讯|时事|资讯|台海之声|星岛|news|\bcnr[- ]?1\b/],
  ['戏曲',/曲艺|戏曲|戏剧|黄梅戏|京剧|越剧|豫剧|粤剧|相声|评弹|德云社/],
  ['故事',/故事|剧场|广播剧|小说|评书|长书|有声书|推理|悬疑|恐怖|历史档案|刑警|story|drama|fiction/],
  ['财经',/财经|经济|股市|金融|证券|商业|财富|business|finance/],
  ['交通',/交通|汽车|路况|私家车|高速|车友|铁路|警察|traffic/],
  ['体育',/体育|奥林匹克|赛事|sport/],
  ['音乐',/音乐|乐曲|爱乐|音悦|金曲|老歌|热歌|流行|古典|民谣|爵士|歌曲|摇滚|怀旧|动感101|飞扬971|天籁|巴赫|贝多芬|亚洲经典|经典fm|music|jazz|concert|hits|classical|remix|folk|beats|pop\b|\bdj\b/],
  ['知识',/气象|天气|科教|科普|科技|教育|知识|人文|读书|课程|讲座|学习|纪实|历史|纪录|documentary/],
  ['国际',/国际|环球|海外|美国之音|澳洲|澳华|马来西亚|旧金山|纽约|西班牙|意大利|新西兰|塞浦路斯|自由亚洲|rfi|voa|cgtn|nhk|\bkbs\b|cri|world|vancouver/],
  ['生活',/生活|健康|都市|旅游|情感|老年|家庭|环保|卫生|乡村|农业|女性|health/],
  ['电视伴音',/伴音|卫视|电视|cctv|cetv/],
  ['综合',/综合|文艺|之声|广播|电台|调频|中波|之音|普通话|联播网|广播网|radio|fm\b|fm\d|cnr-/]
 ];
 function infer(name){
  const key=fold(name);
  return rules.find(([,re])=>re.test(key))?.[0]||'其他'
 }
 // 与 Endpoint::parse 一致。保留路径大小写、端口和鉴权查询串，不用 URL 重写台站签名。
 function urlKey(url){
  if(url.length>320||/[^\x21-\x7e]|[#\\]/.test(url))return '';
  const m=/^(https?:\/\/)([a-z0-9.-]{1,253})(?::(\d{1,5}))?([/?].*)?$/i.exec(url);
  if(!m||m[3]&&(+m[3]===0||+m[3]>65535))return '';
  return m[1].toLowerCase()+m[2].toLowerCase()+url.slice(m[1].length+m[2].length)
 }
 // 取双引号外的第一个逗号，防止台标属性或台名中的逗号打乱配对。
 function fields(info){
  let quoted=false,i=0;
  for(;i<info.length;i++){
   if(info[i]==='"')quoted=!quoted;
   if(info[i]===','&&!quoted)break
  }
  const attrs=info.slice(0,i);
  const attr=key=>{
   const a=new RegExp('(?:^|\\s)'+key+'\\s*=\\s*(?:"([^"]*)"|\\x27([^\\x27]*)\\x27|([^\\s]+))','i').exec(attrs);
   return (a&&(a[1]||a[2]||a[3])||'').trim()
  };
  return {name:info.slice(i+1).trim()||attr('tvg-name'),group:attr('group-title'),id:attr('tvg-id')}
 }
 function parse(text){
  if(typeof text!=='string'||!text.trim())throw Error('订阅内容为空，请稍后重试。');
  if(text.length>limit||encoder.encode(text).length>limit)throw Error('订阅清单超过 256 KiB。');
  if(/[\0\ufffd]|[\ud800-\udfff]/u.test(text))throw Error('订阅文本损坏或不是 UTF-8。');
  if(!/^\s*#(?:EXTM3U(?:\s|$)|EXTINF:)/i.test(text))throw Error('返回内容不是 M3U 电台目录。');
  const items=[],seen=new Set();
  let skipped=0,duplicates=0,info=null,group='';
  const clean=s=>s.replace(/[\x00-\x1f\x7f]/g,' ').trim();
  const lines=/[^\r\n]+/g;
  let m;
  while((m=lines.exec(text))){
   const line=m[0].trim();
   if(!line)continue;
   if(line[0]==='#'){
    if(/^#EXT-X-/i.test(line))throw Error('这是 HLS 直播清单，请用「添加电台」直接播放。');
    if(/^#EXTINF:/i.test(line)){
     if(info){skipped++;group=''}
     info=fields(line.slice(8))
    }else if(/^#EXTGRP:/i.test(line))group=line.slice(8).trim();
    continue
   }
   // 片段标识符只供浏览器使用，不会发往直播服务器。保留 %23 和查询串。
   const url=line.split('#',1)[0];
   const key=urlKey(url),name=clean(info?.name||''),id=info?.id||'';
   const type=clean(info?.group||group);
   info=null;group='';
   if(!key||!name){skipped++;continue}
   if(seen.has(key)){duplicates++;continue}
   seen.add(key);
   items.push({name,url,category:type&&type!=='全部'?type:infer(name),id})
  }
  if(info)throw Error('订阅未下载完整，最后一条缺少地址。');
  if(!items.length)throw Error('订阅中没有可用的 HTTP 或 HTTPS 电台。');
  return {items,skipped,duplicates}
 }
 const compact=s=>s.replace(/[\s·._-]/g,'');
 function match(item,query){
  if(!query?.trim())return true;
  const {name='',category='',url='',id=''}=item;
  const key=compact(fold([name,category,id,url].join('|')));
  return fold(query).trim().split(/\s+/).every(word=>{
   const part=compact(word);
   if(key.includes(part))return true;
   // 例如「江苏音乐」也能找到归类为音乐的「江苏经典流行音乐广播」。
   const kind=compact(fold(category));
   return kind&&part.endsWith(kind)&&key.includes(part.slice(0,-kind.length))
  })
 }
 function saveName(item){
  const {name,category}=item;
  const base=window.boxRadioCategories||['英语','国际','新闻','音乐','故事','知识','其他'];
  const kind=base.includes(category)?category:infer(name);
  const full=base.includes(kind)&&kind!=='其他'&&!name.startsWith(kind+'·')?kind+'·'+name:name;
  if(encoder.encode(full).length<=48)return full;
  if(encoder.encode(name).length<=48)return name;
  let result='',used=0;
  for(const c of name){
   used+=encoder.encode(c).length;
   if(used>45)break;
   result+=c
  }
  return result.trimEnd()+'…'
 }
 return {categories,parse,match,saveName}
})();
