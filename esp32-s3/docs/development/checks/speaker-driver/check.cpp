// 桌面测试。通过头文件搜索路径接入小型模拟，直接编译固件中的播放器。
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include "speakerdriver.h"

namespace audio=speakerDriver;
static uint8_t tone[2048]; // μ-law 0x00 解码为 −32124，便于检查音量与淡出。
static int16_t pcm[4096];
static unsigned count;
enum Action { Normal,Stop,Replace,Quieter,Disable };
static Action action;

static int i2s_write(int,const void *data,size_t bytes,size_t *written,int timeout){
    assert(installed==closed+1&&bytes==512&&timeout>0);
    *written=fault==ShortWrite?bytes-4:bytes;
    if(fault==Write)return -1;
    const auto *p=static_cast<const uint32_t*>(data);
    for(unsigned i=0;i<bytes/4;++i){
        assert(count<4096&&(p[i]>>16)==(p[i]&0xffff));
        pcm[count++]=int16_t(p[i]);
    }
    // 第三块时打断播放，检查旧任务的收尾不会覆盖新请求。
    if(count==3*128){
        if(action==Stop)audio::stop();
        if(action==Replace)assert(audio::play(tone,1024,50));
        if(action==Quieter)audio::setVolume(50);
        if(action==Disable)audio::disable();
    }
    return ESP_OK;
}

static void drain(Action request=Normal){
    count=0;
    action=request;
    if(setjmp(idle)==0)workerTask(nullptr);
    assert(!audio::playing()&&installed==closed&&closed==released);
}

int main(){
    // 8 段起点与各段步幅独立枚举正负码字，包含两个零值。
    const int base[]={0,132,396,924,1980,4092,8316,16764};
    for(unsigned i=0;i<128;++i){
        int value=base[i/16]+int(i%16)*(8<<(i/16));
        assert(audio::detail::decode(255-i)==value&&audio::detail::decode(127-i)==-value);
    }
    assert(!audio::play(tone,64,25));
    denyTask=true;
    assert(!audio::enable()&&audio::failed());
    denyTask=false;
    assert(audio::enable()&&audio::enable()&&!audio::failed()&&!installed);
    assert(!audio::play(nullptr,64,25)&&!audio::play(tone,0,25)&&!audio::play(tone,64,101));

    const unsigned sizes[]={1,127,128,129,256,511,1100,2048};
    for(unsigned n:sizes){
        assert(audio::play(tone,n,100)&&audio::playing());
        drain();
        assert(!audio::failed()&&count==(1+(n+127)/128+4)*128);
        for(unsigned i=0;i<128;++i)assert(!pcm[i]);
        for(unsigned i=128+n-1;i<count;++i)assert(!pcm[i]);
        if(n>256)assert(pcm[128]>pcm[129]&&pcm[129]>pcm[256]&&pcm[256]==-32124);
    }
    const Action actions[]={Stop,Replace,Quieter,Disable};
    for(auto a:actions){
        assert(audio::play(tone,sizeof tone,100));
        drain(a);
        assert(!audio::failed());
        if(a==Stop||a==Disable)assert(count==8*128&&pcm[511]==0);
        if(a==Replace)assert(count==(8+13)*128&&pcm[1400]==-16062);
        if(a==Quieter)assert(pcm[512]==-16062);
    }
    assert(!audio::play(tone,128,15)&&audio::enable());
    assert(audio::play(tone,512,15));
    audio::stop();
    drain();
    assert(!count);
    const Fault failures[]={Install,Pins,Write,ShortWrite};
    for(auto f:failures){
        fault=f;
        assert(audio::play(tone,512,50));
        drain();
        assert(audio::failed());
        fault=None;
        assert(audio::play(tone,512,25));
        drain();
        assert(!audio::failed());
    }
    printf("PASS G.711, stereo, fades, controls, recovery, I2S release %u/%u\n",closed,installed);
}
