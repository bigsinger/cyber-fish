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
#ifdef FISH_C3
    if(k){
        int twilight=k<128?k:256-k;
        // 在同一次遍历中压暗红绿色，叠加冷蓝或晨昏的暖色调。
        const int gain=256-k*5/8;
        for(int y=frameTop;y<frameTop+frameRows;++y){
            int glow=twilight*(240-y)/240;
            int r=glow*14,g=glow*16,b=k*(8-y/48);
            uint16_t *row=canvas+(y-frameTop)*W;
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
#else
    // 全天保持与缩略图相同的青绿色。日落只微调水面反射和浮游微粒，不再覆盖蓝色滤镜。
    water::shafts(ticks,0,mix565(rgb(225,253,188),rgb(196,249,217),k));
    water::ripples(ticks,0,rgb(189,244,208));
    drift(ticks,mix565(rgb(244,255,195),rgb(191,250,214),k),115);
    // 沉木、蕨叶和水草尖端的小气泡先膨大，随后脱离叶片，上升时缓慢横摆。
    static constexpr uint8_t roots[][2]={{22,151},{46,185},{71,174},{87,196},{196,140},{221,165},{202,97}};
    for(unsigned i=0;i<7;i++){
        unsigned t=(ticks+i*497u)&2047u;
        int rise=t>480?int(t)-480:0;
        int x=roots[i][0]*16+wave(t/2+i*337)*rise/2600;
        int y=roots[i][1]*16-((rise*rise)>>10);
        int intensity=t>1740?(2048-t)*2/3:190;
        water::bead(x,y,t<480?8+t/24:28,intensity,0xdbff);
    }
#endif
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
        // 光锥超过屏幕边缘时按行裁剪，避免每个像素反复判断坐标。
        int py=y+i+4;
        if(!inBand(py))continue;
        int left=cx-r+1,right=cx+r;
        if(left<0)left=0;
        if(right>W)right=W;
        auto *row=canvas+(py-frameTop)*W;
        for(int px=left;px<right;++px){
            int side=px<cx?cx-px:px-cx;
            int a=((r-side)*fall)>>8;
            if(a)row[px]=mix565(row[px],lampInk,a);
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

#ifndef FISH_C3
// 光通过水体后只留下少量蓝绿亮度。预先量化光强，逐像素叠加时避开通道溢出。
// 普通海水颜色都在安全范围，换景时只为仍然太亮的像素保留原色。
#ifdef CONFIG_IDF_TARGET_ESP32S3
__attribute__((always_inline))
#endif
inline void shine(uint16_t &pixel,int light){
    struct Tint {
        uint16_t ink;
        constexpr Tint(unsigned k):ink((((k*12+128)>>8)<<11)|(((k*39+128)>>8)<<5)|((k*17+128)>>8)){}
    };
    // 法线亮度上限为 (640+75)*48/512 = 67，投射光不会超过 40。
    static constexpr Tint gain[]={
         0, 1, 2, 3, 4, 5, 6, 7, 8, 9,10,11,12,13,14,15,
        16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,
        32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,
        48,49,50,51,52,53,54,55,56,57,58,59,60,61,62,63,
        64,65,66,67
    };
    unsigned v=pixel,d=gain[light].ink,sum=v+d;
    if(!((sum^v^d)&0x10820u))pixel=sum;
}
// 仰视时，越远的浪面在纵向压缩得越明显。两列斜交的波向不同方向传播，
// 长涌慢慢抬高水面。用法线起伏调节折射亮度，不改变底图原有的细小纹理。
inline void openSea(unsigned ticks) {
    // 鱼缸时钟每 7200 秒回卷，所有波相在这段时间内都走完整周期。
    const int swell=wave(ticks/2)/4+wave(ticks/3+86)/6;
    constexpr int horizon=48;
    for(int y=frameTop;y<frameTop+frameRows && y<horizon;++y){
        auto *row=canvas+(y-frameTop)*W;
        int z=y*(130+y)/2+swell;
        unsigned a=z-ticks*5/8,b=z+z/4+ticks*11/25,c=ticks/3+y*13;
        // 沿横向每 8 像素计算一次波峰，在相邻采样间插值，避免移动时跳格。
        auto normal=[=](int x){
            int slope=wave(a+11*x+(wave(c+7*x)>>2))+wave(b-17*x)+(wave(23*x-c)>>1);
            return (slope+75)*(horizon-y);
        };
        int left=normal(0);
        for(int x=0;x<W;x+=8){
            int right=normal(x+8);
            if(left>0||right>0){
                int value=left,delta=(right-left)>>3;
                for(int j=0;j<8;++j,value+=delta){
                    int light=value>>9;
                    if(light>2)shine(row[x+j],light);
                }
            }
            left=right;
        }
    }
    // 波面折射的几束光在水中扩散，亮度及投射角缓慢错开，越往深处越淡。
    static constexpr uint8_t glows[][4]={{91,8,119,18},{117,14,168,29},{166,6,106,16},{188,11,150,23}};
    for(int i=0;i<4;++i){
        const auto &g=glows[i];
        unsigned p=ticks/3+i*227;
        int center=g[0]*256+wave(p)*8+wave(ticks/5)*7;
        int slope=g[0]-230+wave(ticks/4+i*57)/12;
        int power=g[3]*16+wave(p+ticks*7/50)*3/5;
        int end=frameTop+frameRows<g[2]?frameTop+frameRows:g[2];
        for(int y=frameTop;y<end;++y){
            int strength=power*(g[2]-y)/g[2];
            if(y<32)strength=strength*y/32;
            if(strength<48)continue;
            int mid=center+slope*y,r=g[1]+y/14,ox=mid>>8;
            int gain=strength*4096/(r*r),frac=(mid&255)>>4;
            int lo=ox>=r?1-r:-ox,hi=ox+r<W?r:W-ox-1;
            auto *row=canvas+(y-frameTop)*W;
            for(int x=lo;x<=hi;++x){
                int d=x*16-frac;
                int jitter=(((x+ox)^(3*y))&3)*12-10;
                int light=(strength-((gain*d*d)>>20)+jitter)>>4;
                if(light>2)shine(row[ox+x],light);
            }
        }
    }
}
#endif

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
#ifndef FISH_C3
        case 28: detail::openSea(ticks); break;
#endif
    }
}

} // namespace habitat
