#pragma once
#include <stdint.h>

namespace boxgame {
// 每组单独更新。星座编号在存档、原型、串口按键及网页中完全一致。
struct SkySet {
    uint32_t bits[3];
    static constexpr unsigned size=88;
    static SkySet all(){return {{0xffffffffu,0xffffffffu,0xffffffu}};}
    static SkySet upgrade(uint32_t low){return low==0xffffffu?all():SkySet{{low,0,0}};}
    bool has(unsigned i)const{return i<size && (bits[i>>5]&(1u<<(i&31)));}
    void set(unsigned i,bool on){
        const uint32_t bit=1u<<(i&31);
        if(on)bits[i>>5]|=bit;else bits[i>>5]&=~bit;
    }
    unsigned count()const{
        return __builtin_popcount(bits[0])+__builtin_popcount(bits[1])+__builtin_popcount(bits[2]);
    }
    unsigned nth(unsigned n)const{
        for(unsigned j=0;j<3;j++){
            unsigned v=bits[j],k=__builtin_popcount(v);
            if(n>=k){n-=k;continue;}
            while(n--)v&=v-1;
            return j*32+__builtin_ctz(v);
        }
        return size;
    }
    bool group(unsigned page,unsigned mask){
        if(page==6&&mask==1){*this=all();return true;}
#ifndef CYBERBOX_C3
        if(page==6&&mask==0){*this=SkySet{};return true;}
#endif
        unsigned len=page<2?12:16;
        if(page>=6||mask>=(1u<<len))return false;
        unsigned start=page<2?page*12:24+(page-2)*16;
        SkySet copy=*this;
        for(unsigned i=0;i<len;i++)copy.set(start+i,mask&(1u<<i));
#ifdef CYBERBOX_C3
        if(!copy.count())return false;
#endif
        *this=copy;return true;
    }
    unsigned step(unsigned id,bool forward)const{
        for(unsigned j=0;j<size;j++){
            id=(id+(forward?1:size-1))%size;
            if(has(id))break;
        }
        return id;
    }
    // 每轮洗牌不重复，轮与轮衔接时避开刚看过的一张。
    unsigned draw(const SkySet &selected,unsigned last,uint32_t random){
        for(int j=0;j<3;j++)bits[j]&=selected.bits[j];
        if(!count())*this=selected;
        SkySet choices=*this;
        if(choices.count()>1&&last<size)choices.set(last,false);
        const unsigned n=choices.count();
        if(!n)return last;
        const unsigned id=choices.nth(random%n);
        set(id,false);return id;
    }
};
}
