#pragma once
#include "sea.h"
namespace sea {
struct Swimmer {
    int kind, scale;
    float altitude, excursion, rate, start, speed, target, bite;
};
constexpr Swimmer school[] = {
    {2,1, 145, 6,.41f,2.35f,10.6f,162,3.6f},
    {2,1, 158, 7,.41f,2.78f,11.2f,133,4.4f},
    {2,1, 145, 6,.41f,3.08f,10.0f,111,3.9f},
    {2,1, 157, 7,.41f,3.32f,10.7f, 86,4.1f},
    {1,1,  34, 5,.31f,3.06f, 6.4f,151, .95f},
    {0,1,  94, 5,.34f,1.97f, 7.1f,190,2.25f},
    {1,2, 119, 8,.245f,2.72f,5.8f, 62,3.0f},
    {0,2,  68, 8,.27f,-.49f, 6.2f,112,1.78f}
};
float feedStart=-100;
inline float ease(float k) {k=sat(k); return k*k*(3-2*k);}
inline void feed(float t) {feedStart=t;}
void heart(int x,int y){
    const uint8_t pat[]={0x36,0x7f,0x7f,0x3e,0x1c,0x08};
    for(int i=0;i<6;i++) for(int j=0;j<7;j++)
        if (pat[i]&(1<<j)) px(x+j-3,y+i,rgb(255,94,136));
    px(x-2,y+1,0xffff);
}
void swim(int n,float t){
    const Swimmer &s=school[n];
    float phase=s.start+t*s.rate+.072f*sinf(t*1.27f+n);
    float glide=cosf(phase);
    float x=120+(s.scale==2?89.f:105.f)*sinf(phase);
    float y=s.altitude+s.excursion*sinf(t*.69f+n*1.7f)+2*sinf(t*2.f+n);
    float w=.4f+.6f*sat(fabsf(glide)*5.3f);
    int dir=glide<0?-1:1;
    float dt=t-feedStart;
    float chase=0;
    if(dt>=0 && dt<s.bite+2.6f){
        float crumbX=s.target+3*sinf(3*dt+n);
        float crumbY=4+35*dt;
        if(dt<s.bite){
            int u=nearInt(crumbX),v=nearInt(crumbY);
            for(int i=-2;i<=2;++i) for(int j=-2;j<=2;++j)
                if(i*i+j*j<=5) px(u+i,v+j,rgb(169,64,36));
            for(int j=-1;j<2;++j)for(int i=-1;i<2;++i)
                px(u+i,v+j,rgb(255,186,63));
            px(u-1,v-1,0xfff2);
        }
        else if (dt-s.bite<.86f)
            heart(nearInt(crumbX),nearInt(4+35*s.bite-23*(dt-s.bite)));
        chase=ease(dt/s.bite)*(1-ease((dt-s.bite-.16f)/2.36f));
        int approach=(n%2)?1:-1;
        if (chase>.47f) dir=approach;
        float aim=crumbX-approach*s.scale*(s.kind==2?9:14);
        x+=(aim-x)*chase;
        y+=(4+35*s.bite+3*s.scale-y)*chase;
        w+=(1-w)*chase;
    }
    pivot=nearInt(x);
    width256=nearInt(w*256);
    fish(s.kind,pivot,nearInt(y),dir,t*s.speed+2*n+chase*4,s.scale);
    width256=256;
}

void frame(float t) {
    memcpy(canvas,seabed,W*H*sizeof(*canvas));
    sunlight(t);
    for(int n=0;n<8;n++) swim(n,t);
    bubbles(t);
}
} // namespace sea
