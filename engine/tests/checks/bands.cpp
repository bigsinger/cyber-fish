// 在两条桌面线程中执行 fishbody.h 的行分配代码，模拟另一核忙、抢先完成、未参与的情况。
#include <cassert>
#include <atomic>
#include <condition_variable>
#include <thread>
#include <mutex>
#include <cstdio>

struct Event {
    std::mutex mx;
    std::condition_variable cv;
    bool available=false;
    void give(){
        std::lock_guard<std::mutex> lock(mx);
        available=true;
        cv.notify_one();
    }
    void take(){
        std::unique_lock<std::mutex> lock(mx);
        cv.wait(lock,[&](){return available;});
        available=false;
    }
};
using SemaphoreHandle_t=Event*;
using TaskHandle_t=std::thread*;
using portMUX_TYPE=std::mutex;
#define portMUX_INITIALIZER_UNLOCKED {}
#define portENTER_CRITICAL(g) (g)->lock()
#define portEXIT_CRITICAL(g) (g)->unlock()
static constexpr int portMAX_DELAY=-1,pdTRUE=1,pdPASS=1;
static std::atomic<bool> stop{false};
static Event notify;
struct Exit {};
void ulTaskNotifyTake(int,int){
    notify.take();
    if(stop)throw Exit{};
}
void xTaskNotifyGive(TaskHandle_t){notify.give();}
int xTaskCreatePinnedToCore(void (*run)(void*),const char*,int,void*,int,TaskHandle_t *t,int){
    *t=new std::thread([run](){try{run(nullptr);}catch(Exit&){}});
    return pdPASS;
}
Event* xSemaphoreCreateBinary(){return new Event;}
void xSemaphoreTake(Event *sem,int){sem->take();}
void xSemaphoreGive(Event *sem){sem->give();}
void vSemaphoreDelete(Event *sem){delete sem;}

// INSERT_BANDS

int main(){
    std::atomic<unsigned> lines[240]{};
    const auto primary=std::this_thread::get_id();
    unsigned secondary=0;
    for(unsigned frame=1;frame<=24000;++frame){
        int first=frame%93,end=first+1+frame%(240-first);
        auto draw=[&](int a,int b){
            assert(a>=first&&b<=end&&a<b);
            if(std::this_thread::get_id()!=primary)secondary+=b-a;
            if((frame+a)%7==0)std::this_thread::yield();
            for(int j=a;j<b;++j){
                unsigned old=lines[j].exchange(frame);
                assert(old==0);
            }
        };
        if(frame%2)bands::run(draw,first,end);
        else bands::run([&](int a,int b){draw(a,b);},first,end);
        for(int j=first;j<end;++j)assert(lines[j].exchange(0)==frame);
    }
    {
        std::lock_guard<std::mutex> lock(notify.mx);
        stop=true;
    }
    notify.give();
    bands::helper->join();
    delete bands::helper;
    vSemaphoreDelete(bands::done);
    std::printf("PASS 24000 projection batches, worker rows %u\n",secondary);
}
