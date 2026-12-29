#pragma once
#include <sys/time.h>
namespace weather {
static widgets::Config savedConfig=widgets::defaults;
// 两种 8266 构建只保留时钟和日期。旧位置字段保存在原结构内，网页不再读取或更改。
inline void reset(){
    widgets::config.mask&=~(1u<<widgets::Weather);
    widgets::reading=widgets::Reading{};
}
inline void place(int,int,const char*){} // 共享调度器的兼容入口
inline bool clock(uint32_t utc,int offset){
    timeval tv={(time_t)utc,0};
    if(settimeofday(&tv,nullptr)!=0)return false;
    widgets::config.offset=offset;
    ascii::timeOfDay=widgets::localSeconds(utc);
    return true;
}
inline void tick(bool online){
    using namespace widgets;
    static bool ntp;
    if((on(Clock)||on(Calendar))&&online&&!ntp){
        configTime(0,0,"ntp.aliyun.com","time.cloudflare.com","pool.ntp.org");
        ntp=true;
    }
    time_t utc=time(nullptr);
    static time_t previous=0;
    if(utc>=1577836800&&utc!=previous){previous=utc;ascii::timeOfDay=localSeconds(utc);}
}
inline void load(Preferences &prefs){
    widgets::Config c;
    if(prefs.getBytesLength("widgets1")==sizeof(c)&&prefs.getBytes("widgets1",&c,sizeof(c))==sizeof(c)&&widgets::valid(c))
        widgets::config=c;
    reset();
    savedConfig=widgets::config;
}
inline bool save(Preferences &prefs){
    reset();
    const auto &c=widgets::config;
    if(!memcmp(&c,&savedConfig,sizeof(c)))return true;
    if(!widgets::valid(c)||prefs.putBytes("widgets1",&c,sizeof(c))!=sizeof(c))return false;
    savedConfig=c;return true;
}
} // namespace weather
