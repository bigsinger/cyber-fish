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
    unsigned total=0,peak=0;
    for(unsigned i=0;i<12;i++){
        int d=int(a.amplitude[i])-int(b.amplitude[i]);
        unsigned value=unsigned(d<0?-d:d);
        total+=value;
        if(value>peak)peak=value;
    }
    // 单个频点突变时，归一化会令其余频点一起反向偏移。按最强频点占比
    // 在 1/4 到 1/2 之间连续降权，避免把一条窄带异常当作整段信道变化。
    if(peak*4>total)total=total>2*peak?2*(total-2*peak):0;
    return (total+6)/12;
}
// 不同人的移动速度差异很大。同时比较相邻谱和约半秒的平滑谱。
// 趋势每步限幅，避免一次异常帧污染随后多次判定。
struct Lane {
    Band previous{};
    int16_t mean[12]={};  // Q3
    uint32_t at=0;
    bool valid=false;
    bool push(const Band &b,uint32_t stamp,unsigned &change){
        bool pair=valid&&stamp-at<780;
        unsigned trend=0;
        for(unsigned i=0;i<12;i++){
            int v=int(b.amplitude[i])*8;
            if(!pair){mean[i]=int16_t(v);continue;}
            int d=v-mean[i];
            trend+=unsigned(d<0?-d:d);
            mean[i]=int16_t(mean[i]+(d>64?16:d< -64?-16:d/4));
        }
        if(pair){
            unsigned fast=delta(b,previous);
            unsigned slow=(trend+48)/96;
            // 一帧尖峰后的回落与原基线非常接近，两沿只让首沿进入投票。
            if(slow<=2&&fast>=6)fast=slow;
            // 已停稳时旧均值可能仍在追赶新位置，不能让拖尾独立制造持续活动。
            if(slow>fast*3)slow=fast*3;
            change=fast>slow?fast:slow;
        }
        previous=b;valid=true;at=stamp;return pair;
    }
};

enum Evidence : uint8_t { Unknown, Quiet, Brief, Confirmed, Sustained, Decay };
struct Detector {
    static constexpr uint32_t training=10000;
    uint32_t first=0,last=0,hit=0;
    uint32_t older=0,newest=0,seriesStart=0,learned=0;
    uint16_t count=0,calibration=0;
    uint16_t bins[32]={};
    unsigned used=0;
    uint8_t history=0,soft=0,noise90=0,level=0,gain=255;
    uint8_t difference=0,gateUsed=0,floorUsed=0;
    bool ready=false,moving=false,measured=false,pulse=false;
    void clear(){*this=Detector{};}
    void pause(){level=history=soft=0;moving=measured=pulse=false;}
    Evidence evidence(uint32_t now)const{
        if(!ready||!measured)return Unknown;
        if(moving&&now-hit<2300){
            if(hit!=last)return Decay;
            return hit-seriesStart>=1000?Sustained:Confirmed;
        }
        return pulse&&now-newest<700?Brief:Quiet;
    }
    unsigned progress(uint32_t now,unsigned minSamples)const{
        if(ready)return 100;
        if(!count)return 0;
        unsigned byTime=now-first>=training?99:(now-first)*100/training;
        unsigned byCount=count*100/minSamples;
        return byCount<byTime?byCount:byTime;
    }
    unsigned quantile(unsigned rank) const{
        for(unsigned i=0;i<32;i++){
            if(bins[i]>=rank)return i;
            rank-=bins[i];
        }
        return 31;
    }
    void learn(uint32_t now,unsigned diff,bool csi){
        ++bins[diff<32?diff:31];++used;
        // 中位数与上四分位估计噪声幅度，单个尖峰不会抬高整段阈值。
        // 校准必须覆盖完整时间窗。采样较快时不可在第 120 个样本清空前面的基线。
        if(!ready||used>=120||(used>=24&&now-learned>=12000)){
            const unsigned mid=quantile((used+1)/2),upper=quantile((used*3+3)/4);
            // 丢掉明显远离四分位带的上尾，再取平稳样本的 P90。
            // 避免校准时的短促扰动让后续正常活动完全失去响应。
            const unsigned cutoff=upper+2*(upper-mid)+2;
            unsigned normal=used;
            for(unsigned i=cutoff+1;i<32;i++)normal-=bins[i];
            noise90=uint8_t(quantile((normal*9+9)/10));
            const unsigned floor=csi?4:3;
            const unsigned target=upper+(upper-mid)+mid/2+2;
            const unsigned next=target>floor?target:floor;
            if(!ready)calibration=uint16_t(next);
            else{
                if(calibration<next)++calibration;
                else if(calibration>next)--calibration;
            }
            if(ready){used=0;learned=now;memset(bins,0,sizeof(bins));}
        }
    }
    unsigned threshold(unsigned sensitivity) const{
        unsigned v=(calibration*(sensitivity==0?14u:sensitivity==2?7u:10u)+5u)/10u;
        if(v<=noise90)v=noise90+1;
        return v<2?2:v;
    }
    void observe(uint32_t now,unsigned diff,bool csi,unsigned sensitivity){
        if(count&&now-last>(csi?900u:1500u))pause();
        if(count&&now-last>(csi?500u:700u)){history=soft=0;pulse=false;}
        if(gain!=sensitivity){gain=uint8_t(sensitivity);pause();}
        last=now;
        if(!count)first=now;
        if(count<65535)++count;
        if(!ready){
            learn(now,diff,csi);
            if(now-first>=training&&count>=(csi?30u:16u)){
                ready=true;used=0;learned=now;memset(bins,0,sizeof(bins));
            }
            return;
        }
        measured=true;
        const unsigned gate=threshold(sensitivity);
        gateUsed=uint8_t(gate);floorUsed=noise90;difference=uint8_t(diff>255?255:diff);
        unsigned strength=diff*55u/gate;
        if(strength>100)strength=100;
        level=uint8_t((2*level+strength+(strength?1u:0u))/3);
        history=uint8_t(((history<<1)|(diff>=gate))&0x3f);
        unsigned votes=0;
        for(unsigned vote=history;vote;vote&=vote-1)++votes;
        // 仅 CSI 高灵敏度接受稍弱但持续的变化。要求连续八个样本
        // 都高于静稳背景的第 90 百分位，且每个至多比普通门槛低一级。
        const bool weak=csi&&sensitivity==2&&diff>noise90&&diff+1>=gate;
        soft=uint8_t((soft<<1)|(weak?1:0));
        // 样本稀疏时，几秒内零散的孤立峰不能拼成一段活动。
        const bool recent=diff>=gate&&votes>=3&&now-older<=(csi?900u:1500u);
        if(diff>=gate){older=newest;newest=now;pulse=true;}
        else if(now-newest>=700)pulse=false;
        if(recent||soft==0xff){
            if(!moving||now-hit>(csi?650u:950u))seriesStart=now;
            moving=true;hit=now;pulse=false;
        }
        if(moving&&now-hit>=2300u)moving=false;
        if(!moving)learn(now,diff,csi);
    }
};

