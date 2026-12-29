#pragma once
#include "widgets.h"
#include <sys/time.h>

// 时间、日期、免打扰与闹钟共用系统时钟。SNTP 仅在联网且有使用者时启动。
namespace clockservice {
static widgets::Config savedConfig=widgets::defaults;
inline bool clock(uint32_t utc,int offset){
    timeval tv={(time_t)utc,0};
    if(settimeofday(&tv,nullptr)!=0)return false;
    widgets::config.offset=offset;
    ascii::timeOfDay=widgets::localSeconds(utc);
    return true;
}
inline void tick(bool online){
    using namespace widgets;
    static bool ntp=false;
    bool needsTime=config.mask!=0;
#if defined(CYBERBOX_S3) || defined(CYBERBOX_C3)
    needsTime=needsTime||quiet::plan.enabled;
#endif
#ifdef CYBERBOX_SPEAKER
    needsTime=needsTime||boxSound::alarms.enabled();
#endif
    if(needsTime && online && !ntp){
        configTime(0,0,"ntp.aliyun.com","time.cloudflare.com","pool.ntp.org");
        ntp=true;
    }
    time_t utc=time(nullptr);
    static time_t previous=0;
    if(utc>=1577836800 && utc!=previous){
        previous=utc;ascii::timeOfDay=localSeconds(utc);
    }
}
inline void load(Preferences &prefs){
    widgets::Config c;
    if(prefs.getBytesLength("widgets1")==sizeof(c)&&prefs.getBytes("widgets1",&c,sizeof(c))==sizeof(c)&&widgets::valid(c))
        widgets::config=c;
    // 旧版槽 1 已退役。仅屏蔽显示位，不擦除位置、时区或旧存档，不因启动而重写 NVS。
    widgets::config.mask&=widgets::available;
    savedConfig=widgets::config;
}
inline bool save(Preferences &prefs){
    const auto &c=widgets::config;
    if(!memcmp(&c,&savedConfig,sizeof(c)))return true;
    if(!widgets::valid(c)||prefs.putBytes("widgets1",&c,sizeof(c))!=sizeof(c))return false;
    savedConfig=c;return true;
}
} // namespace clockservice
