// 桌面端同一驱动各编译一次，分别调用静态鱼缸和从动态库载入的鱼缸。
// 采用真实 RGB565 渲染、角色状态、物理步长、网页预览采样和图集，不模拟帧率。
#define CYBERBOX_S3 1
#include <cstdint>
#include <cstring>
#include "motion.h"
namespace boxgame { static void fishOverlay(float){} }
#ifdef CYBER_FISH_ABI
#include "fishhost.h"
#endif

#ifdef _WIN32
#define EXPORT extern "C" __declspec(dllexport)
#else
#define EXPORT extern "C" __attribute__((visibility("default")))
#endif

static uint16_t first[W*H],second[W*H],pixels[W*H];
static motion::Sample sample;

EXPORT int openTank(uintptr_t entry,const uint16_t *images,unsigned bytes){
    if(!images||bytes!=themes::byteCount)return 0;
    themes::assets=images;
    care::init();
    pond::init(first,137,second);
#ifdef CYBER_FISH_ABI
    fishhost::install(entry);
    if(!entry)return 0;
#else
    if(entry)return 0;
#endif
    pond::autoPlay=false;
    return 1;
}

// 每次按完全一致的时序发出控制操作，比较整帧、活动元素及网络实际发送的字节。
// 每次额外比对随机状态，可在视觉效果尚无差别时发现随机数流错位。
EXPORT int stepTank(unsigned n,uint16_t *screen,uint8_t *packet,uint8_t *save,uint32_t *events){
    const unsigned phase=n/400,i=n%400;
    if(!i&&!pond::selectElements(phase%2?0x7f:0xffffff))return -1;
    if(i%35==0)pond::setScene((n/35)%29);
    if(i%11==0)pond::style=(n/11)%9;
    if(i==0)pond::start(phase%2==0?pond::FEED:pond::FISHING);
    if(i==52)pond::scare();
    if(i==62)pond::visit();
    if(i==38)ascii::whale=0;
    if(i==315)pond::nap();
    if(i==307)pond::encounter();
    if(i==127)pond::heartsLeft=pond::durationFx;
    if(i==81)pond::treasureLeft=pond::durationFx;
    if(phase==4)pond::autoPlay=true;
    if(i==300&&phase==5)pond::showcase=30.f;
    widgets::config.mask=(i/5)%2;
    pond::frame(pixels,.039f);
    static_assert(sizeof(care::data)==1464&&sizeof(sample)<=8192,"测试缓冲上限");
    auto size=motion::capture(sample,n);
    memcpy(screen,pixels,sizeof pixels);
    memcpy(packet,&sample,size);
    memcpy(save,&care::data,sizeof care::data);
    events[0]=pond::state;
    events[1]=pond::action;
    events[2]=pond::caught;
    events[3]=pond::escaped;
    return int(size);
}

EXPORT int checkRelease(){
#ifdef CYBER_FISH_ABI
    widgets::config.mask=0;
    auto before=pond::seconds;
    fishhost::install(0);
    memset(pixels,255,sizeof pixels);
    pond::frame(pixels,.039f);
    for(auto c:pixels)if(c)return 0;
    if(pond::seconds!=before)return 0;
#endif
    return 1;
}
