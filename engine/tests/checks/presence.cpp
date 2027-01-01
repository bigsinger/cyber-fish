// cl /nologo /std:c++14 /utf-8 /EHsc /Iengine/tests/checks/presence /Fe:E:\temp\presence.exe /Fo:E:\temp\presence.obj engine/tests/checks/presence.cpp
// g++ -std=c++14 -Iengine/tests/checks/presence engine/tests/checks/presence.cpp -o /tmp/presence
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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
constexpr unsigned HTTP_GET=0,HTTP_POST=1;
constexpr unsigned MALLOC_CAP_SPIRAM=1,MALLOC_CAP_8BIT=2;
static bool oom=false;
static unsigned allocations;
static void *heap_caps_malloc(size_t n,unsigned flags){
    assert(flags==(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(oom)return nullptr;
    auto *p=malloc(n);assert(p);++allocations;return p;
}
static void heap_caps_free(void *p){assert(p&&allocations);free(p);--allocations;}
struct httpd_req_t {unsigned method=0; const char *body=nullptr;bool pin=true,local=true;std::string sent,query;};
static size_t httpd_req_get_url_query_len(httpd_req_t*r){return r->query.size();}
static int httpd_req_get_url_query_str(httpd_req_t*r,char *s,size_t len){
    if(r->query.size()>=len)return -1;
    memcpy(s,r->query.c_str(),r->query.size()+1);return 0;
}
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
static bool empty(const Trend &t){
    for(unsigned i=0;i<Trend::length;i++)if(t.peak[i]!=-1||t.density[i]!=-1)return false;
    return true;
}
static bool confirmed(const Trend &t){
    for(auto score:t.density)if(score>0)return true;
    return false;
}
static std::string series(const char *key,const int8_t *values){
    std::string expected=std::string("\"")+key+"\":[";
    for(unsigned i=0;i<Trend::length;i++){
        if(i)expected+=",";
        expected+=std::to_string(int(values[i]));
    }
    return expected+"]";
}
static void checkPayload(const Trend &t){
    assert(req.sent.find(series("trend",t.peak))!=std::string::npos);
    assert(req.sent.find(series("density",t.density))!=std::string::npos);
    assert(req.sent.find("\"stepMs\":500,\"offsetMs\":"+std::to_string(t.offsetMs)+",")!=std::string::npos);
    assert(req.sent.back()=='}'&&req.sent.size()<2056);
}
static void testTrend(){
    Trend a{};
    constexpr unsigned end=Trend::last;
    Detector d;
    d.ready=d.moving=d.measured=true;d.gain=1;
    const uint32_t base=0xfffffe00u;
    auto push=[&](unsigned offset,uint8_t level,bool hit=false,bool csi=true){
        d.last=base+offset;
        d.level=level;if(hit)d.hit=d.last;
        a.update(d.last,d,csi,d.gain);
    };
    push(0,25);push(125,88,true);
    a.update(base+200,d,true,d.gain); // 无新样本的主循环不增加命中数
    push(250,65);push(375,66,true);
    assert(a.peak[end]==88&&a.density[end]==50&&a.peak[end-1]==-1);
    // 状态保持中但无新触发。跨过 millis 回绕后，未达门槛的变化仍有真实峰值。
    push(625,37);assert(a.peak[end]==37&&!a.density[end]&&a.offsetMs==125);
    push(1500,0);
    assert(a.peak[end]==0&&a.density[end]==0&&a.peak[end-1]==-1&&a.density[end-1]==-1);
    assert(a.peak[end-2]==37&&a.peak[end-3]==88&&a.density[end-3]==50);
    a.update(base+59999,d,true,d.gain);assert(a.peak[0]==88&&a.offsetMs==499);
    a.update(base+60000,d,true,d.gain);assert(a.peak[0]==37&&!confirmed(a));
    a.update(base+120500,d,true,d.gain);assert(empty(a));
    push(121000,67,true);push(122000,91,false,false);
    assert(a.peak[end]==91&&a.peak[end-1]==-1&&!confirmed(a));
    a.update(base+122500,d,false,2);assert(empty(a));
    push(123000,30);d.ready=false;
    a.update(base+123500,d,true,d.gain);assert(empty(a));
    // 校准的最后一个样本没有扰动分，不能被记为一个 0 分观测。
    Detector x;
    for(unsigned i=0;i<=100;i++)x.observe(i*100,1,true,1);
    assert(x.ready&&!x.measured);
    a.update(x.last,x,true,1);assert(empty(a));
    x.observe(10100,1,true,1);a.update(x.last,x,true,1);
    assert(a.peak[end]>0&&!a.density[end]);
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
static void testEvidence(){
    Detector d;
    const uint32_t base=0xffffd400u;
    // 高速采样时第 120 个样本并非校准结束。最后 14 个大扰动不能独占底噪。
    for(unsigned i=0;i<=134;i++)d.observe(base+i*75,i>=121?23:1,true,1);
    assert(d.ready&&d.calibration==4&&d.noise90==1&&d.evidence(d.last)==Unknown);
    auto step=[&](unsigned diff,unsigned delay=100u){
        d.observe(d.last+delay,diff,true,1);return d.evidence(d.last);
    };
    assert(step(0)==Quiet&&step(17)==Brief&&!d.moving);
    assert(d.difference==17&&d.gateUsed==4&&d.floorUsed==1);
    assert(step(0)==Brief&&step(0,400)==Brief&&step(0,200)==Quiet);
    // 帧间隔不超 500 毫秒，三个尖峰分布在 1200 毫秒内，仍不应被拼在一起。
    d.pause();
    for(int i=0;i<8;i++)assert(step(i%2?0:9,300)!=Confirmed);
    d.pause();
    assert(step(8)==Brief&&step(8)==Brief&&step(8,550)==Brief);
    assert(step(8)==Brief&&step(8)==Confirmed);
    for(int i=1;i<10;i++)assert(step(8)==Confirmed);
    assert(step(8)==Sustained);
    for(int i=1;i<=22;i++)assert(step(0)==Decay);
    assert(step(0)==Quiet&&!d.moving&&d.level==0);
    // 低速采样时定期适配渐变环境，不必等到取满 120 个样本。
    Detector r;
    for(unsigned i=0;i<=25;i++)r.observe(i*400,0,false,1);
    assert(r.ready&&r.calibration==3);
    for(unsigned i=26;i<=55;i++)r.observe(i*400,2,false,1);
    assert(!r.moving&&r.calibration==4&&r.noise90==2);
    for(unsigned i=56;i<=85;i++)r.observe(i*400,0,false,1);
    assert(!r.moving&&r.calibration==3&&r.noise90==0);
    // 高灵敏度也必须高于同一平稳环境的 P90。
    Detector noisy;
    for(unsigned i=0;i<=100;i++)noisy.observe(i*100,i%5?2:4,true,2);
    assert(noisy.noise90==4&&noisy.threshold(2)==5);
    for(unsigned i=101;i<=130;i++)noisy.observe(i*100,4,true,2);
    assert(!noisy.moving);
}
static void testInterference(){
    // 单个频点反复受扰、信道一次整体跳变、持续交替扰动。
    for(unsigned period:{75u,110u,190u,300u})for(unsigned gain=0;gain<3;gain++)
    for(int kind=0;kind<3;kind++){
        Analysis a;
        bool seen=false,sustained=false;
        for(unsigned t=0;t<18000;t+=period){
            Band input{};
            memset(input.amplitude,64,12);
            if(t>=11000){
                if(kind==0){
                    if(t/period%2){memset(input.amplitude,56,12);input.amplitude[7]=152;}
                }else{
                    int shift=kind==1||t/period%2?22:-22;
                    for(int k=0;k<12;k++)input.amplitude[k]=uint8_t(64+(k%2?shift:-shift));
                }
            }
            a.receive(t,input,gain);a.expire(t);
            if(a.useCsi&&a.csi.moving)seen=true;
            if(a.csi.evidence(t)==Sustained)sustained=true;
        }
        assert(a.useCsi&&a.csi.ready&&seen==(kind==2)&&sustained==(kind==2));
    }
}
// 与逐秒原始数据独立计算，不重复使用设备的分级聚合算法。
static unsigned weightOf(unsigned i){
    if((i%4000>=172&&i%4000<389)||i%31==0)return 0;
    return i%7?1000:175;
}
static unsigned levelOf(unsigned i){return (i*53+i/31)%101;}
static unsigned markOf(unsigned i){return i%157==0?2:i%83==0?1:0;}
static void checkRange(const History &h,unsigned end,unsigned step,unsigned length){
    HistoryPoint output[1440];
    if(step==1)h.seconds.copy(output,0,length);
    else h.copy(step==60,output,0,length);
    const unsigned groups=(end+step-1)/step;
    for(unsigned pos=0;pos<length;pos++){
        unsigned valid=0,total=0,mark=0;
        if(pos+groups>=length){
            unsigned start=(pos+groups-length)*step;
            for(unsigned i=start;i<end&&i<start+step;i++){
                const unsigned weight=weightOf(i);
                valid+=weight;total+=weight*levelOf(i);
                if(weight&&mark<markOf(i))mark=markOf(i);
            }
        }
        int score=valid?int((total+valid/2)/valid):-1;
        assert(output[pos].value==score&&output[pos].mark==mark);
    }
}
static void testAggregation(){
    History h{};
    // 10 分只有 250ms，90 分占 750ms。两者在一秒内以真实持续时间加权。
    h.observe(0,10,2,1000);
    h.observe(250,90,0,1000);
    h.observe(1000,100,1,250); // 第二秒只有四分之一有样本。
    h.advance(3000);
    HistoryPoint row[1440];
    h.seconds.copy(row,0,60);
    assert(row[57].value==70&&row[57].mark==2);
    assert(row[58].value==100&&row[58].mark==1);
    assert(row[59].value==-1&&row[59].mark==0);
    h.copy(false,row,0,1200);
    assert(row[1199].value==76&&row[1199].mark==2);
    h.copy(true,row,0,1440);assert(row[1439].value==76&&row[1439].mark==2);
    // 断线后旧格保留，长时间无数据以空格推进，不推断无人。
    h.gap(6000);h.copy(false,row,0,1200);
    assert(row[1198].value==76&&row[1199].value==-1);
    h.gap(60000);h.copy(true,row,0,1440);
    assert(row[1439].value==76&&row[1439].mark==2);
    h.observe(60000,20,1,1000);h.advance(61000);h.copy(true,row,0,1440);
    assert(row[1438].value==76&&row[1438].mark==2&&row[1439].value==20&&row[1439].mark==1);
    h.gap(240000);h.copy(true,row,0,1440);
    assert(row[1436].value==76&&row[1437].value==20&&row[1438].value==-1&&row[1439].value==-1);
    h.gap(86400000+240000);h.copy(true,row,0,1440);
    for(unsigned i=0;i<1440;i++)assert(row[i].value==-1&&!row[i].mark);
    // 横跨 millis 回绕和完整的一昼夜，含非整分钟、缺采、部分秒和状态脉冲。
    const unsigned base=0xfff00000u;
    History full{};
    full.at=base;
    for(unsigned i=0;i<86819;){
        const unsigned at=base+i*1000u;
        if(weightOf(i)){
            full.observe(at,uint8_t(levelOf(i)),uint8_t(markOf(i)),weightOf(i));
            ++i;
        }else do{++i;}while(i<86819&&!weightOf(i));
        full.advance(base+i*1000u);
        if(i==1||i==59||i==60||i==61||i==1800||i==3600||i==86400||i==86760||i==86819){
            checkRange(full,i,1,60);checkRange(full,i,3,1200);checkRange(full,i,60,1440);
        }
    }
}
static std::string repeated(unsigned n,const char *value){
    std::string result;
    while(n--){result+=value;if(n)result+=',';}
    return result;
}
static void testHistoryApi(){
    assert(!runtime&&!allocations&&!active.load());
    oom=true;
    assert(!init(settings,true)&&!runtime&&!active.load()&&getStatus()==409);
    oom=false;
    for(unsigned round=0;round<16;round++){
        assert(init(settings,true)&&runtime&&allocations==1);
        req.query="history=hour";
        req.pin=false;assert(getStatus()==401);req.pin=true;
        assert(getStatus()==200&&req.sent=="{\"stepMs\":3000,\"values\":["+repeated(1200,"-1")+
               "],\"marks\":["+repeated(1200,"0")+"]}");
        oom=true;assert(getStatus()==503&&allocations==1);oom=false;
        req.query="history=unknown";assert(getStatus()==400);
        for(unsigned i=0;i<3600;i++){
            runtime->history.observe(ms,100,2,1000);
            ms+=1000;runtime->history.advance(ms);
        }
        req.query="history=hour";
        assert(getStatus()==200&&req.sent=="{\"stepMs\":3000,\"values\":["+repeated(1200,"100")+
               "],\"marks\":["+repeated(1200,"2")+"]}");
        req.query="history=day";
        assert(getStatus()==200&&req.sent=="{\"stepMs\":60000,\"values\":["+repeated(1380,"-1")+
               ","+repeated(60,"100")+"],\"marks\":["+repeated(1380,"0")+","+repeated(60,"2")+"]}");
        if(!round){
            // 满 24 小时后时间轴不能截短。检查最宽的 JSON 载荷和临时缓冲区回收。
            for(unsigned i=3600;i<86400;i++){
                runtime->history.observe(ms,100,2,1000);
                ms+=1000;runtime->history.advance(ms);
            }
            assert(getStatus()==200&&req.sent=="{\"stepMs\":60000,\"values\":["+repeated(1440,"100")+
                   "],\"marks\":["+repeated(1440,"2")+"]}"&&allocations==1);
        }
        req.query.clear();
        assert(getStatus()==200&&req.sent.find("\"seconds\":["+repeated(60,"100")+
               "],\"marks\":["+repeated(60,"2")+"]}")!=std::string::npos);
        // 校准和断网不丢已存记录。
        assert(post("calibrate")==200);
        ms+=3000;tick(ms,false);
        req.query="history=hour";
        assert(getStatus()==200&&req.sent.find("100,100,-1],\"marks\":[")!=std::string::npos);
        assert(init(settings,false)&&!active.load()&&!runtime&&!allocations&&getStatus()==409);
        assert(!callback&&!csiEnabled);
#if CONFIG_ESP32_WIFI_CSI_ENABLED
        assert(!pingOpen);
#endif
        req.query.clear();
    }
}
int main(){
    testAggregation();
    testWeak();testTrend();testEvidence();testInterference();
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
    assert(req.sent.find("\"motion\":\"unknown\"")!=std::string::npos);
    tick(ms,true);
    samples(120,false);
    assert(snapshot().phase==Steady&&!snapshot().csi);
    assert(getStatus()==200&&req.sent.find("\"motion\":\"quiet\"")!=std::string::npos);
    assert(req.sent.find("\"floor90\":0,\"gate\":3,\"delta\":0,\"hitAgeMs\":-1")!=std::string::npos);
    req.pin=false;assert(post("dot\n1")==401);
    req.pin=true;req.local=false;assert(post("dot\n1")==403);req.local=true;
    assert(post("dot\n2")==400&&post("gain\n1q")==400);
    settings.fail=true;assert(post("dot\n1")==503);settings.fail=false;
    assert(post("gain\n2")==200&&settings.value==4);
    for(unsigned i=0;i<6;i++){fake.rssi=i%2?-61:-44;samples(4,false);}
    assert(snapshot().phase==Change);
    assert(getStatus()==200&&req.sent.find("\"motion\":\"sustained\"")!=std::string::npos);
    auto &trend=runtime->trend;
    overlay(panel+1);assert(panel[1+120*240+226]==0&&confirmed(trend));
    assert(post("dot\n1")==200&&settings.value==5);
    overlay(panel+1);
    bool visible=false;
    for(int i=0;i<240*240;i++)if(panel[1+i]){
        assert(i%240>=201&&i%240<237&&i/240>=112&&i/240<=128);
        if(panel[1+i]==0x3ff8)visible=true;
    }
    assert(!panel[0]&&!panel[240*240+1]&&visible);
    samples(10,false);
    overlay(panel+1);
    assert(getStatus()==200&&req.sent.find("\"motion\":\"decay\"")!=std::string::npos);
    checkPayload(trend);
    // 取满值检查最坏响应长度，并覆盖 1、2、3 位数和缺测状态。
    Trend old=trend;
    memset(trend.peak,100,sizeof(trend.peak));memset(trend.density,100,sizeof(trend.density));
    assert(getStatus()==200);checkPayload(trend);
    for(unsigned i=0;i<Trend::length;i++)trend.peak[i]=trend.density[i]=int8_t(i%102-1);
    assert(getStatus()==200);checkPayload(trend);trend=old;
    assert(post("calibrate")==200&&req.sent.find("calibrating")!=std::string::npos);
    Trend blank;blank.clear();checkPayload(blank);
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
    assert(confirmed(trend));
    samples(30,true);assert(snapshot().phase==Steady&&confirmed(trend));
    samples(8,false);assert(!snapshot().csi&&snapshot().phase==Steady);
    assert(!confirmed(trend));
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
    assert(!callback&&!csiEnabled&&snapshot().phase==NoData&&empty(runtime->trend));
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
    testHistoryApi();
    printf("presence OK, SDK CSI %d, runtime %u B\n",CONFIG_ESP32_WIFI_CSI_ENABLED,unsigned(sizeof(Runtime)));
}
