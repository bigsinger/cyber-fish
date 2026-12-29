// 使用确定性的宽带信号测试时差锁定。测试不需要录音、模型、网络或开发板。
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "../src/voiceecho.h"

namespace ec=voiceEcho;
static uint32_t seed=47;
static int noise(){seed=1664525u*seed+1013904223u;return int(seed>>19)-4096;}
static int16_t ring[ec::capacity];
static int16_t signal[ec::frame*80];

static void exercise(int lag,int gain){
    ec::Delay delay;
    int16_t input[ec::frame];
    int v=0;
    for(auto &x:signal){v=(v*3+noise())/4;x=int16_t(v);}
    for(unsigned i=0;i<60;++i){
        const unsigned end=i*ec::frame;
        for(unsigned j=end;j<end+ec::frame;++j)ring[j%ec::capacity]=signal[j];
        for(int k=0;k<int(ec::frame);++k){
            const int t=int(end)-int(ec::frame)+k-lag;
            input[k]=int16_t(t<0?0:gain*signal[t]+noise()/15);
        }
        delay.capture(input);
        if(i>=8&&i%8==0)delay.estimate(ring,end,end+ec::frame);
    }
    assert(delay.locked&&delay.locks==1);
    assert(abs(delay.offset-(96-lag))<=4);
    const auto locked=delay.offset;
    for(int i=0;i<80;++i){
        for(auto &x:input)x=int16_t(noise());
        delay.capture(input);
        delay.estimate(ring,56*ec::frame,57*ec::frame);
    }
    assert(delay.offset==locked&&delay.locks==1);
    delay.lost();
    assert(!delay.locked&&!delay.offset);
}
int main(){
    exercise(188,3);
    exercise(304,-2);
    exercise(513,1);
    ec::Delay f;
    assert(!f.estimate(ring,0,0));
    assert(!f.estimate(ring,1792,2048));
    for(unsigned i=0;i<ec::capacity;i++)ring[i]=i%32<16?1300:-1300;
    for(int n=0;n<8;n++){
        f.capture(ring);f.capture(ring);
        assert(!f.estimate(ring,1792,2048));
    }
    assert(!f.locked);
    ec::Phrase p;
    assert(!p.feed("正在回答"));
    assert(p.feed("你好，小智！"));
    assert(!p.feed("你好，小朋友"));
    assert(!p.feed("你 好"));
    assert(p.feed("。 小智"));
    assert(p.feed("要叫我就说「你好小智」。"));
    assert(!p.feed("你好啊，小智"));
    assert(!p.feed("你好"));
    assert(!p.feed(" abc 小智"));
    assert(!p.feed(nullptr));
    assert(!p.feed("\xe4\xbd"));
    puts("Echo alignment and wake phrase checks passed.");
}