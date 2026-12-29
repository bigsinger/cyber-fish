#pragma once
#include <atomic>
#include <new>
#include <esp_aec.h>
#include "voicemic.h"
#include "voicewake.h"

// 回答期间的音频仅供本地 AEC 和「你好小智」识别，不作为下一轮上行数据。
// 待机和回放交替使用同一个 WakeNet 模型，finish() 等待任务结束才归还所有权。
namespace voiceBarge {
constexpr unsigned frame=256, capacity=4096;
static std::atomic<unsigned> blocks{0},hits{0},failures{0},stack{0},elapsed{0};
static std::atomic<bool> active{false};
static std::atomic<unsigned> rawMax{0},cleanMax{0};

struct alignas(16) Monitor {
    alignas(16) int16_t ref[capacity]{},mic[frame],far[frame],nearby[frame];
    std::atomic<unsigned> written{0},depth{0};
    std::atomic<bool> end{false},done{false},cut{false};
    unsigned pos=0,seen=0,envelope=2000;
    bool started=false,trial=false;

    bool process(aec_handle_t aec){
        const unsigned total=written.load();
        const unsigned queued=depth.load();
        // 回放在每个 8 ms 的 DMA 块写入后提供参考。保留一块提前量，
        // 两路 I²S 用采样计数同步，只有明显欠载或积压时才重定位。
        const unsigned delaySamples=(queued>=3?queued-2:1)*128;
        if(total>=delaySamples+frame){
            const unsigned wanted=total-delaySamples;
            if(!started||abs(int(wanted-pos))>256){
                pos=wanted;started=true;
            }
            for(unsigned k=0;k<frame;k++)far[k]=ref[(pos-frame+k)&(capacity-1)];
            pos+=frame;
        }else memset(far,0,sizeof far);
        aec_process(aec,mic,far,nearby);
        blocks.store(++seen);
        // 前端先按原始量程做回声消除，之后再恢复待机模型使用的电平。
        if(seen<7)return false;
        // 快速抑制大音量，约半秒缓慢恢复。只调节唤醒模型输入，避免回声
        // 过强削顶或人声经 AEC 后过弱。统计不含音频内容的电平峰值。
        unsigned loud=0,clean=0;
        for(unsigned i=0;i<frame;++i){
            loud=max(loud,unsigned(abs(int(mic[i]))));
            clean=max(clean,unsigned(abs(int(nearby[i]))));
        }
        if(loud>rawMax.load())rawMax.store(loud);
        if(clean>cleanMax.load())cleanMax.store(clean);
        envelope=max(clean,envelope-envelope/32);
        const int scale=int(20000u*256/max(1250u,envelope));
        for(auto &v:nearby){
            const int x=(int(v)*scale)>>8;
            v=int16_t(x>32767?32767:x< -32768?-32768:x);
        }
        if(!voicewake::feed(nearby,frame))return false;
        hits.fetch_add(1);
        if(!trial)cut.store(true);
        return true;
    }
    static void run(void *arg){
        auto &m=*static_cast<Monitor*>(arg);
        auto aec=aec_pro_create(16,1,5);
        if(!aec||!voicewake::begin(true))failures.fetch_add(1);
        else{
            const uint32_t start=millis();
            active.store(true);
            while(!m.end.load()){
                if(!voiceMic::read(m.mic,frame,true)){failures.fetch_add(1);break;}
                if(m.end.load())break;
                const bool hit=m.process(aec);
                elapsed.store(millis()-start);
                if(hit)break;
            }
        }
        active.store(false);
        voicewake::end();
        if(aec)aec_destroy(aec);
        stack.store(uxTaskGetStackHighWaterMark(nullptr));
        m.done.store(true);
        vTaskDelete(nullptr);
    }
};
static Monitor *monitor;
static bool listening(){return monitor&&monitor->cut.load();}
static void begin(bool trial){
    blocks.store(0);elapsed.store(0);rawMax.store(0);cleanMax.store(0);
    if(monitor||!voicewake::available()||ESP.getFreePsram()<1024*1024||
       heap_caps_get_free_size(MALLOC_CAP_8BIT|MALLOC_CAP_INTERNAL)<48000){failures.fetch_add(1);return;}
    auto *raw=heap_caps_aligned_alloc(16,sizeof(Monitor),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!raw){failures.fetch_add(1);return;}
    auto *m=new(raw) Monitor;
    m->trial=trial;
    if(!voiceMic::begin()||xTaskCreatePinnedToCore(Monitor::run,"voice-echo",10240,m,3,nullptr,tskNO_AFFINITY)!=pdPASS){
        voiceMic::end();m->~Monitor();heap_caps_free(m);failures.fetch_add(1);return;
    }
    monitor=m;
}
static void reference(const int32_t *pcm,unsigned length,unsigned depth){
    auto *m=monitor;
    if(!m||m->done.load())return;
    const unsigned offset=m->written.load();
    for(unsigned i=0;i<length;++i)
        m->ref[(offset+i)&(capacity-1)]=int16_t(pcm[4*i+2]>>16);
    m->depth.store(depth);
    m->written.store(offset+length);
}
static bool finish(){
    auto *m=monitor;
    if(!m)return false;
    m->end.store(true);
    while(!m->done.load())delay(2);
    const bool wake=m->cut.load();
    m->~Monitor();
    memset(static_cast<void*>(m),0,sizeof(Monitor));
    heap_caps_free(m);monitor=nullptr;
    return wake;
}
} // namespace voiceBarge
