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
static unsigned changes;
static void changed(){++changes;}
namespace clockservice {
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
constexpr unsigned Scene=ModeCount; // 独立主题共用这一逻辑模式，无需扩容旧存档。
struct Plot {unsigned crop,age;};
static struct {unsigned mode,tour;Plot plots[12];} data;
static unsigned action[Scene+1];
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
namespace packages {
// 只替换闪存和资源取用。保留真实协议、输入校验和互动分派。
static unsigned pulses=0;
static unsigned selected=12;
struct Catalog {struct {uint32_t serial;} disk;};
static Catalog catalog={{345}},*db=&catalog;
static void dirty(){}
static bool manage(unsigned action,unsigned slot,uint32_t rev){return !action&&slot==12&&rev==345;}
static bool assign(unsigned slot,unsigned type,uint32_t mask){return slot==12&&type==2&&mask==0x3fffffffu;}
static void unlink(unsigned,unsigned,bool){}
static void trigger(unsigned op){if(pulses<8)assert(op==pulses);++pulses;}
}
#include "actions.h"
#include "boxkeys.h"

static bool parseWire(const char *wire,remote::Request &q){
    char body[48];
    assert(strlen(wire)<sizeof(body));
    memcpy(body,wire,strlen(wire)+1);
    q={};
    return remote::parse(body,q);
}
static void screenCommands(){
    remote::Request q={};
    const char *invalid[]={"screenMode","screenMode\n","screenMode\n-1","screenMode\n3",
        "screenMode\n255","screenMode\n00","screenMode\n2\n","screenMode\n1\n0",
        "screenMode\n1x","screenMode\n 1","bright\n-1","bright\n101"};
    for(auto wire:invalid)assert(!parseWire(wire,q));
    assert(!parseWire("place\n12027\n30016\nHangzhou",q)&&!parseWire("forgetPlace",q));
    assert(!parseWire("widget\n1\n7",q));
    assert(parseWire("widget\n0\n7",q)&&q.op==remote::WIDGET);
    assert(parseWire("widget\n2\n7",q)&&q.op==remote::WIDGET);
    assert(parseWire("bundle\n0\n12\n345",q)&&applyControl(q)==remote::ACCEPT);
    assert(parseWire("bundle\n0\n12\n344",q)&&applyControl(q)==remote::INVALID);
    assert(parseWire("refs\n12\n2\n1073741823",q)&&applyControl(q)==remote::ACCEPT);
    assert(parseWire("refs\n12\n1\n1",q)&&applyControl(q)==remote::INVALID);
    assert(!parseWire("refs\n12\n2\n4294967296",q)&&!parseWire("bundle\n0\n12",q));
    assert(parseWire("@12\nrefs\n12\n2\n1073741823",q)&&applyControl(q)==remote::ACCEPT);
    assert(parseWire("@11\nrefs\n12\n2\n1073741823",q)&&applyControl(q)==remote::INVALID);
    assert(parseWire("@12:345\nrefs\n12\n2\n1073741823",q)&&applyControl(q)==remote::ACCEPT);
    ++packages::catalog.disk.serial;
    assert(applyControl(q)==remote::INVALID); // 旧页面不能写到新包。
    packages::db=nullptr;
    assert(applyControl(q)==remote::INVALID);
    packages::db=&packages::catalog;
    assert(!parseWire("@16\nfeed",q)&&!parseWire("@-1\nfeed",q)&&!parseWire("@\nfeed",q));
    assert(parseWire("@15\nrefs\n15\n2\n4294967295",q)&&q.c==UINT32_MAX);
    const uint8_t original=pond::brightness;
    assert(quiet::manual==quiet::Normal);
    assert(parseWire("screenMode\n1",q)&&q.op==remote::SCREEN_MODE&&q.a==quiet::Dim);
    assert(applyControl(q)==remote::ACCEPT&&quiet::manual==quiet::Dim&&changes==1);
    assert(applyControl(q)==remote::ACCEPT&&changes==1); // 重发不触发保存
    q.a=3;
    assert(applyControl(q)==remote::INVALID&&quiet::manual==quiet::Dim&&changes==1);
    assert(parseWire("screenMode\n2",q)&&applyControl(q)==remote::ACCEPT);
    assert(quiet::manual==quiet::Off&&changes==2&&pond::brightness==original);
    assert(parseWire("bright\n1",q)&&applyControl(q)==remote::ACCEPT);
    assert(quiet::manual==quiet::Normal&&pond::brightness==1);
    assert(parseWire("bright\n0",q)&&applyControl(q)==remote::ACCEPT);
    assert(quiet::manual==quiet::Off&&pond::brightness==1);
    assert(parseWire("screenMode\n0",q)&&applyControl(q)==remote::ACCEPT);
    assert(quiet::manual==quiet::Normal&&pond::brightness==1);
    assert(parseWire("bright\n100",q)&&applyControl(q)==remote::ACCEPT&&pond::brightness==100);
    pond::brightness=original;
    puts("PASS screenMode: parser, dispatcher, duplicate, invalid values and brightness 0/1/100");
}
int main(){
    using namespace boxgame;
    screenCommands();
    static_assert(sizeof(boxKeys::Cycle)==Scene+1,"one byte per mode");
    boxKeys::Cycle keys;
    // 轮换中途来回切换。两种含义不同的快捷操作不能互相推进进度。
    data.plots[0]={1,40};data.plots[1]={2,100};
    for(unsigned i=0;i<16;++i)for(unsigned m=1;m<=Scene;++m){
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
    remote::Request q{};
    const auto burst=pond::currentBurst;
    assert(parseWire("@12\ntap\n70",q)&&applyControl(q)==remote::ACCEPT);
    assert(pond::action==pond::FEED&&packages::pulses==1&&pond::currentBurst==(burst+1)%10);
    assert(parseWire("@12\nscene\n5",q)&&applyControl(q)==remote::ACCEPT);
    assert(pond::scene==5&&pond::action==pond::FEED&&packages::pulses==1);
    pond::action=pond::CRUISE;
    keys.single();assert(pond::action==pond::FISHING);
    assert(parseWire("@12\nstyle\n1",q)&&applyControl(q)==remote::ACCEPT);
    assert(parseWire("@12\ntap\n147",q)&&applyControl(q)==remote::ACCEPT);
    assert(pond::style==1&&pond::action==pond::FISHING&&packages::pulses==2);
    pond::action=pond::CRUISE;
    keys.single();assert(pond::school.count>=11&&pond::school.count<=15);
    keys.single();assert(pond::pair.type);
    keys.single();assert(ascii::shake>0);
    keys.single();assert(pond::heartsLeft>0);
    ascii::whale=42;keys.single();assert(!ascii::whale);
    keys.single();assert(pond::treasureLeft>0&&!keys.next[Fish]);
    assert(packages::pulses==8);
    keys.twice();assert(pond::action==pond::FISHING&&!keys.next[Fish]);
    // 忙碌、来访鱼群仍在，轮到爱心泡泡。不能打断钓鱼。
    keys.single();assert(keys.next[Fish]==6&&pond::action==pond::FISHING);
    pond::action=pond::CRUISE;pond::school={};care::data.count=0;
    keys.next[Fish]=0;keys.single();assert(keys.next[Fish]==3&&pond::school.count);
    keys.single();assert(keys.next[Fish]==6);
    assert(care::add(5,0,""));pond::syncPets();pond::school={};
    keys.next[Fish]=1;keys.single();assert(keys.next[Fish]==3); // 虾不能上钩
    keys.single();assert(keys.next[Fish]==5); // 单只宠物无法相遇
    puts("PASS BOOT: 9 modes + dynamic scene, independent rotation, double click, fish constraints, farm plots, sky and missing assets");
}
