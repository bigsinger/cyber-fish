// 桌面测试。通过头文件搜索路径接入小型模拟，直接编译固件中的播放器。
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <initializer_list>
#include <stdlib.h>
#include <math.h>
#include "speakerdriver.h"

namespace audio=speakerDriver;
static uint8_t tone[2048]; // μ-law 0x00 解码为 −32124，便于检查音量与淡出。
static int32_t pcm[16384]; // Q23，每个原始 PCM16 单位对应 256。
static unsigned count;
enum Action { Normal,Stop,Replace,Quieter,Mute,Disable,WarmMute,WarmStop,WarmReplace };
static Action action;

static int i2s_write(int,const void *data,size_t bytes,size_t *written,int timeout){
    assert(installed==closed+1&&bytes==2048&&timeout>0);
    *written=fault==ShortWrite?bytes-8:bytes;
    if(fault==Write)return -1;
    for(unsigned i=0;i<bytes/8;++i){
        assert(count<16384);
        pcm[count++]=sampleQ23(data,i);
    }
    // 时钟刚启动时取消或切换，旧音频不应再出声。
    if(count==3*256){
        if(action==WarmMute)audio::setVolume(0);
        if(action==WarmStop)audio::stop();
        if(action==WarmReplace)assert(audio::play(tone,1024,50));
    }
    // 跳过静音预热和起音，在第六个有效音频块之后打断。
    if(count==(15+6)*256){
        if(action==Stop)audio::stop();
        if(action==Replace)assert(audio::play(tone,1024,50));
        if(action==Quieter)audio::setVolume(50);
        if(action==Mute)audio::setVolume(0);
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

// 峰值为 Q14 单位脉冲，直接读取两相的实际系数。检查直流、群延时和带外镜像。
static void response(){
    audio::detail::Interpolator filter;
    int h[128]={};
    int dc[2]={};
    for(unsigned n=0;n<64;++n){
        int32_t out[4];
        filter.push(n?0:16384*256,out);
        for(unsigned j=0;j<2;++j){
            int value=sampleQ23(out,j);
            assert(value%256==0);
            h[2*n+j]=value/256;
            dc[j]+=h[2*n+j];
        }
    }
    assert(dc[0]==16384&&dc[1]==16384&&h[21]==16384);
    for(unsigned n=0;n<43;++n)assert(h[n]==h[42-n]);
    for(unsigned n=43;n<128;++n)assert(!h[n]);
    double worst=0;
    for(int f=0;f<=16000;f+=5){
        if(f>6400&&f<9600)continue;
        double value=0;
        for(int i=0;i<43;++i)value+=h[i]*cos(6.283185307179586*f*(i-21)/32000);
        double error=fabs(value/32768-(f<=6400?1:0));
        if(error>worst)worst=error;
    }
    assert(worst<0.00055);
    printf("FIR passband error and stopband max %.6f (%.1f dB)\n",worst,20*log10(worst));
    const int constants[]={-8388608,-257,-1,0,1,257,8388607};
    for(int dcValue:constants){
        int32_t out[4];
        for(unsigned n=0;n<32;++n)filter.push(dcValue,out);
        assert(sampleQ23(out,0)==dcValue&&sampleQ23(out,1)==dcValue);
    }
    // 最坏符号组合会使半采样点超出有符号 24 位，需要饱和而非截断回绕。
    for(int dir=-1;dir<=1;dir+=2){
        int32_t out[4];
        for(int n=42;n>=0;n-=2)filter.push((h[n]>0?31500:-31500)*dir*256,out);
        assert(sampleQ23(out,0)==(dir==1?8388607:-8388608));
    }
    assert(audio::detail::rounded(-16384,15)==-1&&audio::detail::rounded(16384,15)==1);
}
constexpr unsigned first=15*256+21;
static unsigned expected(unsigned n){return (15+(n+21+127)/128+6)*256;}
static int edgeJump(const uint8_t*,uint32_t at){assert(at<1023);return at<512?30000:-30000;}

// 模拟闹铃。源文件首尾符号相反、相差 60000，且循环点不对齐 DMA 块。
static void repeats(){
    constexpr unsigned n=1023*3+297;
    assert(audio::play(tone,1023,100,edgeJump,n));
    drain();
    assert(count==expected(n));
    for(unsigned loop=1;loop<=3;++loop){
        unsigned at=first+2*1023*loop;
        assert(!pcm[at-2]&&!pcm[at]);
        assert(pcm[at-2-2*128]==-30000*256&&pcm[at+2*128]==30000*256);
        for(unsigned i=at-180;i<at+180;++i)assert(abs(pcm[i]-pcm[i-1])<250*256);
    }
    assert(!pcm[first+2*(n-1)]);
    for(unsigned i=first+2*(n-1)+21;i<count;++i)assert(!pcm[i]);
}

int main(){
    response();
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

    // 在低音量下不能先将 PCM16 舍入再放大。±1 样本经 25% 增益应为 ±64 个 Q23 单位。
    auto quiet=[](const uint8_t*,uint32_t i){return i%2?1:-1;};
    assert(audio::play(tone,1024,25,quiet));
    drain();
    for(unsigned i=512;i<896;++i)assert(pcm[first+2*i]==(i%2?64:-64));
    repeats();
    // WAV 和 MP3 两条通路均在预热、连续播放和首次开声时验证真正的数字零。
    for(unsigned rate:{0u,32000u}){
        for(Action a:{Normal,WarmMute,Mute}){
            assert(audio::play(tone,1023,a==Normal?0:100,edgeJump,4096,rate));
            drain(a);
            unsigned silent=a==Mute?23*256:0;
            if(silent)assert(pcm[20*256]!=0);
            assert(count>silent&&!audio::failed());
            for(unsigned i=silent;i<count;++i)assert(!pcm[i]);
        }
    }
    const unsigned sizes[]={1,107,108,127,128,129,256,511,1100,2048};
    for(unsigned n:sizes){
        assert(audio::play(tone,n,100)&&audio::playing());
        drain();
        assert(!audio::failed()&&count==expected(n));
        for(unsigned i=0;i<15*256;++i)assert(!pcm[i]);
        assert(!pcm[first]&&!pcm[first+2*(n-1)]);
        for(unsigned i=first+2*(n-1)+21;i<count;++i)assert(!pcm[i]);
        // 直接核对原始样本所在相位。短片段起音 32 ms 与收尾 8 ms 重叠时取最小增益。
        for(unsigned k=0;k<n;++k){
            unsigned amplitude=k<512?k:512;
            unsigned tail=4*(n-1-k);
            if(tail<amplitude)amplitude=tail;
            assert(pcm[first+2*k]==-16062*int(amplitude));
        }
    }
    assert(audio::play(tone,sizeof tone,100));
    drain(WarmStop);
    assert(count==3*256&&!audio::failed());
    for(unsigned i=0;i<count;++i)assert(!pcm[i]);
    assert(audio::play(tone,sizeof tone,100));
    drain(WarmReplace);
    assert(count==3*256+expected(1024)&&!audio::failed());
    for(unsigned i=0;i<(3+15)*256;++i)assert(!pcm[i]);
    assert(pcm[3*256+first+2*640]==-16062*256);
    const Action actions[]={Stop,Replace,Quieter,Disable};
    for(auto a:actions){
        assert(audio::play(tone,sizeof tone,100));
        drain(a);
        assert(!audio::failed());
        if(a==Stop||a==Disable)assert(count==expected(896)&&pcm[first+2*895]==0);
        if(a==Replace)assert(count==expected(896)+expected(1024)&&pcm[expected(896)+first+2*640]==-16062*256);
        if(a==Quieter){
            assert(pcm[first+2*767]==-32124*256&&pcm[first+2*896]==-16062*256);
            for(unsigned i=first+2*768;i<=first+2*896;++i)assert(abs(pcm[i]-pcm[i-1])<140*256);
        }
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
    printf("PASS G.711, Q23 stereo, fades, controls, recovery, I2S release %u/%u\n",closed,installed);
}
