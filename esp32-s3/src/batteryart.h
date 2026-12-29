#pragma once
#include "widgetart.h"
// 只绘制板端已经采样的值，实屏和浏览器使用同一套图元。
namespace batteryart {
inline void draw(int pos,int n,bool charging){
    if(unsigned(pos)>5)return;
    using namespace widgetart::detail;
    const int x=5+(pos%3)*79,y=pos<3?5:H-27;
    widgetart::detail::panel(x,y);
    uint16_t color=n<0?rgb(154,174,196):n<=15?rgb(255,100,96):n<=30?gold:rgb(92,240,168);
    // 电池轮廓、正极和随百分比变化的填充。
    for(int j=0;j<12;++j){
        bar(x+5,y+5+j,17,color);
        if(j>0&&j<11)bar(x+6,y+5+j,15,rgb(8,32,46));
        if(j>=2&&j<=9&&n>0)bar(x+7,y+5+j,(13*n+99)/100,color);
        if(j>=3&&j<=8)bar(x+22,y+5+j,2,color);
    }
    if(charging){
        static constexpr int8_t bolt[]={2,1,0,-1,-2,-3,-3,-2,1,0,-1,-2};
        for(int i=0;i<12;++i)bar(x+13+bolt[i],y+5+i,i==6?7:3,gold);
    }
    int u=x+(n==100?27:n<0||n>=10?32:37);
    if(n==100){digit(u,y+4,1);u+=10;}
    if(n<0||n>=10){digit(u,y+4,n<0?10:n/10%10);u+=10;}
    digit(u,y+4,n<0?10:n%10);u+=10;
    for(int j=0;j<13;++j)bar(u+8-j*8/12,y+4+j,2,ice);
    circle(u+1,y+6,1,ice);
    circle(u+8,y+14,1,ice);
}
} // namespace batteryart
