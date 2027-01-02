#pragma once
#include <stdint.h>
// 每 20 ms 只检查前导。保留首字之前的 120~152 ms，进入语音后不裁剪字间停顿，
// 不改变采样率、音高和 MultiNet 的判决阈值。用在 I²S 和板内合成音两条路径。
namespace asrFront {
constexpr unsigned unit=320,history=6*unit;
struct Power {
    unsigned mean,peak;
    explicit Power(const int16_t *p):mean(0),peak(0){
        for(unsigned k=0;k<unit;k++){
            const unsigned v=p[k]<0?unsigned(-int(p[k])):unsigned(p[k]);
            mean+=v;if(peak<v)peak=v;
        }
        mean/=unit;
    }
    bool audible()const{return mean>=55&&peak>=170;}
};
struct Lead {
    unsigned floor=170;
    bool open(const Power &v){
        // 低噪环境使用绝对下限，噪声门设有上限，近距离第一帧起声也能立即进入。
        const unsigned limit=floor*2+20;
        if(floor>v.mean)floor=v.mean;
        return v.audible() && (v.mean>=(limit>220?220:limit)||v.peak>=1050);
    }
    static unsigned skip(unsigned at,unsigned frame){
        return at>history?((at-history)/frame)*frame:0;
    }
};
}