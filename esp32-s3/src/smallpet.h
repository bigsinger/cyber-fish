#pragma once
#include <stdint.h>

// 灯鱼、虾、蟹等缩到几十个像素时，普通双线性取样会跳过部分触须或细腿。
// 在四个象限各取样一次。每次的四色权重之和为 8，合起来仍是 32，
// 可沿用 RGB565 的三路定点乘加。不建缩略图缓存，也不先混入底色。
namespace smallpet {
struct Footprint {
    int rx=0,ry=0;
    void reduce(float sx,float sy){
        // 不到四分之一像素的偏移兼顾细纹和清晰度。限制在一个纹素以内，
        // 使放大的透明区索引在鱼转身、横向压缩到最窄时也有效。
        rx=int(48.f/sx);ry=int(48.f/sy);
        if(rx>256)rx=256;
        if(ry>256)ry=256;
    }
    // 有独立透明度表的六种生物使用紧凑行。其余图集带一整圈透明边。
    template<int stride,int rows,bool padded>
    static inline unsigned quarter(const uint8_t *map,const uint32_t *colors,
                                  const uint8_t *opacity,int u,int v,unsigned &sum){
        const int x=u>>8,y=v>>8;
        if(unsigned(x+int(padded))>=127u+2*padded ||
           unsigned(y+int(padded))>=rows-1u+2*padded)return 0;
        const auto *p=map+y*stride+x;
        const unsigned a=p[0],b=p[1],c=p[stride],d=p[stride+1];
        if(!(a|b|c|d))return 0;
        const unsigned fx=(u>>5)&7,fy=(v>>5)&7;
        const unsigned wd=(fx*fy+4)>>3,wb=fx-wd,wc=fy-wd,wa=8-fy-wb;
        const unsigned ca=padded?(a?wa:0):(wa*opacity[a]+128)>>8;
        const unsigned cb=padded?(b?wb:0):(wb*opacity[b]+128)>>8;
        const unsigned cc=padded?(c?wc:0):(wc*opacity[c]+128)>>8;
        const unsigned cd=padded?(d?wd:0):(wd*opacity[d]+128)>>8;
        sum+=colors[a]*ca+colors[b]*cb+colors[c]*cc+colors[d]*cd;
        return ca+cb+cc+cd;
    }
    template<int stride,int rows,bool padded>
    inline bool filter(const uint8_t *map,const uint32_t *colors,const uint8_t *opacity,
                       int u,int v,unsigned &sum,unsigned &cover)const{
        // u、v 以纹素左上角为原点，减半格，再按八分之一格就近舍入。
        u-=112;v-=112;
        sum=0;
        cover=quarter<stride,rows,padded>(map,colors,opacity,u-rx,v-ry,sum);
        cover+=quarter<stride,rows,padded>(map,colors,opacity,u+rx,v-ry,sum);
        cover+=quarter<stride,rows,padded>(map,colors,opacity,u-rx,v+ry,sum);
        cover+=quarter<stride,rows,padded>(map,colors,opacity,u+rx,v+ry,sum);
        return cover>0;
    }
};
} // namespace smallpet
