#pragma once
#include <stdint.h>

// 元素编号是包内的稳定 ID，不是当前可见列表的下标。0 表示保留素材原色。
// 每 8 个元素使用三个色号位平面，覆盖 88 星座。装载时只复制当前玩法的表。
namespace elementink {
constexpr unsigned limit=88;
struct Table {
    uint8_t bits[3][11];
    unsigned get(unsigned id)const{
        if(id>=limit)return 0;
        unsigned b=id>>3,n=id&7;
        return ((bits[0][b]>>n)&1u)|(((bits[1][b]>>n)&1u)<<1)|(((bits[2][b]>>n)&1u)<<2);
    }
    void set(unsigned id,unsigned value){
        if(id>=limit)return;
        const unsigned b=id>>3,bit=1u<<(id&7);
        for(int k=0;k<3;++k)bits[k][b]=(bits[k][b]&~bit)|((value&(1u<<k))?bit:0);
    }
    bool empty()const{
        for(const auto &plane:bits)for(auto b:plane)if(b)return false;
        return true;
    }
};
static_assert(sizeof(Table)==33,"ink table");
static Table active;
static inline unsigned get(unsigned id){return active.get(id);}
// 同一色表用于实屏与 WASM。保留四分之三原始 RGB565 明暗细节，不动轮廓黑。
static inline uint16_t tint(uint16_t c,unsigned variant){
    if(!(variant&7u)||!c)return c;
    constexpr uint16_t hues[]={0,0xff25,0x5e9f,0xff12,0x4ff4,0xcc3f,0xfa4a,0xa785};
    unsigned hue=hues[variant&7u];
    return uint16_t(((((c&0xf81fu)*3+(hue&0xf81fu)+0x1002u)>>2)&0xf81fu)|
                    ((((c&0x07e0u)*3+(hue&0x07e0u)+0x40u)>>2)&0x07e0u));
}
}
