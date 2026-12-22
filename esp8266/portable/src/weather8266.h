#pragma once
#include <sys/time.h>
namespace weather {
static widgets::Config savedConfig=widgets::defaults;
static uint32_t measured;
inline void reset(){widgets::reading=widgets::Reading{};}
inline void place(int lat,int lon,const char *name){
    auto &c=widgets::config;c.lat=lat;c.lon=lon;
    memset(c.place,0,sizeof(c.place));memcpy(c.place,name,strlen(name));reset();
}
inline bool clock(uint32_t utc,int offset){
    timeval tv={(time_t)utc,0};
    if(settimeofday(&tv,nullptr)!=0)return false;
    widgets::config.offset=offset;
    ascii::timeOfDay=widgets::localSeconds(utc);
    return true;
}
// 由已打开的浏览器代查天气，板子仅保存采样。关闭网页仍继续走时。
inline bool update(int temp,int code){
    if(!widgets::on(widgets::Weather)||!widgets::config.place[0]||temp< -99||temp>99||code<0||code>99)return false;
    measured=millis();
    widgets::reading={code,temp,0,widgets::FRESH};
    return true;
}
inline void tick(bool online){
    using namespace widgets;
    static bool ntp;
    if(config.mask&&online&&!ntp){
        configTime(0,0,"ntp.aliyun.com","time.cloudflare.com","pool.ntp.org");
        ntp=true;
    }
    time_t utc=time(nullptr);
    static time_t previous=0;
    if(utc>=1577836800&&utc!=previous){previous=utc;ascii::timeOfDay=localSeconds(utc);}
    if(!on(Weather)){reading.status=OFF;return;}
    if(!config.place[0]){reading.status=NO_PLACE;return;}
    if(reading.code>=0){
        reading.age=(millis()-measured)/60000u;
        if(reading.age>=90)reset();
    }
    reading.status=reading.code>=0?FRESH:FAILED;
}
inline void load(Preferences &prefs){
    widgets::Config c;
    if(prefs.getBytesLength("widgets1")==sizeof(c)&&prefs.getBytes("widgets1",&c,sizeof(c))==sizeof(c)&&widgets::valid(c))
        savedConfig=widgets::config=c;
    reset();
}
inline bool save(Preferences &prefs){
    const auto &c=widgets::config;
    if(!memcmp(&c,&savedConfig,sizeof(c)))return true;
    if(!widgets::valid(c)||prefs.putBytes("widgets1",&c,sizeof(c))!=sizeof(c))return false;
    savedConfig=c;return true;
}
} // namespace weather
