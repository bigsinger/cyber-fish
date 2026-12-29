#pragma once
#include "soundstore.h"
#ifdef ESP_PLATFORM
#include <esp_heap_caps.h>
#endif

// 仅扬声器版编译解码器。播放时从离散页按帧读取，整首 PCM 不进内存。
#define MINIMP3_ONLY_MP3
#define MINIMP3_NO_SIMD
#define MINIMP3_IMPLEMENTATION
#if defined(__XTENSA__) && defined(__GNUC__)
#pragma GCC push_options
#pragma GCC optimize("O2")
#endif
#include "../third_party/minimp3/minimp3.h"
#if defined(__XTENSA__) && defined(__GNUC__)
#pragma GCC pop_options
#endif
#undef MINIMP3_IMPLEMENTATION
#undef MINIMP3_NO_SIMD
#undef MINIMP3_ONLY_MP3

namespace boxMp3 {
struct Info {unsigned rate,samples;};
constexpr unsigned capacity=1441;
inline unsigned frameSize(const uint8_t *h,Info &f){
    static constexpr uint16_t rates[]={44100,48000,32000};
    static constexpr uint16_t high[]={0,32,40,48,56,64,80,96,112,128,160,192,224,256,320,0};
    static constexpr uint8_t low[]={0,8,16,24,32,40,48,56,64,80,96,112,128,144,160,0};
    const unsigned ver=(h[1]>>3)&3,idx=(h[2]>>2)&3;
    if(h[0]!=255||(h[1]&0xe6)!=0xe2||ver==1||idx==3)return 0;
    unsigned kbps=ver==3?high[h[2]>>4]:low[h[2]>>4];
    if(!kbps)return 0;
    f.rate=rates[idx]>>(ver==3?0:ver==2?1:2);
    f.samples=ver==3?1152:576;
    return (ver==3?144000u:72000u)*kbps/f.rate+((h[2]>>1)&1);
}
// 上传接口只接收去除标签的连续 Layer III 帧。允许 VBR，整段共用同一 I²S 时钟。
inline bool inspect(const uint8_t *buf,const boxFiles::Entry *e,unsigned bytes,Info &out){
    if(!boxFiles::validSize(bytes,true)||(!buf&&!e))return false;
    out={0,0};
    for(unsigned pos=0;pos<bytes;){
        uint8_t h[4];Info f;
        if(bytes-pos<4)return false;
        if(e&&boxFiles::read(*e,pos,h,4)!=4)return false;
        const unsigned n=frameSize(e?h:buf+pos,f);
        if(!n||n>capacity||n>bytes-pos||(out.rate&&out.rate!=f.rate))return false;
        out.rate=f.rate;out.samples+=f.samples;
        if(out.samples>120u*out.rate)return false;
        pos+=n;
    }
    return out.samples*10>=out.rate;
}
struct Decoder {
    mp3dec_t dec;
    int16_t pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];
    uint8_t frame[capacity];
    unsigned pos,offset,available,channels;
};
// 仅 I²S 任务读写解码状态。统计值供控制台诊断，按每次播放（含闹钟单次循环）重置。
static Decoder *work;
static volatile unsigned decodedFrames,decodedRate;
inline bool prepare(){
    if(!work){
#ifdef ESP_PLATFORM
        #ifdef CYBERBOX_VOICE
        work=static_cast<Decoder*>(heap_caps_calloc(1,sizeof(Decoder),MALLOC_CAP_8BIT|MALLOC_CAP_SPIRAM));
#else
        work=static_cast<Decoder*>(heap_caps_calloc(1,sizeof(Decoder),MALLOC_CAP_8BIT|MALLOC_CAP_INTERNAL));
#endif
#else
        work=static_cast<Decoder*>(calloc(1,sizeof(Decoder)));
#endif
    }
    return work!=nullptr;
}
constexpr int failed=32768;
inline int sample(const uint8_t *ptr,uint32_t at){
    Decoder &d=*work;
    if(!at){
        d.pos=d.offset=d.available=0;
        decodedFrames=decodedRate=0;
        mp3dec_init(&d.dec);
    }
    if(d.offset==d.available){
        const auto &e=*reinterpret_cast<const boxFiles::Entry*>(ptr);
        if(boxFiles::read(e,d.pos,d.frame,4)!=4)return failed;
        Info f;
        const unsigned n=frameSize(d.frame,f);
        if(n<4||n>capacity||boxFiles::read(e,d.pos+4,d.frame+4,n-4)!=n-4)return failed;
        mp3dec_frame_info_t info={};
        const int got=mp3dec_decode_frame(&d.dec,d.frame,int(n),d.pcm,&info);
        if(got!=int(f.samples)||info.frame_bytes!=int(n)||info.frame_offset||info.hz!=int(f.rate)||
           info.layer!=3||(info.channels!=1&&info.channels!=2))return failed;
        d.pos+=n;d.available=unsigned(got);d.offset=0;d.channels=unsigned(info.channels);
        decodedRate=f.rate;++decodedFrames;
    }
    const unsigned i=d.offset++*d.channels;
    return d.channels==1?d.pcm[i]:(int(d.pcm[i])+d.pcm[i+1])/2;
}
} // namespace boxMp3
