#pragma once
// 主机端口替身。闹钟分配、到期判定、重响、日期解析、双区切换和提醒叠层均编译原实现。
#include <algorithm>
#include <atomic>
#include <cassert>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "../../../src/alarmplan.h"

#ifdef _MSC_VER
#define __attribute__(x)
static unsigned __builtin_ctz(unsigned x){
    assert(x);
    unsigned n=0;
    while(!(x&1)){x>>=1;++n;}
    return n;
}
#endif
static bool noHeap=false,screenOff=false;
static void *ps_malloc(size_t n){return noHeap?nullptr:malloc(n);}
static bool panelPaused(){return screenOff;}
static uint32_t uptime;
static uint32_t millis(){return uptime;}
static void changed(){}
namespace quiet {
static struct {bool blockAlarm=false,mute=false;} state;
}
namespace packages {
static unsigned hidden;
static unsigned privateMask(bool){return hidden;}
}
namespace services {
static bool radioOn=true;
static bool radio(){return radioOn;}
static bool voice(){return true;}
}
namespace boxRadio {
static bool playing;
static bool busy(){return playing;}
}
namespace boxVoice {
static std::atomic<bool> powerOff{false};
static bool talking;
static bool active(){return talking;}
}
namespace speakerDriver {
static bool output;
static bool playing(){return output;}
}
namespace boxFiles {
struct Entry {uint32_t check;};
static Entry library[20];
static Entry &entry(unsigned i){assert(i<20);return library[i];}
}
#ifdef CYBERBOX_VOICE
namespace calendarAudio {static void cancelSpeech();}
namespace speechBridge {
static bool on,isAlarm;
static int state;
static std::string spoken;
static bool available(){return on;}
static bool request(const char *s,bool alarm){spoken=s; isAlarm=alarm;state=1;return true;}
static int poll(){return state;}
static void cancel(){state=-2;}
}
#endif
namespace boxSound {
enum Clip {Woodbell=9,Custom=11};
constexpr unsigned count=31, SceneEnd=34;
static unsigned scenes=7;
static unsigned sceneAvailable(){return scenes;}
static alarmPlan::Book alarms;
static alarmPlan::Calendar calendar;
static alarmPlan::Replays replays;
static bool clockDirty,running;
static unsigned waiting,ringUntil;
static int ringing=-1;
static struct {uint32_t start;} plan;
static int32_t mockMinute=-1;
static std::vector<unsigned> rings,tones;
static bool isRinging(){return ringing>=0;}
static bool exists(unsigned i){return i<20;}
static bool availableSound(unsigned i){
    return i<count?exists(i):i<SceneEnd&&(sceneAvailable()&(1u<<(i-count)));
}
static bool silentAlarm(){return isRinging()&&!alarms.radios[ringing]&&!alarms.speech[ringing][0]&&alarms.rows[ringing].clip==alarmPlan::silentClip;}
static int32_t localMinute(){return mockMinute;}
static void cancelAlarms(unsigned mask){waiting&=~mask;replays.cancel(mask);}
#ifdef CYBERBOX_VOICE
static void stopAudio(){speakerDriver::output=false;running=false;}
#endif
static void stop(bool clear=true){
#ifdef CYBERBOX_VOICE
    calendarAudio::cancelSpeech();
#endif
#ifdef CYBERBOX_CALENDAR_STREAM
    calendarAudio::cancel();
#endif
    if(isRinging()){
        if(clear)cancelAlarms(replays.group[ringing]);
        else if(replays.played[ringing]>=alarmPlan::maxRings)cancelAlarms(1u<<ringing);
    }
    if(silentAlarm()){ringing=-1;return;}
    running=false;ringing=-1;speakerDriver::output=false;
}
static bool start(unsigned clip,bool timed,unsigned seconds){
    assert(!timed&&seconds>=1&&seconds<=300&&availableSound(clip)&&!quiet::state.blockAlarm);
    rings.push_back(clip);
    speakerDriver::output=true;
    return true;
}
static bool command(unsigned op,unsigned clip){
    assert(op==19&&!isRinging()&&!quiet::state.mute);
    assert(exists(clip)||(clip>=count&&clip<SceneEnd&&(scenes&(1u<<(clip-count)))));
    tones.push_back(clip);
    return true;
}
}
namespace servicebank {namespace io {
constexpr unsigned base=0xaf2000,end=0xb00000;
static std::vector<unsigned char> mem(end-base,0xff);
static int failAt=-1;
static unsigned writes;
static bool noInternal,readError;
static uint8_t *allocate(){return noInternal?nullptr:(uint8_t*)malloc(4096);}
static void release(uint8_t *p){free(p);}
static bool read(uint32_t at,void *p,unsigned n){
    assert(at>=base&&at<end&&n<=end-at);
    if(readError)return false;
    memcpy(p,mem.data()+at-base,n);
    return true;
}
static bool replace(uint32_t at,const void *p,unsigned n){
    assert(at>=base&&at<end&&!(at&4095)&&n<=4096&&p);
    ++writes;
    uint8_t *dest=mem.data()+at-base;
    memset(dest,0xff,4096);
    // 模拟写入中途断电，旧页即使在本轮已被擦除也不能当作有效目录。
    if(failAt==0){memcpy(dest,p,n/2);return false;}
    if(failAt>0)--failAt;
    memcpy(dest,p,n);
    return true;
}
static uint32_t crc(uint32_t seed,const void *p,unsigned n){
    uint32_t c=~seed;
    const auto *b=static_cast<const uint8_t*>(p);
    while(n--){
        c^=*b++;
        for(int i=0;i<8;++i)c=(c>>1)^(0xedb88320u&(0u-(c&1)));
    }
    return ~c;
}
}}
using esp_err_t=int;
enum {HTTP_GET,HTTP_POST};
struct httpd_req_t {
    std::string in,out;
    int method=HTTP_GET,status=200;
    bool pin=true,local=true;
    unsigned content_len=0;
};
namespace lan {static bool localRequest(httpd_req_t *r){return r->local;}}
static void httpd_resp_set_type(httpd_req_t *,const char *){}
static void httpd_resp_set_hdr(httpd_req_t *,const char *,const char *){}
static int httpd_resp_send(httpd_req_t *r,const char *p,size_t n){
    r->out.assign(p,n);
    return 0;
}
namespace remote {
static bool permitted(httpd_req_t *r){return r->pin;}
static int fail(httpd_req_t *r,const char *status,const char *message){
    r->status=atoi(status);r->out=message;return 0;
}
static bool readBody(httpd_req_t *r,char *p,size_t limit){
    size_t n=r->content_len;
    if(!n||n>=limit||r->in.size()!=n)return false;
    memcpy(p,r->in.c_str(),n+1);
    return !memchr(p,0,n)&&!strchr(p,'\r');
}
struct Json {
    char *buffer=nullptr;
    size_t n=0,limit=0;
    void append(const char *fmt,...){
        if(n>=limit)return;
        va_list args;va_start(args,fmt);
        int length=vsnprintf(buffer+n,limit-n,fmt,args);va_end(args);
        n+=length<0?limit:size_t(length);
    }
    void byte(char c){if(n<limit)buffer[n++]=c;}
    void string(const char *v){
        byte('"');
        for(;*v&&n<limit;++v){
            if(*v=='"'||*v=='\\')byte('\\');
            byte((uint8_t)*v<32?' ':*v);
        }
        byte('"');
        if(n<limit)buffer[n]=0;
    }
};
}
