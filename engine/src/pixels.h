#pragma once
#include <stdint.h>
#include "elementink.h"
#include <math.h>
#include <string.h>

// 运动积分和逐帧合成复用同一组热函数。放到片内指令 RAM，避免读 PSRAM
// 的同时反复从闪存取整段指令。桌面验证、浏览器与其他目标沿用原代码。
#if defined(CYBERBOX_S3) && defined(CONFIG_IDF_TARGET_ESP32S3) && defined(__XTENSA__) && defined(IRAM_ATTR)
#define POND_FAST IRAM_ATTR
#else
#define POND_FAST
#endif

// ESP8266 IROM 只保证 4 字节对齐的整字读取。索引、字形和跨字高位单独取用。
#if defined(FISH_8266) && defined(__XTENSA__)
#include <sys/pgmspace.h>
#define FISH_ROM PROGMEM
namespace fishrom {
inline uint8_t read8(const uint8_t *p){return pgm_read_byte(p);}
inline uint32_t aligned32(const uint32_t *p){return *static_cast<const volatile uint32_t*>(p);}
inline uint16_t aligned16(const uint16_t *p){return pgm_read_word_aligned(p);}
inline uint32_t read32(const uint8_t *p){
    return (uintptr_t(p)&3u)?pgm_read_dword_unaligned(p):pgm_read_dword_aligned(p);
}
inline void copy(void *dst,const void *src,size_t n){memcpy_P(dst,src,n);}
}
#else
#define FISH_ROM
namespace fishrom {
inline uint8_t read8(const uint8_t *p){return *p;}
inline uint32_t aligned32(const uint32_t *p){return *p;}
inline uint16_t aligned16(const uint16_t *p){return *p;}
inline uint32_t read32(const uint8_t *p){uint32_t value;memcpy(&value,p,4);return value;}
inline void copy(void *dst,const void *src,size_t n){memcpy(dst,src,n);}
}
#endif

constexpr int W=240,H=240;
#if defined(FISH_C3) && !defined(__wasm__) && !defined(FISH_FULL_TEST)
// 物理坐标始终是 240 × 240。仅最后写入时减去当前条带的起始行。
#ifdef FISH_8266
constexpr int frameRows=8;
#else
constexpr int frameRows=48;
#endif
static int frameTop=0;
#else
constexpr int frameRows=H,frameTop=0;
#endif
inline bool inBand(int y){return unsigned(y-frameTop)<unsigned(frameRows);}
constexpr uint16_t rgb(int r,int g,int b) {
    return (uint16_t)(((r&248)<<8)|((g&252)<<3)|(b>>3));
}
static uint16_t *canvas;
// 游戏逻辑使用 240 格方屏。浏览器在绘完水面后切到双倍分辨率，
// 宠物用新的采样间隔，文字和小型特效仍沿用原来的逻辑坐标。
#ifdef __wasm__
namespace retina {
static uint16_t frame[480*480],photo[480*480];
static int photoScene=-1;
static bool enabled=true, hi=false, painting=false;
}
inline int spriteSide(){return retina::hi?480:W;}
struct SpritePass {
    float &x,&y,&length;
    SpritePass(float &x,float &y,float &length,bool active=true):x(x),y(y),length(length){
        if((retina::painting=retina::hi&&active)){x*=2;y*=2;length*=2;}
    }
    ~SpritePass(){
        if(retina::painting){x*=.5f;y*=.5f;length*=.5f;retina::painting=false;}
    }
};
#else
constexpr int spriteSide(){return W;}
#endif
inline int bufferHeight(){return frameRows==H?spriteSide():frameRows;}
inline uint16_t mix565(uint16_t a,uint16_t b,int w) {
    // 红蓝相距 14 位，8 位权重的乘加与舍入不会跨分量进位。
    const uint32_t x=(a&31u)|((a&0xf800u)<<3),y=(b&31u)|((b&0xf800u)<<3);
    const uint32_t rb=(x<<8)+(y-x)*w+0x200080u;
    const uint32_t g=((a&0x7e0u)<<8)+((b&0x7e0u)-(a&0x7e0u))*w+0x1000u;
    return ((rb>>11)&0xf800u)|((g>>8)&0x7e0u)|((rb>>8)&31u);
}
inline void blend(int x,int y,uint16_t c,int alpha) {
#ifdef __wasm__
    if(retina::hi){
        unsigned side=retina::painting?480:240;
        if((unsigned)x>=side||(unsigned)y>=side||alpha<=0)return;
        auto *p=canvas+(y*480+x)*(retina::painting?1:2);
        if(retina::painting){*p=alpha>=255?c:mix565(*p,c,alpha);return;}
        if(alpha>=255)p[0]=p[1]=p[480]=p[481]=c;
        else for(int row=0;row<2;++row,p+=480){
            p[0]=mix565(p[0],c,alpha);p[1]=mix565(p[1],c,alpha);
        }
        return;
    }
#endif
    if ((unsigned)x>=W || !inBand(y) || alpha<=0) return;
    uint16_t &d=canvas[(y-frameTop)*W+x];
    d=alpha>=255?c:mix565(d,c,alpha);
}
