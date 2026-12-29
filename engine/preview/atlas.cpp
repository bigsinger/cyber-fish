// 只输出 6 种新生物及新增画风的网页图鉴，不读取个人素材。
// 桌面端编译后执行 atlas.exe atlas.raw，输出 1280 × 576 的 RGB565LE。
#include <cstdio>
#include <algorithm>
#include "../src/pixels.h"
#include "../src/ascii.h"
#include "../src/meadowpets.h"
#include "../src/life.h"

int main(int argc,char **argv){
    static uint16_t tile[W*H], sheet[9*64][20*64];
    if(argc!=2)return 1;
    canvas=tile;
    for(int style=0;style<9;++style)for(int k=0;k<20;++k){
        if(k<14&&style<4)continue;
        std::fill_n(tile,W*H,0);
        if(style==4)ascii::fish(k,k%10,120,120,36,1,0,.5f,255,-1,40,false);
        else if(style>=6)life::paint(k,0,style,120,120,56,1,0,.53f,255,-1);
        else paintMeadowPet(k,0,style,120,120,56,1,0,.53f,255,-1);
        int x0=W,x1=0,y0=H,y1=0;
        for(int y=0;y<H;++y)for(int x=0;x<W;++x)if(tile[y*W+x]){
            x0=std::min(x0,x);x1=std::max(x1,x);y0=std::min(y0,y);y1=std::max(y1,y);
        }
        if(x0>x1||y0>y1)return 2;
        const float factor=(style==4?48.f:54.f)/std::max(x1-x0+1,y1-y0+1);
        for(int y=0;y<64;y++)for(int x=0;x<64;x++){
            int u=int((x0+x1+1)*.5f+(x-31.5f)/factor);
            int v=int((y0+y1+1)*.5f+(y-31.5f)/factor);
            if(u>=0&&u<W&&v>=0&&v<H)sheet[style*64+y][k*64+x]=tile[v*W+u];
        }
    }
    FILE *f=fopen(argv[1],"wb");
    if(!f)return 3;
    int ok=fwrite(sheet,sizeof(sheet),1,f);
    return fclose(f)||ok!=1?4:0;
}
