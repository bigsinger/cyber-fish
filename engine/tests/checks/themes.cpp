#define _CRT_SECURE_NO_WARNINGS
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
// 此测试使用自己的 blend 检查 alpha，按整屏缓冲提供条带范围。
constexpr int W=240,H=240,frameTop=0,frameRows=H;
inline bool inBand(int y){return unsigned(y)<H;}
constexpr uint16_t rgb(int r,int g,int b){return uint16_t(((r&248)<<8)|((g&252)<<3)|(b>>3));}
uint16_t canvas[W*H],assets[W*H*18];
inline void blend(int x,int y,uint16_t c,int a){
    assert(a>=0 && a<=255);
    if((unsigned)x>=W||(unsigned)y>=H||a<=0)return;
    auto &s=canvas[y*W+x]; int inv=256-a;
    s=uint16_t(((((s&0xf800)*inv+(c&0xf800)*a+0x40000)>>8)&0xf800) |
        ((((s&0x7e0)*inv+(c&0x7e0)*a+0x1000)>>8)&0x7e0) |
        (((s&31)*inv+(c&31)*a+128)>>8));
}
#include "themes.h"
int main(int argc,char** argv){
    static_assert(themes::byteCount==sizeof(assets),"bad image size");
    assert(argc==2); FILE* f=fopen(argv[1],"rb");assert(f);
    assert(fread(assets,1,sizeof(assets),f)==sizeof(assets));assert(fgetc(f)==EOF);fclose(f);
    assert(!themes::frame(0,0));themes::assets=assets;
    assert(!themes::frame(0,9)&&!themes::frame(-1,3)&&!themes::frame(2,1));
    for(int k=0;k<2;k++)for(int i=0;i<9;i++){
        int changes=0;
        themes::render(canvas,k,i);
        assert(memcmp(canvas,assets+(k*9+i)*57600,sizeof(canvas))==0);
        for(int n=0;n<720;n++){
            themes::render(canvas,k,i);
            themes::light(n*9.9831f,i);
            if(memcmp(canvas,themes::frame(k,i),sizeof(canvas)))changes++;
        }
        printf("kind=%d index=%d dynamicFrames=%d/720\n",k,i,changes);
        if(i!=6)assert(changes>=690);else assert(changes==0);
    }
}
