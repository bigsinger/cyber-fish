#pragma once
#include <stdint.h>
#include <stddef.h>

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
} // namespace fsr