// 横轴按设备时间推进。每半秒保留平滑分数峰值和本格内已确认活动的样本占比。
// 未采样用 -1 标记，强度 0 仅表示测得平稳。最新一格在最右侧，无需额外排序。
struct Trend {
    static constexpr unsigned length=120,stepMs=500,last=length-1;
    int8_t peak[length],density[length];
    uint32_t start;
    uint16_t offsetMs;
    uint8_t mode,samples,hits;
    void clear(){
        memset(peak,-1,length);memset(density,-1,length);
        start=offsetMs=mode=samples=hits=0;
    }
    void update(uint32_t now,const Detector &m,bool fromCsi,unsigned sensitivity){
        if(!m.ready||m.gain!=sensitivity){
            if(mode)clear();
            return;
        }
        const unsigned source=1u+sensitivity+(fromCsi?3u:0u);
        if(mode!=source){
            clear();start=now;mode=uint8_t(source);
        }
        const uint32_t steps=(now-start)/stepMs;
        if(steps){
            const unsigned n=steps<length?steps:length;
            if(n<length){
                memmove(peak,peak+n,length-n);
                memmove(density,density+n,length-n);
            }
            memset(peak+length-n,-1,n);memset(density+length-n,-1,n);
            start+=steps*stepMs;
            samples=hits=0;
        }
        offsetMs=uint16_t(now-start);
        // 与主循环的帧率解耦。只有本次确实比较过的样本计入分母，状态保持期不算命中。
        if(!m.measured||m.last!=now)return;
        if(peak[last]<m.level)peak[last]=int8_t(m.level);
        ++samples;
        if(m.moving&&m.hit==now)++hits;
        density[last]=int8_t((hits*100u+samples/2)/samples);
    }
};

struct Analysis {
    Detector csi,rssi;
    Lane lane[3];
    int strength=0;
    uint32_t prevAt=0,lastAp=0,total=0,stamps[32]={};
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
    // 最近两秒的有效频谱数，空窗也会自行衰减。每秒最多接收约 13 个。
    unsigned rate10(uint32_t now)const{
        unsigned n=0;
        while(n<32&&n<total&&now-stamps[(total-1-n)&31]<2000)++n;
        return n*5;
    }
    void receive(uint32_t now,const Band &next,unsigned sensitivity){
        // LLTF 子载波排列由副信道位置确定。同一布局的 20/40 MHz 帧共用历史。
        unsigned kind=next.layout&3;
        if(kind>2)return;
        if(total&&now-prevAt>=780){streak=0;useCsi=false;csi.pause();}
        prevAt=now;stamps[total++&31]=now;
        unsigned diff;
        if(!lane[kind].push(next,now,diff))return;
        csi.observe(now,diff,true,sensitivity);
        if(streak<12)++streak;
        if(streak>=6&&rate10(now)>=30)useCsi=true;
    }
    void expire(uint32_t now){
        if(total&&now-prevAt>=30000&&csi.count){
            csi.clear();for(auto &l:lane)l.valid=false;
        }
        if(streak&&(now-prevAt>=780||now-csi.last>=900||(useCsi&&rate10(now)<20))){
            streak=0;useCsi=false;csi.pause();
        }
    }
};
} // namespace boxPresence
