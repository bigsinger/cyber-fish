// run.py 把固件实际使用的存档和命令代码插入下方。只替代硬件、绘图和时间。
#define CYBERBOX_S3 1
#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstddef>
#include <algorithm>
#ifdef _MSC_VER
#include <intrin.h>
static int __builtin_popcount(unsigned v){return __popcnt(v);}
static int __builtin_ctz(unsigned v){unsigned long index=0;_BitScanForward(&index,v);return (int)index;}
#endif
#include "swim.h"
#include "boxtour.h"
#include "skypick.h"
using std::min;
using std::max;
static uint32_t clockMs;
static uint32_t millis(){return clockMs;}
static uint32_t esp_random(){return 1234;}
static void changed(){}
static struct {void println(const char*){}} Serial;
struct Preferences {
    const char *key;
    size_t length;
    unsigned char bytes[512];
    bool isKey(const char *name){return key&&!strcmp(name,key);}
    size_t getBytesLength(const char *name){return isKey(name)?length:0;}
    size_t getBytes(const char *name,void *out,size_t n){
        assert(isKey(name)&&length==n);memcpy(out,bytes,n);return n;
    }
    size_t putBytes(const char *name,const void *src,size_t n){
        assert(n<=sizeof(bytes));memcpy(bytes,src,n);length=n;key=name;return n;
    }
};
// 没有挂载 ZIP 时使用默认轮换间隔。动态场景只提供此次模拟包的规格。
namespace packages {
constexpr uint8_t sceneMode=9;
static float interval(float fallback){return fallback;}
}
namespace scene3 {
struct Spec {unsigned backgrounds,styles,elements;};
static Spec spec(){return {2,3,5};}
static struct {unsigned fault;} player;
}
namespace boxgame {
static const void *art=&clockMs;
static bool mount(){return true;}
static void drop(unsigned){}
static void clear(){}
static void forgetWorld(){}
static void fishOverlay(float){}
// INSERT_BOXGAME
static void resetShow(){}
static unsigned globalFire(unsigned,int,int){return 100;}
static void clearGlobalFire(){}
static void tap(int,int){}
static bool tapProp(int,int){return false;}
static void start(int op,int,int,int){action[data.mode]=op;}
}
using namespace boxgame;
static void reboot(Preferences &p){
    current={};previous={};dirty=writable=false;
    begin(p,true);
    assert(writable&&data.version==5&&valid(current));
    resume(millis());
    assert(route.valid(data.mode,backgroundId(),styleId(),backgrounds(),styles()));
}
static void migrate(unsigned version,unsigned active,unsigned bg){
    LegacyRecord old={};
    auto &s=old.state;
    s.version=version;s.mode=active;s.tour=1;s.star=6;s.harvest=53;
    s.pats[0]=4;s.pats[1]=9;
    const unsigned masks[]={0,0x101,1,0x21,0x85,0xffffff};
    for(int i=1;i<=Space;i++)s.game[i].mask=masks[i];
    s.game[3].style=1;s.game[4].style=2;s.game[active].bg=bg;
    auto &d=s.game[version==1?active:0];
    d.num=1;d.props[0]={1,42,68};
    if(version>1){d.mask=33;d.extra=1;}
    if(version>=3){old.high[0]=1;old.high[1]=1;}
    old.route.scene=5;old.route.style=1;old.route.step=1;
    old.route.mode=active;old.route.visited[0]=1u<<16;
    Preferences p={};
    switch(version){
        case 1:p.putBytes("box1",&s,sizeof(s));break;
        case 2:p.putBytes("box2",&old,offsetof(LegacyRecord,high));break;
        case 3:p.putBytes("box3",&old,sizeof(old));break;
        case 4:{
            OldRecord last={};last.state=s;
            last.route.restore(old.route);memcpy(last.high,old.high,sizeof(last.high));
            p.putBytes("box4",&last,sizeof(last));break;
        }
    }
    reboot(p);
    assert(data.mode==Pets&&view().mask==(0x21u|(0x85u<<6)));
    assert(view().bg==(active==4||bg>=3?bg+3:bg));
    assert(view().style==(active==4?2:1));
    assert(data.pats[0]==13&&!data.pats[1]&&data.harvest==53);
    assert(skySet(current).count()==(version<3?88:26));
    assert(data.game[Grass].mask==choices(Grass)&&!data.game[Grass].bg);
    assert(decor().num==1&&decor().props[0].k==1&&decor().props[0].x==42);
    assert(decor().mask==(version>1?33:0));
    assert(route.step==1);
    // 首次改动才保存到新键，断电重启后旧的 4 号玩法不能再次合并进萌宠。
    assert(command(0,Grass,0)&&command(1,2,0));
    assert(persist(p,clockMs+60000)&&p.isKey("box5"));
    reboot(p);
    assert(data.mode==Grass&&view().bg==2&&data.game[Pets].mask==(0x21u|(0x85u<<6)));
}
static void tour(){
    Preferences p={};clockMs=UINT32_MAX-5000;
    reboot(p);assert(data.mode==Fish);
    pond::rotationPlan.sceneMinutes=pond::rotationPlan.styleMinutes=1;
    const unsigned count[]={27,6,6,9,6,1,6,7,13};
    static_assert(sizeof(count)/sizeof(*count)==ModeCount,"update tour coverage");
    for(unsigned mode=0;mode<ModeCount;++mode){
        assert(data.mode==mode&&backgrounds()==count[mode]);
        bool seen[boxtour::Round::capacity]={};
        const unsigned total=count[mode]*styles();
        for(unsigned i=0;i<total;++i){
            Snapshot s={};capture(s);
            assert(s.mode==mode&&s.step==i+1&&s.total==count[mode]*styles());
            unsigned id=backgroundId()*styles()+styleId();
            assert(id<s.total&&!seen[id]);seen[id]=true;
            if(!mode)assert(!pond::retiredScene(pond::scene));
            if(i==1){assert(persist(p,clockMs));reboot(p);}
            clockMs+=60000;tick(clockMs);
        }
    }
    assert(data.mode==Fish&&route.step==1);
    assert(!command(0,ModeCount,0)&&command(0,Market,0));
    assert(command(3,0xf,0)&&command(3,64,0)&&command(3,0x7c3,0));
    for(unsigned m=0;m<ModeCount;m++){
        assert(command(0,m,0));
        if(m==Space){
            assert(command(15,6,0)&&!skySet(current).count()&&valid(current));
            assert(persist(p,clockMs+60000));reboot(p);
            assert(!skySet(current).count()&&command(15,6,1)&&skySet(current).count()==88);
        }else{
            unsigned full=m==Fish?0xffffff:choices(m);
            assert(command(3,0,0)&&valid(current));
            Snapshot s={};capture(s);assert(!s.sel.mask);
            if(m==Farm)for(auto a:data.plots)assert(!a.crop);
            assert(command(3,full,0)&&!command(3,full+1,0)&&valid(current));
            capture(s);assert(s.sel.mask==full);
            if(m==Farm){
                unsigned represented=0;
                for(auto a:data.plots)if(a.crop)represented|=1u<<(a.crop-1);
                assert(represented==full);
            }
        }
    }
    for(unsigned m:{Market,Grass,Faith}){
        assert(!ambient(m,0)&&ambient(m,choices(m))==127);
        assert(command(0,m,0)&&command(3,0,0));
        // 空选仍可手动试一次，但不能自动改动选择。
        assert(command(6,3,0)&&!view().mask);
    }
    assert(ambient(Grass,8)==0x69&&ambient(Faith,8)==0x12);
    assert(command(0,City,0));
    for(unsigned i=0;i<8;++i)assert(command(6,i,0)&&view().bg==i/2&&action[City]==int(i));
    assert(command(0,Faith,0)&&command(1,12,0)&&!command(1,13,0));
    assert(valid(current));
}
static void standalone(){
    Preferences p={};
    reboot(p);
    assert(command(0,Grass,0)&&persist(p,clockMs+60000));
    data.mode=Scene;
    assert(backgrounds()==2&&styles()==3);
    assert(command(1,1,0)&&!command(1,2,0));
    assert(command(2,2,0)&&!command(2,3,0));
    assert(command(3,31,0)&&!command(3,32,0));
    assert(command(6,7,0)&&action[Scene]==7&&command(7,1,1));
    scene3::player.fault=2;
    assert(!command(6,0,0)&&!command(7,1,1));
    scene3::player.fault=0;
    // 动态槽位由独立档案管理。旧版 box5 存档必须仍然是九行原生玩法。
    assert(persist(p,clockMs+60000)&&p.isKey("box5"));
    reboot(p);
    assert(data.mode==Fish);
}
int main(){
    static uint16_t base[W*H],night[W*H];
    care::init();pond::init(base,71,night);
    for(unsigned v=1;v<=4;++v)for(unsigned m=3;m<=4;++m)for(unsigned bg=0;bg<6;++bg)migrate(v,m,bg);
    tour();standalone();
    puts("PASS box1..4 to box5, 48 migrations, 9 modes, 405 tour steps, selection limits and reboot");
}
