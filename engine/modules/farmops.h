#pragma once
static unsigned ambient(unsigned m,unsigned mask){
    if(!mask)return 0;
    if(m==Grass)return 0x61u|(mask&0x1eu); // 放牧、细雨、落花与各类已选动物
    if(m==Market)return 0x10u|((mask&63)?0x2du:0u)|((mask>>6)?0x43u:0u);
    if(m==Faith){
        constexpr unsigned cues[]={0,5,2,1,3,6};
        unsigned pool=1u<<4; // 光晕
        for(int i=0;i<6;++i)if(mask&(1u<<i))pool|=1u<<cues[i];
        return pool;
    }
    return 0;
}
static void plant(int i){
    if(!view().mask)return;
    auto &p=data.plots[i];p.crop=1+pick(view().mask);p.age=5;water[i]=4;
}
// 增删作物立即体现在农田。保留未动的地块和成熟度，满田时仅替换重复品种。
static void chooseCrops(unsigned mask){
    unsigned seen=0,duplicates=0;
    for(int i=0;i<12;++i){
        auto &p=data.plots[i];
        if(!p.crop)continue;
        unsigned bit=1u<<(p.crop-1);
        if(!(mask&bit)){p={};water[i]=0;continue;}
        if(seen&bit)duplicates|=1u<<i;
        seen|=bit;
    }
    unsigned missing=mask&~seen;
    for(int round=0;round<2&&missing;++round)for(int i=0;i<12&&missing;++i){
        auto &p=data.plots[i];
        if(round==0?p.crop!=0:!(duplicates&(1u<<i)))continue;
        p.crop=uint8_t(1+__builtin_ctz(missing));p.age=5;water[i]=4;
        missing&=missing-1;
    }
}
static void farmOp(int op,int target){
    for(int i=0;i<12;i++){
        if(target>=0&&target!=i)continue;
        auto &p=data.plots[i];
        if(op==0){if(!p.crop)plant(i);}
        if(op==1)water[i]=16;
        if(op==2&&p.crop)p.age=min(100,p.age+32);
        if(op==3&&p.crop&&p.age==100){p={};++data.harvest;}
    }
    if(op==5)rainUntil=rainUntil>t()?0:t()+8;
}
