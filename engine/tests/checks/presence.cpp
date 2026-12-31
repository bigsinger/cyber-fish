// cl /nologo /std:c++14 /utf-8 /EHsc /Iengine/tests/checks/presence /Fe:E:\temp\presence.exe /Fo:E:\temp\presence.obj engine/tests/checks/presence.cpp
// g++ -std=c++14 -Iengine/tests/checks/presence engine/tests/checks/presence.cpp -o /tmp/presence
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string>
#include <atomic>
#ifdef _MSC_VER
#define __attribute__(x)
#endif
using portMUX_TYPE=int;
#define portMUX_INITIALIZER_UNLOCKED 0
static void portENTER_CRITICAL(int *p){assert(!(*p)++);}
static void portEXIT_CRITICAL(int *p){assert(!--(*p));}
static uint32_t ms=0;
static uint32_t millis(){return ms;}
inline uint64_t esp_timer_get_time(){return uint64_t(ms)*1000;}
struct Preferences {
    unsigned value=2;
    bool fail=false;
    bool isKey(const char*){return true;}
    uint8_t getUChar(const char*,int){return uint8_t(value);}
    int putUChar(const char*,uint8_t v){if(fail)return 0;value=v;return 1;}
};
using esp_err_t=int;
constexpr unsigned HTTP_POST=1;
struct httpd_req_t {unsigned method=0; const char *body=nullptr;bool pin=true,local=true;std::string sent;};
static int httpd_resp_send_500(httpd_req_t*){return 500;}
static void httpd_resp_set_type(httpd_req_t*,const char*){}
static void httpd_resp_set_hdr(httpd_req_t*,const char*,const char*){}
static int httpd_resp_send(httpd_req_t*r,const char*s,unsigned n){r->sent.assign(s,n);return 200;}
namespace remote {
static int fail(httpd_req_t*,const char *s,const char*){return atoi(s);}
static bool permitted(httpd_req_t*r){return r->pin;}
static bool readBody(httpd_req_t*r,char*p,size_t n){
    if(!r->body||strlen(r->body)>=n)return false;
    strcpy(p,r->body);
    return true;
}
}
namespace lan {static bool localRequest(httpd_req_t*r){return r->local;}}
#include "../../plugins/presence/presence.h"
using namespace boxPresence;
static Preferences settings;
static httpd_req_t req;
static int post(const char *s){req.method=HTTP_POST;req.body=s;return boxPresence::http(&req);}
static int getStatus(){req.method=0;return boxPresence::http(&req);}
static uint16_t panel[240*240+2];
static wifi_csi_info_t frame;
static int8_t buffer[128];
static void samples(unsigned n,bool send,bool changes=false){
    for(unsigned i=0;i<n;i++){
        ms+=100;
        memset(buffer,0,sizeof(buffer));
        for(unsigned j=0;j<64;j++)buffer[j*2+1]=!changes?36:((i&1)==(j<32)?54:18);
        if(send&&callback)callback(mockCookie,&frame);
        tick(ms,true);
    }
}
int main(){
    frame.buf=buffer;
    Band a,b;
    assert(!spectrum(nullptr,0,0,a)&&!spectrum(buffer,128,0,a));
    memset(buffer,13,sizeof(buffer));
    assert(!spectrum(buffer,127,0,a)&&spectrum(buffer,128,0,a));
    memset(buffer,26,sizeof(buffer));
    memset(buffer,0,4);
    assert(spectrum(buffer,128,0,b)&&!delta(a,b));
    Detector d;
    uint32_t start=0xFFFFF000U;
    for(unsigned i=0;i<120;i++)d.observe(start+i*100,0,true,1);
    assert(d.ready&&!d.moving);
    for(unsigned i=120;i<122;i++)d.observe(start+i*100,30,true,1);
    assert(!d.moving);
    d.observe(start+12200,30,true,1);
    assert(d.moving);
    d.observe(start+14600,0,true,1);
    assert(!d.ready&&!d.moving);

    assert(init(settings,true)&&getStatus()==200&&req.sent.find("offline")!=std::string::npos);
    tick(ms,true);
    samples(120,false);
    assert(snapshot().phase==Steady&&!snapshot().csi);
    req.pin=false;assert(post("dot\n1")==401);
    req.pin=true;req.local=false;assert(post("dot\n1")==403);req.local=true;
    assert(post("dot\n2")==400&&post("gain\n1q")==400);
    settings.fail=true;assert(post("dot\n1")==503);settings.fail=false;
    assert(post("gain\n2")==200&&settings.value==4);
    for(unsigned i=0;i<6;i++){fake.rssi=i%2?-61:-44;samples(4,false);}
    assert(snapshot().phase==Change);
    overlay(panel+1);assert(panel[1+120*240+226]==0);
    assert(post("dot\n1")==200&&settings.value==5);
    overlay(panel+1);
    assert(!panel[0]&&!panel[240*240+1]&&panel[1+120*240+226]==0x3ff8);
    assert(post("calibrate")==200&&req.sent.find("calibrating")!=std::string::npos);
    samples(1,false);
    assert(snapshot().phase==Learning);
#if CONFIG_ESP32_WIFI_CSI_ENABLED
    assert(csiEnabled&&callback);
    frame.mac[0]=8;samples(20,true);assert(!snapshot().csi);
    frame.mac[0]=2;frame.rx_ctrl.channel=1;samples(20,true);assert(!snapshot().csi);
    frame.rx_ctrl.channel=6;frame.len=64;samples(20,true);assert(!snapshot().csi);
    samples(55,false);assert(snapshot().phase==Steady);
    frame.len=128;
    for(int i=0;i<5;i++){
        samples(16,true);assert(!snapshot().csi&&snapshot().phase==Steady);
        samples(8,false);assert(!snapshot().csi&&snapshot().phase==Steady);
    }
    samples(114,true);assert(snapshot().csi&&snapshot().phase==Steady);
    samples(8,true,true);assert(snapshot().csi&&snapshot().phase==Change);
    samples(30,true);assert(snapshot().phase==Steady);
    samples(8,false);assert(!snapshot().csi&&snapshot().phase==Steady);
    const auto oldRx=callback;void *oldCookie=mockCookie;
    fake.bssid[5]++;
    samples(5,false);assert(snapshot().phase==Learning);
    assert(init(settings,false)&&!callback&&!csiEnabled&&getStatus()==409);
    oldRx(oldCookie,&frame);assert(!csiMailbox::ready);
    assert(init(settings,true)&&config.load()==5);tick(ms,true);
    frame.mac[5]++;ms+=100;
    oldRx(oldCookie,&frame);assert(!csiMailbox::ready);
    callback(mockCookie,&frame);assert(csiMailbox::ready);
#endif
    tick(ms,false);
    assert(!callback&&!csiEnabled&&snapshot().phase==NoData);
    failCsi=true;samples(125,true);assert(!callback&&!csiEnabled&&snapshot().phase==Steady);
#if CONFIG_ESP32_WIFI_CSI_ENABLED
    failCsi=false;
    samples(200,false);assert(callback&&csiEnabled&&snapshot().phase==Steady);
    samples(115,true);assert(snapshot().csi&&snapshot().phase==Steady);
    samples(650,false);assert(!snapshot().csi&&snapshot().phase==Steady&&callback&&csiEnabled);
#endif
    missingAP=true;samples(5,false);
    assert(snapshot().phase==NoData&&getStatus()==200&&req.sent.find("offline")!=std::string::npos);
    assert(init(settings,false)&&getStatus()==409);
    printf("presence OK, SDK CSI %d\n",CONFIG_ESP32_WIFI_CSI_ENABLED);
}
