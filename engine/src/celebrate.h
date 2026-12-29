#pragma once
#include "pond.h"

// 按实际帧间隔计时，手动触发不改变宠物进度或自动事件的随机序列。
namespace pond {
constexpr float durationFx=6.f;
static float heartsLeft,treasureLeft;
inline uint8_t effectTick(float remaining){return uint8_t(limit(remaining*40+.5f,0.f,240.f));}

namespace celebrate {
inline void sparkle(int x,int y,int r,int a){
    for(int i=-r;i<=r;i++){
        int v=a*(r+1-(i<0?-i:i))/(r+1);
        blend(x,y+i,rgb(255,248,189),v);blend(x+i,y,rgb(255,255,234),v);
    }
}
inline void hearts(float t){
    // 两瓣、高光和透亮外沿。大小、摇摆周期和上升速度错开。
    static const uint16_t rows[]={0x18c,0x3de,0x7ff,0x7ff,0x7ff,0x3fe,0x1fc,0x0f8,0x070,0x020};
    for(int i=0;i<25;++i){
        float age=t-.077f*i;
        if(age<0||age>4.06f)continue;
        int y=248-int(age*(67+i%5*4));
        int x=14+i*79%211+rnd(8*sinf(age*2.5f+i));
        if(y<-12)continue;
        int a=int(243*ease(age*4)*ease(4.06f-age));
        int size=i%4==0?2:1;
        auto tint=i%3==0?rgb(255,130,176):i%3==1?rgb(255,69,132):rgb(252,112,108);
        for(int j=0;j<10;j++)for(int k=0;k<11;k++){
            unsigned bit=1u<<k;
            if(!(rows[j]&bit))continue;
            bool edge=j==0||j==9||!(rows[j-1]&rows[j+1]&(rows[j]<<1)&(rows[j]>>1)&bit);
            bool light=(j==2&&(k==2||k==3))||(j==3&&k==1);
            for(int u=0;u<size;u++)for(int v=0;v<size;v++)
                blend(x+size*(k-5)+u,y+size*(j-5)+v,
                    light?rgb(255,255,255):edge?rgb(255,208,221):tint,edge||light?a:a*4/5);
        }
        if((i%4)==0)sparkle(x+12,y-9,2+(i%2),a);
    }
}
inline void chest(float t){
    // 先沉到缸底，再逐渐开盖，金币沿抛物线落回水中。
    int a=int(255*ease((durationFx-t)*1.4f));
    int y=195+int((1-ease(t*.83f))*-218+4*sinf(t*10)*ease(2-t));
    int lift=int(9*ease((t-1.4f)*3));
    const auto shadow=rgb(48,25,38),gold=rgb(255,181,39),light=rgb(255,248,149);
    for(int j=-10-lift;j<=11;j++)for(int x=-17;x<=17;x++){
        bool lid=j<=-lift;
        int k=lid?j+lift:j;
        int u=x<0?-x:x;
        if(lid&&u>15&&k<-8)continue;
        uint16_t col=(u==17||k==-10||j==11||k==0)?shadow:
            (u>=13||k==-2||k==1||j==9)?gold:
            (k==-3||k==-9||k==2)?light:
            (!lid&&j<0)?rgb(255,226,73):k%4?rgb(155,61,34):rgb(94,41,32);
        if(j>=0&&j<6&&u<4)col=(u<1&&j>=2&&j<=4)?shadow:light;
        blend(120+x,y+j,col,a);
    }
    for(int i=0;i<23;i++){
        float dt=t-1.55f-.109f*i;
        if(dt<0||dt>1.65f)continue;
        int x=120+rnd((i*67%91-45)*dt),z=y-3+rnd(dt*(104*dt-128-i%4*10));
        int alpha=int(a*ease((1.65f-dt)*5));
        if(i%3==0){sparkle(x,z,4,alpha);continue;}
        int w=1+rnd(2*fabsf(cosf(dt*11)));
        for(int j=-3;j<=3;j++)for(int k=-w;k<=w;k++){
            if(j*j+k*k>12)continue;
            blend(x+k,z+j,k==-w||j==-3?light:k==w||j==3?rgb(187,83,11):gold,alpha);
        }
        if(i%2==0)sparkle(x-4,z-4,2,alpha);
    }
}
inline void draw(){
    if(heartsLeft>0)hearts(durationFx-.025f*effectTick(heartsLeft));
    if(treasureLeft>0)chest(durationFx-.025f*effectTick(treasureLeft));
}
}
}
