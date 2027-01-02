// 桌面回归使用相同 C 声学核心和权重，不访问硬件。
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include "lvdou.c"
static int budget;
static int more(void){return --budget>0;}
int main(void){
    TtsHost host={CB_TTS_TAG,more,expf,logf,sinf,sqrtf};
    void *mem=malloc(provider.scratchBytes);
    int16_t *pcm=malloc(provider.maxSamples*2);
    assert(mem&&pcm);
    const char *test[]={"早上好，今天是星期一","你好，赛博盒子","这是一次中文语音合成测试","记得喝水。","现在是8点30分，请起床。","生日快乐，万事如意！"};
    for(int k=0;k<6;k++){
        budget=10000;
        int n=provider.render(&host,test[k],mem,provider.scratchBytes,pcm,provider.maxSamples);
        int pk=0,clipped=0;
        double sq=0;
        for(int i=0;i<n;i++){
            int x=abs(pcm[i]);if(x>pk)pk=x;
            if(x>=32767)clipped++;
            sq+=x*x;
        }
        printf("%d samples peak %d rms %.1f clipped %d\n",n,pk,n?sqrt(sq/n):0,clipped);
        assert(n>3000&&n<=(int)provider.maxSamples&&pk>100&&clipped<n/100);
    }
    budget=1;
    assert(!provider.render(&host,test[0],mem,provider.scratchBytes,pcm,provider.maxSamples));
    assert(!provider.render(&host,test[0],mem,16,pcm,100));
    assert(!provider.render(&host,"...",mem,provider.scratchBytes,pcm,100));
    free(mem);free(pcm);return 0;
}
