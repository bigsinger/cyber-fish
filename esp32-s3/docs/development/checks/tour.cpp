// 在主机模拟 S3 的分钟计时。每种背景、画风都作为起点测试，覆盖 millis() 回绕。
#include "boxtour.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <algorithm>
using namespace boxtour;
static unsigned long combinations;
static void play(unsigned mode,unsigned scenes,unsigned styles,unsigned start,unsigned x,unsigned y){
    Round r={};
    r.begin(mode,start/styles,start%styles,styles);
    bool seen[Round::capacity]={};
    uint32_t now=UINT32_MAX-37999,sceneAt=now,styleAt=now;
    unsigned total=scenes*styles;
    for(unsigned i=0;i<total;i++){
        assert(r.step==i+1);
        assert(r.valid(mode,r.scene,r.style,scenes,styles));
        unsigned id=r.scene*styles+r.style;
        assert(id<total&&!seen[id]);seen[id]=true;++combinations;
        if(i==total/2){
            Round restored;memcpy(&restored,&r,sizeof(r));
            assert(restored.valid(mode,r.scene,r.style,scenes,styles));
            restored.step=0;assert(!restored.valid(mode,r.scene,r.style,scenes,styles));
            restored=r;restored.visited[8]|=0x80000000;
            assert(!restored.valid(mode,r.scene,r.style,scenes,styles));
        }
        uint32_t wait=y*60000u-(now-styleAt);
        if(scenes>1)wait=std::min(wait,x*60000u-(now-sceneAt));
        auto early=due(now+wait-1,sceneAt,styleAt,x,y,scenes==1);
        assert(!early.scene&&!early.style);
        now+=wait+(i%23);
        auto d=due(now,sceneAt,styleAt,x,y,scenes==1);
        assert(d.style||d.scene);
        if(scenes==1)assert(!d.scene&&d.style);
        if(scenes>1&&x==y)assert(d.scene&&d.style);
        assert(r.advance(scenes,styles,d.scene,d.style)==(i+1<total));
    }
    for(unsigned j=0;j<total;j++)assert(seen[j]);
}
int main(){
    LegacyRound legacy={};
    for(unsigned i=0;i<252;++i)legacy.visited[i/32]|=1u<<(i%32);
    legacy.scene=27;legacy.style=8;legacy.step=252;
    Round migrated={};migrated.restore(legacy);
    assert(migrated.valid(0,27,8,29,9));
    for(int i=253;i<=261;++i){
        assert(migrated.advance(29,9,true,true));
        assert(migrated.step==i&&migrated.scene==28);
    }
    assert(!migrated.advance(29,9,true,true));
    for(unsigned m=0;m<6;++m){
        unsigned scenes=!m?29:m==5?1:6,styles=m?3:9;
        for(unsigned i=0;i<scenes*styles;++i){
            play(m,scenes,styles,i,60,30);
            play(m,scenes,styles,i,1,1);
            play(m,scenes,styles,i,1,32767);
            play(m,scenes,styles,i,32767,1);
            play(m,scenes,styles,i,7,13);
        }
    }
    printf("PASS %lu combinations, 6 modes, single and simultaneous timers, rollover, recovery\n",combinations);
}
