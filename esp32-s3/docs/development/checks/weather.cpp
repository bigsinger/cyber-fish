// S3 在没有浏览器时也应按计划查询天气。以模拟队列和时钟驱动固件调度器。
#include "widgets.h"
#include <cassert>
#include <cstdio>
#include <ctime>
namespace ascii {static int timeOfDay=-1;}
using QueueHandle_t=int;
static uint32_t nowMs=0xfffff000u; // 首次定时跨过 millis 回绕
static int workers,ntpStarts,queued;
static uint32_t millis(){return nowMs;}
static void configTime(int,int,const char*,const char*,const char*){++ntpStarts;}
static int xQueueCreate(int,size_t){static int id;return ++id;}
static constexpr int pdPASS=1,pdTRUE=1,tskIDLE_PRIORITY=0;
static int xTaskCreatePinnedToCore(void(*)(void*),const char*,size_t,void*,int,void*,int core){
    assert(core==0);++workers;return pdPASS;
}
// INSERT_TYPES
static bool timed=false,waiting=false,ready=false;
static time_t time(time_t*){return timed ? 1760000000 : 0;}
static Query pending;
static Result reply;
static int xQueueOverwrite(int q,Query *p){
    assert(q==requests&&!waiting);
    pending=*p;waiting=true;++queued;return pdTRUE;
}
static void xQueueReset(int q){assert(q==requests);waiting=false;}
static int xQueueReceive(int q,Result *p,int){
    assert(q==results);
    if(!ready)return 0;
    *p=reply;ready=false;return pdTRUE;
}
static void worker(void*){} // 在测试里通过 finish() 交回模拟的 HTTPS 结果。
// INSERT_LAUNCH
// INSERT_PLACE
// INSERT_TICK
}
int main(){
    using namespace widgets;
    using namespace weather;
    auto step=[](unsigned ms=0,bool online=true){nowMs+=ms;tick(online,true);};
    auto finish=[&](int code){
        assert(waiting);waiting=false;
        reply={pending.ticket,code,-4};ready=true;step();
    };
    step();assert(reading.status==OFF&&!queued&&!ntpStarts);
    assert(widgets::select(Weather,7));
    step();assert(reading.status==NO_PLACE&&!queued&&ntpStarts==1);
    place(1200,-900,"A");
    step(0,false);assert(reading.status==NO_NETWORK&&!queued);
    step();assert(reading.status==WAIT_CLOCK&&!queued);
    timed=true;step();
    assert(reading.status==FETCHING&&queued==1&&pending.lat==1200&&pending.lon==-900);
    finish(61);assert(reading.status==FRESH&&reading.temp==-4&&reading.age==0);
    step(1799999);assert(!waiting&&reading.age==29);
    step(1);assert(queued==2);finish(-1);
    assert(reading.status==FAILED&&reading.code==61);
    step(299999);assert(!waiting);
    step(1);assert(queued==3);finish(2);
    assert(reading.status==FRESH&&reading.code==2);
    step(90*60000-1,false);assert(reading.code==2&&reading.age==89);
    step(1,false);assert(reading.code==-1&&reading.age==-1);
    step();assert(queued==4&&waiting);
    // 旧城市的在途结果不能覆盖新城市，关闭后也不能让任务自己重启。
    auto old=pending;waiting=false;
    place(-123,456,"B");step();
    assert(queued==5&&pending.lat==-123&&pending.lon==456);
    reply={old.ticket,99,30};ready=true;step();assert(reading.code==-1&&waiting);
    finish(3);assert(reading.code==3);
    assert(widgets::select(Weather,6));reset();
    step(3600000);assert(reading.status==OFF&&!waiting&&queued==5&&workers==1&&ntpStarts==1);
    puts("PASS S3 autonomous weather: clock, reconnect, 30/5/90 min, rollover, stale results, off");
}
