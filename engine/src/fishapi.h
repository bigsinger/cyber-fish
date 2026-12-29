#pragma once
#include <stdint.h>

// 鱼缸模块有独立的调用表。CBM1 的模式 1～8 继续使用 moduleapi.h 的原签名。
// 声明顺序与尺寸都是 ABI 的一部分。状态保留在动画任务，切换时不引用已释放的模块。
// 不交换位图地址、SPI 句柄、线程对象或 C++ 容器。只有绘制回调能访问宿主的画布。
#define FISH_SHARED(X) \
    X(pond::state) X(pond::group) X(pond::food) X(pond::wake) X(pond::school) \
    X(pond::scene) X(pond::jump) X(pond::biting) X(pond::lastEvent) \
    X(pond::seconds) X(pond::actionTime) X(pond::nextAction) X(pond::nextSwim) \
    X(pond::castX) X(pond::depth) X(pond::hookX) X(pond::hookY) X(pond::topY) X(pond::fade) \
    X(pond::action) X(pond::feeds) X(pond::casts) X(pond::visits) X(pond::meals) \
    X(pond::caught) X(pond::escaped) X(pond::lastResult) X(pond::lastKind) \
    X(pond::autoPlay) X(pond::style) X(pond::showcase) X(pond::feedX) X(pond::nextSurprise) \
    X(pond::currentBurst) X(pond::reelT) X(pond::fight) X(pond::lastBiterId) X(pond::pair) \
    X(pond::nextPair) X(pond::airTail) X(pond::recentPair) X(pond::heartsLeft) X(pond::treasureLeft) \
    X(care::data) X(care::elapsed) X(care::hungerSeconds) X(care::oxygenDebt) \
    X(ascii::whale) X(ascii::shake) X(ascii::sleep) X(ascii::sleepy) X(widgets::config.mask)

namespace fishabi {
enum Event { Frame, Start, Scare, Nap, Visit, Encounter };
#define FISH_COUNT(v) +1
constexpr unsigned fields=0 FISH_SHARED(FISH_COUNT);
#undef FISH_COUNT
struct Host {
    float (*sine)(float);
    float (*cosine)(float);
    float (*root)(float);
    float (*roundDown)(float);
    float (*modulo)(float,float);
    void *(*copy)(void*,const void*,unsigned);
    void *(*fill)(void*,int,unsigned);
    float (*delayAfter)(uint32_t&);
    void (*plate)(uint16_t*,float,float,float);
    void (*resident)(int,int,int,float,float,float,float,float,float,int,float,int,bool,bool);
    void (*visitor)(int,float,float,float,float,float,float,int);
    void (*animal)(int,int,float,float,float,float,float,float,int,float,int);
    void *values[fields];
    uint16_t sizes[fields];
};
using Entry=int(*)(const Host*,uint16_t*,int,int,float);
#ifdef CYBER_FISH_MODULE
static const Host *api;
#endif
}
