#pragma once
#include "widgets.h"
#include <sys/time.h>
#if defined(CYBERBOX_S3) && defined(ARDUINO_ARCH_ESP32)
#include "esp_sntp.h"
#endif

// 时间、日期、免打扰与闹钟共用系统时钟。SNTP 仅在联网且有使用者时启动。
namespace clockservice {
static widgets::Config savedConfig=widgets::defaults;
inline bool clock(uint32_t utc,int offset){
    // 控制台仍可提供时区。SNTP 成功后锁定时间源，防止多个客户端反复校慢闹钟。
    // COMPLETED 只可读取一次。新一轮上电前，断网也沿用已经校准的本机时钟。
#ifdef CYBERBOX_S3
    static bool networkClock=false;
    if(!networkClock && sntp_get_sync_status()==SNTP_SYNC_STATUS_COMPLETED)networkClock=true;
    if(networkClock)utc=uint32_t(time(nullptr));
    else
#endif
    {
        timeval tv={(time_t)utc,0};
        if(settimeofday(&tv,nullptr)!=0)return false;
    }
    widgets::config.offset=offset;
    ascii::timeOfDay=widgets::localSeconds(utc);
    return true;
}
inline void tick(bool online){
    using namespace widgets;
    static bool ntp=false;
    bool needsTime=config.mask!=0;
#if defined(CYBERBOX_S3) && defined(CYBER_SCENE_LUA)
    const auto *spec=scene3::player.info;
    const bool sceneTime=spec&&(spec->features&1);
    needsTime=needsTime||sceneTime;
#endif
#if defined(CYBERBOX_S3)
    needsTime=needsTime||quiet::plan.enabled;
#endif
#ifdef CYBERBOX_SPEAKER
#ifdef CYBERBOX_VOICE
    needsTime=needsTime||services::dates();
#else
    needsTime=needsTime||boxSound::alarms.enabled();
#endif
#endif
    if(needsTime && online && !ntp){
        configTime(0,0,"ntp.aliyun.com","time.cloudflare.com","pool.ntp.org");
        ntp=true;
    }
    time_t utc;
#if defined(CYBERBOX_S3) && defined(CYBER_SCENE_LUA)
    if(sceneTime){
        timeval tv={};gettimeofday(&tv,nullptr);utc=tv.tv_sec;
        auto &w=scene3::wall;
        time_t local=utc+config.offset*60;
        static time_t last=0;
        if(utc<1577836800){w={};last=0;}
        else if(last!=local||!w.year){
            struct tm t;
            if(gmtime_r(&local,&t)){
                w={t.tm_hour,t.tm_min,t.tm_sec,t.tm_mon+1,t.tm_mday,t.tm_wday,t.tm_year+1900,0};
                last=local;
            }else w={};
        }
        w.phase=unsigned(tv.tv_usec/1000);
    }else {scene3::wall={};utc=time(nullptr);}
#else
    utc=time(nullptr);
#endif
    static time_t previous=0;
    static int zone=9999;
    if(utc>=1577836800 && (utc!=previous||zone!=config.offset)){
        zone=config.offset;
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
