#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#ifdef FISH_8266
#include "pixels.h"
#endif

// Read(offset, data, count) 在越界或短读时返回 false。整包应在安装时校验完整性。
namespace fsr {
inline uint16_t u16(const uint8_t *p) {return p[0] | (uint16_t(p[1]) << 8);}
inline uint32_t u32(const uint8_t *p) {return u16(p) | (uint32_t(u16(p+2)) << 16);}

// 输出每像素三个字节，RGB565 小端序再跟透明度。返回像素数，0 表示读失败。
template<class Read>
uint16_t row(Read &read, uint16_t id, uint16_t variant, uint16_t y, uint8_t *out, size_t capacity) {
    uint8_t h[16];
    if(!out || !read(0,h,8) || u32(h)!=0x31525346UL || id>=u32(h+4) ||
       !read(8UL+16UL*id,h,16)) return 0;
    uint16_t width=u16(h), n=u16(h+4);
    if(!width || width>240 || capacity<3UL*width || y>=u16(h+2) ||
       !n || n>256 || variant>=u16(h+6) || variant>=10) return 0;
    uint32_t palette=u32(h+8), lines=u32(h+12);
    if(palette>UINT32_MAX-7680UL || lines>UINT32_MAX-4UL*(y+1UL) ||
       !read(lines+4UL*y,h,4)) return 0;
    palette+=3UL*variant*n;
    uint32_t p=u32(h);
    if(p>UINT32_MAX-2UL*width) return 0;
    uint16_t left=width;
    while(left) {
        uint8_t tag, index=0;
        if(!read(p++,&tag,1)) return 0;
        int run=1+(tag&127);
        if(run>left) return 0;
        left-=run;
        for(int j=0;j<run;++j) {
            if(!j || tag<128) {
                if(!read(p++,&index,1) || index>=n || !read(palette+3UL*index,h,3)) return 0;
            }
            *out++=h[0]; *out++=h[1]; *out++=h[2];
        }
    }
    return width;
}

// FSR 目录、调色板和第二个包都可能跨字。输出行在普通 RAM，仍使用 u16。
#ifdef FISH_8266
inline uint8_t source8(const uint8_t *p){return fishrom::read8(p);}
inline uint16_t source16(const uint8_t *p){return source8(p)|(uint16_t(source8(p+1))<<8);}
inline uint32_t source32(const uint8_t *p){return fishrom::read32(p);}
inline void copySource(uint8_t *dst,const uint8_t *p,size_t n){
    if(n==1){*dst=source8(p);return;}
    if(n==3){dst[0]=source8(p);dst[1]=source8(p+1);dst[2]=source8(p+2);return;}
    fishrom::copy(dst,p,n);
}
#else
inline uint8_t source8(const uint8_t *p){return *p;}
inline uint16_t source16(const uint8_t *p){return u16(p);}
inline uint32_t source32(const uint8_t *p){return u32(p);}
inline void copySource(uint8_t *dst,const uint8_t *p,size_t n){memcpy(dst,p,n);}
#endif

// 只缓存一个八行条带。数据指针在使用期间必须指向不可变的包。
// 交替绘制背景和宠物时可各用一个实例，避免重复解码同一背景条带。
class Stripe {
#if !defined(FISH_8266) || FISH_EXTRA
    uint8_t pixels[8*240];
    const uint8_t *cached=nullptr;
    size_t length=0;
    uint16_t item=0, block=0;

    bool expand(const uint8_t *p,const uint8_t *end,unsigned width,unsigned total) {
        unsigned i=0;
        while(p<end) {
            unsigned tag=source8(p++), n, distance;
            if(tag<32) {
                n=tag+1;
                if(n>total-i || size_t(end-p)<n)return false;
                copySource(pixels+i,p,n);
                p+=n;
                i+=n;
                continue;
            }
            if(tag<64) {
                distance=1;
                n=tag-30;
            } else if(tag<128) {
                distance=tag<80?width:tag<96?width-1:tag<112?width+1:2*width-1;
                n=(tag&15)+2;
            } else {
                if(p==end)return false;
                distance=((tag&7)<<8) + source8(p++) + 1;
                n=((tag>>3)&15)+3;
                if(n==18) {
                    if(p==end)return false;
                    n+=source8(p++);
                }
            }
            if(!distance || distance>i || n>total-i)return false;
            // 回溯区间允许重叠，因此按前向复制。
            while(n--) {
                pixels[i]=pixels[i-distance];
                ++i;
            }
        }
        return i==total;
    }

#endif
public:
    uint16_t row(const uint8_t *data, size_t bytes, uint16_t id, uint16_t variant,
                 uint16_t y, uint8_t *out, size_t capacity) {
        if(!data || !out || bytes<8)return 0;
        if(source32(data)==0x31525346UL) {
            auto read=[data,bytes](uint32_t pos,uint8_t *dest,size_t n) {
                if(pos>bytes || n>bytes-pos)return false;
                copySource(dest,data+pos,n);
                return true;
            };
            return fsr::row(read,id,variant,y,out,capacity);
        }
#if defined(FISH_8266) && !FISH_EXTRA
        // 基础版没有 FSR2，完全省去 1920 B 条带缓存。
        return 0;
#else
        if(source32(data)!=0x32525346UL || variant || id>=source32(data+4) ||
           bytes<24UL+16UL*id)return 0;
        const uint8_t *entry=data+8+16UL*id;
        unsigned w=source16(entry),h=source16(entry+2),n=source16(entry+4);
        if(!w || w>240 || !n || n>256 || h>240 || y>=h ||
           source16(entry+6)!=1 || capacity<w*3)return 0;
        uint32_t pal=source32(entry+8),table=source32(entry+12);
        if(pal>bytes || 3*n>bytes-pal)return 0;
        unsigned b=y/8;
        if(data!=cached || length!=bytes || item!=id || block!=b) {
            if(table>bytes || 4*b+8>bytes-table)return 0;
            const uint8_t *index=data+table+4*b;
            uint32_t start=source32(index),end=source32(index+4);
            if(start>=end || end>table)return 0;
            cached=nullptr;
            unsigned rows=h-8*b;
            if(!expand(data+start,data+end,w,w*(rows<8?rows:8)))return 0;
            cached=data;
            length=bytes;
            item=id;
            block=b;
        }
        const uint8_t *indices=pixels+(y%8)*w;
        for(unsigned x=0;x<w;++x) {
            unsigned index=indices[x];
            if(index>=n)return 0;
            const uint8_t *c=data+pal+3*index;
            copySource(out,c,3);out+=3;
        }
        return w;
#endif
    }
};
} // namespace fsr
