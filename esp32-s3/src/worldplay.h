#pragma once
// /world 的浏览器端适配层。用实机快照替代数据库和事件调度，绘制仍调用实机函数。
#include "worldwire.h"
struct Tile {int w,h;uint16_t *pixels;};
static struct {Tile images[147];} directory;
static auto *art=&directory;
static uint16_t *picture(unsigned id){return id<147?directory.images[id].pixels:nullptr;}
static uint16_t atlas[farmPixels],festive[W*H],items[3][184*184],spark[22*18];
OUT(farmAddress) void *farmAddress(){
    auto *p=atlas;
    for(auto tile:farmTiles){
        directory.images[tile.id]={tile.w,tile.h,p};
        p+=tile.w*tile.h;
    }
    return atlas;
}
OUT(spriteAddress) void *spriteAddress(int id,unsigned slot,unsigned bytes){
    if(slot>=3)return nullptr;
    const int n=id==38?184:id>=39&&id<=43?80:id>=44&&id<=48?W:
                id==144?114:id==145?134:id==146?178:0;
    int w=id==140?22:n,h=id==140?18:n;
    if(!w||bytes!=unsigned(w*h*2))return nullptr;
    auto *p=id==140?spark:n==W?festive:items[slot];
    directory.images[id]={w,h,p};return p;
}
#include "boxsprite.h"
static float water[12],rainUntil;
#include "boxfarm.h"

static constexpr int firstCake=6;
struct PropBounds {uint8_t x,y;};
constexpr PropBounds propBounds[]=WORLD_PROP_RANGES;
constexpr uint8_t propWidths[]=WORLD_PROP_WIDTHS;
static int propCenter(int v,int r){return bounded(v,r,H-r);}
struct Prop {uint8_t k,x,y;};
static struct {int num;Prop props[3];} placed;
static auto &decor(){return placed;}
static float flashAt;
static int lit=-1;
#include "festspan.h"
#include "boxstatic.h"
static bool hasDecor(){return data.fest||decor().num;}
static bool burstActive;
static FireStage overlay;
static DecorFrame decorState;
static float sampled;
static void drawProps(uint32_t a,uint32_t b,uint32_t c){
    const uint32_t propsAt[]={a,b,c};
    placed.num=0;
    for(auto item:propsAt)if(item&&(item&255)<30){
        placed.props[placed.num++]={uint8_t(item),uint8_t(item>>8),uint8_t(item>>16)};
    }
    if(burstActive){
        bool water=data.mode==Fireworks&&view().bg<3;
        drawStage(overlay,decorState.time+(t()-sampled),data.mode!=Fish&&view().bg==4,water,
                  water&&view().extra,decorState.style);
    }
    if(data.fest)festival(t(),data.mode==Space);
    if(placed.num)props(t(),data.mode==Space);
}

#include "skyart.h"
struct SkyFigure {uint8_t dots[78];char paths[64];uint8_t count;};
static struct {SkyFigure figure;const SkyFigure& operator[](int)const{return figure;}} skyFigures;
OUT(figureAddress) void *figureAddress(){return &skyFigures.figure;}
OUT(captionAddress) void *captionAddress(){return mask;}
static SpaceFrame::Tail trails[28];
static bool quiz;
static int current;
static float starAt,glowUntil;
static bool skyMultiple(){return true;}
static struct {int count()const{return current;}} visible;
static auto &skySet(int){return visible;}
namespace pond {static bool autoPlay;}
namespace widgets {
static struct {uint8_t mask,pos[3];} config;
static bool on(int i){return config.mask&(1<<i);}
}
#include "boxsky.h"

// 以字节为单位读入，避免不同平台对齐规则和越界读取。长度已经在 JS 检查。
alignas(4) static uint8_t payload[sizeof(SpaceFrame)+sizeof(DecorFrame)+sizeof(FirePacket)];
OUT(extrasAddress) void *extrasAddress(){return payload;}
OUT(setExtras) int setExtras(int mode,unsigned flags,int ms){
    const uint8_t *p=payload;
    if(mode==Fireworks)p+=sizeof(FirePacket);
    if(mode==Farm){
        FarmFrame f;memcpy(&f,p,sizeof f);p+=sizeof f;
        if(f.magic!=0x314d5246)return 0;
        rainUntil=f.rain;focus[Farm]=f.focus;
        for(unsigned i=0;i<12;i++){
            if(f.plots[2*i]>6||f.plots[2*i+1]>100)return 0;
            data.plots[i]={f.plots[2*i],f.plots[2*i+1]};
            water[i]=(f.wet>>i)&1;
        }
    }else if(mode==Space){
        SpaceFrame f;memcpy(&f,p,sizeof f);p+=sizeof f;
        if(f.magic!=0x31594b53||f.star>=88)return 0;
        data.star=f.star;quiz=f.quiz;pond::autoPlay=f.fade;current=f.visible;
        starAt=f.starAt;glowUntil=f.glowUntil;nightsky::entered=f.entered;
        widgets::config.mask=f.mask;memcpy(widgets::config.pos,f.pos,3);
        memcpy(trails,f.trails,sizeof trails);
    }
    lit=-1;data.fest=0;burstActive=false;
    if(flags&2){
        auto &d=decorState;
        memcpy(&d,p,sizeof d);p+=sizeof d;
        if(d.magic!=0x31524344||d.fest>5||d.style>2||d.burst!=((flags>>2)&1))return 0;
        data.fest=d.fest;lit=d.lit==255?-1:d.lit;flashAt=d.flash;sampled=ms*.001f;
        if(d.burst){
            FirePacket state;memcpy(&state,p,sizeof state);
            if(!state.unpack(overlay))return 0;
            burstActive=true;
        }
    }
    return 1;
}
