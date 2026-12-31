#pragma once
#include <stdint.h>
#include <string.h>

// 只估计无线链路的短时变化。无法据此判定生命、人数、位置或身份。
namespace boxPresence {
struct Band {
    uint8_t amplitude[12];
    uint8_t layout;
};

// 前四字节可能无效，跳开直流、保护带和首字。20 MHz 无副信道时中心为 0，
// 存在副信道时 LLTF 对应的 64 个频点以 32 为中心。
inline bool spectrum(const int8_t *iq,unsigned n,unsigned layout,Band &out){
    if(!iq||n<128)return false;
    unsigned energy=0;
    for(unsigned i=0;i<12;i++){
        unsigned bin=(layout&3)?8+i*4+(i>=6?4:0):4+i*4+(i>=6?12:0);
        int a=iq[bin*2],b=iq[bin*2+1];
        if(a<0)a=-a;
        if(b<0)b=-b;
        // 近似复数幅度，消除相位和整体接收增益对相邻帧的影响。
        unsigned mag=a>b?a+(3*b>>3):b+(3*a>>3);
        out.amplitude[i]=uint8_t(mag);
        energy+=mag;
    }
    if(energy<36)return false;
    for(auto &a:out.amplitude){
        unsigned norm=(a*768u+energy/2)/energy; // 平均幅度 64
        a=uint8_t(norm>255?255:norm);
    }
    out.layout=uint8_t(layout);
    return true;
}
inline unsigned delta(const Band &a,const Band &b){
    unsigned total=0;
    for(unsigned i=0;i<12;i++){
        int d=int(a.amplitude[i])-int(b.amplitude[i]);
        total+=unsigned(d<0?-d:d);
    }
    return (total+6)/12;
}
struct Detector {
    static constexpr uint32_t training=10000;
    uint32_t first=0,last=0,hit=0;
    uint16_t count=0,calibration=0;
    uint32_t sum=0;
    uint8_t history=0,level=0;
    bool ready=false,moving=false;
    void clear(){*this=Detector{};}
    unsigned progress(uint32_t now,unsigned minSamples)const{
        if(ready)return 100;
        if(!count)return 0;
        unsigned byTime=now-first>=training?99:(now-first)*100/training;
        unsigned byCount=count*100/minSamples;
        return byCount<byTime?byCount:byTime;
    }
    void observe(uint32_t now,unsigned diff,bool csi,unsigned sensitivity){
        if(count&&now-last>(csi?950u:1500u))clear();
        last=now;
        if(!count)first=now;
        if(count<65535)++count;
        if(!ready){
            sum+=diff;
            if(now-first>=training&&count>=(csi?30u:16u)){
                // 校准取样本平均波动的三倍，再加最小门槛，闲置时不把偶然微动当活动。
                calibration=uint16_t((3u*sum+count/2)/count+(csi?6u:3u));
                ready=true;
            }
            return;
        }
        const unsigned threshold=(calibration*(sensitivity==0?14:sensitivity==2?7:10)+5)/10;
        unsigned strength=diff*55u/threshold;
        if(strength>100)strength=100;
        level=uint8_t((2*level+strength+1)/3);
        history=uint8_t(((history<<1)|(diff>=threshold))&0x3f);
        // 六个采样至少三次变化，单个离群值来回跳动两次仍不触发。
        unsigned votes=0;
        for(unsigned vote=history;vote;vote&=vote-1)++votes;
        if(diff>=threshold&&votes>=3){
            moving=true;
            hit=now;
        }
        if(moving&&now-hit>=2300u)moving=false;
    }
};
struct Analysis {
    Detector csi,rssi;
    Band prev{};
    int strength=0;
    uint32_t prevAt=0,lastAp=0;
    unsigned streak=0;
    bool useCsi=false;
    void reset(){*this=Analysis{};}
    void signal(uint32_t now,int dBm,unsigned sensitivity){
        if(strength&&now-lastAp<1500u){
            const int diff=strength-dBm;
            rssi.observe(now,unsigned(diff<0?-diff:diff),false,sensitivity);
        }else rssi.clear();
        lastAp=now;strength=dBm;
    }
    void receive(uint32_t now,const Band &next,unsigned sensitivity){
        if(streak&&prev.layout==next.layout&&now-prevAt<600u){
            csi.observe(now,delta(prev,next),true,sensitivity);
            if(streak<12)++streak;
            if(streak>=9)useCsi=true;
        }else{
            streak=1;
            csi.clear();
            useCsi=false;
        }
        prev=next;prevAt=now;
    }
    void expire(uint32_t now){
        if(streak&&now-prevAt>=600u){
            streak=0;useCsi=false;csi.clear();
        }
    }
};
} // namespace boxPresence
