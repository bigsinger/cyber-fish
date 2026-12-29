// run.py 插入 remote.h 的实际代码。用确定性信号量模拟两核交错，无需板子和网络。
#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "care.h"

namespace live { void publish(){} }
namespace remote {
enum Reply { ACCEPT,BUSY };
struct State { int sequence; };
struct Response { uint32_t id;Reply reply;State state; };
// INSERT_WORKSPACE
static int revision;
static State snapshot,*snapshots=&snapshot;
static Response answer,*answers=&answer;
template<class T> void xQueueOverwrite(T *dst,const T *src){*dst=*src;}
static void live(State &s){s.sequence=++revision;}
// INSERT_PUBLISH
// INSERT_JSON

constexpr int W=240,H=240;
struct httpd_req_t { const char *uri; };
using esp_err_t=int;
using TickType_t=int;
constexpr int pdMS_TO_TICKS(int ms){return ms;}
static bool online=true,requested,completed;
static bool *needFrame=&requested,*ready=&completed;
static uint16_t *photo;
static bool permittedFlag=true,noMemory=false;
static int outstanding,frame,allocations,sent,step,sendResult;
static uint16_t pixels[W*H];
static uint16_t valueAt(int i){return uint16_t(i+frame*257);}
static void *ps_malloc(size_t n){
    assert(n==sizeof(pixels)&&!outstanding&&!photo&&!requested&&!completed);
    if(noMemory)return nullptr;
    auto *p=std::malloc(n);
    assert(p);
    ++outstanding;++allocations;
    return p;
}
static void free(void *ptr){
    assert(ptr&&ptr==photo&&outstanding==1&&!completed&&!requested);
    --outstanding;
    std::free(ptr);
}
static bool permitted(httpd_req_t*){return permittedFlag;}
static int fail(httpd_req_t*,const char*,const char *msg){
    if(!strcmp(msg,"memory"))return -1;
    if(!strcmp(msg,"pin"))return -2;
    assert(!strcmp(msg,"busy"));return -3;
}
static void httpd_resp_set_type(httpd_req_t*,const char *){}
static void httpd_resp_set_hdr(httpd_req_t*,const char *,const char *){}
static int httpd_resp_send(httpd_req_t*,const char *data,size_t n){
    assert(outstanding==1&&!requested&&!completed);
    assert((const uint16_t*)data==photo&&n==sizeof(pixels)/(step*step));
    size_t j=0;
    for(int y=step/2;y<H;y+=step)
        for(int x=step/2;x<W;x+=step)assert(photo[j++]==valueAt(y*W+x));
    assert(n==j*sizeof(*photo));
    ++sent;
    return sendResult;
}
enum Mode { NORMAL,UNCLAIMED,CLAIMED,JUST_FINISHED,WAIT_OLD };
static Mode mode;
static void xSemaphoreGive(bool *s){assert(!*s);*s=true;}
static int xSemaphoreTake(bool *s,int wait);
// INSERT_CAPTURE
static int xSemaphoreTake(bool *s,int wait){
    if(wait){
        assert(s==ready&&wait==900&&photo&&outstanding==1);
        if(mode==UNCLAIMED){assert(requested);return 0;}
        if(mode==CLAIMED){assert(requested);requested=false;return 0;}
        if(mode==WAIT_OLD){assert(!requested&&!*s);return 0;}
        if(requested){
            ++frame;
            for(int i=0;i<W*H;i++)pixels[i]=valueAt(i);
            capture(pixels);
            if(mode==JUST_FINISHED){assert(*s);return 0;}
        }
    }
    if(!*s)return 0;
    *s=false;
    return 1;
}
// INSERT_SCREEN

static void done(){assert(!photo&&!outstanding&&!requested&&!completed);}
void run(){
    Workspace ws{};work=&ws;
    for(uint32_t i=0;i<1000;i++){
        respond(25+i,BUSY);
        work->http=*answers;
        assert(work->http.id==25+i&&work->http.reply==BUSY&&snapshot.sequence==work->http.state.sequence);
        publish();
        assert(snapshot.sequence==work->http.state.sequence+1);
        Json j;
        assert(j.buffer==ws.payload&&j.limit==sizeof(ws.payload));
        j.string("a\"b");assert(!strcmp(j.buffer,"\"a\\\"b\""));
    }
    httpd_req_t req{"/screen"};
    permittedFlag=false;assert(screen(&req)==-2);done();permittedFlag=true;
    noMemory=true;assert(screen(&req)==-1);done();noMemory=false;
    for(int i=0;i<1000;i++){
        step=i%3+1;req.uri=step==1?"/screen":step==2?"/medium":"/fast";
        mode=NORMAL;sendResult=i%2?-4:0;assert(screen(&req)==sendResult);done();
        // 未领取就超时，可以撤销请求并马上回收。
        mode=UNCLAIMED;assert(screen(&req)==-3);done();
        // 领取后迟到，连续两次超时。禁止复用正在写入的缓冲区。
        mode=CLAIMED;assert(screen(&req)==-3);assert(photo&&outstanding&&!requested&&!completed);
        mode=WAIT_OLD;assert(screen(&req)==-3);assert(photo&&outstanding&&!requested&&!completed);
        memset(photo,0xff,sizeof(pixels));xSemaphoreGive(ready);
        mode=NORMAL;assert(screen(&req)==sendResult);done();
        // 在等待超时和撤销尝试之间写完，下一次要丢掉旧帧。
        mode=JUST_FINISHED;assert(screen(&req)==-3);assert(photo&&outstanding&&!requested&&completed);
        mode=NORMAL;assert(screen(&req)==sendResult);done();
    }
    assert(sent==3000&&allocations==4000);
    printf("PASS 1000 replies, %d photo allocations, %d sends including HTTP errors, outstanding=%d\n",
           allocations,sent,outstanding);
}
}
int main(){remote::run();}
