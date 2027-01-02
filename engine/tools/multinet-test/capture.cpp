// 宿主模拟 I²S 与调度。被测实现由 run.cjs 从 voicebox.h 逐字提取。
#include <atomic>
#include <thread>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <chrono>
using std::min;
static std::atomic<bool> stop{false},cancel{false};
static std::thread producer;
static bool startFails=false, fast=false;
static unsigned blocks=0,limit=0;
static bool interrupted(){return cancel;}
static void meter(int16_t *,unsigned){}
static unsigned millis(){return 1;}
static void fail(const char*){}
static void *ps_malloc(size_t size){return malloc(size);}
static void vTaskDelay(int){std::this_thread::yield();}
constexpr int pdPASS=1;
static int xTaskCreatePinnedToCore(void (*f)(void*),const char*,unsigned,void *arg,int,void*,int){
    if(startFails)return 0;
    producer=std::thread(f,arg);return pdPASS;
}
namespace services {
    static std::atomic<unsigned> tasks[1]{};
    static void departed(int){--tasks[0];}
    namespace meter {
        static int ram=0;
        static void psram(unsigned,int n){ram+=n;}
        struct Scope{Scope(int,int){}void leave(){}};
    }
}
namespace voiceMic {
    constexpr unsigned samples=320;
    static bool active=false;
    static bool begin(){blocks=0;return active=true;}
    static void end(){active=false;}
    static bool read(int16_t* out,unsigned n=samples){
        assert(active&&n==samples);
        if(!fast)std::this_thread::sleep_for(std::chrono::microseconds(90));
        for(unsigned j=0;j<n;j++)out[j]=int16_t((blocks-4)*n+j);
        if(++blocks==limit+4)stop=true;
        return true;
    }
}
#include "../../plugins/asr/front.h"
static std::atomic<unsigned> skipMs{0};
#include "capture-under-test.h"
static void finished(){
    if(producer.joinable())producer.join();
    assert(!voiceMic::active && services::meter::ram==0 && services::tasks[0]==0);
}
static void testLead(){
    // 20 ms 的低电平片段在模型启动期间积压，首字需保留足够的前导样本。
    Capture q;
    int16_t *buf=(int16_t*)calloc(Capture::capacity,sizeof(int16_t));
    assert(buf);
    q.ring=buf;
    services::meter::psram(0,Capture::capacity*2);
    for(unsigned first:{0u,1u,17u,50u,241u}){
        std::fill_n(buf,Capture::capacity,int16_t(11));
        std::fill_n(buf+first*320,320,int16_t(-800));
        q.published=(first+1)*320;
        q.taken=0;
        assert(q.seek(512));
        unsigned at=q.taken;
        assert(at%512==0&&at<=first*320&&at+asrFront::history+512>first*320);
        assert(!at||at+asrFront::history<=first*320);
        assert(!first||first<20||at>0);
    }
    q.taken=0;
    std::fill_n(buf,Capture::capacity,int16_t(9));
    assert(!q.seek(512));
    // 紧跟在低噪声之后的轻声，不能只看固定的大音量阈值。
    q.taken=0;
    for(unsigned i=0;i<320;i+=2)buf[100*320+i]=-190;
    assert(q.seek(512)&&q.taken<=100*320);
    q.close();
    finished();
}
int main(){
    testLead();
    for(unsigned chunk:{512u,160u,1024u}){
        stop=false;limit=713;
        Capture stream;
        assert(stream.begin(true));
        int16_t pcm[1024];
        unsigned count=0;
        for(unsigned n;(n=stream.read(pcm,chunk));){
            for(unsigned k=0;k<n;k++)assert(pcm[k]==int16_t(count++));
        }
        assert(!stream.failed && count==limit*320 && !overruns);
        stream.close();finished();
    }
    stop=false;limit=900;fast=true;
    {Capture stream;assert(stream.begin(true));while(!stream.done)vTaskDelay(1);
     assert(stream.failed && overruns==1 && stream.published==Capture::capacity);}
    finished();
    fast=false;
    {Capture stream;assert(stream.begin(true));cancel=true;}
    finished();
    cancel=false;startFails=true;
    {Capture stream;assert(!stream.begin(true));}
    finished();
    puts("ASR PCM FIFO: 3 frame sizes, wrap, tail, overrun, cancellation, task failure OK");
}
