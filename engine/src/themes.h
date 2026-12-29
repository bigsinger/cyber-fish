#pragma once
#include <stdint.h>
#include <string.h>
#include "water.h"

// The caller owns a contiguous RGB565LE buffer (see art/pack-themes.py).
// Both styles use the same scene numbering as the FuBoTV 2.7 gallery.
namespace themes {
constexpr int side = 240, count = 9, frameWords = side*side;
constexpr uint32_t byteCount = 2u * count * frameWords * sizeof(uint16_t);
static const uint16_t *assets = nullptr;
static int displayedKind = 0;
inline bool available(){
#ifdef FISH_C3
    return true;
#endif
#if defined(CONFIG_IDF_TARGET_ESP32S3)
    if(sceneStorage::book)return true;
#endif
    return assets!=nullptr;
}

inline const uint16_t *frame(int kind, int index) {
    if (!assets || unsigned(kind)>1u || unsigned(index)>=unsigned(count)) return nullptr;
    return assets + (kind*count + index)*frameWords;
}
inline void render(uint16_t *pixels, int kind, int index) {
    displayedKind = kind;
    const uint16_t *src = frame(kind, index);
    if (!pixels || pixels==src) return;
    if (src) memcpy(pixels,src,frameWords*sizeof(uint16_t));
    else memset(pixels,0,frameWords*sizeof(uint16_t));
}

namespace detail {
// RGB565 的近似亮度，取值 0..254。只用原始亮度求邻域，避免原地处理
// 时把上一行已增强的边缘带到下一行。三行窗口共用 720 字节栈空间。
inline int luma(uint16_t c) {
    return (19*((c>>11)+((c>>5)&63))+4)/8+(c&31);
}
inline void readLuma(uint8_t *row,const uint16_t *src) {
    for(int x=0;x<side;x++)row[x]=uint8_t(luma(src[x]));
}
inline void enhancePhoto(uint16_t *image) {
    uint8_t rows[3][side];
    auto *a=rows[0],*b=rows[1],*c=rows[2];
    readLuma(a,image);
    readLuma(b,image+side);
    for(int y=1;y<side-1;y++){
        auto *line=image+side*y;
        readLuma(c,line+side);
        for(int x=1;x<side-1;x++){
            const int v=b[x];
            if(v<40||v>228)continue;
            // 真实亮度减去 3×3 高斯均值，放大 16 倍。保留平滑渐层，
            // 不放大色阶噪声。只向局部极值靠近，不越过边界产生光晕。
            const int d=12*v-2*(b[x-1]+b[x+1]+a[x]+c[x])
                       -a[x-1]-a[x+1]-c[x-1]-c[x+1];
            const int mag=d>0?d:-d;
            if(mag<96)continue;
            int room=0;
            for(int k=x-1;k<=x+1;k++){
                const int da=d>0?a[k]-v:v-a[k],db=d>0?b[k]-v:v-b[k],dc=d>0?c[k]-v:v-c[k];
                if(da>room)room=da;
                if(db>room)room=db;
                if(dc>room)room=dc;
            }
            if(room<9)continue;
            int step=mag>=224 && room>=17 && v>=72 && v<=192 ? 2:1;
            if(d<0)step=-step;
            // R、G、B 每步分别调整 1、2、1 档，维持原色调且不截断通道。
            const int p=line[x],r=(p>>11)+step,g=((p>>5)&63)+step*2,blue=(p&31)+step;
            if(unsigned(r)<=31 && unsigned(g)<=63 && unsigned(blue)<=31)
                line[x]=uint16_t((r<<11)|(g<<5)|blue);
        }
        auto *old=a;a=b;b=c;c=old;
    }
}

// Highlights stay on the 2x grid of the original 120-pixel art.
inline void cell(int x,int y,uint16_t c,int a) {
    x*=2; y*=2;
    blend(x,y,c,a); blend(x+1,y,c,a);
    blend(x,y+1,c,a); blend(x+1,y+1,c,a);
}
inline void crest(unsigned clock, int index) {
    uint16_t ice = rgb(175,245,255);
    uint16_t tint = index==5 ? rgb(240,170,198) : index==7 ? rgb(230,255,212) : ice;
    for(int i=0;i<17;i++) {
        unsigned p = (clock*(3+i%4))/4 + i*727;
        int a = (water::wave(p)+98)/7;
        if(a<=0)continue;
        int x = (i*83)%120 + water::wave((p>>1)+230)/47;
        int y = (i*47)%4;
        if(index==4 && (x<39 || x>82))continue; // Under the ice ceiling.
        for(int k=0;k<3+i%6;k++)cell(x+k,y,tint,a);
    }
    for(int i=0;i<15;i++){
        unsigned p=i*251u + clock*(i%4+3)/13;
        int a=(water::wave(p)+123)/8;
        if(a<=0)continue;
        cell((i*67)%112+4+water::wave(p/2)/110,
             12+int((i*31u+clock*(i%4+2)/528)%71),tint,a);
    }
}
inline void shimmer(unsigned clock,int x,int y,uint16_t color,unsigned offset) {
    int a=water::wave(clock+offset)-174;
    if(a<=0)return;
    blend(x,y,color,a*2);
    for(int d=-2;d<=2;d++){
        if(!d)continue;
        int v=d<0?-d:d;
        blend(x+d,y,color,a/v);
        blend(x,y+d,color,a/v);
    }
}
inline void ice(unsigned clock,bool photo) {
    // Sparkles sit on the ice tips and front edges of the cave.
    static const uint8_t tips[2][7][2]={
        {{12,148},{50,176},{194,149},{232,169},{37,80},{219,73},{10,25}},
        {{18,73},{60,65},{205,100},{211,134},{64,179},{28,158},{180,194}}
    };
    for(int i=0;i<7;i++){
        const uint8_t *p=tips[photo][i];
        shimmer(clock*(8+i%4)/10,p[0],p[1],rgb(216,252,255),i*391);
    }
}
inline void vent(unsigned clock,bool photo) {
    // Warm mineral flecks diffuse above the fissures. Keep the rising
    // particles separate from the ordinary aerator bubbles.
    static const uint8_t cracks[2][3][2]={
        {{166,169},{190,166},{138,211}},{{46,229},{86,201},{203,201}}
    };
    for(int i=0;i<18;i++){
        const uint8_t *p=cracks[photo][i%3];
        unsigned phase = clock*(5+i%5)/5 + i*967;
        int h=(phase>>2)&255;
        int x=p[0]*16 + water::wave(phase+123)/3 + water::wave(phase/3)*h/384;
        int y=p[1]*16 - h*(4+i%2);
        int a=(h<40 ? h*5 : 240-h);
        if(a<=0)continue;
        if(photo) {
            water::glint(x,y,rgb(255,173,67),a);
            water::glint(x+15,y,rgb(255,90,14),a/3);
        } else {
            cell(x>>5,y>>5,i%3?rgb(255,139,72):rgb(255,207,112),a*2/3);
        }
    }
}
} // namespace detail

// 仅在上电验证背景包之后运行。像素原画与棱镜黑保持逐字节不变。
inline void enhancePhotos(uint16_t *pack,void (*pauseBetween)()=nullptr) {
    for(int index=0;index<count;index++)if(index!=6){
        detail::enhancePhoto(pack+(count+index)*frameWords);
        if(pauseBetween)pauseBetween();
    }
}

inline void light(float t,int index,int kind) {
    if(index==6 || unsigned(index)>=unsigned(count))return; // Preserve prism blacks.
    unsigned clock=unsigned(t*256.f);
    bool photo=kind==1;
    if(photo && index<3) {
        water::light(t,index);
        return;
    }
    if(!photo)detail::crest(clock,index);
    else {
        if(index==3 || index==8) water::shafts(clock,1,rgb(187,240,216));
        if(index!=5) water::ripples(clock,2,rgb(183,241,255));
    }
    if(index==3 && !photo){
        // A warm glint crosses the five portholes of the wreck.
        static const uint8_t ports[5][2]={{19,89},{29,90},{40,92},{63,92},{73,91}};
        for(int i=0;i<5;i++){
            int a=(water::wave(clock/2+i*82)-60)/3;
            if(a>0)detail::cell(ports[i][0],ports[i][1],rgb(255,187,99),a);
        }
    } else if(index==4) detail::ice(clock,photo);
    else if(index==5) detail::vent(clock,photo);
    else if(index==7){
        // Short glints follow the shallow white sand shelf.
        for(int i=0;i<12;i++){
            int x=54+i*79%136;
            int y=174+i*31%44;
            detail::shimmer(clock,x,y,rgb(255,255,230),i*557);
        }
    } else if(index==8){
        // Low plankton drifting between temple columns.
        for(int i=0;i<14;i++){
            unsigned p = clock*(i%3+2)/6 + i*237;
            int y=190-int((p/16+i*31)%96);
            int x=80+i*67%80;
            int a=(water::wave(p)+236)/4;
            if(a>0)water::glint(x*16+water::wave(p/2)/3,y*16,rgb(179,255,209),a);
        }
    }
}
inline void light(float t,int index) {
    light(t,index,displayedKind);
}
} // namespace themes
