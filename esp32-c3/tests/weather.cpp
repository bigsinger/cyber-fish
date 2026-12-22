// 时间、堆容量、任务和 HTTPS 结果均由测试控制。调度与重试逻辑取自共享头文件。
#include <cstdint>
#include <cstdio>
#include <cassert>
#include <ctime>
#include "widgets.h"
namespace ascii {static double timeOfDay;}
using QueueHandle_t=int;
static unsigned fakeNow=1255;
static unsigned heap=100*1024,largest=29*1024;
constexpr int MALLOC_CAP_INTERNAL=1,MALLOC_CAP_8BIT=2,pdPASS=1,pdTRUE=1,tskIDLE_PRIORITY=0;
static size_t heap_caps_get_free_size(int){return heap;}
static size_t heap_caps_get_largest_free_block(int){return largest;}
static int uxTaskGetStackHighWaterMark(void*){return 0;}
static unsigned millis(){return fakeNow;}
static void configTime(int,int,const char*,const char*,const char*){}
static QueueHandle_t xQueueCreate(int,size_t){return 1;}
static int destroyed,launched,attempts;
static bool failTask=false,failTls=false;
static void vTaskDelete(void*){++destroyed;}
static int xTaskCreate(void(*)(void*),const char*,size_t,void*,int,void*){
    if(failTask)return 0;
    ++launched;return pdPASS;
}
struct Print { operator bool(){return false;} void printf(const char*,...){} } Serial;
// INSERT_TYPES
static time_t fixedTime;
static time_t time(time_t*){return fixedTime+fakeNow/1000;}
static bool hasResult;
static Result ret;
static Result retrieve(Query q){++attempts;return Result{q.ticket,failTls?-1:2,28};}
static void xQueueOverwrite(int,Result*r){ret=*r;hasResult=true;}
static int xQueueReceive(int,Result*r,int){if(!hasResult)return 0;*r=ret;hasResult=false;return pdTRUE;}
// INSERT_WORKER
// INSERT_PLACE
// INSERT_TICK
}
int main(){
    using namespace widgets;
    config.mask=(1<<Weather);
    weather::place(0,0,"A");
    auto step=[](int ms=0){fakeNow+=ms;weather::tick(true,false);};
    auto checkBusy=[](){assert(reading.status==FETCHING&&weather::inFlight&&weather::running);};
    auto checkFailed=[](){assert(reading.status==FAILED&&!weather::inFlight&&!weather::running);};
    auto run=[](){weather::worker(nullptr);assert(launched==destroyed);};
    weather::tick(false,false);assert(reading.status==NO_NETWORK&&!launched);
    step();assert(reading.status==WAIT_CLOCK&&!launched);
    weather::fixedTime=1735689600;
    // 分别模拟总量不足、碎片过多、任务创建失败、创建后堆不足。
    heap=55*1024;step();checkFailed();
    step(299999);checkFailed();assert(!launched);
    heap=99*1024;largest=16*1024;step(1);checkFailed();assert(!launched);
    largest=20*1024;failTask=true;step(300000);checkFailed();
    failTask=false;step(300000);checkBusy();
    heap=43*1024;run();step();checkFailed();assert(!attempts);
    heap=99*1024;step(300000);checkBusy();run();step();
    assert(reading.status==FRESH&&reading.code==2&&reading.temp==28&&attempts==1);
    // 请求失败后仍保留上次读数。切换地点时旧请求的结果不能覆盖新地点。
    failTls=true;step(1800000);run();step();checkFailed();
    assert(reading.code==2&&reading.temp==28&&attempts==2);
    failTls=false;step(300000);checkBusy();
    weather::place(20,45,"B");step();
    assert(launched==4&&!weather::running&&weather::inFlight);
    run();step();checkBusy();assert(launched==5&&reading.code==-1);
    run();step();assert(reading.status==FRESH&&reading.code==2);
    printf("PASS C3 weather low heap/contiguous memory, worker creation, TLS failure, five-minute retries, stale query, previous value retention and task cleanup\n");
}
