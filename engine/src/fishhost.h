#pragma once
#ifdef CYBER_FISH_ABI
#include "fishapi.h"

// 此头由主程序在 swim.h 之后引入，只有动画任务切换模块与派发操作。
// 图像池、投影工作线程、SPI 双缓冲和浏览器抓帧始终归宿主管理。
namespace fishhost {
static fishabi::Entry current=nullptr;
static void install(uintptr_t entry){
    current=reinterpret_cast<fishabi::Entry>(entry);
}
static float nextDelay(uint32_t &seed){
    pond::state=seed;
#ifdef CB_FISH_POLICY
    float result=fishEventDelay();
#else
    float result=pond::range(15,29);
#endif
    seed=pond::state;
    return result;
}
static void plate(uint16_t *target,float time,float fade,float shake){
    // 投喂、惊鱼与换景的时间刚在本次模拟中更新，先交给背景与图集绘制器。
    pond::fade=fade;
    ascii::shake=shake;
    pond::paintWater(target,time);
}
#define HOST_REF(v) &v,
#define HOST_SIZE(v) sizeof(v),
static const fishabi::Host services={
    sinf,cosf,sqrtf,floorf,fmodf,
    [](void *p,const void *q,unsigned n){return memcpy(p,q,n);},
    [](void *p,int c,unsigned n){return memset(p,c,n);},
    nextDelay,plate,pond::drawResident,pond::drawFish,shoal::animal,
    {FISH_SHARED(HOST_REF)},{FISH_SHARED(HOST_SIZE)}
};
#undef HOST_REF
#undef HOST_SIZE
static int event(int code,int arg=0){
    return current?current(&services,nullptr,code,arg,0):0;
}
}
#undef FISH_SHARED
namespace pond {
void start(Action what){fishhost::event(fishabi::Start,int(what));}
void scare(){fishhost::event(fishabi::Scare);}
bool nap(){return fishhost::event(fishabi::Nap)>0;}
void visit(bool summoned){fishhost::event(fishabi::Visit,summoned);}
bool encounter(){return fishhost::event(fishabi::Encounter)>0;}
void frame(uint16_t *target,float elapsed){
    canvas=target;
    if(!fishhost::current||fishhost::current(&fishhost::services,target,fishabi::Frame,0,elapsed)<=0)
        memset(target,0,W*H*2);
    boxgame::fishOverlay(elapsed);
    finishFrame(target);
}
}
#endif
