#pragma once
// 在 swim.h 之后引入。与 S3 共享 PLY3 的八个动作编号、随机掩码和间隔。
// 只在动画循环读当前策略，上传中的包不参与调度。
static float fishEventDelay(){
    const auto &p=portableplay::store.meta();
    return portableplay::store.ready()?p.autoMs*.001f+pond::range(0,p.spread):1.f;
}
static void runPortableEvent(){
    using namespace pond;
    nextAction=fishEventDelay();
    if(!portableplay::store.ready())return;
    unsigned mask=portableplay::store.meta().autoBits;
    if(!canCast())mask&=~2u;
    if(school.count)mask&=~4u;
    if(pair.type||care::data.count<2)mask&=~8u;
    if(!mask)return;
    int index=pick(__builtin_popcount(mask));
    while(index--)mask&=mask-1;
    switch(__builtin_ctz(mask)){
        case 0:start(FEED);break;
        case 1:start(FISHING);break;
        case 2:visit();break;
        case 3:encounter();break;
        case 4:scare();break;
        case 5:heartsLeft=durationFx;break;
        case 6:ascii::whale=0;break;
        case 7:treasureLeft=durationFx;break;
    }
}
static void portableFrame(uint16_t *pixels,float dt){
    if(!portableplay::store.ready()){
        memset(pixels,0,W*frameRows*sizeof(*pixels));
        return;
    }
    static uint32_t serial=0;
    if(serial!=portableplay::store.revision()){
        serial=portableplay::store.revision();
        pond::nextAction=fishEventDelay();
    }
    pond::frame(pixels,dt);
}
