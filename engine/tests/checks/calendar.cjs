// node engine/tests/checks/calendar.cjs。直接运行固件的离线日历解析代码。
'use strict';
const fs=require('node:fs'),assert=require('node:assert/strict'),path=require('node:path');
const js=fs.readFileSync(path.resolve(__dirname,'../../web/calendar.js'),'utf8');
const {parse,title}=Function(js.split('const calendarUI=')[0]+';return calendarFiles')();
const wrap=events=>['BEGIN:VCALENDAR','VERSION:2.0',...events,'END:VCALENDAR'].join('\r\n');
const event=(start,end,name,other='')=>['BEGIN:VEVENT','DTSTART;VALUE=DATE:'+start,
 end?'DTEND;VALUE=DATE:'+end:'','SUMMARY:'+name,other,'END:VEVENT'].filter(Boolean).join('\r\n');
const source=wrap([
 'BEGIN:VTIMEZONE\nTZID:Asia/Shanghai\nBEGIN:STANDARD\nDTSTART:19700101T000000\nEND:STANDARD\nEND:VTIMEZONE',
 event('20251231','20260103','跨年'),
 event('20260102','','临时补班'),
 event('20260102','','假期延长'),
 event('20260105','','节日\\,快乐\\;祝福\\n顺\\'+'\\利'),
 event('20260106','','折行\r\n 内容'),
 event('20260701','','取消','STATUS:CANCELLED'),
 event('20260701T104500Z','','会议'),
 event('20260401','','提醒','BEGIN:VALARM\nSUMMARY:忽略\nEND:VALARM'),
 event('20260218','','两天','DURATION:P2D'),
 event('20261231','20270102','跨到次年')
]);
const cal=parse('\ufeff'+source,2026,true);
assert.deepEqual(cal.rows,[[20260101,0,'跨年'],[20260102,1,'临时补班'],[20260105,0,'节日,快乐;祝福 顺\\利'],
 [20260106,0,'折行内容'],[20260218,0,'两天'],[20260219,0,'两天'],[20260401,0,'提醒'],[20261231,0,'跨到次年']]);
assert.equal(cal.skipped,2);
assert.deepEqual(parse(source,2027,false).rows,[[20270101,'跨到次年']]);
assert.equal(parse(source,2026,false).rows.filter(x=>x[0]===20260102).length,3);
const annual=wrap([
 event('20220201','','生日','RRULE:FREQ=YEARLY;COUNT=5'),
 event('20221231','20230102','跨年','RRULE:FREQ=YEARLY;INTERVAL=3'),
 event('20241231','','旧','RRULE:FREQ=YEARLY;UNTIL=20251231'),
 event('20221201','','排除','RRULE:FREQ=YEARLY\nEXDATE;VALUE=DATE:20261201'),
 event('20240101','','附加','RDATE;VALUE=DATE:20260301,20270301'),
 event('20241128','','十一月第四个周四','RRULE:FREQ=YEARLY;BYMONTH=11;BYDAY=4TH'),
 event('20230228','','二月末','RRULE:FREQ=YEARLY;BYMONTH=2;BYMONTHDAY=-1'),
 event('20240229','','闰日','RRULE:FREQ=YEARLY;COUNT=2')]);
assert.deepEqual(parse(annual,2026,false).rows,[[20260101,'跨年'],[20260201,'生日'],[20260228,'二月末'],[20260301,'附加'],[20261126,'十一月第四个周四']]);
assert.deepEqual(parse(annual,2028,false).rows.filter(r=>r[0]===20280229),[[20280229,'二月末'],[20280229,'闰日']]);
const days=[{date:'2026-01-02',name:'甲',isOffDay:true},{date:'2026-01-04',name:'甲',isOffDay:false}];
const cn=JSON.stringify({year:2026,days});
assert.deepEqual(parse(cn,2026,true).rows,[[20260102,0,'甲'],[20260104,1,'甲']]);
assert.throws(()=>parse(cn,2026,true,true));
assert.throws(()=>parse(cn,2025,true));
assert.throws(()=>parse(cn.replace('01-04','02-29'),2026,true));
assert.throws(()=>parse(cn.replace('false','0'),2026,true));
assert.throws(()=>parse('你好',2026,true));
for(const rule of ['FREQ=MONTHLY','FREQ=YEARLY;BYDAY=TH','FREQ=YEARLY;INTERVAL=0','FREQ=YEARLY;BYDAY=4TH;BYMONTH=1','FREQ=YEARLY;BYMONTHDAY=4,5'])
 assert.throws(()=>parse(wrap([event('20260101','','甲','RRULE:'+rule)]),2026,false));
assert.throws(()=>parse(wrap([event('20260101','20260101','不是全天')]),2026,true));
assert.throws(()=>parse(wrap([event('20260229','','不是闰年')]),2026,true));
assert.throws(()=>title('一'.repeat(17)));
assert.throws(()=>title(''));
assert.equal(title('一'.repeat(16)),'一'.repeat(16));
console.log('日历解析通过 · 调休、跨年、冲突、折行、转义、全天筛选、闰日、重复、例外与容量');
