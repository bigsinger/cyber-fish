#pragma once
#include "boxtour.h"

#if !defined(FISH_C3) || !defined(CYBERBOX_C3) || defined(CYBERBOX_S3) || defined(FISH_8266)
#error "C3 multi-mode profile required"
#endif

namespace c3games {
static void trigger(unsigned op,int x,int y);
static void reset();
}

// 基础版和扩展版共用 S3 的玩法编号和同一份存档。基础版保留未开放玩法的选择。
namespace c3modes {
enum Mode : uint8_t {Fish,Fireworks,Farm,Pets,Grass,Space,Market,City,Faith,Slots};
constexpr uint8_t counts[Slots]={0,15,6,18,6,24,12,8,6};
constexpr uint8_t scenes[Slots]={0,6,6,9,6,1,6,7,13};
#if defined(CYBERBOX_C3_EXPANDED) && CYBERBOX_C3_EXPANDED
constexpr bool expanded=true;
#else
constexpr bool expanded=false;
#endif
constexpr uint8_t fishScenes[]={19,20,21,22,23,4,5,6,7,8,9,10,11,12
#if FISH_EXTRA
    ,24,25,26,27
#endif
};
constexpr uint8_t fishStyles[]={2,5,4
#if FISH_EXTRA
    ,6,7,8
#endif
};
static_assert(sizeof(fishScenes)*sizeof(fishStyles)<=boxtour::Round::capacity,"C3 tour capacity");
struct View {uint32_t mask;uint8_t bg,style,extra;};
struct Record {
    uint8_t version,mode,tour,reserved;
    View selections[Slots];
    boxtour::Round route;
};
static_assert(sizeof(Record)==120,"C3 modes v1");
static Record data;
static uint8_t &mode=data.mode;
static View &view(){return data.selections[mode];}
static bool pending;
static void update(){pending=true;::changed();}
static bool supported(unsigned id){return id<Slots&&(expanded||(id!=Pets&&id!=City&&id!=Faith));}
static unsigned backgrounds(unsigned id){return id==Fish?sizeof(fishScenes):scenes[id];}
static unsigned styles(){return mode==Fish?sizeof(fishStyles):3;}
static bool valid(const Record &r){
    if(r.version!=1||r.mode>=Slots||r.tour>1)return false;
    for(unsigned i=1;i<Slots;i++){
        const auto &v=r.selections[i];
        if(v.bg>=backgrounds(i)||v.style>=3||v.extra>1||v.mask>=(1u<<counts[i]))return false;
    }
    return true;
}
constexpr char key[]="c3-modes-v1";
template<class Storage> static void load(Storage &p,bool nvs){
    pending=false;
    if(nvs&&p.getBytesLength(key)==sizeof(data)&&p.getBytes(key,&data,sizeof(data))==sizeof(data)&&valid(data)){
        if(!supported(mode)){mode=Fish;data.route={};}
        return;
    }
    data={};data.version=1;data.tour=1;
    for(unsigned i=1;i<Slots;i++){
        auto &v=data.selections[i];
        v.extra=1;v.mask=(1u<<counts[i])-1;
    }
    data.selections[Pets].mask=0xc3;
    data.selections[Market].mask=0x5c7;
    data.selections[Faith].mask=9;
}
template<class Storage> static bool save(Storage &p){
    if(!pending)return true;
    if(p.putBytes(key,&data,sizeof(data))!=sizeof(data))return false;
    pending=false;return true;
}
template<size_t N> static unsigned indexOf(const uint8_t (&ids)[N],int id){
    for(unsigned i=0;i<N;i++)if(ids[i]==id)return i;
    return 0;
}
static unsigned bgIndex(){return mode==Fish?indexOf(fishScenes,pond::scene):view().bg;}
static unsigned styleIndex(){return mode==Fish?indexOf(fishStyles,pond::style):view().style;}
static void resetTour(uint32_t now){
    if(!data.tour)return;
    data.route.begin(mode,bgIndex(),styleIndex(),styles());
    pond::rotationPlan.sceneAt=pond::rotationPlan.styleAt=now;
    update();
}
static void resume(uint32_t now){
    if(mode!=Fish)c3games::reset();
    if(!data.tour)return;
    ascii::cycle=pond::rotationPlan.styles=true;
    if(!data.route.valid(mode,bgIndex(),styleIndex(),backgrounds(mode),styles()))resetTour(now);
}
static void enter(unsigned id,uint32_t now){
    if(id==mode)return;
    mode=id;
    if(mode!=Fish)c3games::reset();
    pond::rotationPlan.sceneAt=pond::rotationPlan.styleAt=now;
    resetTour(now);update();
}
// HTTP 线程只校验与当前玩法无关的范围。动画线程再按此刻的玩法校验。
static bool validCommand(unsigned op,unsigned a,unsigned b){
    if(op==6)return a<W&&b<H;
    if(b)return false;
    switch(op){
        case 0:return supported(a);
        case 1:return a<(expanded?13u:6u);
        case 2:return a<3;
        case 3:return a<0x1000000;
        case 4:case 7:return a<=1;
        case 5:return a<8;
        default:return false;
    }
}
static void background(unsigned id){
    view().bg=id;
    if(expanded&&mode==City)c3games::reset();
}
// 城市场景一组两种载具。互动时确保当前站点至少有一种载具能进出。
static void cityTraffic(unsigned pair){
    if(!(view().mask&(3u<<pair))){view().mask|=1u<<pair;update();}
}
static bool command(unsigned op,unsigned a,unsigned b){
    if(!validCommand(op,a,b))return false;
    const uint32_t now=millis();
    if(!op){enter(a,now);return true;}
    if(op==7){
        if(data.tour!=a){
            data.tour=a;
            if(a){ascii::cycle=pond::rotationPlan.styles=true;resetTour(now);}
            update();
        }
        return true;
    }
    if(mode==Fish)return false;
    auto &v=view();
    switch(op){
        case 1:
            if(a>=backgrounds(mode))return false;
            if(v.bg==a)return true;
            background(a);pond::rotationPlan.sceneAt=now;resetTour(now);break;
        case 2:
            if(v.style==a)return true;
            v.style=a;pond::rotationPlan.styleAt=now;resetTour(now);break;
        case 3:
            if(a>=(1u<<counts[mode]))return false;
            if(v.mask==a)return true;
            v.mask=a;break;
        case 4:if(v.extra==a)return true;v.extra=a;break;
        case 5:
            if(expanded&&mode==City){
                if(v.bg!=a/2){
                    background(a/2);pond::rotationPlan.sceneAt=now;resetTour(now);update();
                }
                cityTraffic(a&~1u);
            }
            c3games::trigger(a,120,120);return true;
        case 6:
            if(expanded&&mode==City)cityTraffic(v.bg<4?2*v.bg:0);
            c3games::trigger(8,pond::mirror?W-1-a:a,b);return true;
        default:return false;
    }
    update();return true;
}
static void tick(uint32_t now){
    auto &p=pond::rotationPlan;
    if(!data.tour){
        if(mode==Fish){p.tick(now);return;}
        auto &v=view();
        if(ascii::cycle&&mode!=Space&&now-p.sceneAt>=p.sceneMinutes*60000u){
            p.sceneAt=now;background((v.bg+1)%backgrounds(mode));update();
        }
        if(p.styles&&now-p.styleAt>=p.styleMinutes*60000u){
            p.styleAt=now;v.style=(v.style+1)%3;update();
        }
        return;
    }
    auto &r=data.route;
    if(r.mode!=mode||r.scene!=bgIndex()||r.style!=styleIndex())resetTour(now);
    const auto due=boxtour::due(now,p.sceneAt,p.styleAt,p.sceneMinutes,p.styleMinutes,mode==Space);
    if(!due.scene&&!due.style)return;
    if(!r.advance(backgrounds(mode),styles(),due.scene,due.style)){
        unsigned next=mode;
        do {next=(next+1)%Slots;}while(!supported(next));
        pond::showcase=0;
        enter(next,now);return;
    }
    if(mode==Fish){pond::setScene(fishScenes[r.scene]);pond::style=fishStyles[r.style];}
    else {if(view().bg!=r.scene)background(r.scene);view().style=r.style;}
    update();
}
struct Snapshot {View selection;uint8_t mode,tour;uint16_t step,total;};
static void capture(Snapshot &s){
    s.selection=view();s.mode=mode;s.tour=data.tour;
    s.step=data.tour?data.route.step:0;s.total=backgrounds(mode)*styles();
}
template<class Json> static void json(Json &j,const Snapshot &s){
    const auto &v=s.selection;
    j.append("\"game\":{\"mode\":%u,\"bg\":%u,\"style\":%u,\"mask\":%u,\"extra\":%u,\"tour\":%u,\"step\":%u,\"total\":%u},",
        unsigned(s.mode),unsigned(v.bg),unsigned(v.style),unsigned(v.mask),unsigned(v.extra),
        unsigned(s.tour),unsigned(s.step),unsigned(s.total));
}
}
