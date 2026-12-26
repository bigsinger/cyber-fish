#include "paneltone.h"
#include <assert.h>
#include <stdio.h>
int main(){
    uint16_t src[65536],out[65536];
    for(unsigned i=0;i<65536;i++)src[i]=i;
    panel::Tone t;
    for(int percent=20;percent<=100;percent++){
        unsigned gain=percent*256/100;
        for(int swap=0;swap<2;swap++){
            t.prepare(percent,swap!=0);
            t.copy(out,src,65536);
            for(unsigned p=0;p<65536;p++){
                auto dim=[&](unsigned x){return (x*gain+128)>>8;};
                unsigned expected=(dim(p>>11)<<11)|(dim((p>>5)&63)<<5)|dim(p&31);
                if(swap)expected=(expected>>8)|((expected&255)<<8);
                assert(out[p]==expected);
            }
        }
    }
    // 补偿仅作用在已调光的像素上。普通 SPI 原地转换，DMA 直接输出大端字节。
    for(unsigned level=1;level<=3;level++){
        for(unsigned peak=31;peak<=63;peak=peak*2+1){
            for(unsigned x=0;x<=peak;x++){
                unsigned v=panel::Tone::compensate(x,peak,level);
                assert(v>=x && v<=peak);
                assert((v==0)==(x==0) && (v==peak)==(x==peak));
                assert(v>=panel::Tone::compensate(x,peak,level-1));
                if(x)assert(v>=panel::Tone::compensate(x-1,peak,level));
            }
        }
        for(int percent=20;percent<=100;percent++){
            t.prepare(percent,false);
            t.copy(out,src,65536);
            t.prepare(100,false,level);
            t.copy(out,out,65536);
            t.prepare(percent,true,level);
            for(unsigned p=0;p<65536;p++){
                uint16_t q;
                t.copy(&q,src+p,1);
                assert(q==panel::Tone::order(out[p],true));
            }
        }
    }
    // 一帧每个像素都不同。测试 30 个 DMA 块和普通 SPI 的原地路径。
    static uint16_t temp[240*240];
    for(unsigned level=0;level<=3;level++)for(int pct=20;pct<=100;pct+=5){
        t.prepare(pct,false,level);
        t.copy(out,src,240*240);
        for(int i=0;i<240*240;i++)temp[i]=src[i];
        t.reflected<240>(temp,temp,240);
        for(int y=0;y<240;y++)for(int x=0;x<240;x++)
            assert(temp[y*240+x]==out[y*240+239-x]);
        t.prepare(pct,true,level);
        for(int i=0;i<240*240;i+=8*240)t.reflected<240>(temp+i,src+i,8);
        for(int y=0;y<240;y++)for(int x=0;x<240;x++){
            int i=y*240+x;
            assert(src[i]==i);
            assert(temp[i]==panel::Tone::order(out[y*240+239-x],true));
        }
    }
    puts("PASS horizontal reflection: 240 rows, in-place and 8-row DMA");
    puts("PASS RGB565 x 81 brightness settings x 4 optical levels, in-place and DMA");
}
