// 使用多玩法构建目录的 src 头文件。仅模拟 NVS、时钟和特效入口，使用真实的协议和轮换代码。
#undef NDEBUG
#define FISH_C3 1
#define FISH_EXTRA 0
#define FISH_NO_WEATHER 1
#define CYBERBOX_C3 1
#include <cassert>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include "swim.h"
static uint32_t now,saveAt,careSaveAt;
static bool dirty,hasNvs=true;
static int rotation;
static uint32_t millis(){return now;}
static void changed(){dirty=true;saveAt=now+2300;}
#include "c3modes.h"
#include "control.h"

namespace c3games {
static int x,y;
static unsigned last,resetCount;
static void reset(){++resetCount;}
static void trigger(unsigned op,int a,int b){last=op;x=a;y=b;}
}
struct Memory {
    c3modes::Record record={};
    quiet::Plan plan={};
    size_t length=0;
    uint8_t display=0;
    unsigned writes=0;
    bool full=false;
    size_t getBytesLength(const char *key){
        assert(!strcmp(key,c3modes::key));
        return length;
    }
    size_t getBytes(const char *key,void *p,size_t n){
        assert(!strcmp(key,c3modes::key)&&n==sizeof(record));
        memcpy(p,&record,n);return n;
    }
    size_t putBytes(const char *key,const void *p,size_t n){
        if(full)return 0;
        if(!strcmp(key,c3modes::key)){
            assert(n==sizeof(record));
            ++writes;memcpy(&record,p,n);length=n;
        }else{
            assert(!strcmp(key,quiet::key)&&n==sizeof(plan));
            memcpy(&plan,p,n);
        }
        return n;
    }
    unsigned getUInt(const char *,unsigned fallback){return fallback;}
    size_t putUInt(const char *,uint32_t){return 4;}
    uint8_t getUChar(const char *key,uint8_t){assert(!strcmp(key,"screenMode"));return display;}
    size_t putUChar(const char *key,uint8_t v){assert(!strcmp(key,"screenMode"));display=v;return 1;}
} prefs;
namespace weather {
static bool clock(unsigned,int){return true;}
static bool save(Memory &){return true;}
}
namespace lan {static bool locked; static void reveal(){}}
namespace notes {
static bool settingsOK;
static void persist(Memory &,bool){}
static remote::Reply handle(const remote::Request&){return remote::INVALID;}
}
namespace remote {static bool saved;}
static bool saveTank(){return true;}
#include "actions.h"
#include "layoutsave.h"

