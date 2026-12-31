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
static bool emptyTrail(const uint8_t *peaks){
    for(unsigned i=0;i<Activity::length;i++)if(peaks[i])return false;
    return true;
}
static void testTrail(){
    Activity a;
    Detector d;
    d.ready=d.moving=true;d.gain=1;
    const uint32_t base=0xfffffe00u;
    auto push=[&](unsigned offset,uint8_t level,bool csi=true){
        d.hit=base+offset;
        d.level=level;
        a.update(d.hit,d,csi,d.gain);
    };
    push(0,25);push(250,88);push(625,37);
    assert(a.peak[0]==88&&a.peak[1]==0);
    // 状态保持中但无新触发，跨过毫秒回绕后只应留一个历史点。
    a.update(base+1500,d,true,d.gain);
    assert(!a.peak[0]&&a.peak[1]==88);
    push(2350,48);
    assert(a.peak[0]==48&&a.peak[1]==0&&a.peak[2]==88);
    a.update(base+23999,d,true,d.gain);assert(a.peak[23]==88);
    a.update(base+24000,d,true,d.gain);assert(!a.peak[23]&&a.peak[22]==48);
    a.update(base+49999,d,true,d.gain);assert(emptyTrail(a.peak));
    push(50000,67);push(51000,91,false);
    assert(a.peak[0]==91&&!a.peak[1]);
    a.update(base+51500,d,false,2);assert(emptyTrail(a.peak));
    push(52000,30);d.ready=false;
    a.update(base+52500,d,true,d.gain);assert(emptyTrail(a.peak));
}
static void testWeak(){
    for(unsigned gain=0;gain<3;gain++){
        Detector d;
        for(unsigned i=1;i<=110;i++)d.observe(i*100,1,true,gain);
        assert(d.ready&&d.noise90==1&&d.calibration==4);
        for(unsigned i=111;i<=117;i++)d.observe(i*100,2,true,gain);
        assert(!d.moving);
        // 一次弱波动中断即从头累计。只有高档连续八帧才会触发。
        d.observe(11800,0,true,gain);
        for(unsigned i=119;i<=125;i++)d.observe(i*100,2,true,gain);
        assert(!d.moving);
        d.observe(12600,2,true,gain);assert(d.moving==(gain==2));
        d.pause();
        for(unsigned i=127;i<=133;i++)d.observe(i*100,2,true,gain);
        assert(!d.moving);
    }
    // 背景本身就在门槛下一级时，不能误用弱波动路径。
    Detector noise;
    for(unsigned i=1;i<=110;i++)noise.observe(i*100,i%6?1:2,true,2);
    assert(noise.noise90==2&&noise.threshold(2)==3);
    for(unsigned i=111;i<=140;i++)noise.observe(i*100,2,true,2);
    assert(!noise.moving);
    Detector r;
    for(unsigned i=1;i<=110;i++)r.observe(i*400,0,false,2);
    for(unsigned i=111;i<=120;i++)r.observe(i*400,1,false,2);
    assert(!r.moving);
}
int main(){
    testWeak();testTrail();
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
    assert(d.ready&&!d.moving); // 短缺口不丢基线
    assert(d.threshold(0)>d.threshold(1)&&d.threshold(1)>d.threshold(2));
    // 同一组确定性样本，分别检验静稳噪声、瞬时突变与缓慢、往返的频谱变化。
    // 每 150 ms 取一次，频点交替增减，保持平均能量不变。
    for(unsigned gain=0;gain<3;++gain)for(int kind=0;kind<3;++kind){
        for(unsigned seed=1;seed<=100;++seed){
            Analysis example;
            unsigned rng=seed;
            bool hit=false;
            for(int j=0;j<112;++j){
                Band input{};
                int amplitude=0;
                if(kind==1&&j==82)amplitude=28;
                if(kind==2&&j>=80&&j<96)amplitude=2*(j<88?j-79:95-j);
                for(int k=0;k<12;++k){
                    rng=rng*1664525u+1013904223u;
                    int noise=int((rng>>16)%3)-1;
                    input.amplitude[k]=uint8_t(64+(k%2?amplitude:-amplitude)+noise);
                }
                example.receive(1+j*150,input,gain);
                example.expire(1+j*150);
                if(j>=80&&example.useCsi&&example.csi.ready&&example.csi.moving)hit=true;
            }
            assert(hit==(kind==2));
        }
    }
    Analysis mixed;
    Band normal{};memset(normal.amplitude,64,12);
    for(unsigned i=0;i<120;i++){
        normal.layout=uint8_t((i%3)|((i&1)<<2));
        mixed.receive(start+i*100,normal,1);
        mixed.expire(start+i*100);
    }
    assert(mixed.useCsi&&mixed.csi.ready&&mixed.rate10(start+11900)==100);
    mixed.expire(start+12800);
    assert(!mixed.useCsi&&mixed.csi.ready&&!mixed.csi.moving);
    for(unsigned i=0;i<10;++i)mixed.receive(start+13000+i*100,normal,1);
    assert(mixed.useCsi&&mixed.csi.ready&&!mixed.csi.moving);
    // 单个异常频谱及其回落不应形成一次活动。
    normal.amplitude[1]=224;mixed.receive(start+14000,normal,1);
    normal.amplitude[1]=64;
    for(unsigned i=1;i<9;++i)mixed.receive(start+14000+i*100,normal,1);
    assert(!mixed.csi.moving);
    mixed.expire(start+46000);
    assert(!mixed.csi.ready&&!mixed.useCsi);
#if CONFIG_ESP32_WIFI_CSI_ENABLED
    assert(Support::allowed(WiFi.localIP(),WiFi.subnetMask(),WiFi.gatewayIP()));
    for(uint32_t v:{0u,WiFi.localIP(),0x1002a8c0u,0xff01a8c0u,0x0001a8c0u,0x0100007fu})
        assert(!Support::allowed(WiFi.localIP(),WiFi.subnetMask(),v));
    Support test;
    pingDenied=true;test.poll(0,0,5000);assert(!pingOpen&&test.error==19);
    pingDenied=false;test.poll(5000,0,5000);assert(!pingOpen);
    test.poll(10001,0,5000);assert(pingOpen==1);
    for(int i=1;i<=20;++i)test.poll(10001+i*400,100,50);
    assert(!pingOpen);test.poll(19100,0,5000);assert(!pingOpen);
    test.poll(20500,0,5000);assert(pingOpen);
    test.poll(36000,0,20000);assert(!pingOpen);
#endif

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
    assert(!emptyTrail(snapshot().activity));
    samples(10,false);
    overlay(panel+1);
    assert(panel[1+133*240+226]==0x3ff8);
    assert(getStatus()==200&&req.sent.find("\"activity\":[")!=std::string::npos);
    assert(post("calibrate")==200&&req.sent.find("calibrating")!=std::string::npos);
    assert(req.sent.find("\"activity\":[0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0]")!=std::string::npos);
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
        // 持续满十秒后，即使校准期间夹有短缺口，仍可进入 CSI。
        samples(16,true);assert(snapshot().csi==(i==4)&&snapshot().phase==Steady);
        samples(8,false);assert(!snapshot().csi&&snapshot().phase==Steady);
    }
    samples(114,true);assert(snapshot().csi&&snapshot().phase==Steady);
    assert(getStatus()==200&&req.sent.find("\"csiStatus\":\"ready\"")!=std::string::npos);
    assert(snapshot().counts.foreign&&snapshot().counts.wrongChannel&&snapshot().counts.bad);
    assert(snapshot().hz10==100&&snapshot().csiProgress==100);
    samples(8,true,true);assert(snapshot().csi&&snapshot().phase==Change);
    assert(!emptyTrail(snapshot().activity));
    samples(30,true);assert(snapshot().phase==Steady&&!emptyTrail(snapshot().activity));
    samples(8,false);assert(!snapshot().csi&&snapshot().phase==Steady);
    assert(emptyTrail(snapshot().activity));
    const auto oldRx=callback;void *oldCookie=mockCookie;
    fake.bssid[5]++;
    samples(5,false);assert(snapshot().phase==Learning);
    assert(init(settings,false)&&!callback&&!csiEnabled&&!pingOpen&&getStatus()==409);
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
