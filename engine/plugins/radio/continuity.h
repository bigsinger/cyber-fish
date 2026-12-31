#pragma once
// 由 player.h 在 boxRadio 内包含。仅用有效音频和设备时钟判断供给，HTTP 头和元数据不计入。
static std::atomic<int> flowPct{-1};
static std::atomic<bool> standby{false};
static std::atomic<unsigned> handoffs{0},probes{0},attemptTls{0};
struct Delivery {
    struct Mark {uint32_t at,samples;};
    Mark history[7]={};
    unsigned head=0,num=0;
    uint32_t changed=0,previous=0;
    int pct=-1;
    void reset(){
        head=num=0;pct=-1;flowPct.store(-1);
    }
    void observe(uint32_t now,unsigned samples,unsigned hz,bool full){
        // FIFO 已满的主动限流无需调整。每个记录覆盖约两秒，时间戳和样本计数均允许回绕。
        if(full||!samples||!hz){reset();return;}
        if(!num||previous!=samples){changed=now;previous=samples;}
        if(num&&now-history[head].at<2000)return;
        if(num)head=(head+1)%7;
        history[head]={now,samples};
        if(num<7)++num;
        if(num<4)return;
        auto &old=history[(head+8-num)%7];
        uint64_t v=uint64_t(samples-old.samples)*100000u/((uint64_t(now-old.at))*hz);
        pct=v>999?999:int(v);
        flowPct.store(pct);
    }
    bool weak(uint32_t now,unsigned left)const{
        return num&&left<4000&&(now-changed>=1500||(pct>=0&&pct<85));
    }
};

// 仅在原连接供给不足时短暂使用。接收独立的 HTTP/ICY 状态，不向播放队列写半帧。
struct Prefetch {
    HTTP parser;
    static constexpr unsigned capacity=80*1024;
    uint8_t data[capacity];
    unsigned size=0,start=0,parsed=0,samples=0,hz=0;
    unsigned bytes=0,reads=0;
    uint32_t dial=0,first=0,linkMs=0;
    bool feed(const uint8_t *p,unsigned n){
        if(!parser.feed(p,n,[this](const uint8_t *block,unsigned len){
            if(len>capacity-size)return false;
            memcpy(data+size,block,len);size+=len;return true;
        })||parser.redirect||parser.stage==HTTP::End||(parser.sized&&!parser.chunked))return false;
        while(size-parsed>=4){
            boxMp3::Info f={},g={};
            unsigned len=boxMp3::frameSize(data+parsed,f);
            bool valid=len>=4&&len<=boxMp3::capacity&&f.rate==hz;
            if(valid){
                if(size-parsed<len+(samples?0u:4u))break;
                if(!samples)valid=boxMp3::frameSize(data+parsed+len,g)&&g.rate==hz;
            }
            if(!valid){
                if(samples||++parsed>4096)return false;
                continue;
            }
            if(!samples)start=parsed;
            samples+=f.samples;parsed+=len;
        }
        return true;
    }
    bool sufficient(uint32_t now)const{
        // 要求可用的完整帧，且收包速度至少约为实时，不能仅凭握手或状态码换线。
        unsigned ms=hz?unsigned(uint64_t(samples)*1000/hz):0;
        return ms>=4000&&ms+250>=now-first;
    }
};