static bool send(const char *text){
    char body[72];
    assert(strlen(text)<sizeof(body));
    memcpy(body,text,strlen(text)+1);
    remote::Request q={};
    return remote::parse(body,q)&&applyControl(q)==remote::ACCEPT;
}
struct Json {
    char buf[256];
    void append(const char *fmt,...){
        va_list args;va_start(args,fmt);
        int n=vsnprintf(buf,sizeof(buf),fmt,args);va_end(args);
        assert(n>0&&n<int(sizeof(buf)));
    }
};
static void controls(){
    using namespace c3modes;
    assert(mode==Fish&&data.tour&&ascii::cycle&&pond::rotationPlan.styles);
    const char *invalid[]={"box\n0\n9\n0","box\n0\n1\n1",
        "box\n0\n1","box\n0\n1\n0\n0","box\n0\n-1\n0","box\n2\n3\n0","box\n3\n16777216\n0",
        "box\n4\n2\n0","box\n5\n8\n0","box\n6\n240\n0","box\n6\n0\n240","box\n7\n2\n0",
        "box\n8\n0\n0","box\n5\n0\n0","box\n1\n1\n0","sound\n0\n1","widget\n1\n7",
        "notefollow\n1","cycle\n0","styleCycle\n0","screenMode\n3"};
    for(auto wire:invalid)assert(!send(wire));
    if(!expanded)assert(!send("box\n0\n3\n0")&&!send("box\n0\n7\n0")&&!send("box\n0\n8\n0"));
    assert(send("box\n0\n5\n0")&&mode==Space&&c3games::resetCount==1);
    assert(!send("box\n1\n1\n0")&&send("box\n3\n16777215\n0"));
    assert(send("box\n3\n0\n0")&&!view().mask);
    assert(send("box\n0\n6\n0")&&mode==Market);
    assert(send("box\n1\n5\n0")&&send("box\n2\n2\n0")&&send("box\n4\n0\n0"));
    assert(!send("box\n3\n4096\n0")&&send("box\n3\n4095\n0"));
    Snapshot s={};capture(s);
    assert(s.mode==Market&&s.step==1&&s.total==18);
    Json j;json(j,s);
    assert(!strcmp(j.buf,"\"game\":{\"mode\":6,\"bg\":5,\"style\":2,\"mask\":4095,\"extra\":0,\"tour\":1,\"step\":1,\"total\":18},"));
    assert(send("box\n5\n7\n0")&&c3games::last==7&&c3games::x==120&&c3games::y==120);
    assert(send("box\n6\n219\n11")&&c3games::last==8&&c3games::x==219&&c3games::y==11);
    assert(send("mirror\n1")&&send("box\n6\n0\n137"));
    assert(c3games::last==8&&c3games::x==239&&c3games::y==137);
    boxKeys::Cycle keys;
    keys.single();assert(c3games::last==0);
    keys.twice();assert(c3games::last==1&&keys.next[Market]==1);
    assert(send("box\n0\n4\n0"));keys.single();assert(c3games::last==0);
    assert(!send("box\n3\n64\n0")&&send("box\n3\n63\n0"));
    assert(send("box\n0\n6\n0"));keys.single();assert(c3games::last==1);
    assert(send("box\n7\n0\n0")&&send("cycle\n0")&&send("styleCycle\n0"));
    tick(now+=3600000);assert(view().style==2&&view().bg==5);
    assert(send("cycle\n1")&&send("styleCycle\n1"));
    tick(now+=1800000);assert(view().style==0&&view().bg==5);
    tick(now+=1800000);assert(view().style==1&&view().bg==0);
    assert(send("cycle\n0")&&send("styleCycle\n0")&&send("box\n7\n1\n0"));
    assert(ascii::cycle&&pond::rotationPlan.styles);
    assert(send("bright\n1")&&send("bright\n0")&&quiet::manual==quiet::Off);
    assert(pond::brightness==1&&send("bright\n100")&&quiet::manual==quiet::Normal);
    assert(pond::brightness==100&&!send("bright\n101"));
    assert(send("screenMode\n1")&&send("quiet\n6\n1"));
    quiet::tick(60);assert(quiet::display()==quiet::Off);
    quiet::tick(600);assert(quiet::display()==quiet::Dim);
    uint8_t level=20,prism=0;uint32_t reveal=0;
    quiet::adjustDisplay(level,prism,now,reveal);
    assert(level==10);
    static uint16_t rows[W*frameRows];
    memset(rows,255,sizeof(rows));canvas=rows;pond::brightness=20;
    pond::finishFrame(rows);
    assert(rows[0]==65535&&rows[W*frameRows-1]==65535); // 收尾时尚未压暗
    uint16_t preview=rows[0];
    pond::dimPixels(&preview,1,pond::brightness);pond::dimFrame(rows,level);
    assert(rows[0]==rgb(24,24,24)&&rows[W*frameRows-1]==rows[0]&&preview==rgb(48,52,48));
}
static void storage(){
    using namespace c3modes;
    prefs.full=true;
    persistLayout(now+=2300);assert(!remote::saved&&pending&&dirty);
    prefs.full=false;
    persistLayout(now+=60000);assert(remote::saved&&!pending&&!dirty&&prefs.writes==1);
    assert(prefs.display==quiet::Dim&&prefs.plan.enabled);
    assert(send("box\n5\n1\n0")&&!dirty);
    assert(send("box\n2\n1\n0")&&!dirty);
    assert(send("box\n0\n0\n0")&&mode==Fish);
    load(prefs,true);resume(now);
    assert(mode==Market&&view().mask==4095&&view().style==1&&!view().extra);
    prefs.record.route.step=65535;
    load(prefs,true);resume(now);assert(data.route.step==1&&mode==Market);
    const Record intact=data;
    prefs.record.mode=City;
    prefs.record.selections[City]={128,6,2,1};
    load(prefs,true);resume(now);
    assert(mode==(expanded?City:Fish));
    assert(data.selections[Market].mask==4095&&data.selections[City].bg==6&&data.selections[City].mask==128);
    for(int test=0;test<5;++test){
        prefs.record=intact;
        if(test==0)prefs.record.selections[Faith].bg=13;
        if(test==1)prefs.record.mode=255;
        if(test==2)prefs.record.selections[Space].bg=1;
        if(test==3)prefs.record.selections[Farm].mask=64;
        if(test==4)--prefs.length;
        load(prefs,true);resume(now);assert(mode==Fish&&valid(data));
    }
}
static void extended(){
    using namespace c3modes;
    assert(send("box\n0\n3\n0")&&mode==Pets);
    assert(send("box\n1\n8\n0")&&!send("box\n1\n9\n0"));
    assert(send("box\n3\n262143\n0")&&!send("box\n3\n262144\n0"));
    assert(send("box\n0\n8\n0")&&mode==Faith);
    assert(send("box\n1\n12\n0")&&!send("box\n1\n13\n0"));
    assert(send("box\n3\n0\n0")&&!send("box\n3\n64\n0"));
    assert(send("box\n0\n7\n0")&&mode==City);
    assert(send("box\n1\n6\n0")&&!send("box\n1\n7\n0"));
    assert(send("box\n3\n0\n0")&&!send("box\n3\n256\n0"));
    assert(send("box\n6\n125\n36")&&view().mask==1&&view().bg==6&&c3games::last==8);
    for(unsigned i=0;i<8;++i){
        assert(command(5,i,0)&&c3games::last==i&&view().bg==i/2&&(view().mask&(1u<<(i&~1u))));
    }
    assert(send("box\n3\n128\n0")&&send("box\n5\n7\n0")&&view().mask==128);
    assert(send("box\n0\n0\n0")&&mode==Fish);
}
static void tour(){
    using namespace c3modes;
    now=UINT32_MAX-9900;
    pond::rotationPlan.sceneMinutes=2;pond::rotationPlan.styleMinutes=1;
    resetTour(now);
    unsigned total=0;
    for(unsigned id=Fish;id<Slots;id++){
        if(!supported(id))continue;
        assert(mode==id);
        bool seen[boxtour::Round::capacity]={};
        const unsigned n=backgrounds(id)*styles();
        for(unsigned i=1;i<=n;i++){
            const unsigned pair=bgIndex()*styles()+styleIndex();
            assert(mode==id&&data.route.step==i&&pair<n&&!seen[pair]);
            if(mode==Fish)assert(pond::supportsScene(pond::scene)&&pond::supportsStyle(pond::style));
            ++total;seen[pair]=true;
            tick(now+=60000);
        }
    }
    assert(mode==Fish&&total==(expanded?204u:117u)&&data.route.step==1);
    boxKeys::Cycle keys;
    keys.single();assert(pond::action==pond::FEED);
    pond::action=pond::CRUISE;keys.twice();assert(pond::action==pond::FISHING);
}
int main(){
    care::init();pond::init(nullptr,123,nullptr);
    c3modes::load(prefs,true);c3modes::resume(now);
    controls();storage();
    if(c3modes::expanded)extended();
    tour();
    printf("PASS C3: %d modes, %d tour combinations, controls, BOOT, quiet, rollover, storage and retry\n",
        c3modes::expanded?9:6,c3modes::expanded?204:117);
    return 0;
}
