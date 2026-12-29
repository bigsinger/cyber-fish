#pragma once
#include "care.h"

// 免打扰只影响设备本地输出。时间采用与闹钟一致的本地分钟数，结束时刻不包含在内。
namespace quiet {
constexpr unsigned slots=6;
enum Flags : uint8_t { Enabled=1, Black=2, Mute=4, AllowAlarm=8 };
struct Period {
    uint16_t start,end;
    uint8_t flags;
    char name[33];
};
struct Plan {
    uint8_t version,enabled;
    Period periods[slots];
};
static_assert(sizeof(Plan)==230,"quiet-v1");
static Plan plan={1,0,{{23*60,7*60,Enabled|Black|Mute|AllowAlarm,"睡眠"}}};
static bool modified;
struct State {
    uint8_t matches;
    bool black,mute,blockAlarm,synced;
};
static State state;
// 手动设置独立保存，兼容旧 quiet-v1 时段和 layout3 亮度。仅作用于本地屏幕。
enum Display : uint8_t { Normal=0, Dim=1, Off=2 };
static uint8_t manual=Normal;
constexpr char displayKey[]="screenMode";
template<class Storage> inline void loadDisplay(Storage &storage){
    const uint8_t saved=storage.getUChar(displayKey,Normal);
    manual=saved<=Off?saved:uint8_t(Normal);
}
template<class Storage> inline bool saveDisplay(Storage &storage){
    return storage.getUChar(displayKey,Normal)==manual||storage.putUChar(displayKey,manual)==1;
}
inline uint8_t display(){
    if(!state.matches)return manual;
    return state.black||manual==Off?Off:Dim;
}
inline void adjustDisplay(uint8_t &brightness,uint8_t &prism,uint32_t now,uint32_t &reveal){
    const uint8_t mode=display();
    if(reveal&&(mode==Normal||int32_t(now-reveal)>=0))reveal=0;
    if(mode!=Normal&&!reveal){
        prism=0;
        if(mode==Off)brightness=0;
        else if(manual==Dim||brightness>10)brightness=10; // 低于 10% 时免打扰不提亮
    }
}
struct Report {Plan schedule; State current;};
constexpr char key[]="quiet-v1";

inline bool valid(const Plan &cfg){
    if(cfg.version!=1||cfg.enabled>1)return false;
    for(const auto &p:cfg.periods){
        if(!p.name[0]){
            if(p.flags||p.start||p.end)return false;
            continue;
        }
        if(p.flags>15||p.start>=1440||p.end>=1440||p.start==p.end||
           !memchr(p.name,0,sizeof(p.name))||!care::validName(p.name))return false;
    }
    return true;
}
template<class Storage> inline void load(Storage &storage){
    Plan saved;
    if(storage.getBytesLength(key)==sizeof(saved)&&storage.getBytes(key,&saved,sizeof(saved))==sizeof(saved)&&valid(saved))
        plan=saved;
}
template<class Storage> inline bool save(Storage &storage){
    if(!modified)return true;
    if(storage.putBytes(key,&plan,sizeof(plan))!=sizeof(plan))return false;
    modified=false;
    return true;
}
inline bool contains(const Period &p,int minute){
    return p.start<p.end ? (minute>=p.start&&minute<p.end) : (minute>=p.start||minute<p.end);
}
inline void tick(int minute){
    State s={};
    s.synced=minute>=0&&minute<1440;
    if(s.synced&&plan.enabled)for(unsigned i=0;i<slots;++i){
        const auto &p=plan.periods[i];
        if((p.flags&Enabled)&&contains(p,minute)){
            s.matches|=1<<i;
            s.black|=(p.flags&Black)!=0;
            s.mute|=(p.flags&Mute)!=0;
            s.blockAlarm|=!(p.flags&AllowAlarm);
        }
    }
    state=s;
}
inline int localMinute(int64_t utc,int offset){
    return utc<1577836800?-1:int((utc/60+offset)%1440);
}
// 编辑时整条替换，避免调到一半的时间短暂熄屏。删除和总开关都只有一行参数。
inline bool number(const char *&p,unsigned maxValue,uint32_t &out,char end){
    if(*p<'0'||*p>'9')return false;
    out=0;
    while(*p>='0'&&*p<='9'){
        out=out*10+(*p++-'0');
        if(out>maxValue)return false;
    }
    if(*p!=end)return false;
    if(end)++p;
    return true;
}
template<class Request> inline bool parse(const char *p,Request &q){
    if(!number(p,slots,q.a,'\n'))return false;
    q.name[0]=0;q.b=q.c=0;
    if(q.a==slots)return number(p,1,q.b,0);
    if(!strcmp(p,"0"))return true;
    uint32_t start,end;
    if(!number(p,1439,start,'\n')||!number(p,1439,end,'\n')||start==end||
       !number(p,15,q.c,'\n')||!*p||strlen(p)>32||!care::validName(p))return false;
    q.b=(start<<11)|end;
    strcpy(q.name,p);
    return true;
}
template<class Request> inline bool apply(const Request &q){
    if(q.a>slots)return false;
    Plan next=plan;
    if(q.a==slots){
        if(q.b>1)return false;
        next.enabled=q.b;
    }else{
        if(q.c>15||q.b>>22)return false;
        auto &p=next.periods[q.a];
        p.start=q.b>>11;p.end=q.b&2047;
        p.flags=q.c;
        memcpy(p.name,q.name,sizeof(p.name));
        if(!valid(next))return false;
        memset(p.name+strlen(p.name),0,sizeof(p.name)-strlen(p.name));
    }
    if(memcmp(&plan,&next,sizeof(plan))){plan=next;modified=true;}
    return true;
}
template<class Json> inline void json(Json &j,const Report &r){
    const auto &s=r.current;
    j.append("\"quiet\":{\"enabled\":%u,\"synced\":%d,\"active\":%u,\"dark\":%d,\"mute\":%d,\"blockAlarm\":%d,\"periods\":[",
        unsigned(r.schedule.enabled),int(s.synced),unsigned(s.matches),int(s.black),int(s.mute),int(s.blockAlarm));
    for(unsigned i=0;i<slots;++i){
        const auto &p=r.schedule.periods[i];
        if(i)j.append(",");
        if(!p.name[0]){j.append("null");continue;}
        j.append("[%u,%u,%u,",unsigned(p.start),unsigned(p.end),unsigned(p.flags));
        j.string(p.name);j.append("]");
    }
    j.append("]},");
}
} // namespace quiet
