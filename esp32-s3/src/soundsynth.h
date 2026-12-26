#pragma once
#include <stdint.h>

// 两段原创铃音。每个音符用 16 位频率表示，合成器只保存短序列，不缓存整段 PCM。
// 以 32 位相位累加器生成基音与两个泛音，配合起音、余振和交叠的低声部。
namespace boxChime {
static constexpr uint16_t winter[]={988,0,740,1175,831,0,622,988,659,880,1319,0,1109,831,740,0,
                                   988,1479,1175,0,831,622,1245,988,880,1319,0,740,1175,0,988,0};
static constexpr uint16_t candle[]={523,784,0,659,988,0,880,523,0,698,1047,880,0,659,784,988,
                                   587,880,0,698,1175,0,988,784,659,0,880,698,784,0,1047,0};
static constexpr uint16_t bass[][8]={{247,208,165,185,247,208,220,247},{131,220,175,165,147,196,175,131}};
inline uint32_t step(unsigned id){return id==9?3616:4176;}
inline uint32_t size(unsigned id){return 32*step(id)+12544;}
inline int wave(uint32_t x){
    int v=int((x>>17)&16383);
    int y=v*(16384-v)>>12;
    return x>>31?-y:y;
}
inline int note(uint32_t hz,uint32_t age,bool bell){
    if(!hz||age>=20000)return 0;
    uint32_t phase=(hz*268435u)*age;
    int left=20000-int(age);
    int env=left*left/25000;
    if(age<120)env=env*int(age)/120;
    int upper=bell?wave(phase*3+age*1073742u):wave(phase*2);
    int tone=wave(phase)+(upper/3+wave(phase*5)/6)*left/20000;
    return tone*env/16384;
}
inline int sample(const uint8_t *which,uint32_t index){
    unsigned id=*which,r=step(id),beat=index/r;
    int v=0;
    for(unsigned j=0;j<5&&j<=beat;j++){
        unsigned n=beat-j;
        if(n>=32)continue;
        unsigned age=index-r*n;
        v+=note((id==9?winter:candle)[n],age,id==9)/(2+int(j));
        if(!(n%4))v+=note(bass[id-9][n/4],age,false)/3;
    }
    return v>26500?26500:v< -26500?-26500:v;
}
} // namespace boxChime
