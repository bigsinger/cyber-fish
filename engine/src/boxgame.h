#pragma once
#include "boxversion.h"
#include "bundles.h"
#include "boxtour.h"
#include "skypick.h"
#include <string.h>
#include <esp_spi_flash.h>

// 只有动画线程修改这些状态。网络线程只读取快照。
// 各玩法按需解码活动图片，不把四兆像素常驻在 PSRAM。
namespace boxgame {
constexpr uint32_t address=0xb00000,limit=0x200000;
constexpr int count=180;
struct Block {uint32_t offset,bytes;uint16_t w,h;};
struct Archive {uint32_t magic,size,crc,total;Block images[count];};
static_assert(sizeof(Archive)==2176,"CBX1 layout");
static const Archive *art;
static uint16_t *images[count];
static spi_flash_mmap_handle_t mapping;
inline bool mount(){
    uint32_t header[4],size=0;
    if(esp_flash_get_size(esp_flash_default_chip,&size)!=ESP_OK||size<address+limit||
       esp_flash_read(esp_flash_default_chip,header,address,16)!=ESP_OK||
       header[0]!=0x31584243||header[1]<sizeof(Archive)||header[1]>limit||
       header[2]!=BOX_CRC||header[3]!=count)return false;
    const void *p=nullptr;
    if(spi_flash_mmap(address,header[1],SPI_FLASH_MMAP_DATA,&p,&mapping)!=ESP_OK)return false;
    auto *a=static_cast<const Archive*>(p);
    bool ok=esp_rom_crc32_le(0,(const uint8_t*)p+16,a->size-16)==a->crc;
    uint32_t at=sizeof(Archive);
    for(const auto &b:a->images){
        if(!b.bytes)continue;
        if(!b.w||!b.h||b.w>W||b.h>H||b.offset!=at||b.bytes>a->size-at){ok=false;break;}
        at+=b.bytes;
    }
    if(!ok||at!=a->size){spi_flash_munmap(mapping);return false;}
    art=a;return true;
}
static uint32_t cached;
static uint16_t *picture(unsigned id){
    if(!art||id>=count)return nullptr;
    const Block &b=art->images[id];
    if(!images[id]&&b.bytes){
        auto *p=sceneStorage::decode((const uint8_t*)art+b.offset,b.bytes,b.w*b.h*2,true);
        if(p){images[id]=(uint16_t*)p;cached+=b.w*b.h*2;}
    }
    return images[id];
}
static void drop(unsigned id){
    if(images[id]){
        const Block &b=art->images[id];
        cached-=b.w*b.h*2;free(images[id]);images[id]=nullptr;
    }
}
// 扩展主题和旧图集共享场景生命周期。换玩法后不再保留 115200 字节的底图。
static uint16_t *worldPixels=nullptr;
static int activeWorld=-1;
static void forgetWorld(){
    if(worldPixels){free(worldPixels);worldPixels=nullptr;cached-=W*H*2;}
    activeWorld=-1;
}
static void clear(){forgetWorld();for(int i=0;i<count;i++)drop(i);}
// 编号 0–3 和 5 保持旧值，4 在迁移旧汪队后交给草原。
enum Mode {Fish,Fireworks,Farm,Pets,Grass,Space,Market,City,Faith,ModeCount};
constexpr unsigned scenes[]={0,6,6,9,6,1,6,7,13};
static_assert(ModeCount==9,"mode catalog");
// box5 始终只有原来的九行。新包使用独立选择和 CBP2 Profile，避免覆盖任一原生存档。
constexpr unsigned Scene=packages::sceneMode;
static_assert(Scene==ModeCount,"extra mode follows native catalog");
static bool hasWorld(int m){return m==Pets||m==Grass||m==Market||m==City||m==Faith;}
// 返回应用内图号，-1/-2/-3 表示三种素色底图。供实机和预览共用。
static int worldId(int m,int bg){
    if(!hasWorld(m)||bg<0||bg>=scenes[m])return -3;
    const int total=scenes[m]-3;
    if(bg>=total)return total-bg-1;
    constexpr int faith[]={10,11,18,12,13,14,15,16,17,19};
    return m==Pets?20+bg:m==Faith?faith[bg]:(m==Grass?0:m==Market?3:6)+bg;
}
constexpr unsigned sizes[]={0,15,6,18,6,24,12,8,6};
// 图集保留透明边距。圣诞树的可见高度为 160，三款蛋糕的可见宽度分别为 80、120、160。
// 绘制使用整张图的宽度，摆放与触摸只使用可见区域。
constexpr uint8_t propWidths[]={184,45,39,42,45,42,114,134,178,56,72,76,36,47,62,54,72,87,38,56,78,96,144,192,96,144,192,96,144,192,64,64,130,122,114,104,104,120,108,98,208,186,164,212};
constexpr unsigned propCount=sizeof(propWidths)/sizeof(propWidths[0]);
constexpr unsigned firstCake=6;
struct Prop {uint8_t k,x,y;};
struct PropBounds {uint8_t x,y;};
constexpr PropBounds propBounds[]={{72,81},{21,21},{21,21},{21,21},{21,21},{21,21},{40,52},{60,61},{80,82},
    {28,28},{36,36},{38,38},{18,18},{24,24},{31,31},{27,16},{36,20},{44,23},
    {19,18},{28,22},{39,26},{48,40},{72,60},{96,80},
    {48,40},{72,60},{96,80},{48,40},{72,60},{96,80},{32,32},{32,32},
    {65,42},{61,40},{57,40},{52,38},{52,38},{60,43},{54,39},{49,46},
    {104,30},{93,29},{82,37},{106,26}};
static_assert(sizeof(propBounds)/sizeof(propBounds[0])==propCount&&propCount<=64,"prop hit map");
static_assert(sizeof(propBounds)/sizeof(propBounds[0])==propCount,"prop geometry");
static uint8_t propCenter(int v,int r){
    return uint8_t(v<r?r:v>W-r?W-r:v);
}
static Prop placed(unsigned k,int x,int y){
    return {uint8_t(k),propCenter(x,propBounds[k].x),propCenter(y,propBounds[k].y)};
}
// 给树冠、蜡烛两侧的透明区域留出空隙，重叠时可以点到下面的一层。
static bool propHit(const Prop &p,int x,int y){
    auto b=propBounds[p.k];
    int dx=abs(x-int(p.x)),dy=y-int(p.y);
    if(p.k>0&&p.k<firstCake)return dx*dx+dy*dy<22*22;
    if(dx>b.x||abs(dy)>b.y)return false;
    if(p.k>=9)return true;
    if(!p.k)return dx<=min(72,16+max(0,dy+65)*46/100);
    if(dy<-b.y/3)return dx<=(p.k==6?11:p.k==7?30:40);
    if(p.k==8&&dy<6)return dx<=50;
    return true;
}
// box1 至 box5 的每个玩法都只留三个位置。完整摆放跟随 cbp2 的玩法档。
constexpr unsigned placementLimit=9;
template<unsigned N> struct Placement {
    uint32_t mask;
    uint8_t bg,style,extra,num;
    Prop props[N];
    uint8_t pad[3];
};
using SavedSelection=Placement<3>;
using Selection=Placement<placementLimit>;
static_assert(sizeof(SavedSelection)==20,"box1..5 compatible slots");
struct Plot {uint8_t crop,age;};
template<unsigned N> struct SaveData {
    uint16_t version;
    uint8_t mode,fest;
    SavedSelection game[N];
    uint32_t pats[2],harvest;
    Plot plots[12];
    uint8_t star,tour,pad[2];
};
// box4 扩容轮换计数，兼容读取旧存档。首次修改才写新键，保留原始数据。
using OldSave=SaveData<6>;
using Save=SaveData<ModeCount>;
struct OldRecord {OldSave state;boxtour::Round route;uint32_t high[2];};
struct LegacyRecord {OldSave state;boxtour::LegacyRound route;uint32_t high[2];};
struct Record {Save state;boxtour::Round route;uint32_t high[2];};
static SkySet skySet(const Record &r){return {{r.state.game[Space].mask,r.high[0],r.high[1]}};}
static Record current,previous;
static Save &data=current.state;
static boxtour::Round &route=current.route;
static_assert(pond::sceneCount*pond::styleCount<=boxtour::Round::capacity,"tour bitmap capacity");
static bool writable,dirty,quiz;
static uint32_t saveAfter;
static SkySet starPool;
static bool skyMultiple(){return skySet(current).count()>1;}
static void setSky(const SkySet &set){
    data.game[Space].mask=set.bits[0];
    current.high[0]=set.bits[1];current.high[1]=set.bits[2];starPool={};
}
static float clockAt[ModeCount+1],nextAuto[ModeCount+1],effectAt[ModeCount+1],meteorAt,starAt,flashAt=-8,water[12],rainUntil,glowUntil;
static int action[ModeCount+1],focus[ModeCount+1],aimX[ModeCount+1],aimY[ModeCount+1],lit=-1;
static unsigned rnd(unsigned n){return n?esp_random()%n:0;}
static unsigned choices(unsigned i){return (1u<<sizes[i])-1;}
// 第 0 组保留旧版点缀的存档位置。运行时只放当前玩法实际摆放的道具。
static Selection activeDecor;
static Selection &decor(){return activeDecor;}
static SavedSelection sceneView;
static SavedSelection &view(){return data.mode==Scene?sceneView:data.game[data.mode];}
static float t(){return clockAt[data.mode];}
static int pick(uint32_t mask){
    if(!mask)return 0;
    unsigned n=rnd(__builtin_popcount(mask));
    while(n--)mask&=mask-1;
    return __builtin_ctz(mask);
}
static unsigned ripe(){
    unsigned n=0;for(auto &p:data.plots)n+=p.crop&&p.age>=100;return n;
}
// 自动互动只从已选的常驻元素中取角色。主动点击可做一次演示，不会改动勾选。
#ifndef CYBER_PLAY_ABI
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
#endif
static bool validSet(unsigned mode,unsigned mask){
    return mode<ModeCount&&mask<=choices(mode);
}
static bool valid(const Record &r){
    const auto &v=r.state;
    if(v.mode>=(v.version<5?6:ModeCount)||v.fest>5||v.star>=SkySet::size||
       ((v.version<5||skySet(r).count())&&!skySet(r).has(v.star))||r.high[1]>0xffffffu)return false;
    if(v.version>=2){
        const auto &d=v.game[Fish];
        if(v.tour>1||d.num>3||d.extra>1||d.mask>choices(Fireworks))return false;
        uint64_t seen=0;
        for(unsigned j=0;j<d.num;++j){
            const auto &p=d.props[j];
            if(p.k>=(v.version<4?firstCake:v.version<5?9:propCount)||p.x>=W||p.y>=H||(seen&(uint64_t(1)<<p.k)))return false;
            seen|=uint64_t(1)<<p.k;
        }
    }
    for(int i=1;i<(v.version<5?6:ModeCount);i++){
        const auto &g=v.game[i];
        if(((i!=Space||v.version<3)&&(v.version<5?(!g.mask||g.mask>(i==3?63u:i==4?255u:choices(i))):!validSet(i,g.mask)))||g.style>=3||g.bg>=(v.version<5?(i==Space?1:6):scenes[i])||g.extra>1||g.num>3||(i==Space&&g.num))return false;
        for(int j=0;j<g.num;j++)if(g.props[j].k>=firstCake||g.props[j].x>=W||g.props[j].y>=H)return false;
    }
    for(auto &p:v.plots)if(p.crop>6||p.age>100)return false;
    return true;
}
static void importState(Save &out,const OldSave &old){
    out.version=old.version;out.mode=old.mode;out.fest=old.fest;
    memcpy(out.game,old.game,sizeof(old.game));
    memcpy(out.pats,old.pats,sizeof(old.pats));out.harvest=old.harvest;
    memcpy(out.plots,old.plots,sizeof(old.plots));
    out.star=old.star;out.tour=old.tour;
}
static void begin(Preferences &prefs,bool nvs){
    data.version=5;
    for(int i=1;i<ModeCount;i++){
        auto &g=data.game[i];g.extra=1;g.mask=choices(i);
        effectAt[i]=-100;action[i]=-1;nextAuto[i]=3;
    }
    data.game[1].style=1;data.game[1].mask=0x7fcf; // 前四种与九种特效
    data.game[Pets].mask=0xc3;
    data.game[Market].mask=0x5c7;
    data.game[Faith].mask=9;
    data.star=12;
    for(int i=0;i<12;i++)data.plots[i]={uint8_t(1+i%6),uint8_t(i%4?15+i*6:100)};
    if(!mount()){Serial.println("CBX1 missing, aquarium only");return;}
    data.tour=1;
    Record saved=current;
    if(nvs&&prefs.isKey("box5")){
        if(prefs.getBytesLength("box5")==sizeof(saved)&&
           prefs.getBytes("box5",&saved,sizeof(saved))==sizeof(saved)&&
           saved.state.version==5&&valid(saved)){current=saved;writable=true;}
    }else if(nvs&&prefs.isKey("box4")){
        OldRecord old={};
        if(prefs.getBytesLength("box4")==sizeof(old)&&prefs.getBytes("box4",&old,sizeof(old))==sizeof(old)){
            importState(saved.state,old.state);
            memcpy(saved.high,old.high,sizeof(old.high));
            if(old.state.version==4&&valid(saved)){current=saved;writable=true;}
        }
    }else if(nvs&&(prefs.isKey("box3")||prefs.isKey("box2"))){
        const bool v3=prefs.isKey("box3");
        const char *key=v3?"box3":"box2";
        LegacyRecord legacy={};
        size_t length=v3?sizeof(legacy):offsetof(LegacyRecord,high);
        if(prefs.getBytesLength(key)==length&&prefs.getBytes(key,&legacy,length)==length&&
           legacy.state.version==(v3?3:2)){
            importState(saved.state,legacy.state);saved.route.restore(legacy.route);
            memcpy(saved.high,legacy.high,sizeof(saved.high));
            if(valid(saved)){current=saved;writable=true;}
        }
    }else if(nvs&&prefs.isKey("box1")){
        OldSave old={};
        if(prefs.getBytesLength("box1")==sizeof(old)&&
           prefs.getBytes("box1",&old,sizeof(old))==sizeof(old)&&old.version==1&&(importState(saved.state,old),valid(saved))){
            data=saved.state;data.version=2;data.tour=1;writable=true;
            // 当前主题已摆放的优先，其他主题依次补齐，保留坐标并按种类去重。
            auto &legacy=data.game[Fish];legacy={};
            uint64_t used=0;
            for(unsigned i=0;i<=Space;++i){
                const auto &g=old.game[i?i:old.mode];
                for(unsigned j=0;j<g.num&&legacy.num<3;++j){
                    const auto &p=g.props[j];
                    if(!(used&(uint64_t(1)<<p.k)))legacy.props[legacy.num++]=p;
                    used|=uint64_t(1)<<p.k;
                }
            }
            for(unsigned i=1;i<=Space;++i)data.game[i].num=0;
        }
    }else writable=nvs;
    if(data.version<3){
        setSky(SkySet::upgrade(data.game[Space].mask));
    }
    const auto &savedDecor=data.game[Fish];
    decor()={};decor().mask=savedDecor.mask;decor().extra=savedDecor.extra;
    decor().num=savedDecor.num;
    memcpy(decor().props,savedDecor.props,sizeof(savedDecor.props));
    // 保留旧存档的摆放顺序和有效坐标，仅将放大后会超出屏幕的道具移回边界。
    for(unsigned i=0;i<decor().num;++i){
        auto &p=decor().props[i];
        if(!p.k||p.k>=firstCake)p=placed(p.k,p.x,p.y);
    }
    if(data.version<5){
        auto &pets=data.game[Pets];const auto dogs=data.game[Grass];
        pets.mask|=dogs.mask<<6;
        data.pats[0]+=data.pats[1];data.pats[1]=0;
        if(data.mode==Grass){
            data.mode=Pets;pets.bg=dogs.bg+3;
            pets.style=dogs.style;pets.extra=dogs.extra;
        }else if(pets.bg>=3)pets.bg+=3;
        data.game[Grass]={};data.game[Grass].mask=choices(Grass);data.game[Grass].extra=1;
        route={};
    }
    data.version=5;
    // 旧版勾选仅限制下次播种，清除已取消的作物，避免隐藏地块还能收获。
    for(auto &p:data.plots)if(p.crop&&!(data.game[Farm].mask&(1u<<(p.crop-1))))p={};
    // 不修改烟花主题单独设置的演出列表。公共烟花复用图形、色彩与算法。
    // 兼容早期 box2 的独立开关。关闭时旧花型仅是预选，不能在升级后自动燃放。
    if(!decor().extra)decor().mask=0;
    decor().extra=decor().mask!=0;
    previous=current;starAt=12;meteorAt=.75f;
}
static void change(){if(!dirty)saveAfter=millis()+2400;dirty=true;}
static bool persist(Preferences &p,uint32_t now){
    if(!dirty||int32_t(now-saveAfter)<0)return true;
    auto &legacy=data.game[Fish];
    legacy.mask=decor().mask;legacy.extra=decor().extra;
    legacy.num=decor().num>3?3:decor().num;
    memcpy(legacy.props,decor().props,sizeof(legacy.props));
    Record saved=current;
    if(saved.state.mode==Scene)saved.state.mode=Fish; // 实际槽位在 cbp2 中
    if(!memcmp(&saved,&previous,sizeof(saved))){dirty=false;return true;}
    if(writable&&p.putBytes("box5",&saved,sizeof(saved))==sizeof(saved)){previous=saved;dirty=false;return true;}
    saveAfter=now+60000;return false;
}
// 鱼缸画风按照控制台的显示顺序遍历。
constexpr uint8_t looks[]={0,1,2,5,3,4,6,7,8};
static_assert(sizeof(looks)==pond::styleCount,"fish tour styles");
// 用户设置、互动和绘制仍使用稳定的原图号。自动巡游只遍历存在的图和三种素色。
static unsigned backgroundMask(){
#ifdef CYBER_NATIVE_PACKS
    if(data.mode==Pets||data.mode==Faith){
        const auto *m=packages::meta();
        if(m&&m->mode==data.mode&&m->artMask)return m->artMask|(7u<<(scenes[data.mode]-3));
    }
#endif
    return 0;
}
static unsigned rawBackgrounds(){return data.mode==Fish?pond::activeSceneCount():data.mode==Scene?scene3::spec().backgrounds:scenes[data.mode];}
static unsigned styles(){return data.mode==Fish?pond::styleCount:data.mode==Scene?scene3::spec().styles:3;}
static bool validBackground(unsigned bg){
    if(bg>=rawBackgrounds())return false;
    const unsigned bits=backgroundMask();
    return !bits||(bits&(1u<<bg));
}
static unsigned backgrounds(){
    const unsigned bits=backgroundMask();
    return bits?__builtin_popcount(bits):rawBackgrounds();
}
static unsigned backgroundId(){
    if(data.mode==Fish)return pond::scenePosition(pond::scene);
    const unsigned bits=backgroundMask();
    return bits?__builtin_popcount(bits&((1u<<view().bg)-1)):view().bg;
}
static unsigned backgroundAt(unsigned i){
    unsigned bits=backgroundMask();
    if(!bits)return i;
    while(bits&&i--){bits&=bits-1;}
    return bits?__builtin_ctz(bits):0;
}
static unsigned nextBackground(){return backgroundAt((backgroundId()+1)%backgrounds());}
static unsigned styleId(){
    if(data.mode!=Fish)return view().style;
    for(unsigned i=0;i<sizeof(looks);++i)if(looks[i]==pond::style)return i;
    return 0;
}
static void resetTour(uint32_t now){
    if(!data.tour)return;
    route.begin(data.mode,backgroundId(),styleId(),styles());
    pond::rotationPlan.sceneAt=pond::rotationPlan.styleAt=now;
    change();
}
static void resume(uint32_t now){
    if(!art||!data.tour)return;
    ascii::cycle=pond::rotationPlan.styles=true;
    if(!route.valid(data.mode,backgroundId(),styleId(),backgrounds(),styles()))resetTour(now);
}
static unsigned globalFire(unsigned kind,int x,int y);
static void drawGlobalFire(float elapsed);
static void clearGlobalFire();
static bool burstActive;
static uint32_t lastBurst,burstDuration;
static int lastKind=-1;
static void fireOne(uint32_t now){
    unsigned mask=decor().mask;
    if(!mask)return;
    if(lastKind>=0&&(mask&(mask-1)))mask&=~(1u<<lastKind);
    lastKind=pick(mask);
    burstDuration=globalFire(lastKind,64+rnd(113),65+rnd(35));
    burstActive=true;lastBurst=now;
}
static void beginEffects(){
    clearGlobalFire();burstActive=false;
    if(decor().extra)fireOne(millis());
}
static int showAction=-1;
static float showEnd;
static void resetShow();
struct Snapshot {
    Selection sel;
    SkySet sky;
    uint32_t pats,harvest;
    uint8_t mode,fest,star,ripe,tour;
    uint16_t step,total;
    bool quiz,ready,fx,burst;
    uint16_t fxMask,remain;
    float seconds,effect;
    int16_t aimX,aimY;
    int8_t action;
    bool dynamic;
    int8_t show,petTarget;
#ifdef CYBER_NATIVE_PACKS
    uint8_t bundle,sceneVars[4];
    elementink::Table palette;
    uint32_t refs[5],pulse;
    uint16_t duration;
    bool localActive,localAudio,localProp;
#endif
};
static void capture(Snapshot &s){
    const auto &v=view();
    s.sel.mask=v.mask;s.sel.style=v.style;s.sel.bg=v.bg;s.sel.extra=v.extra;
    s.sky=skySet(current);s.mode=data.mode;s.fest=data.fest;
    s.remain=s.mode==Fireworks&&showAction>=0&&showEnd>t()?uint16_t((showEnd-t())*1000):0;
    s.show=s.remain?showAction:-1;
#ifdef CYBER_NATIVE_PACKS
    s.bundle=packages::selected;s.palette=elementink::active;
    if(s.mode==Scene){
        for(unsigned i=0;i<3;i++)s.sceneVars[i]=uint8_t(scene3::player.vars[i]);
        s.sceneVars[3]=scene3::player.fault;
    }
    memcpy(s.refs,packages::refs(),sizeof(s.refs));
    s.remain=packages::remaining(millis());
    s.show=s.remain?packages::cue.action:-1;
    s.duration=packages::cue.duration;s.pulse=packages::cue.seq;
    s.localActive=packages::overlay();
    auto *pack=packages::meta();
    s.localAudio=pack&&pack->sound.bytes;s.localProp=pack&&pack->prop.bytes;
#endif
    s.fx=decor().extra;s.fxMask=decor().mask;s.burst=burstActive;
    if(s.mode==Fish){s.sel.mask=care::elementMask();s.sel.extra=0;}
    s.sel.num=decor().num;memcpy(s.sel.props,decor().props,sizeof(s.sel.props));
    s.tour=data.tour;s.step=data.tour?route.step:0;s.total=backgrounds()*styles();
    s.star=quiz||!s.sky.count()?255:data.star;s.quiz=quiz;s.ready=art!=nullptr;
    s.seconds=t();s.effect=effectAt[s.mode];s.action=action[s.mode];
    s.aimX=aimX[s.mode];s.aimY=aimY[s.mode];
    s.dynamic=!s.fest&&!s.fx&&!s.burst&&(lit<0||s.seconds-flashAt>=.84f);
    for(int i=0;i<s.sel.num;i++)if(s.sel.props[i].k<9)s.dynamic=false;
#ifdef CYBER_NATIVE_PACKS
    if(s.localActive)s.dynamic=false;
#endif
    s.petTarget=data.mode==Pets&&s.action==1?focus[Pets]:-1;
    s.pats=data.mode==Pets?data.pats[0]:0;
    s.harvest=data.harvest;s.ripe=ripe();
}
template<class Json> static void json(Json &j,const Snapshot &s){
    const auto &g=s.sel;
    j.append("\"game\":{\"tour\":%d,\"step\":%d,\"total\":%d,",s.tour,s.step,s.total);
#ifdef CYBER_NATIVE_PACKS
    if(!s.palette.empty()){
        char colors[elementink::limit+1];
        unsigned n=0;
        for(unsigned i=0;i<elementink::limit;++i){
            colors[i]=char('0'+s.palette.get(i));
            if(colors[i]!='0')n=i+1;
        }
        colors[n]=0;
        j.append("\"ink\":\"%s\",",colors);
    }
    j.append("\"bundle\":%u,\"refs\":[%u,%u,%u,%u,%u],\"duration\":%u,\"pulse\":%u,\"localActive\":%d,\"localAudio\":\"%s\",\"localProp\":\"%s\",",
        unsigned(s.bundle),unsigned(s.refs[0]),unsigned(s.refs[1]),unsigned(s.refs[2]),unsigned(s.refs[3]),
        unsigned(s.refs[4]),unsigned(s.duration),unsigned(s.pulse),s.localActive,s.localAudio?"主题音效":"",s.localProp?"主题点缀":"");
#endif
    if(s.mode==Scene)scene3::controls(j,s.bundle,s.sceneVars);
    else scene3::nativeControls(j,s.bundle);
    if(s.mode==Space)j.append("\"skyMasks\":[%u,%u,%u],",unsigned(s.sky.bits[0]),unsigned(s.sky.bits[1]),unsigned(s.sky.bits[2]));
    j.append("\"show\":%d,\"remain\":%d,",s.show,s.remain);
    j.append("\"fx\":%d,\"fxMask\":%u,\"burst\":%d,",s.fx,unsigned(s.fxMask),s.burst);
    j.append("\"mode\":%d,\"bg\":%d,\"style\":%d,\"mask\":%u,\"extra\":%d,\"fest\":%d,\"star\":%d,\"quiz\":%d,\"pats\":%u,\"harvest\":%u,\"ripe\":%d,\"ready\":%d,\"props\":[",
        s.mode,g.bg,g.style,unsigned(g.mask),g.extra,s.fest,s.star,s.quiz,unsigned(s.pats),unsigned(s.harvest),s.ripe,s.ready);
    for(int i=0;i<g.num;i++){
        const auto &p=g.props[i];j.append("%s[%u,%u,%u]",i?",":"",p.k,p.x,p.y);
    }
    j.append("]},");
}
static void skySelect(unsigned id){
    data.star=id;starAt=t()+packages::interval(12);quiz=false;
    starPool.set(id,false);
}
static void skyNext(){
    const auto set=skySet(current);
    if(set.count())skySelect(starPool.draw(set,data.star,esp_random()));
}
static void skyUpdate(const SkySet &set){
    setSky(set);
    if(!set.count()){quiz=false;glowUntil=0;}
    else if(!set.has(data.star))skyNext();
    else starAt=t()+12;
}
#ifdef CYBER_PLAY_ABI
namespace modules {
static bool prepare(unsigned slot);
static int call(int event,int a=0,int b=0,float dt=0);
}
#else
static void plant(int i){
    if(!data.game[Farm].mask)return;
    auto &p=data.plots[i];p.crop=1+pick(data.game[Farm].mask);p.age=5;water[i]=4;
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
#endif
static void start(int op,int x=120,int y=76,int target=-1);
static void tap(int x,int y);
static bool tapProp(int x,int y);
static void dropProp(int k){
    if(k<6)drop(38+k);
    else if(k<9)drop(144+k-firstCake);
}
static void changeBg(int i){
    auto &g=view();
    if(g.bg==i)return;
    if(hasWorld(data.mode)&&worldId(data.mode,i)<0)forgetWorld();
    if(data.mode<=Farm&&g.bg<3)drop((data.mode-1)*3+g.bg);
    if(data.mode==Pets&&g.bg<6)drop(6+g.bg);
    if(data.mode==City&&g.bg!=i){action[City]=-1;effectAt[City]=-100;}
    g.bg=i;
}
#ifdef CYBER_NATIVE_PACKS
#include "packplay.h"
#endif
// 只处理新置位的稳定编号。增删与配色不改画风、背景或自动轮换的计时。
static void addedElements(unsigned added,unsigned base=0){
    if(!added)return;
    if(data.mode==Fish){
        // 已经在缸里的鱼保持颜色。重新放入的鱼保留养成记录，换一个不同的色号。
        unsigned palette=(1u<<care::colorCount)-1;
        for(int i=0;i<care::data.count;++i){
            auto &p=care::data.tank[i];
            if(!(added&(1u<<p.species)))continue;
            const unsigned previous=1u<<p.color;
            if(!(palette&~previous))palette=(1u<<care::colorCount)-1;
            p.color=pick(palette&~previous);
            palette&=~(1u<<p.color);
        }
    }
    else {
        while(added){
            const unsigned id=base+__builtin_ctz(added);
            const unsigned prior=elementink::get(id);
            // 从其余色号抽一个。保留已移除元素的旧色号，以免重新添加又抽中同色。
            unsigned color=1+rnd(prior?6:7);
            if(prior&&color>=prior)++color;
            elementink::active.set(id,color);
            added&=added-1;
        }
#ifdef CYBER_NATIVE_PACKS
        if(packages::record&&packages::has(packages::selected)){
            packages::record->palette[packages::selected]=elementink::active;
            packages::dirty();
        }
#endif
    }
}
static bool command(unsigned op,unsigned a,unsigned b){
    if(data.mode==Fish&&op==3){
        const unsigned before=care::elementMask();
        if(b||!pond::selectElements(a))return false;
        addedElements(a&~before);
        ::changed();return true;
    }
    if(!art||op>15)return false;
    const int m=data.mode;
    auto &g=view();
    if(!op){
        if(a>=ModeCount)return false;
#ifdef CYBER_NATIVE_PACKS
        return packages::has(a)&&activate(a);
#else
        if(a!=m){
            resetShow();clear();data.mode=a;quiz=false;lit=-1;
            if(a==Space)starAt=t()+12;
            notes::setMode(a);beginEffects();
            resetTour(millis());
        }
#endif
    }else if(op==5){
        if(a>5)return false;
        if(data.fest)drop(43+data.fest);
        data.fest=a;
    }else if(op==11){
        if(a>1||b)return false;
        if(data.tour!=a){
            data.tour=a;
            if(a){
                ascii::cycle=pond::rotationPlan.styles=true;
                resetTour(millis());
            }
            ::changed();
        }
    }else if(op==13){
        if(b||a>choices(Fireworks))return false;
        bool startOrStop=!a||!decor().mask;
        decor().mask=a;
        decor().extra=a!=0;
        if(startOrStop)beginEffects();
    }else if(op==14){
        if(a||b||!decor().mask)return false;
        fireOne(millis());
        return true; // 单次试放不写存档
    }else if(op==12||(!m&&op!=7&&op!=8&&op!=9))return false;
    else switch(op){
        case 1:if(!validBackground(a)||m==Space)return false;changeBg(a);pond::rotationPlan.sceneAt=millis();resetTour(millis());break;
        case 2:if(a>=styles())return false;g.style=a;pond::rotationPlan.styleAt=millis();resetTour(millis());break;
        case 3:
            if(b||(m==Scene?(a>>scene3::spec().elements)!=0:!validSet(m,a)))return false;
            addedElements(a&~g.mask);
            if(m==Space)skyUpdate(SkySet{{a,0,0}}); // 兼容旧页面的 24 位指令
            else if(g.mask!=a){
                g.mask=a;
#ifdef CYBER_PLAY_ABI
                if(m==Farm)modules::call(playabi::Choose);
                if((m==Grass||m==Faith||m==Market)&&action[m]>=0&&!(modules::call(playabi::Pool)&(1u<<action[m]))){
#else
                if(m==Farm)chooseCrops(a);
                if((m==Grass||m==Faith||m==Market)&&action[m]>=0&&!(ambient(m,a)&(1u<<action[m]))){
#endif
                    effectAt[m]=-100;action[m]=-1;
                }
                if(m==Fireworks){resetShow();nextAuto[m]=t()+.1f;}
            }
            break;
        case 4:if(a>1)return false;g.extra=a;break;
        case 6:
            if(a>7||(m==Scene&&scene3::player.fault==2))return false;
            if(m==City){
                if(g.bg!=a/2){changeBg(a/2);resetTour(millis());}
            }
            start(a);break;
        case 7:
            if(a>=W||b>=H||(m==Scene&&scene3::player.fault==2))return false;
            if(!m){if(!tapProp(a,b))return false;}
            else tap(a,b);
            break;
        case 8:case 9:{
            if(a>=propCount)return false;
#ifdef CYBER_NATIVE_PACKS
            if((op==9||b==1)&&!packages::hasDecoration(a))return false;
#endif
            auto &g=decor();
            int j=0;while(j<g.num&&g.props[j].k!=a)++j;
            if(op==9){
                if(j==g.num||(b&255)>=W||(b>>8)>=H)return false;
                g.props[j]=placed(a,b&255,b>>8);
            }else if(b==2){
                for(unsigned k=0;k<g.num;k++)dropProp(g.props[k].k);
                g.num=0;
            }else if(b==0&&j<g.num){
                dropProp(a);
                --g.num;for(;j<g.num;j++)g.props[j]=g.props[j+1];
            }else if(b==1&&j==g.num&&j<int(placementLimit)){
                // 原有落点优先，再在九宫格内挑选遮挡最少的位置。大云团从天空向下排列。
                int cy=m==Farm?63:m==Fireworks?171:m==Space?125:175;
                int xs[]={m==Space?26:120,m==Space?211:47,m==Space?119:193,0,239,0,239};
                int best=1000000;Prop chosen{};
                auto r=propBounds[a];
                // 木柴与炭火初始落在底边，先居中，再尝试两端减小遮挡。摆放后允许自由拖动。
                const bool hearth=a>=21&&a<30;
                const bool clouds=a>=40&&a<44;
                for(int slot=0;slot<(hearth?3:clouds?7:16)&&best;++slot){
                    auto p=hearth?placed(a,slot==0?120:slot==1?0:239,239)
                          :clouds?placed(a,120,34+slot*29)
                          :slot<7?placed(a,xs[slot],slot<3?cy:slot<5?0:239)
                          :placed(a,40+(slot-7)%3*80,40+(slot-7)/3*80);
                    int score=0;
                    for(int k=0;k<g.num;k++){
                        auto q=g.props[k];auto s=propBounds[q.k];
                        score+=max(0,r.x+s.x+4-abs(p.x-q.x))*max(0,r.y+s.y+4-abs(p.y-q.y));
                    }
                    if(score<best){best=score;chosen=p;}
                }
                g.props[g.num++]=chosen;
            }else if(b>1||(b==1&&j>=int(placementLimit)))return false;
            break;
        }
        case 10:{
            if(m!=Space||a>=SkySet::size||b)return false;
            auto set=skySet(current);
            if(!set.has(a)){set.set(a,true);setSky(set);addedElements(1,a);}
            skySelect(a);break;
        }
        case 15:{
            const auto before=skySet(current);
            auto set=before;
            if(m!=Space||!set.group(a,b))return false;
            for(unsigned i=0;i<3;++i)addedElements(set.bits[i]&~before.bits[i],i*32);
            skyUpdate(set);break;
        }
        default:return false;
    }
    change();return true;
}
static void tick(uint32_t now,bool holdRotation=false){
    if(burstActive&&now-lastBurst>=burstDuration){burstActive=false;clearGlobalFire();}
    if(decor().extra&&!burstActive&&now-lastBurst>=6000u)fireOne(now);
    if(holdRotation)return;
    if(data.tour){
        auto &p=pond::rotationPlan;
        if(route.mode!=data.mode||route.scene!=backgroundId()||route.style!=styleId())resetTour(now);
        const auto due=boxtour::due(now,p.sceneAt,p.styleAt,p.sceneMinutes,p.styleMinutes,data.mode==Space);
        if(!due.scene&&!due.style)return;
        if(!route.advance(backgrounds(),styles(),due.scene,due.style)){
            // 与手选共用一条切换路径，释放旧图块并切换跟随提示。
            pond::showcase=0;
#ifdef CYBER_NATIVE_PACKS
            unsigned next=packages::nextSlot(packages::selected);
            if(next==packages::selected)resetTour(now);
            else activate(next);
#else
            command(0,(data.mode+1)%ModeCount,0);
#endif
            return;
        }
        if(data.mode==Fish){
            pond::setScene(pond::sceneIdAt(route.scene));pond::style=looks[route.style];::changed();
        }else{
            if(view().bg!=backgroundAt(route.scene))changeBg(backgroundAt(route.scene));
            view().style=route.style;
        }
        change();return;
    }
    if(!data.mode){pond::rotationPlan.tick(now);return;}
    auto &p=pond::rotationPlan;auto &g=view();
    if(ascii::cycle&&now-p.sceneAt>=p.sceneMinutes*60000u){
        p.sceneAt=now;if(data.mode!=Space){changeBg(nextBackground());change();}
    }
    if(p.styles&&now-p.styleAt>=p.styleMinutes*60000u){
        p.styleAt=now;g.style=(g.style+1)%styles();change();
    }
}
} // namespace boxgame
#include "boxdraw.h"
