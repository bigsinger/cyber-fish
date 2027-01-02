#pragma once
#include "playlist.h"
#include "ts.h"
#ifdef ESP_PLATFORM
#include "radioaac.h"
#else
#include "../../third_party/radioaac/mock.h"
#endif
namespace boxRadio {
// MP3 和 ADTS 共用原有帧环形缓冲。使用两帧校准起点，分片边界不丢掉未完成的帧。
constexpr unsigned maxCompressed=2048;
enum class Encoding:uint8_t { Unknown, Mp3, Aac };
static std::atomic<const char*> streamFormat{"direct"},codecName{""};
static std::atomic<unsigned> segments{0},skippedSegments{0};
static void clearFormat(){
    streamFormat.store("direct");codecName.store("");segments.store(0);skippedSegments.store(0);
}
static unsigned frameBytes(const uint8_t *h,unsigned length,boxMp3::Info &f,Encoding &codec){
    if(length<4)return 0;
    unsigned n=boxMp3::frameSize(h,f);
    if(n&&n<=boxMp3::capacity){codec=Encoding::Mp3;return n;}
    n=radioaac::inspect(h,length,f.rate);
    if(!n||n>maxCompressed)return 0;
    f.samples=1024;
    codec=Encoding::Aac;
    return n;
}

struct StreamList {
    static constexpr unsigned limit=65536;
    char text[limit+1],base[urlMax+1];
    Playlist list;
    TsDemux ts;
    uint64_t next;
    uint32_t lastNew;
    bool follow;
    unsigned missed,bytes;
    bool append(const uint8_t *p,unsigned n){
        if(n>limit-bytes||memchr(p,0,n))return false;
        memcpy(text+bytes,p,n);bytes+=n;text[bytes]=0;
        return true;
    }
};
} // namespace boxRadio
