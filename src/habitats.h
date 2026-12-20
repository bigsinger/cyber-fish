#pragma once
#include "pixels.h"
#include "water.h"

// 底图由 web/pack.py 压成索引色，下面只处理光影、生物和表盘。
namespace habitat {
namespace detail {
using water::wave;

inline void disk(int x,int y,int r,uint16_t c,int a=255) {
    for(int v=-r;v<=r;v++)for(int u=-r;u<=r;u++) {
        int d=u*u+v*v;
        if(d<=r*r+r)blend(x+u,y+v,c,d<=r*r-r?a:a/2);
    }
}

inline void sparkle(int x,int y,int a,uint16_t c) {
    if(a<=0)return;
    blend(x,y,0xffff,a);
    for(int i=-2;i<=2;i++)if(i){
        int v=a/(1+i*i);
        blend(x+i,y,c,v);blend(x,y+i,c,v);
    }
}

inline void drift(unsigned ticks,uint16_t ink,int power) {
    for(unsigned i=0;i<42;i++){
        unsigned p=ticks*(3+i%4)/7+i*393;
        int x=106+int(i*1393%3583)+wave(p)/4;
        int y=3760-int((ticks*(i%5+3)/8+i*581)%3632);
        int a=power*(270+wave(2*p))>>9;
        water::glint(x,y,ink,a);
        if(i%5==2 && a>90)sparkle(x/16,y/16,a-80,ink);
    }
}

// 双面叶片末端随水流摆动，叶根锚定在底图两侧的草丛里。
inline void grasses(unsigned ticks) {
    static constexpr int stems[][4]={
        {12,180,74,20},{36,194,52,-11},{19,193,42,25},
        {232,171,57,-13},{207,200,37,-19},{216,208,49,11}
    };
    for(int i=0;i<6;++i){
        const int *s=stems[i];
        int len=s[2],sway=wave(ticks/2+i*223);
        for(int j=0;j<len;j++){
            int u=j*256/len;
            int d=(u*s[3]+(wave(3*u+i*127+ticks/4)*(256-u)+sway*u)/28)*u/4096;
            int px=s[0]*16+d,y=s[1]-j,r=8+(wave(2*u)+256)*5/64;
            int x=px/16, f=px&15;
            for(int k=-3;k<=3;++k){
                int m=k*16-f;
                int a=r-(m>=0?m:-m);
                if(a>0)blend(x+k,y,m<0?rgb(21,92,49):rgb(96,149,42),a<16?a*13:210);
            }
            water::glint(px,y*16,rgb(198,230,92),148);
        }
    }
}

// 日出 05–07，日落 17–19。未校时保留白天的自然颜色。
inline int nightLevel(int timeOfDay) {
    if(timeOfDay<0)return 0;
    int daylight=timeOfDay<43200?timeOfDay:86400-timeOfDay;
    if(daylight<=18000)return 256;
    if(daylight>=25200)return 0;
    return (25200-daylight)*256/7200;
}

inline void garden(unsigned ticks,int timeOfDay) {
    int k=nightLevel(timeOfDay);
    grasses(ticks);
    if(k){
        int twilight=k<128?k:256-k;
        // 在同一次遍历中压暗红绿色，叠加冷蓝或晨昏的暖色调。
        const int gain=256-k*5/8;
        for(int y=0;y<H;++y){
            int glow=twilight*(240-y)/240;
            int r=glow*14,g=glow*16,b=k*(8-y/48);
            uint16_t *row=canvas+y*W;
            for(int x=0;x<W;++x){
                int v=row[x];
                row[x]=uint16_t((((v>>11)*gain+r)>>8)<<11 |
                                 ((((v>>5)&63)*gain+g)>>8)<<5 |
                                 (((v&31)*gain+b)>>8));
            }
        }
    }
    water::shafts(ticks,0,k>128?rgb(154,209,255):rgb(230,255,186));
    water::ripples(ticks,0,rgb(180,246,214));
    drift(ticks,k>128?rgb(148,255,235):rgb(251,255,185),148+k/3);
    water::bubbles(ticks/256.f,0);
}

inline void probe(unsigned ticks) {
    // 绕到屏幕外才掉头。灯锥用逐行的横截面插值衰减。
    int p=(ticks/2+538)%4800;
    int dir=p<2400?1:-1;
    int x=(dir>0?p:4800-p)/8-30;
    int y=44+wave(ticks/3)/25+wave(ticks/2+344)/43;
    int lamp=x+dir*13, slope=dir*(124+wave(ticks/2)/2);
    const auto lampInk=rgb(156,238,255);
    for(int i=0;i<160;++i){
        int cx=lamp+(slope*i>>8),r=4+i/4;
        int fall=(160-i)*135/r;
        for(int j=-r+1;j<r;++j){
            int side=j<0?-j:j;
            int a=((r-side)*fall)>>8;
            blend(cx+j,y+i+4,lampInk,a);
        }
    }
    // 推进器、观景舱和短潜望镜。
    for(int j=-2;j<=2;++j)for(int i=12;i<19;i++)
        blend(x-dir*i,y+j,rgb(45,77,92),255);
    int blade=2+(wave(ticks*12)+256)/85;
    for(int j=-blade;j<=blade;++j){
        int dx=j>0?1:0;
        blend(x-dir*(19+dx),y+j,rgb(166,195,204),205);
        blend(x-dir*(18+dx),y+j,rgb(82,110,127),180);
    }
    for(int d=7;d<=15;d++)for(int w=0;w<2;++w)
        blend(x+dir*(w+(d==15?1:0)),y-d,rgb(240,175,82),255);
    disk(x+dir*3,y-15,1,rgb(247,100,65));
    if(wave(ticks*4)>150)sparkle(x+dir*3,y-15,238,rgb(255,90,54));
    for(int i=-6;i<=6;i++)for(int j=-11;j<-6;++j)
        blend(x+i,y+j,(j==-11?rgb(249,200,85):rgb(159,104,56)),255);
    for(int j=-7;j<=7;j++){
        int half=15-j*j/7;
        for(int i=-half;i<=half;++i){
            uint16_t c=j<-5?rgb(255,225,133):j<=2?rgb(240,163,46):
                j<5?rgb(187,93,28):rgb(85,60,49);
            if(i==half||i==-half)c=rgb(109,82,55);
            blend(x+i,y+j,c,255);
        }
    }
    for(int i=-1;i<=1;i++){
        int sx=x+i*8;
        disk(sx,y,3,rgb(85,56,34));
        disk(sx,y,2,rgb(34,131,160));
        blend(sx-1,y-1,0xffff,255);
    }
    disk(lamp,y+4,3,rgb(255,250,192),223);
    disk(lamp,y+5,1,0xffff);
    for(int i=0;i<5;++i){
        int r=(ticks/8+i*91)%384;
        water::bead((x-dir*19)*16-dir*r,y*16-r*r/420,11+i*4,170-r*4/9,0xafff);
    }
}

// 数字笔画用小折线和圆笔尖合成。坐标相对 13 × 21 的字面。
struct Path {uint8_t count; int8_t xy[36];};
inline void number(int digit,int x,int y,uint16_t ink) {
    static const Path glyphs[]={
        {13,{ 6,0, 9,0, 12,3, 12,17, 9,20, 3,20, 0,17, 0,3, 2,1, 4,0, 6,0, 7,0, 8,0 }},
        {5, { 2,4, 7,0, 7,20, 2,20, 12,20 }},
        {10,{ 0,3, 3,0, 9,0, 12,3, 12,6, 10,9, 2,15, 0,18, 0,20, 12,20 }},
        {14,{ 0,2, 3,0, 9,0, 12,3, 12,7, 9,10, 5,10, 9,10, 12,13, 12,17, 9,20, 4,20, 1,19, 0,18 }},
        {5, { 10,20, 10,0, 0,12, 0,14, 13,14 }},
        {10,{ 12,0, 1,0, 0,9, 4,8, 9,8, 12,11, 12,17, 9,20, 3,20, 0,18 }},
        {13,{ 11,1, 8,0, 5,0, 2,2, 0,6, 0,17, 3,20, 9,20, 12,17, 12,12, 9,9, 4,9, 0,12 }},
        {4, { 0,0, 12,0, 12,2, 3,20 }},
        {17,{ 3,10, 0,7, 0,3, 3,0, 9,0, 12,3, 12,7, 9,10, 3,10, 0,13, 0,17, 3,20, 9,20, 12,17, 12,13, 9,10, 6,10 }},
        {13,{ 1,19, 4,20, 7,20, 10,18, 12,14, 12,3, 9,0, 3,0, 0,3, 0,8, 3,11, 8,11, 12,8 }},
        {2, { 2,10, 10,10 }}
    };
    const auto &p=glyphs[digit];
    for(int j=1;j<p.count;++j){
        int x0=p.xy[2*j-2],y0=p.xy[2*j-1];
        int dx=p.xy[2*j]-x0,dy=p.xy[2*j+1]-y0;
        int nx=dx<0?-dx:dx,ny=dy<0?-dy:dy,n=nx>ny?nx:ny;
        for(int i=0;i<=n && n;i++)
            disk(x+x0+(dx*i+(dx>=0?n:-n)/2)/n,y+y0+(dy*i+(dy>=0?n:-n)/2)/n,2,ink);
    }
}
} // namespace detail

inline void animate(int scene,float seconds,int timeOfDay) {
    unsigned ticks=unsigned(seconds*256);
    switch(scene){
        case 25: detail::garden(ticks,timeOfDay); break;
        case 26:
            detail::drift(ticks,rgb(122,246,255),201);
            detail::probe(ticks);break;
        case 27:
            water::shafts(ticks,1,rgb(200,255,251));
            water::ripples(ticks,1,0xffff);
            water::bubbles(seconds,1);
            detail::drift(ticks,0xbfff,132);
            break;
    }
}

inline void clockFace(float seconds,int timeOfDay) {
    // 最后绘制，开启鱼缸镜像时数字仍可正向阅读。
    const int minutes=timeOfDay<0?0:timeOfDay/60%1440;
    int digits[]={minutes/600,minutes/60%10,minutes/10%6,minutes%10};
    if(timeOfDay<0)for(int &d:digits)d=10;
    int xs[]={93,115,151,173};
    unsigned ticks=unsigned(seconds*256);
    bool night=minutes<360 || minutes>=1080;
    if(timeOfDay<0)night=false;
    const uint16_t deep=rgb(4,35,79);
    for(int i=0;i<4;i++)detail::number(digits[i],xs[i],18,deep);
    for(int i=0;i<4;i++)detail::number(digits[i],xs[i],16,0xffff);
    for(int d=21;d<=31;d+=10){
        detail::disk(139,d+2,2,deep);
        detail::disk(139,d,2,0xffff,198+detail::wave(ticks*4)/5);
    }
    if(night){
        for(int j=-12;j<=12;j++)for(int i=-12;i<=12;i++){
            if(i*i+j*j>139||(i-5)*(i-5)+(j+4)*(j+4)<109)continue;
            blend(65+i,26+j,rgb(255,239,184),255);
        }
        detail::sparkle(70,24,250,0xffb0);
        detail::sparkle(77,15,168+detail::wave(ticks)/3,0xffef);
    }else{
        for(int i=0;i<10;i++){
            unsigned p=ticks/13+i*1024/10;
            for(int d=11;d<=14;d++){
                int dx=detail::wave(p+256),dy=detail::wave(p);
                detail::disk(65+(dx*d+128)/256,26+(dy*d+128)/256,1,rgb(255,213,93));
            }
        }
        detail::disk(65,26,9,rgb(255,173,61));
        detail::disk(65,25,8,rgb(255,219,99));
        detail::disk(63,22,3,rgb(255,241,161),172);
    }
}
} // namespace habitat
