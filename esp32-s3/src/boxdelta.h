#pragma once
// HTTP 线程独占。两个基准槽按浏览器最后收到的序号命中，不依赖 TCP 连接。
// 采集、两个基准、差分输出各至多一帧。原图预留 8 字节包头，完整帧可直接发送。
namespace boxdelta {
constexpr int pixels=W*H,words=pixels+4;
constexpr int headroom=128; // 预留 HTTP 头，和二进制包一起提交给 TCP
inline uint16_t *allocate(){
    auto *p=(uint16_t*)ps_malloc(words*2+headroom);
    return p?p+headroom/2:nullptr;
}
struct Base {uint16_t *frame;uint32_t id;};
static Base bases[2];
static uint16_t *spare,*out;
static uint32_t sequence;
static unsigned recent;

inline uint16_t *acquire(){
    if(spare){
        auto *p=spare;spare=nullptr;return p;
    }
    auto *p=allocate();
    if(p)return p+4;
    // 内存不足时优先保证截图可用。被淘汰的客户端下次从完整帧恢复。
    auto &victim=bases[bases[recent^1].frame?recent^1:recent];
    p=victim.frame;victim={};return p;
}
inline void recycle(uint16_t *p){spare=p;}

inline uint32_t pairAt(const uint16_t *p){
    uint32_t v;
#if defined(__GNUC__)
    p=(const uint16_t*)__builtin_assume_aligned(p,4);
#endif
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
// 浏览器可选的紧凑格式。只编码变化像素，一段 1..16 点，短跳距和长度共一字节。
// 255 表示紧随 RGB565 原值，其他值命中本包颜色表。哈希碰撞只增加字节，绝不量化。
// p=2 允许单字节跳过 15..255 个像素。连续同色可写一个颜色和一个长度。
// 模板生成两版，不增加常驻缓冲。跨过未变化的同色像素也能精确还原。
template<bool grouped>
#if defined(__GNUC__) && defined(__XTENSA__)
__attribute__((optimize("O2")))
#endif
inline int pack(const uint16_t *base,const uint16_t *frame){
    uint16_t colors[256]={};
    auto *bytes=(uint8_t*)out;
    int n=10,x=0;
    while(x<pixels){
        int first=x;
        if((x&1)&&base[x]==frame[x])++x;
        if(!(x&1)){
            while(x+1<pixels&&pairAt(base+x)==pairAt(frame+x))x+=2;
            if(x<pixels&&base[x]==frame[x])++x;
        }
        if(x>=pixels)break;
        if(n+4+48>=words*2)return 0;
        int skip=x-first,token=n++,start=x;
        if(skip>=15){
            if(!grouped){bytes[n++]=skip;bytes[n++]=skip>>8;}
            else if(skip<256)bytes[n++]=skip;
            else if(skip<3840){bytes[n++]=skip>>8;bytes[n++]=skip;}
            else {bytes[n++]=0;bytes[n++]=skip;bytes[n++]=skip>>8;}
            skip=15;
        }
        unsigned c=frame[x];
        if(grouped&&x+2<pixels&&frame[x+1]==c&&frame[x+2]==c){
            x+=3;
            while(x<pixels&&x-start<258&&frame[x]==c)++x;
            bytes[token]=(skip<<4)|15;
            bytes[n++]=x-start-3;
            unsigned idx=((c*40503u)>>8)&255;
            if(idx==255)idx=0;
            if(colors[idx]==c)bytes[n++]=idx;
            else{
                colors[idx]=c;
                bytes[n++]=255;bytes[n++]=c;bytes[n++]=c>>8;
            }
            continue;
        }
        do{
            c=frame[x++];
            unsigned idx=((c*40503u)>>8)&255;
            if(idx==255)idx=0;
            if(colors[idx]==c)bytes[n++]=idx;
            else{
                colors[idx]=c;
                bytes[n++]=255;bytes[n++]=c;bytes[n++]=c>>8;
            }
        }while(x<pixels&&x-start<(grouped?15:16)&&base[x]!=frame[x]);
        bytes[token]=(skip<<4)|(x-start-1);
    }
    if(n==10)return 4;
    // 普通差分首个跳距最大 57599。每版用一对保留值，低位表示末尾是否补齐。
    out[4]=uint16_t((grouped?0xfffc:0xfffe) + (n&1));
    if(n&1)bytes[n++]=0;
    return n/2;
}
inline esp_err_t reply(httpd_req_t *r,uint16_t *payload,int bytes){
    char header[headroom];
    int len=snprintf(header,sizeof(header),
        "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: %d\r\nCache-Control: no-store\r\n\r\n",bytes);
    if(len<=0||len>=headroom)return ESP_FAIL;
    char *data=(char*)payload-len;
    memcpy(data,header,len);
    for(int left=bytes+len;left>0;){
        int sent=httpd_send(r,data,left);
        if(sent<=0||sent>left)return ESP_FAIL;
        left-=sent;data+=sent;
    }
    return ESP_OK;
}
inline esp_err_t send(httpd_req_t *r,uint16_t *&frame){
    char *tail;
    const uint32_t ref=strtoul(r->uri+14,&tail,10);
    unsigned slot=recent^1;
    if(ref&&bases[recent].id==ref)slot=recent;
    auto &base=bases[slot];
    int n=0;
    if(ref&&base.id==ref){
        if(!out)out=allocate();
        if(out){
            if(!strcmp(tail,"&p=2"))n=pack<true>(base.frame,frame);
            else if(!strcmp(tail,"&p=1"))n=pack<false>(base.frame,frame);
            else n=encode(base.frame,frame);
        }
    }
    if(!sequence)sequence=esp_random()|1;
    do{++sequence;}while(!sequence||sequence==bases[0].id||sequence==bases[1].id);
    const uint32_t prefix[]={sequence,n?ref:0};
    auto *packet=n?out:frame-4;
    memcpy(packet,prefix,sizeof(prefix));
    auto result=reply(r,packet,(n?n:words)*2);
    if(result==ESP_OK){
        // 发送完毕才移交所有权。失败时客户端仍可使用之前的基准重试。
        auto *old=base.frame;
        base={frame,sequence};frame=old;recent=slot;
    }
    return result;
}
}
