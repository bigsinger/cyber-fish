#pragma once
#include <stdint.h>
#include <math.h>
#include <string.h>

constexpr int W=240,H=240;
constexpr uint16_t rgb(int r,int g,int b) {
    return (uint16_t)(((r&248)<<8)|((g&252)<<3)|(b>>3));
}
static uint16_t *canvas;
inline uint16_t mix565(uint16_t a,uint16_t b,int w) {
    // Round in separate channels so small highlights don't change the hue.
    uint32_t ia=256-w;
    return (((ia*(a&0xf800)+w*(b&0xf800)+0x40000)>>8)&0xf800) |
           (((ia*(a&0x07e0)+w*(b&0x07e0)+0x1000)>>8)&0x07e0) |
           ((ia*(a&31)+w*(b&31)+128)>>8);
}
inline void blend(int x,int y,uint16_t c,int alpha) {
    if ((unsigned)x>=W || (unsigned)y>=H || alpha<=0) return;
    uint16_t &d=canvas[y*W+x];
    d=alpha>=255?c:mix565(d,c,alpha);
}
