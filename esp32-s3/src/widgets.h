#pragma once
#include "pixels.h"
#include "widgetart.h"
#include "care.h"
#include <time.h>

// 组件位置从左上角开始逐行编号。只交换已启用的组件，关闭后记住最后的位置。
namespace widgets {
// 位置与掩码是已发布的存档和预览协议。1 保留给历史数据，日期始终为 2。
enum Kind { Clock, Reserved, Calendar, Count };
constexpr uint8_t available=(1u<<Clock)|(1u<<Calendar);
constexpr bool supported(unsigned i){return i==Clock||i==Calendar;}
struct Config {
    uint8_t version, mask, pos[Count], pad;
    int16_t lat, lon, offset;
    char place[33];
    uint8_t reserved;
};
static constexpr Config defaults={1,0,{2,0,1},0,0,0,480,{},0};
static_assert(sizeof(Config)==46,"widgets1 storage layout");
static Config config=defaults;
#ifdef FISH_8266
// 旧移植适配器的占位响应，无查询任务。
constexpr int Weather=Reserved;
enum Status { OFF, FRESH=5 };
struct Reading {int code=-1,temp=0,age=-1,status=OFF;};
static Reading reading;
#endif
static int date=-1,weekday=-1;
inline bool on(int i){return config.mask&(1u<<i);}
inline bool valid(const Config &c){
    if(c.version!=1||c.mask>=8||c.offset< -720||c.offset>840||c.lat< -9000||c.lat>9000||
       c.lon< -18000||c.lon>18000||c.place[32]||!care::validName(c.place))return false;
    unsigned taken=0;
    for(int i=0;i<Count;i++){
        if(c.pos[i]>5)return false;
        if(!(c.mask&(1u<<i)))continue;
        unsigned bit=1u<<c.pos[i];
        if(taken&bit)return false;
        taken|=bit;
    }
    return true;
}
inline bool select(unsigned kind,unsigned pos){
    if(!supported(kind)||pos>7)return false;
    if(pos==6){config.mask&=~(1u<<kind);return true;}
    unsigned used=0;
    for(unsigned i=0;i<Count;i++)if(i!=kind&&on(i))used|=1u<<config.pos[i];
    unsigned freePos=config.pos[kind];
    if(used&(1u<<freePos))for(freePos=0;used&(1u<<freePos);freePos++){}
    if(pos==7)pos=freePos;
    for(unsigned i=0;i<Count;i++)
        if(i!=kind&&on(i)&&config.pos[i]==pos)config.pos[i]=freePos;
    config.mask|=1u<<kind;
    config.pos[kind]=pos;
    return true;
}
inline int localSeconds(time_t utc){
    date=weekday=-1;
    if(utc<1577836800)return -1;
    time_t local=utc+config.offset*60;
    struct tm t;
#ifdef _WIN32
    if(gmtime_s(&t,&local))return -1;
#else
    if(!gmtime_r(&local,&t))return -1;
#endif
    date=(t.tm_mon+1)*100+t.tm_mday;
    weekday=t.tm_wday;
    return t.tm_hour*3600+t.tm_min*60+t.tm_sec;
}
inline void POND_FAST draw(int seconds){
    if(on(Clock))widgetart::draw(Clock,config.pos[Clock],seconds,0);
    if(on(Calendar))widgetart::draw(Calendar,config.pos[Calendar],date,weekday);
}
} // namespace widgets
