#pragma once
#include "pixels.h"

// 每格 72 × 22，固定在屏幕坐标内。所有字形、天气图标均在此处绘制。
namespace widgetart {
namespace detail {
constexpr uint16_t white = rgb(247,252,255);
constexpr uint16_t ice = rgb(114,232,255);
constexpr uint16_t gold = rgb(255,212,103);

inline void bar(int x,int y,int width,uint16_t ink) {
    for(int i=0;i<width;++i)blend(x+i,y,ink,255);
}

inline void panel(int x,int y) {
    static constexpr uint8_t inset[]={5,3,2,1,1,0};
    for(int j=0;j<22;++j) {
        int d=j<11?j:21-j;
        int pad=inset[d<5?d:5];
        // 组件六个位置均在屏幕内。分开描边和底色，让内层只做定值混色。
        if(!inBand(y+j))continue;
        auto *row=canvas+(y+j-frameTop)*W+x;
        const uint16_t rim=rgb(28,68,87);
#ifdef __wasm__
        if(retina::hi){
            for(int i=pad;i<=71-pad;++i){
                bool stroke=d==0||i==pad||i==71-pad;
                blend(x+i,y+j,stroke?rim:rgb(3,18,36),stroke?163:200);
            }
            continue;
        }
#endif
        row[pad]=mix565(row[pad],rim,163);
        row[71-pad]=mix565(row[71-pad],rim,163);
        if(d==0){
            for(int i=pad+1;i<71-pad;++i)row[i]=mix565(row[i],rim,163);
        }else{
            for(int i=pad+1;i<71-pad;++i)row[i]=mix565(row[i],rgb(3,18,36),200);
        }
    }
}

// 自绘 8 × 13 粗体数字，10 为占位横线，11 为摄氏符号中的字母 C。
inline void digit(int x,int y,int n,uint16_t ink=white) {
    alignas(4) static const uint8_t rows[][13] FISH_ROM={
        {0x3c,0x7e,0xe7,0xc3,0xc3,0xc3,0xc3,0xc3,0xc3,0xc3,0xe7,0x7e,0x3c},
        {0x18,0x38,0x78,0xd8,0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x7e,0x7e},
        {0x3c,0x7e,0xe7,0xc3,0x03,0x07,0x0e,0x1c,0x38,0x70,0xe0,0xff,0xff},
        {0x7c,0xfe,0xc7,0x03,0x07,0x3e,0x3e,0x07,0x03,0x03,0xc7,0xfe,0x7c},
        {0x06,0x0e,0x1e,0x36,0x66,0xc6,0xc6,0xff,0xff,0x06,0x06,0x06,0x06},
        {0xff,0xff,0xc0,0xc0,0xc0,0xfc,0xfe,0x07,0x03,0x03,0xc7,0xfe,0x7c},
        {0x3c,0x7e,0xe6,0xc0,0xc0,0xfc,0xfe,0xc7,0xc3,0xc3,0xe7,0x7e,0x3c},
        {0xff,0xff,0x03,0x07,0x06,0x0e,0x0c,0x1c,0x18,0x38,0x30,0x30,0x30},
        {0x3c,0x7e,0xe7,0xc3,0xe7,0x7e,0x7e,0xe7,0xc3,0xc3,0xe7,0x7e,0x3c},
        {0x3c,0x7e,0xe7,0xc3,0xc3,0xe3,0x7f,0x3f,0x03,0x03,0x67,0x7e,0x3c},
        {0,0,0,0,0,0x7e,0x7e,0,0,0,0,0,0},
        {0x3c,0x7e,0xe7,0xc3,0xc0,0xc0,0xc0,0xc0,0xc0,0xc3,0xe7,0x7e,0x3c}
    };
    for(int j=0;j<13;++j){
        if(!inBand(y+j))continue;
        unsigned mask=fishrom::read8(rows[n]+j);
        for(int i=0;i<8;++i)if(mask&(0x80>>i))blend(x+i,y+j,ink,255);
    }
}

inline void pair(int x,int y,int n) {
    digit(x,y,n<0?10:n/10);
    digit(x+10,y,n<0?10:n%10);
}

inline void circle(int x,int y,int r,uint16_t ink) {
    for(int j=-r;j<=r;++j)for(int i=-r;i<=r;++i)
        if(i*i+j*j<=r*r+r/2)blend(x+i,y+j,ink,255);
}

inline void timeBadge(int x,int y,int seconds) {
    circle(x+12,y+10,7,ice);
    for(int j=6;j<=10;++j)bar(x+11,y+j,2,rgb(6,55,81));
    for(int j=0;j<3;++j)bar(x+11+j,y+10+j,3,rgb(6,55,81));
    pair(x+23,y+4,seconds<0?-1:seconds/3600%24);
    pair(x+49,y+4,seconds<0?-1:seconds/60%60);
    for(int j=7;j<=13;j+=6) {
        bar(x+44,y+j,2,ice);
        bar(x+44,y+j+1,2,ice);
    }
}

inline void dateBadge(int x,int y,int date,int day) {
    // 日、一、二、三、四、五、六。星期从零开始，最后一项为缺省。
    alignas(4) static constexpr uint16_t weekdays[][11] FISH_ROM={
        {0x3fe,0x3fe,0x306,0x306,0x306,0x3fe,0x306,0x306,0x306,0x3fe,0x3fe},
        {0,0,0,0,0,0x7ff,0x7ff,0,0,0,0},
        {0,0x3fe,0x3fe,0,0,0,0,0,0x7ff,0x7ff,0},
        {0x3fe,0x3fe,0,0,0x1fc,0x1fc,0,0,0,0x7ff,0x7ff},
        {0x7ff,0x7ff,0x491,0x491,0x491,0x51d,0x601,0x401,0x401,0x7ff,0x7ff},
        {0x7ff,0x7ff,0x080,0x080,0x3fc,0x104,0x104,0x104,0x204,0x7ff,0x7ff},
        {0x060,0x030,0,0x7ff,0x7ff,0,0x088,0x18c,0x306,0x603,0x401},
        {0,0,0,0,0,0x1fc,0,0,0,0,0}
    };
    if(date<101||date>1231)date=-1;
    if(date<0||day<0||day>6)day=7;
    pair(x+5,y+4,date<0?-1:date/100);
    pair(x+33,y+4,date<0?-1:date%100);
    for(int j=0;j<13;++j)bar(x+29-j*5/12,y+4+j,2,ice);
    for(int j=0;j<11;++j){
        if(!inBand(y+5+j))continue;
        unsigned mask=fishrom::aligned16(weekdays[day]+j);
        for(int i=0;i<11;++i)if(mask&(0x400>>i))blend(x+56+i,y+5+j,gold,255);
    }
}

inline void sun(int x,int y,int radius) {
    for(int i=radius+2;i<=radius+3;++i) {
        int d=i*3/4;
        for(int s=-1;s<=1;s+=2) {
            blend(x+s*i,y,gold,255); blend(x,y+s*i,gold,255);
            blend(x+s*d,y+d,gold,255); blend(x+s*d,y-d,gold,255);
        }
    }
    circle(x,y,radius,rgb(255,166,55));
    circle(x,y-1,radius-1,gold);
    circle(x-1,y-2,1,rgb(255,245,171));
}

inline void cloud(int x,int y,uint16_t ink) {
    circle(x-4,y,3,ink);
    circle(x,y-2,4,ink);
    circle(x+5,y,3,ink);
    bar(x-4,y+2,10,ink);
    bar(x-4,y+3,10,ink);
    bar(x-6,y+2,14,rgb(158,196,220));
    bar(x-4,y+3,10,rgb(121,162,200));
}

// Open-Meteo 的 WMO 天气代码。下方预留五行，简化降水类型和雷电。
inline void weatherIcon(int x,int y,int code) {
    if(code==0) {
        sun(x,y,5);
    } else if(code==1||code==2) {
        sun(x-3,y-3,3);
        cloud(x+1,y+3,white);
    } else if(code==45||code==48) {
        for(int i=0;i<4;++i) {
            int a=x-8+(i%2)*3,b=y-5+i*3;
            bar(a,b,14,white);
            bar(a,b+1,14,rgb(124,176,208));
        }
    } else if(code<51) {
        cloud(x,y+1,code<0?rgb(132,163,182):white);
    } else {
        cloud(x,y-2,code>=95?rgb(183,189,246):rgb(200,224,241));
        if(code>=95) {
            static constexpr int8_t bolt[][2]={{0,3},{-1,3},{-2,3},{-3,6},{-1,3},{-1,2},{-2,2},{-2,1}};
            for(int i=0;i<8;++i)bar(x+bolt[i][0],y+1+i,bolt[i][1],gold);
            if(code==96||code==99) {
                circle(x-6,y+4,1,white);
                circle(x+6,y+5,1,white);
            }
        } else if((code>=71&&code<=77)||code==85||code==86) {
            for(int i=-1;i<=1;++i) {
                int a=x+5*i,b=y+(i?4:6);
                bar(a-1,b,3,white);
                blend(a,b-1,ice,255);blend(a,b+1,ice,255);
            }
        } else {
            bool icy=code==56||code==57||code==66||code==67;
            int depth=code<60?3:5;
            for(int i=-1;i<=1;++i)for(int j=0;j<depth;++j)
                bar(x+5*i-j/2,y+3+j,2,icy&&i==0?white:ice);
        }
    }
}

inline void weatherBadge(int x,int y,int temp,int code) {
    bool missing=code<0||code>99||temp< -99||temp>99;
    weatherIcon(x+13,y+11,missing?-1:code);
    int n=missing?0:(temp<0?-temp:temp);
    int count=missing?2:1+(temp<0)+(n>=10);
    int u=x+24+5*(3-count);
    if(missing) {
        pair(u,y+4,-1);
        u+=20;
    } else {
        if(temp<0) { digit(u,y+4,10); u+=10; }
        if(n>=10) { digit(u,y+4,n/10); u+=10; }
        digit(u,y+4,n%10);
        u+=10;
    }
    for(int j=0;j<5;++j) {
        if(j==0||j==4)bar(u+1,y+4+j,3,ice);
        else { blend(u,y+4+j,ice,255); blend(u+4,y+4+j,ice,255); }
    }
    digit(u+7,y+4,11,ice);
}
} // namespace detail

// pos 顺序为左上、上中、右上、左下、下中、右下。
// 时间传当天秒数，天气传摄氏度和 WMO 代码，日期传月 × 100 + 日和星期。
// 未校时时 value 为 -1，天气缺失时以 第四个参数为 -1 区分实际的零下 1 度。
inline void draw(int kind,int pos,int value,int info) {
    if(unsigned(kind)>2||unsigned(pos)>5)return;
    int x=5+(pos%3)*79,y=pos<3?5:H-27;
    if(frameRows!=H && (y>=frameTop+frameRows || y+22<=frameTop))return;
    detail::panel(x,y);
    if(kind==0)detail::timeBadge(x,y,value);
    else if(kind==1)detail::weatherBadge(x,y,value,info);
    else detail::dateBadge(x,y,value,info);
}
} // namespace widgetart
