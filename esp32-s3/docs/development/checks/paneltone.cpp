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
    puts("PASS RGB565 x 81 brightness settings x 4 optical levels, in-place and DMA");
}
