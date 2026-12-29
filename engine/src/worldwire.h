#pragma once
// /world 头以后只带当前玩法需要的数据。状态中不含指针或结构体填充位。
// 农场每块地同步作物、成熟度和浇水标志，星海同步星图编号、时间轴与流星队列。
// SLV1 只同步当前状态。图集及精灵表按包版本另取，脚本仅在设备执行。
struct SceneFrame {
    uint32_t magic,revision,slot,ms;
    uint16_t elapsed,duration;
    uint8_t vars[12];
};
constexpr uint32_t sceneLiveTag=0x31564c53;
static_assert(sizeof(SceneFrame)==32,"SLV1 layout");
struct FarmFrame {
    uint32_t magic;
    float rain;
    int32_t focus;
    uint16_t wet,reserved;
    uint8_t plots[24];
};
struct SpaceFrame {
    uint32_t magic;
    uint8_t star,quiz,fade,visible;
    float starAt,glowUntil,entered;
    uint8_t mask,pos[3];
    struct Tail {float born;uint8_t x,y;int8_t dir;uint8_t huge;} trails[28];
};
struct DecorFrame {
    uint32_t magic;
    uint8_t fest,lit,style,burst;
    float flash,time;
};
static_assert(sizeof(FarmFrame)==40&&sizeof(SpaceFrame)==248&&sizeof(DecorFrame)==16,"/world layout");
struct FarmTile {uint8_t id,w,h;};
constexpr FarmTile farmTiles[]={
    {18,42,42},{19,42,42},{20,42,42},{21,42,42},{22,42,42},{23,42,42},
    {128,42,42},{129,42,42},{130,42,42},{131,42,42},{132,42,42},{133,42,42},
    {134,43,29},{135,18,18},{136,24,20},{140,22,18}
};
constexpr unsigned farmPixels=12*42*42+43*29+18*18+24*20+22*18;
