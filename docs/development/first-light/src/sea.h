#pragma once
#include <stdint.h>
#include <math.h>
#include <string.h>

// The desktop preview and the S3 both render to a native RGB565 framebuffer.
constexpr int W=240, H=240;
constexpr uint16_t rgb(int r,int g,int b) { return ((r>>3)<<11)|((g>>2)<<5)|(b>>3); }
static uint16_t *canvas, *seabed;
static int pivot, width256=256;
inline void px(int x,int y,uint16_t c) {
    if(width256!=256) x=pivot+((x-pivot)*width256>>8);
    if ((unsigned)x<W && (unsigned)y<H) canvas[y*W+x]=c;
}
#include "fish.h"
#include "reef.h"

namespace sea {
inline int nearInt(float x) { return (int)floorf(x+.5f); }
static unsigned seed;
static unsigned dice(unsigned n) {
    seed=seed*1664525UL+1013904223UL;
    return (seed>>8)%n;
}
inline int lesser(int a,int b) { return a<b?a:b; }
inline int greater(int a,int b) { return a>b?a:b; }
inline float sat(float f) { return f<0?0:(f>1?1:f); }
inline uint16_t tint(uint16_t c,uint16_t d,int a) {
    int ia=32-a;
    return ((((c&0xf81f)*ia+(d&0xf81f)*a)>>5)&0xf81f) |
           ((((c&0x7e0)*ia+(d&0x7e0)*a)>>5)&0x7e0);
}
inline void glow(int x,int y,uint16_t c,int alpha) {
    if ((unsigned)x<W && (unsigned)y<H) {
        uint16_t &v=canvas[y*W+x]; v=tint(v,c,alpha);
    }
}

void init(uint16_t *frame,uint16_t *back) {
    canvas=frame; seabed=back; seed=573;
    const uint16_t stops[]={rgb(85,235,235),rgb(14,177,211),rgb(7,126,184),
        rgb(7,90,157),rgb(6,64,121),rgb(3,39,83),rgb(2,28,67)};
    for (int y=0;y<H;y++){
        int band=y/40;
        for (int x=0;x<W;x++) {
            int mix=(y%40*32+(int)dice(30))/40;
            px(x,y,tint(stops[band],stops[band+1],mix));
        }
    }
    // Submerged rock faces and tiny distant sea fans.
    for(int layer=0;layer<2;layer++){
        int crest=0;
        for (int x=0;x<W;x+=2) {
            crest=lesser(6,greater(-6,crest+(int)dice(5)-2));
            int top=nearInt(169+layer*22-58*powf(fabsf(x-116.f)/126.f,2)
                            +6*sinf(.08f*x+layer*3)+crest);
            uint16_t tone=layer?rgb(6,51,98):rgb(5,71,125);
            for(int y=top;y<H;y++){
                for (int z=x;z<x+2;z++) glow(z,y,tone,layer?24:17);
            }
            if(dice(5)==0){
                int ht=5+dice(16);
                for(int k=0;k<ht;k++){
                    int u=x+nearInt(2*sinf(k*.34f+x));
                    glow(u,top-k,tone,18); glow(u+1,top-k,tone,18);
                    if(k%4==0) for(int j=1;j<4;j++) glow(u+(k%8?j:-j),top-k-j,tone,19);
                }
            }
        }
    }
    drawReef();
    memcpy(seabed,canvas,W*H*sizeof(*frame));
}

void sunlight(float t){
    // Moving bands narrow at the surface. Work in pairs of pixels for crisp rays.
    uint8_t beam[420];
    for(int x=0;x<420;x++) {
        float k=x+6*sinf(.8f*t+.045f*x)+4*sinf(.027f*x-.7f*t);
        float a=sinf(.064f*k)+.45f*sinf(.156f*k)+.36f*sinf(.238f*k);
        beam[x]=uint8_t(11*sat((a-.24f)*.68f));
    }
    for(int y=0;y<183;y++) {
        int shift=(int)(y*.46f)+12, fall=(183-y)*45/256;
        for (int x=0;x<W;x+=2){
            int a=beam[x+shift]*fall>>5;
            if(a>0){
                int p=y*W+x;
                canvas[p]=tint(canvas[p],0xafff,a);
                canvas[p+1]=tint(canvas[p+1],0xafff,a);
            }
        }
    }
    seed=512;
    for(int i=0;i<136;i++){
        int x=(int)dice(260)-10;
        int y=dice(13);
        int width=dice(17)+2;
        float th=t*1.45f+i*7.91f;
        x+=nearInt(4*sinf(th));
        y+=nearInt(1.35f*sinf(.098f*x+t)+.85f*cosf(.13f*x-t*1.23f));
        int a=int((20-y)*(.95f+.55f*sinf(th)));
        for (int j=0;j<width;j++) glow(x+j,y,0xe7ff,a);
    }
    for(int i=0;i<58;i++){
        int x=nearInt(dice(240)+sinf(t*.56f+i*17)*7);
        int y=int(fmodf(200+dice(194)-fmodf(t*(1+i%4),200.f),200.f));
        int a=nearInt(9+7*sinf(i+t*1.2f));
        glow(x,y,0xdfff,a);
        if(i%11==0) {glow(x-1,y,0xafff,a/2);glow(x+1,y,0xafff,a/2);
                      glow(x,y-1,0xafff,a/2);glow(x,y+1,0xafff,a/2);}
    }
}
void bubbles(float t) {
    for(int i=0;i<21;i++) {
        int vent=(i%3), h=vent==0?178:(vent==1?157:198);
        float k=fmodf(t*(12+(i*7)%15)+i*83.1f, h+23.f);
        int y=h-(int)k;
        int x=nearInt((vent==0?33:(vent==1?209:151))+4*sinf(.067f*k+i)+5*sinf(.021f*k+i));
        int r=1+(i*13%5);
        if(y<0||y>h||k<3) continue;
        if (r<=2) {
            glow(x,y,0x9fff,11); glow(x+1,y,0xdbff,25);
            glow(x,y+1,0xe7ff,17); glow(x+1,y+1,0x7fff,9);
            continue;
        }
        for(int j=-r;j<=r;j++) for(int l=-r;l<=r;l++){
            int q=l*l+j*j;
            if(q>r*r+1) continue;
            if(q>=(r-1)*(r-1)) glow(x+l,y+j,rgb(128,248,255),j<0?17:10);
            else if(j>0) glow(x+l,y+j,rgb(22,209,253),6);
        }
        px(x-r+2,y-2,0xffff); glow(x-r+3,y-2,0xe7ff,21);
        glow(x+1,y+r-1,0xe7ff,17);
    }
}
} // namespace sea
