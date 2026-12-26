#pragma once
#include <stdint.h>

// 不依赖网络、系统时间或玩法切换。millis() 回绕时无符号差值仍为实际间隔。
namespace boxSound {
enum Command { Enable, Timer, Minutes, Volume, Mask, Shuffle, Play, Stop, Linked };
template<unsigned N>
struct Plan {
    static_assert(N>0 && N<=31,"sound mask exceeds 31 bits");
    static constexpr unsigned all=(1u<<N)-1;
    uint32_t mask=all;
    uint16_t minutes=5;
    uint8_t volume=25;
    bool enabled=false, timer=false, shuffle=false, linked=false;
    int last=-1;
    uint32_t start=0;
    uint64_t pack()const{
        return (mask&65535u) | (uint64_t(mask>>16)<<38) | (uint64_t(minutes)<<16) | (uint64_t(volume)<<27) |
               (uint64_t(enabled)<<34) | (uint64_t(timer)<<35) |
               (uint64_t(shuffle)<<36) | (uint64_t(linked)<<37);
    }
    bool restore(uint64_t v,uint32_t now){
        Plan next;
        next.mask=(v&65535)|uint32_t((v>>38)<<16);next.minutes=(v>>16)&2047;next.volume=(v>>27)&127;
        next.enabled=(v>>34)&1;next.timer=(v>>35)&1;
        next.shuffle=(v>>36)&1;next.linked=(v>>37)&1;
        if(v>>53 || next.mask>all || !next.minutes || next.minutes>1440 ||
           !next.volume || next.volume>100 || (!next.enabled && (next.timer||next.linked)) ||
           (next.timer && !next.mask))return false;
        next.start=now;*this=next;return true;
    }
    bool update(unsigned op,unsigned v,uint32_t now){
        if(op!=Enable && !enabled)return false;
        switch(op){
        case Enable:
            if(v>1)return false;
            enabled=v;
            if(!v){timer=linked=false;last=-1;}
            break;
        case Timer:
            if(v>1 || (v&&!mask))return false;
            if(v && !timer){start=now;last=-1;}
            timer=v;break;
        case Minutes:
            if(v<1||v>1440)return false;
            if(minutes!=v){minutes=v;start=now;}
            break;
        case Volume:if(v<1||v>100)return false;volume=v;break;
        case Mask:
            if(v>all)return false;
            mask=v;
            if(!mask)timer=false;
            break;
        case Shuffle:if(v>1)return false;shuffle=v;break;
        case Linked:if(v>1)return false;linked=v;break;
        default:return false;
        }
        return true;
    }
    uint32_t wait(uint32_t now)const{
        uint32_t interval=minutes*60000u,elapsed=now-start;
        return timer && elapsed<interval?(interval-elapsed+999)/1000:0;
    }
    int next(uint32_t now,uint32_t entropy){
        if(!enabled||!timer||!mask||wait(now))return -1;
        // 随机播放在有多条可选时排除上一条。顺序播放只走勾选项。
        unsigned pool=mask;
        if(shuffle && last>=0 && (pool & (pool-1)))pool&=~(1u<<last);
        unsigned skip=shuffle?entropy%__builtin_popcount(pool):0;
        for(unsigned i=1;i<=N;i++){
            unsigned k=(unsigned(last+1)+i-1)%N;
            if(!(pool&(1u<<k)))continue;
            if(skip){--skip;continue;}
            start=now;last=k;return last;
        }
        return -1;
    }
};
} // namespace boxSound
