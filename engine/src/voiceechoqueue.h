#pragma once
#include <atomic>
#include <stdint.h>
#include "voiceecho.h"

// 宿主侧单写者。电台的最后一级音量包络经 16 kHz 重采样后作为 AEC 参考。
// 回声缓冲由 ASR 按需注册，音频线程不访问插件中的函数或对象代码。
namespace boxEcho {
struct alignas(16) Ring {
    alignas(16) int16_t ref[voiceEcho::capacity]{};
    std::atomic<unsigned> written{0},delay{0};
    unsigned fraction=0,rate=0;
};
static std::atomic<Ring*> target{nullptr};
static std::atomic<unsigned> writers{0};
inline void push(const int32_t *data,unsigned frames,unsigned rate,unsigned depth){
    if(!target.load()||!rate)return;
    writers.fetch_add(1);
    auto *q=target.load();
    if(q){
        unsigned at=q->written.load(),phase=q->rate==rate?q->fraction:0;
        // 电台数据为双槽重复的单声道。累加余数跨块保留，避免 44.1 kHz 累计错位。
        for(unsigned k=0;k<frames;k++){
            phase+=16000;
            while(phase>=rate){
                phase-=rate;
                q->ref[at++&(voiceEcho::capacity-1)]=int16_t(data[2*k]>>16);
            }
        }
        q->rate=rate;q->fraction=phase;
        q->delay.store((depth>2?depth-2:1)*frames*16000/rate);
        q->written.store(at);
    }
    writers.fetch_sub(1);
}
}
