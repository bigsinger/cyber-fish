// 使用与 S3 相同的位图，重点检查分组跨越两个 32 位字和旧存档迁移。
#include <cassert>
#include <cstdio>
#ifdef _MSC_VER
#include <intrin.h>
static int __builtin_popcount(unsigned v){return __popcnt(v);}
static int __builtin_ctz(unsigned v){unsigned long index=0;_BitScanForward(&index,v);return (int)index;}
#endif
#include "skypick.h"
using boxgame::SkySet;
int main(){
    auto all=SkySet::upgrade(0xffffff);
    assert(all.count()==88);
    auto custom=SkySet::upgrade(0x800001);
    assert(custom.count()==2&&custom.has(23)&&custom.has(0));
    assert(custom.step(23,true)==0&&custom.step(0,false)==23);
    SkySet a=all;
    for(unsigned i=0;i<5;i++)assert(a.group(i,0));
    assert(a.count()==16&&a.group(5,0)&&!a.count());
    assert(a.group(6,1)&&a.count()==88&&a.group(6,0)&&!a.count());
    assert(!a.group(6,2)&&!a.group(5,65536)&&!a.group(0,4096)&&!a.group(7,1));
    assert(a.group(5,32768)&&a.has(87)&&a.step(87,true)==87&&a.nth(0)==87);
    assert(a.group(2,0x0180)&&a.has(31)&&a.has(32));
    assert(a.group(4,0x0180)&&a.has(63)&&a.has(64));
    assert(a.group(6,1)&&a.count()==88);
    for(unsigned k=1;k<=88;k++){
        SkySet list={},pool={};
        for(unsigned i=0;i<k;i++)list.set(i,true);
        unsigned last=0;
        for(unsigned round=0;round<400;round++){
            SkySet seen={};
            for(unsigned j=0;j<k;j++){
                auto id=pool.draw(list,last,round*34597u+j*135214u);
                assert(list.has(id)&&!seen.has(id)&&(id!=last||k==1));
                last=id;seen.set(id,true);
            }
            assert(seen.count()==k);
        }
    }
    puts("PASS 88 sky cards, groups, migration, 35200 shuffle cycles");
}
