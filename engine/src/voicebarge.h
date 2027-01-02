#pragma once
#include <esp_aec.h>
#include <new>
#include "voiceechoqueue.h"
#include "voicemic.h"
#include "voicewake.h"

// 电台播放时麦克风先经过 AEC，再进入 WakeNet。唤醒、命令和自检共用一条任务，
// 不同模型顺序释放。仅在播音且启用电台唤醒时分配参考环、滤波器。
namespace voiceBarge {
constexpr unsigned frame=voiceEcho::frame, capacity=voiceEcho::capacity;
static std::atomic<unsigned> blocks{0},hits{0},failures{0},locks{0};
static std::atomic<bool> active{false};
struct alignas(16) Monitor {
    boxEcho::Ring ring;
    voiceEcho::Delay timing;
    aec_handle_t filter=nullptr;
    alignas(16) int16_t mic[frame],far[frame],nearby[frame];
    unsigned pos=0,seen=0,envelope=2000;
    bool started=false;
    bool process(){
        const unsigned total=ring.written.load(),queued=ring.delay.load();
        timing.capture(mic);
        if(total>=queued+frame){
            const unsigned wanted=total-queued;
            if(!started||abs(int(wanted-pos))>512||pos>total-192){
                pos=wanted;started=true;timing.lost();
            }
            if(seen>=16&&seen%8==0){
                timing.estimate(ring.ref,pos,total);
                locks.store(timing.locks);
            }
            const int aligned=int(pos)+timing.offset;
            const unsigned cursor=aligned>=int(frame)&&unsigned(aligned)<=total?unsigned(aligned):pos;
            for(unsigned k=0;k<frame;k++)far[k]=ring.ref[(cursor-frame+k)&(capacity-1)];
            pos+=frame;
        }else memset(far,0,sizeof far);
        aec_process(filter,mic,far,nearby);
        blocks.fetch_add(1);
        if(++seen<7)return false;
        unsigned clean=0;
        for(int16_t x:nearby)clean=max(clean,unsigned(abs(int(x))));
        envelope=max(clean,envelope-envelope/32);
        const int scale=int(20000u*256/max(1250u,envelope));
        for(auto &v:nearby){
            const int x=(int(v)*scale)>>8;
            v=int16_t(x>32767?32767:x< -32768?-32768:x);
        }
        if(!voicewake::feed(nearby,frame))return false;
        hits.fetch_add(1);
        return true;
    }
};
static Monitor *monitor;
static bool begin(){
    if(monitor)return true;
    if(ESP.getFreePsram()<1024*1024||
       heap_caps_get_free_size(MALLOC_CAP_8BIT|MALLOC_CAP_INTERNAL)<36500)return false;
    auto *raw=heap_caps_aligned_alloc(16,sizeof(Monitor),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!raw)return false;
    auto *m=new(raw)Monitor;
    m->filter=aec_pro_create(16,1,5);
    if(!m->filter){m->~Monitor();heap_caps_free(m);return false;}
    monitor=m;
    services::meter::psram(0,sizeof(Monitor));
    boxEcho::target.store(&monitor->ring);
    active.store(true);
    return true;
}
static void end(){
    if(!monitor)return;
    boxEcho::target.store(nullptr);
    while(boxEcho::writers.load())vTaskDelay(1);
    active.store(false);
    aec_destroy(monitor->filter);
    monitor->~Monitor();
    memset(static_cast<void*>(monitor),0,sizeof(Monitor));
    heap_caps_free(monitor);monitor=nullptr;
    services::meter::psram(0,-int(sizeof(Monitor)));
}
}
