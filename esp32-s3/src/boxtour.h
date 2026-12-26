#pragma once
#include <stdint.h>

namespace boxtour {
// 共用一个小位图，仅在定时器到点时找下一组。以实际呈现的组合为准，
// 同时到点和不同间隔产生的重复项均跳过，避免在少数几组之间循环。
// 旧存档的布局固定为 36 字节。保留原来的组合编号，追加的背景从第 253 组开始。
struct LegacyRound {
    uint32_t visited[8];
    uint8_t mode,scene,style,step;
};
static_assert(sizeof(LegacyRound)==36, "box2/3 tour layout");
struct Round {
    static constexpr unsigned capacity=9*32;
    uint32_t visited[capacity/32];
    uint8_t mode,scene,style;
    uint16_t step;
    void restore(const LegacyRound &old){
        *this={};
        for(unsigned i=0;i<8;i++)visited[i]=old.visited[i];
        mode=old.mode;scene=old.scene;style=old.style;step=old.step;
    }
    bool seen(unsigned id) const {return visited[id>>5]&(1u<<(id&31));}
    void mark(unsigned s,unsigned a,unsigned styles){
        scene=s;style=a;++step;
        unsigned id=s*styles+a;
        visited[id>>5]|=1u<<(id&31);
    }
    void begin(unsigned m,unsigned s,unsigned a,unsigned styles){
        *this={};mode=m;mark(s,a,styles);
    }
    bool valid(unsigned m,unsigned s,unsigned a,unsigned scenes,unsigned styles)const{
        if(scenes*styles>capacity||mode!=m||scene!=s||style!=a||!step||s>=scenes||a>=styles||
           step>scenes*styles||!seen(s*styles+a))return false;
        unsigned n=0;
        for(unsigned i=0;i<capacity;i++)if(seen(i)){
            if(i>=scenes*styles)return false;
            ++n;
        }
        return n==step;
    }
    // 传入的是控件的顺序，非固件内的素材编号。false 表示末组已经展示完。
    bool advance(unsigned scenes,unsigned styles,bool sceneDue,bool styleDue){
        if(!sceneDue&&!styleDue)return true;
        if(scenes*styles>capacity||step>=scenes*styles)return false;
        unsigned s=(scene+unsigned(sceneDue))%scenes,a=(style+unsigned(styleDue))%styles;
        bool byScene=sceneDue&&!styleDue;
        for(unsigned i=0;i<scenes*styles;++i){
            unsigned x=(s+(byScene?i:i/styles))%scenes;
            unsigned y=(a+(byScene?i/scenes:i))%styles;
            if(!seen(x*styles+y)){mark(x,y,styles);return true;}
        }
        return false;
    }
};

struct Due {bool scene,style;};
// 按原计划的截止点推进，避免两只钟因为渲染耗时而逐渐错开。
// 只比较无符号时间差，覆盖 millis() 的 32 位回绕。
inline Due due(uint32_t now,uint32_t &sceneAt,uint32_t &styleAt,
               uint16_t sceneMinutes,uint16_t styleMinutes,bool singleScene){
    const uint32_t x=sceneMinutes*60000u,y=styleMinutes*60000u;
    Due d={!singleScene&&now-sceneAt>=x,now-styleAt>=y};
    if(d.scene)sceneAt+=x;
    if(d.style)styleAt+=y;
    return d;
}
} // namespace boxtour
