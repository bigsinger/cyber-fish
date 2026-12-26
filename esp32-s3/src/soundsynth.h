#pragma once
#include <stdint.h>

// 两份历史公版谱的器乐版，出处和改编说明见 art/speaker/README.md。
// 以十六分音符为时间单位，存储起音位置及 MIDI 音高。每一声部的尾项只标明结束位置。
namespace boxChime {
struct Note {uint8_t at,key;};
// Waite，《College Songs》（1887），印刷页 70，Jingle, Bells 的八小节副歌。
static constexpr Note bells[]={
    {0,72},{2,72},{4,72},{8,72},{10,72},{12,72},
    {16,72},{18,75},{20,68},{23,70},{24,72},
    {32,73},{34,73},{36,73},{39,73},{40,73},{42,72},{44,72},{46,72},{47,72},
    {48,72},{50,70},{52,70},{54,68},{56,70},{58,75},
    {64,72},{66,72},{68,72},{72,72},{74,72},{76,72},
    {80,72},{82,75},{84,68},{87,70},{88,72},
    {96,73},{98,73},{100,73},{103,73},{104,73},{106,72},{108,72},{110,72},{111,72},
    {112,75},{114,75},{116,73},{118,70},{120,68},{128,0}
};
static constexpr Note sleigh[]={
    {0,56},{8,63},{16,56},{24,60},{32,61},{40,56},{48,63},{56,55},
    {64,56},{72,63},{80,56},{88,60},{96,61},{104,56},{112,63},{120,56},{128,0}
};
// The Cable Company，《Beginners Book of Songs》（1912），三拍子生日曲。
// 移高八度适配小喇叭，弱起按生日歌词拆为同音的长短两音。
static constexpr Note birthday[]={
    {0,74},{3,74},{4,76},{8,74},{12,79},{16,78},
    {24,74},{27,74},{28,76},{32,74},{36,81},{40,79},
    {48,74},{51,74},{52,86},{56,83},{60,79},{64,78},{68,76},
    {76,84},{79,84},{80,83},{84,79},{88,81},{92,79},{100,0}
};
static constexpr Note musicBox[]={
    {4,55},{12,62},{16,50},{24,57},{28,50},{36,62},{40,55},
    {48,62},{52,55},{60,59},{64,60},{76,60},{80,55},{88,50},{92,55},{100,0}
};
constexpr unsigned tail=4800;
constexpr unsigned tick(unsigned id){return id==9?1920:2240;}
constexpr unsigned size(unsigned id){return (id==9?128:100)*tick(id)+tail;}
// 16 kHz 输入，A4 = 440 Hz。保留 32 位相位增量，避免整数 Hz 取整带来的音准误差。
static constexpr uint32_t phaseStep[]={
    35114789u,37202823u,39415018u,41758757u,44241862u,46872620u,
    49659811u,52612737u,55741253u,59055800u,62567441u,66287895u,
    70229578u,74405646u,78830036u,83517514u,88483724u,93745240u,
    99319622u,105225474u,111482506u,118111601u,125134882u,132575789u,
    140459156u,148811292u,157660072u,167035027u,176967447u,187490479u,
    198639243u,210450947u,222965012u,236223201u,250269764u,265151578u,
    280918312u,297622584u,315320144u
};
static constexpr int16_t quarter[]={
    0,402,804,1205,1606,2005,2404,2801,3196,3590,3981,4370,
    4756,5139,5519,5896,6270,6639,7005,7366,7723,8075,8423,8765,
    9102,9433,9759,10079,10393,10701,11002,11297,11585,11865,12139,12405,
    12664,12915,13159,13394,13622,13841,14052,14255,14449,14634,14810,14977,
    15136,15285,15425,15556,15678,15790,15892,15985,16068,16142,16206,16260,
    16304,16339,16363,16378,16383
};
inline int wave(uint32_t phase){
    uint32_t x=(phase&0x40000000u)?0x7fffffffu-(phase&0x7fffffffu):phase&0x3fffffffu;
    int i=x>>24,frac=(x>>8)&65535;
    int mag=quarter[i]+((quarter[i+1]-quarter[i])*frac+32768)/65536;
    return phase>>31?-mag:mag;
}
inline int strike(uint8_t key,unsigned age,unsigned held,bool bell,bool low){
    if(age>=held+tail)return 0;
    // 起音、衰减、余振只与本音的年龄有关。后一音开始时，前音仍能自然衰减。
    int decay=low?7600:(bell?5200:6900);
    int env=(16384*decay)/(decay+int(age));
    unsigned attack=low?180:88;
    if(age<attack)env=env*int(age)/int(attack);
    if(age>held){
        int left=int(held+tail-age);
        env=(env*left/int(tail))*left/int(tail);
    }
    uint32_t step=phaseStep[key-48];
    uint32_t phase=step*age;
    int tone=wave(phase);
    if(low)tone+=wave(phase*2)/5;
    else{
        // 泛音比基音衰减更快。钟声使用轻微偏离整数倍的高音，音乐盒更柔和。
        uint32_t upper=bell?(step*2+step/190)*age:phase*2;
        int color=wave(upper)/(bell?4:6)+wave(phase*3)/10;
        if(bell)color+=wave((step*4+step/12)*age)/13;
        tone+=color*env/16384;
    }
    return tone*env/16384;
}
template<unsigned N>
inline int voice(const Note (&part)[N],unsigned unit,unsigned pos,bool bell,bool low){
    // 二分定位，循环或拖动播放位置后也不依赖上一帧的状态。
    unsigned beat=pos/unit,lo=0,hi=N-1;
    while(lo+1<hi){
        unsigned mid=(lo+hi)/2;
        if(part[mid].at<=beat)lo=mid;else hi=mid;
    }
    int sum=0;
    for(int i=int(lo);i>=0;--i){
        unsigned at=part[i].at*unit,until=part[i+1].at*unit;
        if(pos>=until+tail)break;
        if(pos>=at)sum+=strike(part[i].key,pos-at,until-at,bell,low);
    }
    return sum;
}
inline int sample(const uint8_t *which,uint32_t pos){
    unsigned t=tick(*which);
    bool bell=*which==9;
    int melody=bell?voice(bells,t,pos,true,false):voice(birthday,t,pos,false,false);
    int bass=bell?voice(sleigh,t,pos,false,true):voice(musicBox,t,pos,false,true);
    return (melody*3+bass)/4;
}
} // namespace boxChime
