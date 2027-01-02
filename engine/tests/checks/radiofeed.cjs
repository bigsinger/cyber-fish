// node engine/tests/checks/radiofeed.cjs [下载到本地的订阅文件]
// 只解析文本。测试中不会访问节目地址，也不需要接设备。
'use strict';
const assert=require('node:assert/strict'),fs=require('node:fs');
global.window={};
require('../../web/radiofeed.js');
const {parse,match,saveName,categories}=window.radioFeed;
const row=(s,u)=>'#EXTINF:-1,'+s+'\n'+u;
const feed=rows=>'\ufeff#EXTM3U x-tvg-url="https://bogus.invalid/list.xml"\r\n'+rows.join('\r\n');
const same='中国之声',first='http://station.invalid/a?id=abc%23&sig=foo%2F';
const {items,duplicates,skipped}=parse(feed([
 '#EXTINF:-1 tvg-id="cnr-1" tvg-logo="1,2",CNR-1 中国之声\n# Comment\n'+first,
 row(same,'http://STATION.invalid/a?id=abc%23&sig=foo%2F#foo'),
 row(same,'https://station.invalid/a?id=abc%23&sig=foo%2F'),
 row(same,'http://station.invalid/A?id=abc%23&sig=foo%2F'),
 '#EXTINF:-1 group-title="新闻,访谈",晚间访谈, 周末\n#EXTGRP:后备分组\nhttps://a.invalid/live',
 '#EXTINF:-1 tvg-name="广东交通广播",\n#EXTGRP:通勤\nhttp://b.invalid:65535/abc.mp3',
 '#EXTINF:-1,江苏经典流行音乐广播（HLS）\nhttp://radio.invalid:8000/a',
 '#EXTINF:-1,臺灣廣播電臺\nhttp://e.invalid/live',
 '#EXTINF:-1,儿童故事广播\nhttp://f.invalid/abc',
 '#EXTINF:-1,<img src=x onerror="throw 1">\nhttp://g.invalid/m3u#?.mp3',
 row('缺少地址',''),
 row('无效协议','javascript:alert("denied")'),
 row('内含空白','https://bad.invalid/a b'),
 row('超出长度','http://bad.invalid/'+'x'.repeat(301+1)),
 row('端口号越界','http://bad.invalid:65536/'),
 row('无效端口','http://bad.invalid:0/'),
 row('包含账户','http://user:password@bad.invalid/'),
 row('转义符','http://bad.invalid/\\abc'),
 row('','http://bad.invalid/unknown')
]));
assert.equal(items.length,9);
assert.equal(duplicates,1);
assert.equal(skipped,9);
assert.equal(items[0].url,first);
assert.equal(items[0].category,'新闻');
assert.equal(items[3].name,'晚间访谈, 周末');
assert.equal(items[3].category,'新闻,访谈');
assert.equal(items[4].category,'通勤');
assert.equal(items[4].name,'广东交通广播');
assert.equal(items[5].category,'音乐');
assert.equal(items[7].category,'少儿');
assert.equal(items[8].url,'http://g.invalid/m3u');
assert.equal(items[8].name,'<img src=x onerror="throw 1">');
assert.equal(saveName(items[0]),'新闻·CNR-1 中国之声');
assert.equal(saveName({name:'音乐·好声音',category:'音乐'}),'音乐·好声音');
for(const [q,n] of [['',9],['中国之声',3],['中国 之聲',3],[' 新闻 cnr1',1],['ＦＭ',0],
                    ['江苏音乐',1],['經典  ＨＬＳ',1],['台湾广播',1],['中国 交通',0]]){
 assert.equal(items.filter(i=>match(i,q)).length,n,q)
}
assert.equal(match({name:'北京交通广播'},'北京交通'),true);
assert.equal(match({name:'北京交通广播'},'上海'),false);
assert.equal(match({name:'ＦＭ １０１.７',url:'https://host.invalid/radio'},'fm101.7'),true);
assert.equal(match({name:'慢速英语',id:11},'慢速英语'),true);
for(const name of ['𠮷🎵中文'.repeat(10),'少儿故事'.repeat(4),'a'.repeat(60)]){
 const result=saveName({name,category:'故事'});
 assert.ok(Buffer.byteLength(result)<=48);
 assert.equal(Buffer.from(result).toString(),result);
 assert.ok(!result.includes('�'))
}
for(const text of ['',null,'<html>错误页</html>','#EXTM3U\n#EXT-X-STREAM-INF:BANDWIDTH=1234\nhttp://tv.invalid/stream',
 '#EXTM3U\n#EXT-X-TARGETDURATION:4\n#EXTINF:4,\nclip.ts',feed([row('abc','ftp://not-radio.invalid')]),
 feed([row('a',first),'#EXTINF:-1,截断']),feed([row('a\0b',first)]),feed([row('坏�',first)]),
 feed([row('台'.repeat(90000),first)])]){
 assert.throws(()=>parse(text),Error)
}
const many=Array.from({length:710},(_,i)=>row('测试'+i,'http://stream.invalid/live/'+i));
assert.equal(parse(feed(many)).items.length,710);
if(process.argv[2]){
 const list=parse(fs.readFileSync(process.argv[2],'utf8'));
 const groups=new Map();
 for(const item of list.items){
  assert.ok(item.name&&item.category&&item.url.length<=320);
  assert.ok(Buffer.byteLength(saveName(item))<=48);
  groups.set(item.category,(groups.get(item.category)||0)+1)
 }
 assert.equal(groups.size,[...groups.keys()].filter(Boolean).length);
 console.log(list.items.length,'条',groups.size,'类，跳过',list.skipped,'条，重复',list.duplicates,'条');
 console.log('中国之声匹配数',list.items.filter(item=>match(item,'中国之声')).length)
}
assert.equal(new Set(categories).size,categories.length);
console.log('订阅解析、同名多源、分类、搜索、收藏名与无效输入测试通过。');
