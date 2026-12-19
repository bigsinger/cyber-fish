#pragma once
#include <stdint.h>

namespace cyber {
namespace abyss {
constexpr uint16_t col(uint32_t n) {
    return rgb(n>>16,(n>>8)&255,n&255);
}
inline int wave(unsigned t) {
    int a=int(t&255)-128;
    int q=128-((a*a)>>7);
    return (t&256)?-q:q;
}
struct Tile {
    uint16_t *p;
    uint32_t state;
    int pick(int n) {
        state=state*1664525u+1013904223u;
        return (state>>16)%n;
    }
    // One logical cell covers a 2x2 square. Windows use the finer grid.
    void dot(int x,int y,uint16_t c) {
        if ((unsigned)x>=120 || (unsigned)y>=120) return;
        uint16_t *d=p+(y*240+x)*2;
        d[0]=d[1]=d[240]=d[241]=c;
    }
    void line(int x,int y,int width,uint16_t c) {
        for(int i=0;i<width;++i) dot(x+i,y,c);
    }
    void sky() {
        for(int y=0;y<100;++y) for(int x=0;x<120;++x) {
            int d=x-60;
            int halo=40-d*d/112;
            int haze=y>55 ? (y-55)*(y-55)/40 : 0;
            int surf=y<38 ? (38-y)*(38-y)/22 : 0;
            // A few shafts of light fall from gaps in the ripples.
            int shaft=0;
            if(y<49) {
                int k=x*4-y*3;
                if((k>26 && k<67) || (k>78 && k<93) ||
                   (x*4+y*2>360 && x*4+y*2<389)) shaft=(49-y)/3;
            }
            int noise=(x&1)==(y&1) ? 2 : -2;
            dot(x,y,rgb(9+halo/5+haze/2+noise,6+halo/4+surf+shaft+haze/6+noise,
                    31+halo+surf+shaft*2+haze+noise));
        }
        for(int i=0;i<100;++i) {
            int x=pick(120),y=pick(6);
            int a=pick(50);
            line(x,y,2+pick(11),rgb(8,95-y*7+a,132+a));
        }
        for(int i=0;i<24;++i) {
            int x=pick(120),y=pick(3);
            line(x,y,2+pick(9),i%3?col(0x24bada):col(0x7a88fa));
        }
    }
    void tower(int x,int y,int w,int tone) {
        const uint16_t neon[]={col(0x176d9f),col(0x6847bb),col(0xa533a4)};
        int roof=pick(5);
        for(int j=y;j<100;++j) {
            int edge=(j-y<roof)?1:0;
            line(x+edge,j,w-2*edge,col(0x0b1135));
            line(x+edge,j,2,col(0x201c53));
            dot(x+w-1-edge,j,col(0x191049));
            if(j==y || j==y+roof+1) line(x+edge,j,w-2*edge,neon[tone]);
            if(j>y+roof+2 && j%3==0) {
                for(int k=x+2;k<x+w-1;k+=2) {
                    int i=j*480+k*2;
                    if(k>=0 && k<120 && pick(3)) {
                        p[i]=p[i+1]=pick(4)?neon[tone]:col(0x244676);
                    }
                }
            }
        }
        for(int j=1;j<=roof+1;++j) dot(x+2,y-j,col(0x262362));
        if(roof>1) dot(x+2,y-roof-2,neon[tone]);
    }
    void skyline() {
        for(int x=0;x<120;x+=3) {
            int h=pick(10)+(x-60)*(x-60)/210;
            int w=3+pick(4);
            for(int j=94-h;j<99;++j) {
                line(x,j,w,col(0x251755));
                if(pick(4)==0) dot(x+1,j,col(0x443389));
            }
        }
        tower(1,59,10,1); tower(12,70,6,0); tower(17,80,8,2);
        tower(25,86,6,1); tower(31,91,8,0); tower(40,94,4,1);
        tower(73,91,5,1); tower(79,86,8,0); tower(88,77,6,1);
        tower(96,67,9,2); tower(106,73,7,0); tower(113,54,9,1);
        for(int y=96;y<120;++y) {
            int h=y-96;
            line(0,y,120,rgb(20-h/2,7,45-h));
            if(h==0 || h==2 || h==5 || h==10 || h==17)
                line(0,y,120,rgb(88-h,27+h,121+h*3));
            for(int i=-7;i<=7;++i) {
                for(int k=0;k<2;++k) {
                    int x=120+i*(2*h+8+k)*3/4;
                    int stop=120+i*(2*h+9+k)*3/4;
                    int sign=i<0?-1:1;
                    do {
                        if((unsigned)x<240)
                            p[(2*y+k)*240+x]=col(0x4956ae);
                        x+=sign;
                    } while((stop-x)*sign>0);
                }
            }
        }
    }
    void crag(int x,int y,int w) {
        for(int j=y;j<120;++j) {
            int d=j-y;
            int bevel=d<5?5-d:0;
            line(x-w+bevel,j,w*2-bevel*2,col(0x080a24));
            if(d<4) line(x-w+bevel,j,w*2-bevel*2,d?col(0x242053):col(0x424583));
            if(d>1 && d<10) line(x-w+bevel,j,w/2-d/2,col(0x17133b));
            if(d==1) line(x-w+bevel+2,j,w/2,col(0x384a9a));
            if(pick(3)==0) line(x-w+pick(w),j,2,col(0x242659));
        }
    }
    void frond(int x,int y,int dx,int h,int kind) {
        const uint16_t stem[]={col(0x53328f),col(0x015886),col(0x842479)};
        const uint16_t rim[]={col(0x9762f0),col(0x18bccc),col(0xec459c)};
        const uint16_t bud[]={col(0xd59eff),col(0x63f8ec),col(0xff9ab0)};
        for(int i=0;i<h;++i) {
            int a=x+dx*i/h + wave(i*408/h)*(dx>0?2:-2)/128;
            int j=y-i;
            dot(a-1,j,stem[kind]);
            dot(a,j,i<h/5?stem[kind]:rim[kind]);
            if(i>3 && i<h-3 && i%3==0) {
                int dir=i%6?-1:1;
                int len=2+(h-i)/7;
                for(int k=1;k<=len;++k) {
                    dot(a+dir*k,j-k+1,stem[kind]);
                    dot(a+dir*k,j-k,rim[kind]);
                }
                dot(a+dir*len,j-len,bud[kind]);
            }
            if(i==h-1) dot(a,j,bud[kind]);
        }
    }
    void islands() {
        crag(8,95,14); crag(108,93,15);
        frond(11,100,-8,32,0); frond(12,101,6,21,2);
        frond(107,100,-6,24,0); frond(107,102,9,34,1);
        crag(23,103,11); crag(99,102,11);
        frond(21,109,7,15,1); frond(100,110,-11,19,2);
        crag(7,106,16); crag(113,105,14);
        frond(7,116,5,19,1); frond(108,116,-3,15,2);
        frond(38,117,-5,11,0); frond(83,116,2,9,1);
        crag(28,113,16); crag(93,113,12);
        crag(1,115,18); crag(115,114,16);
    }
};
}  // namespace abyss

inline void backdrop(uint16_t *pixels) {
    abyss::Tile tile={pixels,314159u};
    tile.sky();
    tile.skyline();
    tile.islands();
}

inline void light(float t) {
    const unsigned q=(unsigned)(t*128.f);
    for(int i=0;i<29;++i) {
        unsigned p=q+i*173;
        int x=(i*89%246)-5+abyss::wave(p/2)/18;
        int y=(i*7%11)+abyss::wave(p)/100;
        int a=71+abyss::wave(p*2)/2;
        for(int k=0;k<3+i%12;++k)
            blend(x+k,y,abyss::col(0x90ffff),a);
    }
    for(int i=0;i<41;++i) {
        unsigned p=i*419u+q*(1+i%3)/4;
        int x=(i*97)%240+abyss::wave(p)/20;
        int y=205-int((i*73u+q*(2+i%4)/64)%206);
        int a=65+abyss::wave(p+280)/3;
        uint16_t c=i%3?abyss::col(0x54dcff):abyss::col(0xca75ff);
        blend(x,y,c,a);
        if(i%5==0) {
            blend(x+1,y,c,a/2);
            blend(x,y+1,c,a/2);
        }
    }
}
}  // namespace cyber
