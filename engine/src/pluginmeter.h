#pragma once
#include <stdint.h>
#include <atomic>

// 每项只有宿主主循环写入滑动窗口。分母是两个核实际收到的节拍总数。
// 保留约四秒以抑制单点误差，差值按无符号处理回绕，换代后不继承旧样本。
namespace services { namespace meter {
struct Window {
    struct Point { unsigned all,hits; } ring[4]{};
    unsigned pos=0,used=0,version=0;
    int advance(unsigned all,unsigned hits,unsigned serial){
        if(version!=serial){version=serial;pos=used=0;}
        const auto base=ring[used==4?pos:0];
        int result=-1;
        if(used&&all!=base.all){
            const unsigned n=all-base.all,h=hits-base.hits;
            result=h>=n?1000:int((uint64_t(h)*1000+n/2)/n);
        }
        ring[pos]={all,hits};pos=(pos+1)%4;
        if(used<4)++used;
        return result;
    }
};
}}
#ifdef CYBERBOX_PLUGIN_METER
#ifndef METER_TEST
#include <esp_freertos_hooks.h>
#endif
namespace services { namespace meter {
constexpr unsigned nativeCount=servicebank::slots, count=nativeCount+packages::pluginSlots;
constexpr unsigned addon(unsigned i){return nativeCount+i;}
struct Usage {
    std::atomic<int> local{0},external{0},cpu{-1};
    std::atomic<unsigned> serial{0};
    Window window;
};
static Usage usage[count];
static void reset(unsigned id){
    usage[id].serial.fetch_add(1);
    usage[id].cpu.store(-1);
}
static void ram(unsigned id,int delta){usage[id].local.fetch_add(delta);}
static void psram(unsigned id,int delta){usage[id].external.fetch_add(delta);}
struct Charge {
    unsigned id,stack,external;
    Charge(unsigned i,unsigned s,unsigned p=0):id(i),stack(s),external(p){
        if(stack)ram(id,int(stack));
        if(external)psram(id,int(external));
    }
    Charge(const Charge&)=delete;
    void leave(){
        if(stack){ram(id,-int(stack));stack=0;}
        if(external){psram(id,-int(external));external=0;}
    }
    ~Charge(){leave();}
};

// 只标记进入插件的任务范围，阻塞等待期间该核调度的其他任务不算给插件。
// 占用对象均在内部 DRAM，节拍回调不分配、不加锁、不进入插件的映射区。
struct Tag {
    std::atomic<TaskHandle_t> task{nullptr};
    std::atomic<unsigned> owner{0};
};
static Tag tags[12];
struct Scope:Charge {
    Tag *tag=nullptr;
    Scope(unsigned i,unsigned s=0,unsigned p=0):Charge(i,s,p){
        auto self=xTaskGetCurrentTaskHandle();
        for(auto &t:tags){
            TaskHandle_t empty=nullptr;
            if(t.task.compare_exchange_strong(empty,self)){
                tag=&t;t.owner.store(i+1);break;
            }
        }
    }
    void leave(){
        if(tag){tag->owner.store(0);tag->task.store(nullptr);tag=nullptr;}
        Charge::leave();
    }
    ~Scope(){leave();}
};
struct Samples {
    std::atomic<unsigned> all{0},hits[count]{};
};
static Samples samples[2];
static void IRAM_ATTR sample(){
    auto &s=samples[xPortGetCoreID()];
    // 单核各有独立计数器，只有本核回调写。此处只用 32 位对齐的原子读写。
    s.all.store(s.all.load(std::memory_order_relaxed)+1,std::memory_order_relaxed);
    const auto self=xTaskGetCurrentTaskHandle();
    if(!self)return;
    for(auto &t:tags){
        if(t.task.load(std::memory_order_acquire)!=self)continue;
        auto owner=t.owner.load(std::memory_order_relaxed);
        if(!owner)continue;
        auto &hits=s.hits[owner-1];
        hits.store(hits.load(std::memory_order_relaxed)+1,std::memory_order_relaxed);
        break;
    }
}
static std::atomic<uint32_t> requested{0};
static std::atomic<bool> sampling{false};
static std::atomic<bool> failed{false};
static void poll(uint32_t now){
    static uint32_t then=0;
    uint32_t req=requested.load();
    if(!req)return;
    if(int32_t(now-req)>15000){
        if(sampling.exchange(false)){
            for(unsigned k=0;k<2;k++)esp_deregister_freertos_tick_hook_for_cpu(sample,k);
        }
        requested.compare_exchange_strong(req,0);
        failed.store(false);
        return;
    }
    if(!sampling.load()){
        if(failed.load())return;
        for(unsigned k=0;k<2;k++){
            if(esp_register_freertos_tick_hook_for_cpu(sample,k)!=ESP_OK){
                if(k)esp_deregister_freertos_tick_hook_for_cpu(sample,0);
                failed.store(true);return;
            }
        }
        for(auto &u:usage){u.window={};u.cpu.store(-1);}
        sampling.store(true);
    }else if(now-then<1000)return;
    then=now;
    const auto total=samples[0].all.load()+samples[1].all.load();
    for(unsigned i=0;i<count;i++){
        auto &u=usage[i];unsigned serial=u.serial.load();
        auto val=u.window.advance(total,samples[0].hits[i].load()+samples[1].hits[i].load(),serial);
        u.cpu.store(val);
        if(u.serial.load()!=serial)u.cpu.store(-1);
    }
}
template<class Json> static void append(Json &j,unsigned i,bool active,unsigned extraPs=0){
    auto &u=usage[i];
    int inner=u.local.load(),outer=u.external.load();
    if(active)requested.store(millis()|1u);
    const int cpu=!active?0:failed.load()?-2:sampling.load()?u.cpu.load():-1;
    j.append(",\"ramBytes\":%u,\"psramBytes\":%u,\"cpu10\":%d",
        inner>0?unsigned(inner):0u,extraPs+(outer>0?unsigned(outer):0u),cpu);
}
}}
#endif
