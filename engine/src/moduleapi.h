#pragma once
#include <stdint.h>
#include "elementink.h"

// 仅在构建端或已签名的小智 S3 模块中使用。ABI 以 32 位字传递，避免暴露 Arduino 对象。
namespace playabi {
enum Event { Touch, Action, Auto, Paint, Foreground, Caption, Choose, Pool, Available, Reset };
struct Cell { uint8_t crop,age; };
struct Trail { float born; int x,y,dir; bool huge; };
struct Figure { const uint8_t *dots; const char *paths; uint8_t count; };
struct Choice { unsigned mask; uint8_t bg,style,extra,pad; };
struct State {
    uint16_t *pixels;
    Choice choice;
    float now,effect,next,delay;
    int op,x,y,target;
    unsigned automatic;
    bool hasPlan,autoPlay,decor,busy;
    unsigned pats,harvest;
    Cell plots[12];
    float water[12],rain;
    float starAt,meteorAt,glowUntil,entered;
    unsigned star;
    bool quiz;
    uint8_t positions[3];
    unsigned sky[3];
    Trail trails[28];
    // ABI 1 扩展尾部，仅在 choice.pad 标识可用时才读。
    elementink::Table colors;
};
struct Host {
    float (*sin)(float);
    float (*cos)(float);
    float (*root)(float);
    float (*floor)(float);
    float (*mod)(float,float);
    unsigned (*random)(unsigned);
    void (*sprite)(unsigned,int,int,int,int,int,bool,int,int,int);
    void (*save)();
    void (*trigger)(int,unsigned);
    void (*select)(int);
    void (*caption)(int,int,int);
    Figure (*figure)(unsigned);
    unsigned (*burst)(int,int,int,int);
    void (*display)(int);
    void *(*copy)(void*,const void*,unsigned);
    void *(*fill)(void*,int,unsigned);
};
using Entry=int(*)(const Host*,State*,int,int,int,float);
} // namespace playabi
