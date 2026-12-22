#pragma once
// HTTP 线程独占。两个基准槽按浏览器最后收到的序号命中，不依赖 TCP 连接。
// 采集、两个基准、差分输出各至多一帧。原图预留 8 字节包头，完整帧可直接发送。
namespace boxdelta {
constexpr int pixels=W*H,words=pixels+4;
struct Base {uint16_t *frame;uint32_t id;};
static Base bases[2];
static uint16_t *spare,*out;
static uint32_t sequence;
static unsigned recent;

inline uint16_t *acquire(){
    if(spare){
        auto *p=spare;spare=nullptr;return p;
    }
    auto *p=(uint16_t*)ps_malloc(words*2);
    if(p)return p+4;
    // 内存不足时优先保证截图可用。被淘汰的客户端下次从完整帧恢复。
    auto &victim=bases[bases[recent^1].frame?recent^1:recent];
    p=victim.frame;victim={};return p;
}
inline void recycle(uint16_t *p){spare=p;}

inline uint32_t pairAt(const uint16_t *p){
    uint32_t v;
    memcpy(&v,p,sizeof(v)); // 只在偶数像素处调用，不依赖指针别名
    return v;
}
inline int encode(const uint16_t *base,const uint16_t *frame){
    int n=4,x=0;
    while(x<pixels){
        const int first=x;
        if((x&1)&&base[x]==frame[x])++x;
        if(!(x&1)){
            while(x+1<pixels&&pairAt(base+x)==pairAt(frame+x))x+=2;
            if(x<pixels&&base[x]==frame[x])++x;
        }
        if(x==pixels)break;
        const int begin=x;
        // 连续 3 个未变化的像素才值得切断，短间隔直接复制。
        do{
            ++x;
            if(x+2<pixels&&base[x]==frame[x]&&base[x+1]==frame[x+1]&&base[x+2]==frame[x+2])break;
        }while(x<pixels&&x-begin<32767);
        if(n+2+x-begin>=words)return 0;
        out[n++]=uint16_t(begin-first);out[n++]=uint16_t(x-begin);
        memcpy(out+n,frame+begin,2*(x-begin));n+=x-begin;
    }
    return n;
}
inline esp_err_t send(httpd_req_t *r,uint16_t *&frame){
    const uint32_t ref=strtoul(r->uri+14,nullptr,10);
    unsigned slot=recent^1;
    if(ref&&bases[recent].id==ref)slot=recent;
    auto &base=bases[slot];
    int n=0;
    if(ref&&base.id==ref){
        if(!out)out=(uint16_t*)ps_malloc(words*2);
        if(out)n=encode(base.frame,frame);
    }
    if(!sequence)sequence=esp_random()|1;
    do{++sequence;}while(!sequence||sequence==bases[0].id||sequence==bases[1].id);
    const uint32_t prefix[]={sequence,n?ref:0};
    auto *packet=n?out:frame-4;
    memcpy(packet,prefix,sizeof(prefix));
    auto result=httpd_resp_send(r,(const char*)packet,(n?n:words)*2);
    if(result==ESP_OK){
        // 发送完毕才移交所有权。失败时客户端仍可使用之前的基准重试。
        auto *old=base.frame;
        base={frame,sequence};frame=old;recent=slot;
    }
    return result;
}
}
