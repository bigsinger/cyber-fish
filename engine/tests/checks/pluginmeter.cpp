#include <cassert>
#include <cstdint>
#define CYBERBOX_PLUGIN_METER 1
#define METER_TEST
#define IRAM_ATTR
#define ESP_OK 0
using TaskHandle_t=void*;
namespace servicebank { constexpr unsigned slots=4; }
namespace packages { constexpr unsigned pluginSlots=8; }
static int tasks[4],core,registered,fail=-1;
static TaskHandle_t current;
static uint32_t now;
static uint32_t millis(){return now;}
static int xPortGetCoreID(){return core;}
static TaskHandle_t xTaskGetCurrentTaskHandle(){return current;}
static int esp_register_freertos_tick_hook_for_cpu(void(*)(),int c){
    if(c==fail)return -1;
    assert(!(registered&(1<<c)));registered|=1<<c;return 0;
}
static void esp_deregister_freertos_tick_hook_for_cpu(void(*)(),int c){
    assert(registered&(1<<c));registered&=~(1<<c);
}
#include "../../src/pluginmeter.h"
using namespace services::meter;
struct Json {
    unsigned ram,ps;int cpu;
    void append(const char*,unsigned a,unsigned b,int c){ram=a;ps=b;cpu=c;}
};
int main(){
    Window w;
    assert(w.advance(0xfffffff0u,0xfffffff0u,0)==-1);
    assert(w.advance(16,0,0)==500);
    assert(w.advance(48,0,0)==250);
    assert(w.advance(80,0,0)==167);
    assert(w.advance(112,0,0)==125);
    assert(w.advance(144,0,0)==0);
    assert(w.advance(176,32,1)==-1);
    Json j;
    now=100;
    append(j,0,true);assert(j.cpu==-1);
    poll(now);assert(registered==3);
    current=tasks;
    Scope worker(0,12288,32768);
    current=tasks+1;
    Scope lua(addon(3),10240,4096);
    for(int sec=0;sec<5;sec++){
        for(int i=0;i<1000;i++){
            // 每秒两个核共 2000 个样本。任务等待时其他任务的节拍不算入插件。
            core=0;current=i<500?tasks:tasks+2;sample();
            core=1;current=i<10?tasks+1:tasks+3;sample();
        }
        now+=1000;poll(now);
        append(j,0,true);assert(j.ram==12288&&j.ps==32768&&j.cpu==250);
        append(j,addon(3),true,9856);assert(j.ram==10240&&j.ps==13952&&j.cpu==5);
        append(j,1,true);assert(!j.ram&&!j.ps&&!j.cpu);
    }
    worker.leave();worker.leave();lua.leave();
    append(j,0,false);assert(!j.ram&&!j.ps&&!j.cpu);
    for(int i=0;i<1000;i++){
        current=tasks;Scope s(0,4096,1024);
        {Charge c(0,64,0);append(j,0,true);assert(j.ram==4160&&j.ps==1024);}
    }
    reset(0);append(j,0,true);assert(!j.ram&&!j.ps&&j.cpu==-1);
    append(j,addon(3),false,596);assert(!j.ram&&j.ps==596&&!j.cpu);
    now+=15100;poll(now);assert(!registered);
    fail=1;append(j,0,true);poll(now);assert(!registered);
    append(j,0,true);assert(j.cpu==-2);
    now+=16000;poll(now);fail=-1;append(j,0,true);poll(now);
    assert(registered==3&&j.cpu==-1);
    now+=16000;poll(now);assert(!registered);
}
