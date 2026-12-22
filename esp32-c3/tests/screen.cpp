// 一个线程反复覆写同一块 48 行缓冲，另一个调用实机截图接口并逐像素核对。
#include <thread>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include <cstring>
#include <cstdint>
#include <cassert>
#include <cstdio>
#include <vector>
#include <atomic>
namespace live {int updates; void publish(){++updates;}}
namespace remote {
using TickType_t=int;
using esp_err_t=int;
struct httpd_req_t{const char *uri;};
constexpr TickType_t portMAX_DELAY=-1;
constexpr int W=240,H=240,pdTRUE=1,ESP_FAIL=-11,ESP_OK=0;
constexpr int pdMS_TO_TICKS(int n){return n;}
struct Sem {
    std::mutex mu;std::condition_variable cv;bool has;
    Sem(bool free=false):has(free){}
} gate(true),resume,begin;
using SemaphoreHandle_t=Sem*;
static auto *frameLock=&gate,*resumeFrame=&resume,*ready=&begin;
int xSemaphoreTake(Sem *s,TickType_t wait){
    std::unique_lock<std::mutex> lock(s->mu);
    if(!s->has){
        if(!wait)return 0;
        if(wait==portMAX_DELAY)s->cv.wait(lock,[&]{return s->has;});
        else if(!s->cv.wait_for(lock,std::chrono::milliseconds(wait),[&]{return s->has;}))return 0;
    }
    s->has=false;return 1;
}
void xSemaphoreGive(Sem *s){
    {std::lock_guard<std::mutex> lock(s->mu);s->has=true;}
    s->cv.notify_one();
}
static bool online=true;
// INSERT_ROWS
static_assert(captureRows==48,"C3 five-stripe frame");
struct Workspace{uint16_t rows[3072];} ws;
static Workspace *work=&ws;
// INSERT_CAPTURE
bool permitted(httpd_req_t*){return true;}
int fail(httpd_req_t*,const char*,const char*){return -14;}
void httpd_resp_set_type(httpd_req_t*,const char*){}
void httpd_resp_set_hdr(httpd_req_t*,const char*,const char*){}
static int rowStep=1,packets=0,stallAt=0,failAt=0;
static std::atomic<bool> skip{false};
static std::vector<uint16_t> frame;
int httpd_resp_send_chunk(httpd_req_t*,const char *ptr,size_t n){
    if(!n)return 0;
    if(++packets==failAt)return -11;
    if(packets==stallAt){
        // 等到渲染线程实际收回缓冲区再恢复发送，避免依赖调度速度。
        auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(3);
        for(;;){
            xSemaphoreTake(frameLock,portMAX_DELAY);
            bool done=!borrowed;
            xSemaphoreGive(frameLock);
            if(done)break;
            assert(std::chrono::steady_clock::now()<deadline);
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }
    auto *p=(const uint16_t*)ptr;
    assert(n==8*W*2/rowStep);
    frame.insert(frame.end(),p,p+n/2);
    return 0;
}
// INSERT_SCREEN
std::atomic<bool> stop{false};
static uint16_t expected(int frame,int x,int y){return uint16_t(frame+x*7+y*13);}
static void draw(){
    static uint16_t p[W*captureRows];
    unsigned seq=0;
    while(!stop){
        ++seq;
        for(int top=0;top<H;top+=captureRows){
            if(skip&&top==96)continue;
            for(int y=0;y<captureRows;y++)for(int x=0;x<W;x++)p[y*W+x]=expected(seq,x,top+y);
            capture(p,top);
            assert(live::updates==seq);
        }
        std::this_thread::yield();
    }
}
static void check(){
    frame.clear();packets=0;
    httpd_req_t r{rowStep==1?"/screen":rowStep==2?"/medium":"/fast"};
    int code=screen(&r);
    if(stallAt||failAt||skip){assert(code==-11);return;}
    assert(code==0&&frame.size()==W*H/(rowStep*rowStep));
    // 第一像素反推帧号。任何混入其他帧的分段均会改变预期像素值。
    int seq=frame[0]-expected(0,rowStep/2,rowStep/2),idx=0;
    for(int y=rowStep/2;y<H;y+=rowStep)
        for(int x=rowStep/2;x<W;x+=rowStep)
            assert(frame[idx++]==expected(seq,x,y));
}
void run(){
    httpd_req_t r{"/screen"};
    assert(screen(&r)==-14);
    std::thread t(draw);
    for(int j=0;j<500;j++){
        rowStep=j%3+1;
        check();
        if(j%10==0){
            failAt=4;check();failAt=0;
        }
    }
    // 分别在段中和段末模拟慢连接，再主动漏掉中间 48 行。
    rowStep=1;stallAt=1;check();stallAt=12;check();stallAt=0;
    skip=true;check();skip=false;
    for(int j=0;j<100;j++){rowStep=j%3+1;check();}
    for(rowStep=1;rowStep<=3;rowStep++)check();
    stop=true;t.join();
    assert(nextTop==-1&&!borrowed);
    printf("PASS C3 5x48 frame, skipped segment, concurrent 603 snapshots 240/120/80, 50 network failures, renderer absent, slow socket mid-stripe and end-stripe cancellation and recovery\n");
}
}
int main(){remote::run();}
