#pragma once
#include <stdint.h>
#include <string.h>
#include <time.h>
#include "workdays.h"

// 闹钟使用固定槽号。删除中间的记录，不会让其他页面的编辑指向另一条。
namespace alarmPlan {
constexpr unsigned limit=8;
enum Repeat : uint8_t { Once=0, Workday=1, Daily=2 };
struct Entry {
    uint16_t minute=420,seconds=30;
    uint8_t clip=10,repeat=Workday,enabled=0,used=0;
    // 一次性闹钟存目标本地日，重复闹钟存最近一次已处理的本地日。
    int32_t day=-1;
    bool valid()const{
        return minute<1440 && seconds>0 && seconds<=300 && clip<31 && repeat<=Daily &&
               enabled<=1 && used<=1 && (!enabled||used) && day>=-1;
    }
    uint32_t pack()const{
        return minute|(uint32_t(seconds)<<11)|(uint32_t(clip)<<20)|
            (uint32_t(repeat)<<25)|(uint32_t(enabled)<<27);
    }
    static Entry unpack(uint32_t word){
        Entry e;
        e.used=1;e.minute=word&2047;e.seconds=(word>>11)&511;
        e.clip=(word>>20)&31;e.repeat=(word>>25)&3;e.enabled=(word>>27)&1;
        return e;
    }
    void arm(int32_t local){
        day=-1;
        if(!enabled||local<0)return;
        if(repeat==Once)day=local/1440+(minute<=local%1440);
        else if(minute==local%1440)day=local/1440;
    }
};
struct Book {
    uint32_t version=2,rev=1;
    Entry rows[limit];
    bool valid()const{
        if(version!=2||!rev||rev>0x7fffffffu)return false;
        for(const auto &e:rows)if(!e.valid())return false;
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
static_assert(sizeof(Book)==104,"alarm-v2 archive layout");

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
                e.day=day;modified=true;
            }
            result|=1u<<n;
        }
        return result;
    }
};

// /control 的一条命令包含槽号、列表版本和整条配置，或以 del 结尾。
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
template<class Request> inline bool parse(const char *s,Request &q){
    unsigned id,rev,minute,repeat,seconds,clip,enabled;
    if(!number(s,limit-1,id,'\n')||!number(s,0x7fffffffu,rev,'\n')||!rev)return false;
    q.a=id;q.c=rev;q.b=0;
    if(!strcmp(s,"del"))return true;
    if(!number(s,1439,minute,'\n')||!number(s,Daily,repeat,'\n')||
       !number(s,300,seconds,'\n')||!seconds||!number(s,30,clip,'\n')||
       !number(s,1,enabled,0))return false;
    Entry e;
    e.minute=minute;e.repeat=repeat;e.seconds=seconds;e.clip=clip;e.enabled=enabled;
    q.b=e.pack();return true;
}
} // namespace alarmPlan
