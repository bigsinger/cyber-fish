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
    // 原有 31 位编号不变。扩展的 4 位分别表示三种环境音和主题包自己的声音。
    uint8_t layers=0;
    uint64_t playlist()const{return mask|(uint64_t(layers)<<N);}
    uint16_t minutes=5;
    uint8_t volume=25;
    bool enabled=false, timer=false, shuffle=false, linked=false;
    int last=-1;
    uint32_t start=0;
    uint64_t pack()const{
        return (mask&65535u) | (uint64_t(mask>>16)<<38) | (uint64_t(minutes)<<16) | (uint64_t(volume)<<27) |
               (uint64_t(enabled)<<34) | (uint64_t(timer)<<35) |
               (uint64_t(shuffle)<<36) | (uint64_t(linked)<<37) | (uint64_t(layers)<<53);
    }
    bool restore(uint64_t v,uint32_t now){
        Plan next;
        next.mask=(v&65535)|uint32_t((v>>38)<<16);next.minutes=(v>>16)&2047;next.volume=(v>>27)&127;
        next.enabled=(v>>34)&1;next.timer=(v>>35)&1;
        next.shuffle=(v>>36)&1;next.linked=(v>>37)&1;
        next.mask&=0x7fffffffu;next.layers=(v>>53)&15;
        if(v>>57 || next.mask>all || next.minutes>1440 ||
           next.volume>100 || (!next.enabled && (next.timer||next.linked)) ||
           (next.timer && !next.playlist()))return false;
        next.start=now;*this=next;return true;
    }
    bool update(unsigned op,unsigned v,uint32_t now){
        if(!enabled&&op!=Enable&&op!=Mask&&op!=Minutes&&op!=Shuffle&&op!=Volume)return false;
        switch(op){
        case Enable:
            if(v>1)return false;
            enabled=v;
            if(!v){timer=linked=false;last=-1;}
            break;
        case Timer:
            if(v>1 || (v&&!playlist()))return false;
            if(v && !timer){start=now;last=-1;}
            timer=v;break;
        case Minutes:
            if(v>1440)return false;
            if(minutes!=v){minutes=v;start=now;}
            break;
        case Volume:if(v>100)return false;volume=v;break;
        case Mask:
            if(v>all)return false;
            mask=v;
            if(!playlist())timer=false;
            break;
        case Shuffle:if(v>1)return false;shuffle=v;break;
        case Linked:if(v>1)return false;linked=v;break;
        default:return false;
        }
        return true;
    }
    uint32_t wait(uint32_t now,bool force=false)const{
        uint32_t interval=minutes*60000u,elapsed=now-start;
        return (timer||force) && elapsed<interval?(interval-elapsed+999)/1000:0;
    }
    int next(uint32_t now,uint32_t entropy){
        if(!enabled||!timer||!playlist()||wait(now))return -1;
        // 随机播放在有多条可选时排除上一条。顺序播放只走勾选项。
        uint64_t pool=playlist();
        if(shuffle && last>=0 && (pool & (pool-1)))pool&=~(1ull<<last);
        unsigned skip=shuffle?entropy%(__builtin_popcount(uint32_t(pool))+__builtin_popcount(uint32_t(pool>>32))):0;
        for(unsigned i=1;i<=N+4;i++){
            unsigned k=(unsigned(last+1)+i-1)%(N+4);
            if(!(pool&(1ull<<k)))continue;
            if(skip){--skip;continue;}
            start=now;last=k;return last;
        }
        return -1;
    }
};
// 控制台播放器使用自己的游标，不占用定时播放的 last 和 start。
// 重放同一轮时用相同种子重建顺序，跨轮点“上一条”也能回到刚刚听到的那一条。
template<unsigned N>
struct Order {
    uint32_t seed=1,round=0;
    uint64_t mask=0;
    bool shuffle=false;
    int cursor=-1;
    uint8_t list[N+4]={};
    unsigned size=0;
    void fill(uint8_t *out,uint32_t cycle)const{
        unsigned n=0;
        for(unsigned i=0;i<N+4;i++)if(mask&(1ull<<i))out[n++]=i;
        if(!shuffle)return;
        uint32_t x=seed+(n>2?cycle*0x9e3779b9u:0);
        if(!x)x=1;
        for(unsigned i=n;i>1;i--){
            x^=x<<13;x^=x>>17;x^=x<<5;
            unsigned j=x%i;
            uint8_t tmp=out[j];out[j]=out[i-1];out[i-1]=tmp;
        }
    }
    void rebuild(){
        fill(list,round);
        if(shuffle&&size>2){
            uint8_t prev[N+4];
            fill(prev,round-1);
            if(prev[size-1]==list[0]){
                uint8_t tmp=list[0];list[0]=list[1];list[1]=tmp;
            }
        }
    }
    void reset(const Plan<N> &p,uint32_t entropy,int anchor=-1){
        seed=entropy;round=0;mask=p.playlist();shuffle=p.shuffle;
        size=__builtin_popcount(uint32_t(mask))+__builtin_popcount(uint32_t(mask>>32));cursor=-1;
        rebuild();
        for(unsigned i=0;i<size;i++)if(list[i]==anchor)cursor=int(i);
    }
    int step(bool forward){
        if(!size)return -1;
        if(cursor<0)cursor=forward?0:int(size)-1;
        else if(forward){
            if(++cursor==int(size)){++round;cursor=0;rebuild();}
        }else if(--cursor<0){--round;cursor=int(size)-1;rebuild();}
        return list[cursor];
    }
};
} // namespace boxSound
