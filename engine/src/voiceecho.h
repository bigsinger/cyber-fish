#pragma once
#include <stdint.h>
#include <string.h>

// 只估计喇叭与麦克风之间的采样时差，不改动扬声器 PCM。
namespace voiceEcho {
constexpr unsigned frame=256, capacity=4096;
struct Delay {
    // 32 ms 历史按每四点一组降采样，点积上界 128 * 2048²。
    int16_t mic[128]{};
    int16_t reference[384]{};
    int offset=0,candidate=0;
    unsigned votes=0,locks=0;
    bool locked=false;

    void capture(const int16_t *input){
        memcpy(mic,mic+64,64*sizeof(int16_t));
        for(int i=0;i<64;++i){
            const auto *p=input+4*i;
            mic[64+i]=int16_t((p[0]+p[1]+p[2]+p[3])>>6);
        }
    }
    void lost(){
        votes=0;locked=false;offset=0;
    }
    // 每 128 ms 至多一次。相关平方消除反相及不同音量的影响。
    // 对静音、混响、周期重复峰和双讲不作强制更新。
    bool estimate(const int16_t *ring,unsigned end,unsigned written){
        constexpr int first=-768,last=192,advance=96;
        if(end<1280||end+last>written||written-end>capacity-1536)return false;
        int energy=0;
        for(int x:mic)energy+=x*x;
        if(energy<128*6*6)return false;
        constexpr int window=(last-first)/4;
        unsigned start=end+first-512;
        for(int i=0;i<128+window;i++){
            const unsigned j=(start+4*i)&(capacity-1);
            // end 和偏移量都按 4 的倍数对齐。
            const auto *r=ring+j;
            reference[i]=int16_t((r[0]+r[1]+r[2]+r[3])>>6);
        }
        unsigned best=0,second=0;
        int index=0;
        const int center=locked?(offset-advance-first)/4:0;
        const int lo=locked&&center>6?center-6:0;
        const int hi=locked&&center+6<window?center+6:window;
        unsigned scores[window+1];
        for(int k=lo;k<=hi;++k){
            int dot=0,power=0;
            for(int i=0;i<128;++i){
                const int y=reference[i+k];
                dot+=mic[i]*y;power+=y*y;
            }
            const int d=dot/128;
            const uint64_t denom=uint64_t(energy>>7)*unsigned(power>>7);
            const unsigned score=power<128*2*2?0:unsigned((int64_t(d)*d*1024)/denom);
            scores[k]=score;
            if(score>best){best=score;index=k;}
        }
        for(int k=lo;k<=hi;++k){
            if((k<index-5||k>index+5)&&scores[k]>second)second=scores[k];
        }
        if(best<155||best*8<second*9){votes=0;return false;}
        const int proposed=first+4*index+advance;
        if(locked&&proposed>=offset-8&&proposed<=offset+8){votes=0;return true;}
        if(!votes||proposed<candidate-8||proposed>candidate+8){
            candidate=proposed;votes=1;return true;
        }
        if(++votes>=(locked?4u:2u)){
            offset=candidate;votes=0;locked=true;++locks;
        }
        return true;
    }
};

// 只保留唤醒词匹配进度，兼容“你好，小智”和分句下发的字幕。
struct Phrase {
    unsigned matched=0;
    bool feed(const char *p){
        bool found=false;
        static const char word[]="你好小智";
        while(p&&*p){
            const auto c=static_cast<unsigned char>(*p);
            if(c<128){
                if((c>='0'&&c<='9')||(c>='a'&&c<='z')||(c>='A'&&c<='Z'))matched=0;
                ++p;continue;
            }
            unsigned n=c<0xe0?2u:c<0xf0?3u:4u;
            unsigned len=1;
            while(len<n&&(static_cast<unsigned char>(p[len])&0xc0)==0x80)++len;
            if(len==3&&!memcmp(p,word+matched,3)){
                matched+=3;
                if(matched==sizeof(word)-1){found=true;matched=0;}
            }else if(c!=0xe3&&c!=0xef){
                matched=len==3&&!memcmp(p,word,3)?3:0;
            }
            p+=len;
        }
        return found;
    }
};
} // namespace voiceEcho
