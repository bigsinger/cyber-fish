// 使用确定性的宽带信号测试时差锁定。测试不需要录音、模型、网络或开发板。
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "../src/voiceechoqueue.h"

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
    boxEcho::Ring ref;
    int32_t samples[2*441]={};
    for(int k=0;k<441;k++)samples[2*k]=samples[2*k+1]=k<<16;
    boxEcho::push(samples,441,44100,5);
    assert(!ref.written.load());
    boxEcho::target.store(&ref);
    for(unsigned count=1;count<90;count++){
        boxEcho::push(samples,137,44100,5);
        assert(ref.written.load()==count*137*16000/44100);
    }
    assert(!boxEcho::writers.load());
    unsigned before=ref.written.load();
    boxEcho::push(samples,441,16000,6);
    assert(ref.delay.load()==4*441&&ref.written.load()==before+441);
    assert(ref.ref[(before+315)&(ec::capacity-1)]==315);
    boxEcho::target.store(nullptr);
    boxEcho::push(samples,441,16000,6);
    assert(ref.written.load()==before+441);
    // 确保回卷时非四字对齐的队尾不会越界。
    f.capture(ring);f.capture(ring);
    for(unsigned k=ec::capacity-18;k<ec::capacity+64;k++)f.estimate(ring,k,k+ec::frame);
    puts("Echo alignment and reference resampling checks passed.");
}
