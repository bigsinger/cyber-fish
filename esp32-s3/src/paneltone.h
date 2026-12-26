#pragma once
#include <stdint.h>

namespace panel {
// 只在传屏和生成实屏预览时做一次亮度转换，不把整帧从 PSRAM 读回再改写。
// 每个任务使用自己的小查表。DMA 表直接存屏幕字节序，预览保留 RGB565LE。
struct Tone {
    uint16_t red[32],green[64],blue[32];
    static uint16_t order(uint16_t c,bool swap){return swap?uint16_t((c>>8)|(c<<8)):c;}
    // 仅实屏启用分光镜补偿。在建表时抬高中间调，纯黑不发灰，接近白色的层次不截成纯白。
    static unsigned compensate(unsigned x,unsigned peak,uint8_t level){
        if(!level || !x || x==peak)return x;
        const unsigned k=level==1?4:level==2?9:16;
        const unsigned den=8*peak+k*x;
        const unsigned y=((8+k)*x*peak+den/2)/den;
        return y<peak?y:peak-1;
    }
    void prepare(int percent,bool swap,uint8_t level=0){
        const unsigned gain=percent*256/100;
        for(unsigned i=0;i<64;++i){
            unsigned v=(i*gain+128)>>8;
            green[i]=order(compensate(v,63,level)<<5,swap);
            if(i<32){
                unsigned rb=compensate(v,31,level);
                red[i]=order(rb<<11,swap);blue[i]=order(rb,swap);
            }
        }
    }
    void copy(uint16_t *out,const uint16_t *pixels,int n)const{
        for(int i=0;i<n;++i){
            unsigned p=pixels[i];
            out[i]=red[p>>11]|green[(p>>5)&63]|blue[p&31];
        }
    }
};
} // namespace panel
