#pragma once
#include <atomic>
#define CAL_API __attribute__((noinline,noclone,used))
#define CAL_DATA __attribute__((section(".rodata.cbcalendar.tables"),used))
#include "plan.h"
#include "journal.h"

// 插件之间不直跳 XIP 地址。原生服务的状态由始终驻留的宿主在主循环读取。
namespace calendarAudio {
#ifdef CYBERBOX_VOICE
#define CYBERBOX_CALENDAR_SPEECH 1
// 只有宿主跨服务派发，日历插件从不调用其他插件映射区的函数。
struct Speech { bool active,alarm;unsigned kind;uint32_t until; };
static Speech speech{};
static bool speechActive(){return speech.active;}
static __attribute__((noinline,noclone)) void cancelSpeech(){
    if(speech.active){speech.active=false;speechBridge::cancel();}
}
static __attribute__((noinline,noclone)) bool speak(const char *text,bool alarm,unsigned kind,uint32_t now){
    if(!text||!*text||speech.active||!speechBridge::available()||!speechBridge::request(text,alarm))return false;
    speech={true,alarm,kind,now+45000u};return true;
}
static __attribute__((noinline,noclone)) int speechPoll(uint32_t now){
    int result=speechBridge::poll();
    if(result!=1)speech.active=false;
    else if(int32_t(now-speech.until)>=0){cancelSpeech();return -1;}
    return result;
}
#endif
static __attribute__((noinline,noclone)) bool occupied(){
    return (services::radio()&&boxRadio::busy())||(services::voice()&&boxVoice::active());
}
}
namespace boxCalendar {
// 只有 HTTP 服务线程发布新表；主循环在帧边界接管。HTTP 请求与原生插件卸载串行。
static std::atomic<Table*> published{nullptr};
static std::atomic<bool> pending{false};
static Table *live;
static Journal journal;
static Date today;
static int32_t lastMinute=-1,lastReminder=-1;
static uint32_t began,lastCardTick;
static unsigned cards;
static const char *titles[8];
static Kind categories[8];
static unsigned offered;
static bool announce;
static_assert(boxSound::Custom==11&&boxSound::count==31&&boxSound::SceneEnd==34,"calendar clip IDs");
static bool available(int id){
    return id>=0&&id<int(boxSound::SceneEnd)&&boxSound::availableSound(id)&&
        (id>=int(boxSound::count)||!(packages::privateMask(true)&(1u<<id)));
}
static uint32_t tag(int id){
    return id>=boxSound::Custom&&id<int(boxSound::count)?boxFiles::entry(id-boxSound::Custom).check:0;
}
static int soundRevision(){
    uint32_t marks[boxSound::count-boxSound::Custom]={};
    for(unsigned i=boxSound::Custom;i<boxSound::count;++i)
        if(available(i))marks[i-boxSound::Custom]=tag(i);
    return int(servicebank::io::crc(0,marks,sizeof(marks))&0x7fffffffu);
}
static int resolved(const Table &t,unsigned k){
    const int id=t.cfg.clips[k];
    return available(id)&&tag(id)==t.audio[k]?id:-1;
}
static bool attach(Table &t,bool migrating){
    for(unsigned k=0;k<Types;++k){
        const int id=t.cfg.clips[k];
        if(id<0)continue;
        if(!available(id)){
            if(!migrating)return false;
            // 旧档只记槽号。若旧文件已经无效，不能在未来重新占用槽位时生效。
            t.audio[k]=0;
        }else t.audio[k]=tag(id);
    }
    t.identified=true;return true;
}
static CAL_API bool init(bool enable){
    if(!enable){
#ifdef CYBERBOX_CALENDAR_STREAM
        calendarAudio::cancel();
#endif
#ifdef CYBERBOX_CALENDAR_SPEECH
        calendarAudio::cancelSpeech();
#endif
        if(boxSound::isRinging())boxSound::stop();
        boxSound::cancelAlarms((1u<<alarmPlan::limit)-1);
        auto *p=published.exchange(nullptr);
        if(p!=live)free(p);
        free(live);live=nullptr;pending=false;
    }else{
        auto *table=(Table*)ps_malloc(sizeof(Table));
        char *buffer=(char*)ps_malloc(maxStored+1);
        bool ok=table&&buffer&&journal.load(*table,buffer);
        if(ok&&table->cfg.uploads()&&!table->identified){
            attach(*table,true);
            auto *scratch=servicebank::io::allocate();
            ok=scratch&&journal.migrate(*table,buffer,scratch);
            if(scratch)servicebank::io::release(scratch);
        }
        free(buffer);
        if(!ok){free(table);return false;}
        live=table;published.store(table);
    }
    boxSound::calendar=alarmPlan::Calendar{};
    cards=0;announce=false;lastMinute=-1;
    return true;
}

static const char *localHoliday(int date){
    auto &c=workdays::calendars[date/10000-workdays::firstYear];
    int md=date%10000;
    for(auto day:c.shifts)if(md==day)return "调休上班";
    const char *names[]={"元旦","春节","清明节","劳动节","端午节","中秋节","国庆节"};
    for(unsigned i=0;i<7;i++){
        auto h=c.holidays[i];
        if(md>=h.start&&md<=h.end)return h.start==1001?"国庆节":names[i];
    }
    return nullptr;
}
static const char *holidayName(const Table &t,int date){
    if(!date)return "";
    bool overrideYear;
    auto day=t.find(date,overrideYear);
    if(day)return day->work?"调休上班":day->title;
    if(!overrideYear&&workdays::covered(date/10000)){
        auto name=localHoliday(date);
        if(name)return name;
    }
    return "";
}
static void add(const char *title,Kind kind){
    if(!title||!*title||cards>=8)return;
    // 同一标题只合并声音也相同的条目，避免一个分类吞掉另一个分类的提示音。
    for(unsigned i=0;i<cards;i++)if(!strcmp(titles[i],title)&&
        (categories[i]==kind||(resolved(*live,categories[i])==resolved(*live,kind)&&
                               live->cfg.radios[categories[i]]==live->cfg.radios[kind]&&
                               !strcmp(live->cfg.speech[categories[i]],live->cfg.speech[kind]))))return;
    categories[cards]=kind;titles[cards++]=title;
}
static bool advance(int32_t local){
    const bool changed=pending.load();
    if(!changed&&local==lastMinute)return false;
    if(changed){
        Table *old=live;
        live=published.load();
        cards=0;announce=false;
        free(old);
        pending.store(false);
    }
    lastMinute=local;
    today.set(local);
    if(!today.date)return false;
    boxSound::calendar.work=live->working(today.date,today.wday);
    auto &cfg=live->cfg;
    if(cfg.enabled&&local%1440==cfg.minute&&today.date!=lastReminder){
        lastReminder=today.date;
        cards=0;
        const char *holiday=cfg.holiday?holidayName(*live,today.date):"";
        const bool lunar=cfg.lunar&&(today.lunarDay==1||today.lunarDay==15);
        // 保证多条纪念日不会挤掉今天的其他类别。每类最多发声一次。
        const unsigned capacity=8-(*holiday!=0)-(cfg.terms&&*today.term)-lunar;
        if(cfg.events)for(unsigned i=0;i<live->nEvents&&cards<capacity;i++){
            auto &e=live->events[i];
            if(today.matches(e))add(e.title,Events);
        }
        add(holiday,Holiday);
        if(cfg.terms)add(today.term,Terms);
        if(lunar)add(today.lunar,Lunar);
        announce=cards!=0;
    }
    return changed;
}
static void notify(uint32_t now){
#ifdef CYBERBOX_CALENDAR_SPEECH
    auto &voice=calendarAudio::speech;
    if(voice.active&&!voice.alarm){
        if(!cards||announce||panelPaused()||quiet::state.mute||boxVoice::powerOff.load()){
            calendarAudio::cancelSpeech();
        }else{
            const int result=calendarAudio::speechPoll(now);
            began+=now-lastCardTick;lastCardTick=now;
            if(result==1)return;
            if(result==-1&&!boxSound::isRinging()&&!boxSound::running&&
               !speakerDriver::playing()&&!calendarAudio::occupied()){
                int fallback=resolved(*live,voice.kind);
                if(fallback>=0)boxSound::command(19,unsigned(fallback));
            }
        }
    }
#endif
#ifdef CYBERBOX_CALENDAR_STREAM
    auto &s=calendarAudio::stream;
    if(s.active&&!s.alarm){
        if(!cards||announce||panelPaused()||quiet::state.mute||boxVoice::powerOff.load()){
            calendarAudio::cancel();
        }else{
            const auto result=calendarAudio::poll(now);
            // 一类只播放一次。在播放期间保持当前提醒卡，不漏报后面的类别。
            began+=now-lastCardTick;lastCardTick=now;
            if(result==calendarAudio::Active)return;
            calendarAudio::cancel();
            if(result==calendarAudio::Failed&&!boxSound::isRinging()&&!boxSound::running&&
               !speakerDriver::playing()&&!calendarAudio::occupied()){
                int fallback=resolved(*live,s.kind);
                if(fallback>=0)boxSound::command(19,unsigned(fallback));
            }
        }
    }
#endif
    if(!cards)return;
    if(announce){announce=false;began=now;offered=0;}
    if(panelPaused()||quiet::state.mute||boxVoice::powerOff.load()){
        cards=0;return;
    }
    const unsigned index=(now-began)/8000u;
    if(index>=cards){cards=0;return;}
    const unsigned kind=categories[index];
    const char *say=live->cfg.speech[kind];
    // 自定义模板中的标题依日程变化，必须逐条朗读。同类固定提示仍只播一次。
    const char *mark=strstr(say,"{标题}");
    const unsigned bit=1u<<(mark?Types+index:kind);
    if(offered&bit)return;
    offered|=bit;
    const int clip=resolved(*live,kind);
    if(boxSound::isRinging()||boxSound::running||speakerDriver::playing()||calendarAudio::occupied())return;
#ifdef CYBERBOX_CALENDAR_SPEECH
    if(*say){
        char expanded[145];
        if(mark){
            const auto n=unsigned(mark-say);
            memcpy(expanded,say,n);
            snprintf(expanded+n,sizeof expanded-n,"%s%s",titles[index],mark+strlen("{标题}"));
            say=expanded;
        }
        if(calendarAudio::speak(say,false,kind,now)){lastCardTick=now;return;}
    }
#endif
#ifdef CYBERBOX_CALENDAR_STREAM
    if(calendarAudio::begin(live->cfg.radios[kind],false,kind,60,now)){
        lastCardTick=now;return;
    }
#endif
    if(clip>=0)boxSound::command(19,unsigned(clip));
}
#include "ring.h"

static const Glyph *lookup(unsigned code){
    for(auto &g:font)if(g.cp==code)return &g;
    for(unsigned i=0;i<live->nGlyph;i++)if(live->ink[i].cp==code)return live->ink+i;
    return nullptr;
}
static CAL_API void overlay(uint16_t *pixels){
    if(drawSilentAlarm(pixels))return;
    if(!cards||announce)return;
    const unsigned index=(millis()-began)/8000u;
    if(index>=cards||quiet::state.mute){cards=0;return;}
    // 只有实际出现提示的几秒需要画这块。缓存字形，避免每帧扫描字典。
    static const Glyph *line[48];
    static unsigned n,lastBegin,lastIndex;
    if(lastBegin!=began||index!=lastIndex||!n){
        lastBegin=began;lastIndex=index;n=0;
        const uint8_t *p=(const uint8_t*)titles[index];
        while(*p&&n<48){
            unsigned c=*p++,extra=c<128?0:c<224?1:c<240?2:3;
            if(extra)c&=(1u<<(6-extra))-1;
            for(unsigned k=0;k<extra;k++)c=(c<<6)|(*p++&63);
            if(!(line[n]=lookup(c))){n=0;break;}
            ++n;
        }
        if(!n){
            char s[20];snprintf(s,sizeof s,"%02d/%02d",today.date/100%100,today.date%100);
            for(char *q=s;*q;q++)line[n++]=lookup(*q);
            for(const unsigned code:{0x65e5u,0x671fu,0x63d0u,0x9192u})line[n++]=lookup(code);
        }
    }
    int rows=(n+11)/12,y0=18;
    for(int y=y0-6;y<y0+rows*18+4;y++)
        for(int x=11;x<229;x++)pixels[y*240+x]=y==y0-6||x<14?0x35fa:0x08c6;
    for(unsigned i=0;i<n;i++){
        int width=(n-i/12*12)>12?12:int(n-i/12*12);
        int x=120-width*9+(i%12)*18,y=y0+(i/12)*18;
        if(line[i])for(int j=0;j<256;j++)if(line[i]->bits[j/8]&(128>>(j%8)))
            pixels[(y+j/16)*240+x+j%16]=0xffff;
    }
}
static const char *boolean(bool b){return b?"true":"false";}
static void encode(remote::Json &j,const Table &t){
    Date d;d.set(boxSound::localMinute());
    const auto &c=t.cfg;
    j.append("{\"rev\":%u,\"today\":%d,\"lunar\":\"%s\",\"term\":\"%s\",\"builtIn\":[",t.rev,d.date,d.lunar,d.term);
    for(int y=workdays::firstYear;y<=workdays::lastYear;y++)j.append("%s%d",y==workdays::firstYear?"":",",y);
    j.append("],\"holiday\":");j.string(holidayName(t,d.date));
    j.append(",\"annual\":1,\"soundRev\":%d",soundRevision());
    const int h=resolved(t,Holiday),event=resolved(t,Events),l=resolved(t,Lunar),s=resolved(t,Terms);
    j.append(",\"cfg\":{\"enabled\":%s,\"minute\":%d,\"clip\":%d,\"holiday\":%s,\"terms\":%s,\"lunar\":%s,\"events\":%s,"
             "\"clips\":{\"holiday\":%d,\"events\":%d,\"lunar\":%d,\"terms\":%d}",
        boolean(c.enabled),c.minute,(h==event&&h==l&&h==s)?h:-1,boolean(c.holiday),boolean(c.terms),boolean(c.lunar),boolean(c.events),h,event,l,s);
    j.append(radioFields,unsigned(c.radios[Holiday]),unsigned(c.radios[Events]),
             unsigned(c.radios[Lunar]),unsigned(c.radios[Terms]));
    if(c.hasSpeech()){
        const char *keys[]={"holiday","events","lunar","terms"};
        bool comma=false;j.append(",\"tts\":{");
        for(unsigned i=0;i<Types;++i)if(*c.speech[i]){
            j.append("%s\"%s\":",comma?",":"",keys[i]);j.string(c.speech[i]);comma=true;
        }
        j.byte('}');
    }
    j.append("},\"schedule\":1,\"years\":[");
    for(unsigned i=0;i<t.nYears;i++){
        const auto &y=t.years[i];
        j.append("%s{\"year\":%d,\"label\":",i?",":"",y.year);j.string(y.label);j.append(",\"days\":[");
        for(unsigned k=0;k<y.count;k++){
            const auto &e=t.days[y.offset+k];
            j.append("%s[%d,%u,",k?",":"",e.date,unsigned(e.work));j.string(e.title);j.byte(']');
        }
        j.append("]}");
    }
    j.append("],\"events\":[");
    for(unsigned i=0;i<t.nEvents;i++){
        const auto &e=t.events[i];
        j.append("%s[%d,",i?",":"",e.date);j.string(e.title);
        if(e.repeat!=OnceDate)j.append(",\"%s\"",e.repeat==EverySolar?"solar":e.repeat==EveryLunar?"lunar":"month");
        j.byte(']');
    }
    // 今日摘要也用设备的判定结果，网页无需再存一份农历表。
    j.append("],\"due\":[");
    bool comma=false;
    for(unsigned i=0;i<t.nEvents;++i)if(d.matches(t.events[i])){
        j.append("%s%u",comma?",":"",i);comma=true;
    }
    j.append("]}");
}
static CAL_API esp_err_t http(httpd_req_t *r){
    using namespace remote;
    if(!permitted(r))return fail(r,"401 Unauthorized","pin");
    const bool writing=r->method==HTTP_POST;
    if(writing&&!lan::localRequest(r))return fail(r,"403 Forbidden","local controls only");
    if(writing&&r->content_len>maxInput)return fail(r,"413 Payload Too Large","日历内容过大");
    auto *t=published.load();
    if(!t||pending.load())return fail(r,"503 Service Unavailable","日历正在切换，请稍后刷新");
    const unsigned limit=maxInput+1024+4*maxEvents;
    char *buffer=(char*)ps_malloc(limit);
    if(!buffer)return fail(r,"503 Service Unavailable","内存不足");
    if(writing){
        Table *next=(Table*)ps_malloc(sizeof(Table));
        auto *scratch=servicebank::io::allocate();
        const char *msg=nullptr;
        unsigned radioAt=0;
        if(!scratch||!next)msg="没有足够内存，原日历未更改";
        else if(!readBody(r,buffer,limit)||!Reader{buffer}.read(*next,nullptr,&radioAt))msg="日期或日历格式不正确，原日历未更改";
        else if(next->rev!=t->rev)msg="另一台设备已更改日历，请刷新后重试";
        // 旧页面只认识两字段事件，整表写回时可能丢掉全部年度规则。
        else if((t->hasExtended()||next->hasExtended())&&!next->extended)msg="日历包含每月日程或语音，请刷新控制台后再保存";
        else if(radioAt&&next->cfg.hasSpeech())msg="请刷新提醒音设置后重试";
        else if(t->hasAnnual()&&!next->annual)msg="日历包含年度纪念日，请刷新控制台后再保存";
        else if(next->cfg.uploads()&&next->soundRev>=0&&next->soundRev!=soundRevision())
            msg="全局音频已更新，请刷新后重新选择";
        else if(!attach(*next,false))msg="提醒音已移除或不是全局资源，请刷新后重新选择";
        else{
            if(radioAt)memcpy(next->cfg.radios,t->cfg.radios,sizeof(next->cfg.radios));
            if(!journal.commit(buffer,r->content_len,*next,scratch,radioAt))msg="日历写入失败，请重新读取";
        }
        if(scratch)servicebank::io::release(scratch);
        if(msg){free(next);free(buffer);return fail(r,"409 Conflict",msg);}
        next->rev=successor(t->rev);
        published.store(next);pending.store(true);t=next;
    }
    Json out;out.buffer=buffer;out.limit=limit;encode(out,*t);
    httpd_resp_set_type(r,"application/json; charset=utf-8");
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    auto rc=out.n<limit?httpd_resp_send(r,buffer,out.n):fail(r,"500 Internal Server Error","日历输出失败");
    free(buffer);return rc;
}
} // namespace boxCalendar
#undef CAL_API
#undef CAL_DATA
