// 直接运行固件的短按轮换、控制分派和鱼缸互动。用内存替代硬件、其他玩法画面与音频驱动。
#undef NDEBUG
#define CYBERBOX_S3 1
#include <cassert>
#include <cstdio>
#include "swim.h"
#include "control.h"

static unsigned millis(){return 0;}
static int prefs,rotation;
static bool hasNvs;
static void changed(){}
namespace weather {
static void reset(){}
static void place(int,int,const char*){}
static bool clock(unsigned,int){return true;}
}
namespace lan {static bool locked; static void reveal(){}}
namespace notes {
static bool settingsOK;
static void persist(int,bool){}
static remote::Reply handle(const remote::Request&){return remote::INVALID;}
}
namespace boxgame {
enum Mode {Fish,Fireworks,Farm,Pets,Grass,Space,Market,City,Faith,ModeCount};
struct Plot {unsigned crop,age;};
static struct {unsigned mode,tour;Plot plots[12];} data;
static unsigned action[ModeCount];
static bool multiple=true,ready=true;
static bool skyMultiple(){return multiple;}
static void fishOverlay(float){}
static void resetTour(unsigned){}
static bool command(unsigned op,unsigned slot,unsigned b){
    assert(data.mode&&op==6&&slot<8&&!b);
    if(!ready)return false;
    action[data.mode]=slot;return true;
}
}
#include "actions.h"
#include "boxkeys.h"

int main(){
    using namespace boxgame;
    static_assert(sizeof(boxKeys::Cycle)==ModeCount,"one byte per mode");
    boxKeys::Cycle keys;
    // 轮换中途来回切换。两种含义不同的快捷操作不能互相推进进度。
    data.plots[0]={1,40};data.plots[1]={2,100};
    for(unsigned i=0;i<16;++i)for(unsigned m=1;m<ModeCount;++m){
        data.mode=m;
        keys.twice();assert(action[m]==1&&keys.next[m]==i%8);
        keys.single();assert(action[m]==i%8);
    }
    data.mode=Farm;
    for(auto &p:data.plots)p={1,100};
    keys.single();assert(action[Farm]==3); // 满地成熟，直接收获
    for(auto &p:data.plots)p={1,10};
    keys.next[Farm]=0;
    keys.single();assert(action[Farm]==1);
    keys.single();assert(action[Farm]==2);
    keys.single();assert(action[Farm]==4); // 尚无收成
    data.mode=Space;multiple=false;
    keys.single();assert(action[Space]==3);
    ready=false;keys.single();assert(keys.next[Space]==4);
    ready=true;keys.single();assert(action[Space]==4);

    data.mode=Fish;
    static uint16_t base[W*H],city[W*H];
    care::init();pond::init(base,123,city);
    keys.single();assert(pond::action==pond::FEED);
    pond::action=pond::CRUISE;
    keys.single();assert(pond::action==pond::FISHING);
    pond::action=pond::CRUISE;
    keys.single();assert(pond::school.count>=11&&pond::school.count<=15);
    keys.single();assert(pond::pair.type);
    keys.single();assert(ascii::shake>0);
    keys.single();assert(pond::heartsLeft>0);
    ascii::whale=42;keys.single();assert(!ascii::whale);
    keys.single();assert(pond::treasureLeft>0&&!keys.next[Fish]);
    keys.twice();assert(pond::action==pond::FISHING&&!keys.next[Fish]);
    // 忙碌、来访鱼群仍在，轮到爱心泡泡。不能打断钓鱼。
    keys.single();assert(keys.next[Fish]==6&&pond::action==pond::FISHING);
    pond::action=pond::CRUISE;pond::school={};care::data.count=0;
    keys.next[Fish]=0;keys.single();assert(keys.next[Fish]==3&&pond::school.count);
    keys.single();assert(keys.next[Fish]==6);
    assert(care::add(5,0,""));pond::syncPets();pond::school={};
    keys.next[Fish]=1;keys.single();assert(keys.next[Fish]==3); // 虾不能上钩
    keys.single();assert(keys.next[Fish]==5); // 单只宠物无法相遇
    puts("PASS BOOT: 9 modes, independent rotation, double click, fish constraints, farm plots, sky and missing assets");
}
