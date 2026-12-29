// 模拟双缓冲及三缓冲，验证送屏按块归还时，画面及下一张底图都不串行。
#include <cassert>
#include <cstdio>
#include <cstring>
#include "frameprep.h"
constexpr int side=240,pixels=side*side;
static uint16_t current[3][pixels],back[3][pixels],origin[pixels],sent[pixels];
int main(){
    frameprep::Plate state[3]={};
    for(int i=0;i<3;++i)state[i].copy=back[i];
    for(int t=0;t<1400;++t){
        int slot=t%(t<700?2:3);
        auto &cache=state[slot];
        auto *dst=current[slot];
        int scene=(t/17)%6;
        cache.begin();
        for(int i=0;i<pixels;i++)origin[i]=scene?uint16_t(i*31+scene):0;
        if(t%29!=0){
            bool ready=scene?cache.water(scene,origin,sizeof origin):cache.black();
            if(!ready)memcpy(dst,origin,sizeof origin);
            assert(!memcmp(dst,origin,sizeof origin));
        }
        for(int i=0;i<pixels;i++)dst[i]=uint16_t(t*137+i);
        memset(origin,0,sizeof origin); // 模拟切换底图时发生的解码槽复用
        bool ok=t%31!=0;
        for(int y=0;y<side;){
            int rows=y==0?4:side-y>20?20:side-y;
            memcpy(sent+y*side,dst+y*side,rows*side*2);
            cache.restore(dst+y*side,y*side,rows*side);
            y+=rows;
            if(!ok)break;
        }
        cache.finish(ok);
        if(ok)for(int i=0;i<pixels;i++)assert(sent[i]==uint16_t(t*137+i));
        else assert(!cache.clean);
    }
    frameprep::Plate fallback={};
    assert(!fallback.water(3,origin,sizeof origin)&&!fallback.requested);
    puts("PASS 1400 alternating frames, transfer failures, blackouts and plate changes");
}
