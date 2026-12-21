// 个人版图鉴使用相同的绘制接口。每个品种独占一格 64 × 64 的透明区域。
#include <stdint.h>
#include <math.h>
#include <stdio.h>
#include <algorithm>
#include <string.h>

struct Pixel { uint8_t r,g,b,a; };
struct Accum { int r,g,b,a; };
static Accum canvas[240][240];

inline uint16_t mix565(uint16_t a,uint16_t b,int w){
    uint32_t ia=256-w;
    return (((ia*(a&0xf800)+w*(b&0xf800)+0x40000)>>8)&0xf800) |
           (((ia*(a&0x07e0)+w*(b&0x07e0)+0x1000)>>8)&0x07e0) |
           ((ia*(a&31)+w*(b&31)+128)>>8);
}

// 先按透明度加权，缩小图像后再换回普通的 RGBA，避免轮廓发黑。
inline void blend(int x,int y,uint16_t c,int alpha){
    if((unsigned)x>=240 || (unsigned)y>=240 || alpha<=0)return;
    auto &p=canvas[y][x];
    p.r=((c>>11)*255+15)/31*alpha+(p.r*(255-alpha)+127)/255;
    p.g=((c>>5&63)*255+31)/63*alpha+(p.g*(255-alpha)+127)/255;
    p.b=((c&31)*255+15)/31*alpha+(p.b*(255-alpha)+127)/255;
    p.a=alpha+(p.a*(255-alpha)+127)/255;
}

#define PET_ICON_SHEET
constexpr int spriteSide(){return 240;}
#include "petart.h"

static bool cell(Pixel (&row)[64][896],int style,int k){
    static const int color[14]={0,1,2,4,6,5,0,3,2,4,6,1,3,8};
    const int factor=style==0?2:1;
    const int target=style==0?53:57;
    int len=factor*target, x0,x1,y0,y1;
    // 测量图案边界，使长尾、触角和发光边缘都能放进同样大小的格子。
    for(int n=0;n<4;n++){
        memset(canvas,0,sizeof(canvas));
        paintPet(k,style==0?0:color[k],style,120.f,120.f,float(len),1.f,0,0,255);
        x0=240;x1=-1;y0=240;y1=-1;
        for(int i=0;i<240;i++)for(int j=0;j<240;j++)if(canvas[j][i].a){
            x0=std::min(i,x0);x1=std::max(i,x1);
            y0=std::min(j,y0);y1=std::max(j,y1);
        }
        int span=std::max(x1-x0+1,y1-y0+1);
        if(span<=0)return false;
        if(span<=factor*(style==0?55:60) && span>=factor*(style==0?50:54))break;
        len=len*factor*target/span;
    }
    if(x1-x0+1>factor*62 || y1-y0+1>factor*62)return false;
    const int left=(x0+x1+1)/2-32*factor,top=(y0+y1+1)/2-32*factor;
    if(left<0 || top<0 || left+64*factor>240 || top+64*factor>240)return false;
    for(int y=0;y<64;y++)for(int x=0;x<64;x++){
        Accum sum={};
        for(int i=0;i<factor;i++)for(int j=0;j<factor;j++){
            const auto &s=canvas[top+y*factor+j][left+x*factor+i];
            sum.r+=s.r;sum.g+=s.g;sum.b+=s.b;sum.a+=s.a;
        }
        auto &p=row[y][64*k+x];
        if(sum.a>0){
            p.r=uint8_t(std::min(255,(sum.r+sum.a/2)/sum.a));
            p.g=uint8_t(std::min(255,(sum.g+sum.a/2)/sum.a));
            p.b=uint8_t(std::min(255,(sum.b+sum.a/2)/sum.a));
            p.a=uint8_t((sum.a+factor*factor/2)/(factor*factor));
        }
    }
    return true;
}

int main(){
    static Pixel data[4][64][896];
    for(int style=0;style<4;style++)for(int k=0;k<14;k++){
        if(!cell(data[style],style,k)){
            fprintf(stderr,"无法绘制图标，画风 %d，品种 %d。\n",style,k);
            return 1;
        }
    }
    FILE *fp=fopen("sheet.rgba","wb");
    if(!fp)return 2;
    bool ok=fwrite(data,sizeof(data),1,fp)==1;
    return fclose(fp)==0 && ok?0:3;
}
