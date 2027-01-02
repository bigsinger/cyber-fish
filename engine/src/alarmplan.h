#pragma once
#include <stdint.h>
#include <stddef.h>
#include "care.h"
#include <string.h>
#include <time.h>
#include "workdays.h"

// 闹钟使用固定槽号。删除中间的记录，不会让其他页面的编辑指向另一条。
namespace alarmPlan {
constexpr unsigned limit=8;
constexpr uint8_t silentClip=34; // 只在闹钟协议中代表无铃声，不是可播放的资源编号。
enum Repeat : uint8_t { Once=0, Workday=1, Daily=2, Weekly=3 };
constexpr unsigned speechLimit=96;
struct Extra { uint8_t days; bool hasSpeech; char speech[speechLimit+1]; };
struct Entry {
    uint16_t minute=420,seconds=30;
    uint8_t clip=10,repeat=Workday,enabled=0,used=0;
    // 一次性闹钟存目标本地日，重复闹钟存最近一次已处理的本地日。
    int32_t day=-1;
    bool valid()const{
        return minute<1440 && seconds>0 && seconds<=300 && clip<=silentClip && repeat<=Weekly &&
               enabled<=1 && used<=1 && (!enabled||used) && day>=-1;
    }
    uint32_t pack()const{
        // 第 28 位扩展铃声编号，0～30 的旧命令逐位不变。NVS 仍直接保存字节。
        return minute|(uint32_t(seconds)<<11)|(uint32_t(clip&31)<<20)|(uint32_t(clip>>5)<<28)|
            (uint32_t(repeat)<<25)|(uint32_t(enabled)<<27);
    }
    static Entry unpack(uint32_t word){
        Entry e;
        e.used=1;e.minute=word&2047;e.seconds=(word>>11)&511;
        e.clip=((word>>20)&31)|((word>>23)&32);e.repeat=(word>>25)&3;e.enabled=(word>>27)&1;
        return e;
    }
    void arm(int32_t local){
        day=-1;
        if(!enabled||local<0)return;
        if(repeat==Once)day=local/1440+(minute<=local%1440);
        else if(minute==local%1440)day=local/1440;
    }
};
constexpr size_t originalBytes=104,namedBytes=368,radioBytes=400,weeklyBytes=408;
struct Book {
    uint32_t version=2,rev=1;
    Entry rows[limit];
    // 继续使用 alarm-v2，一次提交 8 个槽。只在有引用时追加电台键，旧档按长度补零。
    char names[limit][33]={};
    uint32_t radios[limit]={};
    // 星期一到星期日依次为低 7 位。扩展字段按需追加，原有三种档案布局均可直接加载。
    uint8_t days[limit]={};
    char speech[limit][speechLimit+1]={};
    size_t bytes()const{
        for(const auto &t:speech)if(*t)return sizeof(Book);
        for(auto mask:days)if(mask)return weeklyBytes;
        for(auto key:radios)if(key)return radioBytes;
        for(const auto &name:names)if(*name)return namedBytes;
        return originalBytes;
    }
    bool valid()const{
        if(version!=2||!rev||rev>0x7fffffffu)return false;
        for(unsigned i=0;i<limit;++i){
            if(days[i]>127||bool(days[i])!=(rows[i].repeat==Weekly)||
               !memchr(speech[i],0,sizeof speech[i])||!care::validName(speech[i],speechLimit)||
               (*speech[i]&&(!rows[i].used||radios[i])))return false;
            if(!rows[i].valid()||(!rows[i].used&&(names[i][0]||radios[i]))||
               !memchr(names[i],0,sizeof(names[i]))||!care::validName(names[i]))return false;
        }
        return true;
    }
    bool enabled()const{
        for(const auto &e:rows)if(e.used&&e.enabled)return true;
        return false;
    }
    bool uses(unsigned clip)const{
        for(const auto &e:rows)if(e.used&&e.clip==clip)return true;
        return false;
    }
    void bump(){rev=rev==0x7fffffffu?1:rev+1;}
};
static_assert(offsetof(Book,names)==originalBytes&&offsetof(Book,radios)==namedBytes&&
              offsetof(Book,days)==radioBytes&&offsetof(Book,speech)==weeklyBytes&&
              sizeof(Book)==weeklyBytes+limit*(speechLimit+1),"alarm-v2 archive layout");

// 首次响铃与重响构成一轮，运行中的轮次不写入闹钟存档。只一次闹钟在
// 首响时关闭日历开关，仍可完成本轮。用单调时钟，避免校时、跨日影响间隔。
constexpr uint32_t intervalMs=10u*60u*1000u;
constexpr unsigned maxRings=3;
constexpr uint32_t dismiss=0xffffffffu; // 不与 Entry::pack() 和删除命令的 0 冲突
struct Replays {
    uint32_t next[limit]={};
    uint8_t played[limit]={},group[limit]={};
    unsigned scheduled=0;
    void cancel(unsigned mask){
        scheduled&=~mask;
        for(unsigned i=0;i<limit;++i){
            group[i]&=~mask;
            if(mask&(1u<<i))played[i]=0;
        }
    }
    void begin(unsigned mask){
        cancel(mask);
        for(unsigned i=0;i<limit;++i)if(mask&(1u<<i))group[i]=uint8_t(mask);
    }
    void started(unsigned i,uint32_t now,bool immediate){
        if(++played[i]<maxRings){
            // 首响起算，隔帧检查的几毫秒误差不累计。若排队等待其他闹钟，
            // 重新按实际响铃时间计时，避免等待太久后接连补响。
            if(played[i]==1||!immediate||now-next[i]>=intervalMs)next[i]=now;
            next[i]+=intervalMs;
            scheduled|=1u<<i;
        }
    }
    unsigned due(uint32_t now){
        if(!scheduled)return 0;
        unsigned ready=0;
        for(unsigned i=0;i<limit;++i)
            if((scheduled&(1u<<i))&&int32_t(now-next[i])>=0)ready|=1u<<i;
        scheduled&=~ready;
        return ready;
    }
    unsigned minutes(unsigned i,uint32_t now)const{
        if(!(scheduled&(1u<<i))||int32_t(now-next[i])>=0)return 0;
        return (next[i]-now+59999u)/60000u;
    }
    unsigned nearestGroup(uint32_t now)const{
        unsigned nearest=limit;
        for(unsigned i=0;i<limit;++i)if(scheduled&(1u<<i))
            if(nearest==limit||int32_t(next[i]-now)<int32_t(next[nearest]-now))nearest=i;
        return nearest==limit?0:group[nearest];
    }
};

struct Calendar {
    int32_t minute=-1;
    int year=0;
    bool work=false;
    // 仅在换日或重新校时后查询公历和调休表。
    bool update(int32_t now){
        if(now==minute)return false;
        const int32_t previous=minute;
        minute=now;
        if(now<0){year=0;return false;}
        if(previous<0||previous/1440!=now/1440){
            time_t stamp=time_t(now)*60;
            struct tm d={};
#ifdef _WIN32
            if(gmtime_s(&d,&stamp)){minute=-1;year=0;return false;}
#else
            if(!gmtime_r(&stamp,&d)){minute=-1;year=0;return false;}
#endif
            year=d.tm_year+1900;
            work=workdays::isWorkday(year,d.tm_mon+1,d.tm_mday,d.tm_wday);
        }
        return true;
    }
    // 只消费到点的分钟。免打扰过滤在消费后执行，退出静音不补响。
    unsigned due(Book &book,bool &modified)const{
        if(minute<0)return 0;
        const int32_t day=minute/1440,now=minute%1440;
        unsigned result=0;
        for(unsigned n=0;n<limit;++n){
            Entry &e=book.rows[n];
            if(!e.used||!e.enabled)continue;
            if(e.repeat==Once){
                if(e.day<0){e.day=day+(e.minute<now);modified=true;}
                if(day<e.day||(day==e.day&&now<e.minute))continue;
                e.enabled=0;modified=true;book.bump();
                if(e.day!=day||now!=e.minute)continue; // 断电错过的一次不顺延到次日。
            }else{
                if(now!=e.minute||day<=e.day||(e.repeat==Workday&&!work))continue;
                // 1970-01-01 是星期四，输入为带时区偏移的本地日。按星期独立于调休表。
                if(e.repeat==Weekly&&!(book.days[n]&(1u<<((day+3)%7))))continue;
                e.day=day;modified=true;
            }
            result|=1u<<n;
        }
        return result;
    }
};

// /control 的一条命令包含槽号、列表版本和整条配置，或以 del / dismiss 结尾。
inline bool number(const char *&s,unsigned max,unsigned &n,char end){
    if(*s<'0'||*s>'9')return false;
    n=0;
    do{
        unsigned digit=*s++-'0';
        if(n>max/10||(n==max/10&&digit>max%10))return false;
        n=n*10+digit;
    }while(*s>='0'&&*s<='9');
    if(*s!=end)return false;
    if(end)++s;
    return true;
}
template<class Request> inline bool parse(const char *s,Request &q,Extra *extra=nullptr){
    if(extra)*extra={};
    unsigned id,rev,minute,repeat,seconds,clip,enabled;
    if(!number(s,limit-1,id,'\n')||!number(s,0x7fffffffu,rev,'\n')||!rev)return false;
    q.a=id;q.c=rev;q.b=0;q.alarmNamed=false;q.alarmRadioSet=false;q.alarmRadio=0;
    if(!strcmp(s,"del"))return true;
    if(!strcmp(s,"dismiss")){q.b=dismiss;return true;}
    if(!number(s,1439,minute,'\n')||!number(s,Weekly,repeat,'\n')||
       !number(s,300,seconds,'\n')||!seconds||!number(s,silentClip,clip,'\n'))return false;
    bool more=strchr(s,'\n')!=nullptr;
    if(!number(s,1,enabled,more?'\n':0))return false;
    // 缺少扩展行时保留现有引用和备注。name= 和 radio=0 分别显式清空。
    if(more&&!strncmp(s,"name=",5)){
        s+=5;
        const size_t n=strcspn(s,"\n");
        if(n>=sizeof(q.name))return false;
        memcpy(q.name,s,n);q.name[n]=0;
        if(!care::validName(q.name))return false;
        q.alarmNamed=true;s+=n;
        more=*s=='\n';
        if(more)++s;
    }
    if(more&&!strncmp(s,"radio=",6)){
        s+=6;unsigned key;
        more=strchr(s,'\n')!=nullptr;
        if(!number(s,UINT32_MAX,key,more?'\n':0))return false;
        q.alarmRadio=key;q.alarmRadioSet=true;
    }
    if(repeat==Weekly){
        if(!extra||!more||strncmp(s,"week=",5))return false;
        s+=5;unsigned mask;
        more=strchr(s,'\n')!=nullptr;
        if(!number(s,127,mask,more?'\n':0)||!mask)return false;
        extra->days=uint8_t(mask);
    }
    if(more){
        if(!extra||strncmp(s,"tts=",4))return false;
        s+=4;
        if((q.alarmRadio&&*s)||strlen(s)>speechLimit||!care::validName(s,speechLimit))return false;
        strcpy(extra->speech,s);extra->hasSpeech=true;
    }
    Entry e;
    e.minute=minute;e.repeat=repeat;e.seconds=seconds;e.clip=clip;e.enabled=enabled;
    q.b=e.pack();return true;
}
} // namespace alarmPlan
