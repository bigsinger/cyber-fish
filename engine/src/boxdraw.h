#pragma once
namespace boxgame {
#if defined(__GNUC__) && defined(__XTENSA__)
#pragma GCC push_options
#pragma GCC optimize ("O2")
#endif
static constexpr float tau=6.2831853f;
static float squareF(float x){return x*x;}
static int bounded(int x,int lo,int hi){return x<lo?lo:x>hi?hi:x;}
static float unit(float x){return x<0?0:x>1?1:x;}
static void dot(int x,int y,int radius,uint16_t color,int alpha=255){
    for(int j=-radius;j<=radius;j++)for(int i=-radius;i<=radius;i++)
        if(i*i+j*j<=radius*radius)blend(x+i,y+j,color,alpha);
}
static void line(int x,int y,int X,int Y,uint16_t c,int a=255){
    int dx=abs(X-x),dy=abs(Y-y),n=max(dx,dy);
    const int sx=x<X?1:-1,sy=y<Y?1:-1;
    int u=0,v=0;
    for(int k=0;k<=n;k++){
        blend(x,y,c,a);
        if((u+=dx)>=n){u-=n;x+=sx;}
        if((v+=dy)>=n){v-=n;y+=sy;}
    }
}
#include "boxsprite.h"
// 当前玩法包只解码一张底图。HTTP 预览读取同一压缩块。
static bool worldBackdrop(int index){
#ifdef CYBER_SCENE_SPANS
    static int plateGeneration=0;
#endif
    if(index<0||index>=26)return false;
    if(activeWorld!=index){
        if(!worldPixels){
            worldPixels=static_cast<uint16_t*>(ps_malloc(W*H*2));
            if(!worldPixels)return false;
            cached+=W*H*2;
        }
        unsigned length=0;
        auto *packed=packages::image(packages::selected,view().bg,length);
        bool ok=packed&&sceneStorage::inflateInto(packed,length,reinterpret_cast<uint8_t*>(worldPixels),W*H*2,true);
        free(packed);
        if(!ok){
            forgetWorld();return false;
        }
        activeWorld=index;
#ifdef CYBER_SCENE_SPANS
        // 同一槽位更新、同名背景换包也要失效。只把独立副本交给显示任务。
        plateGeneration=plateGeneration<=-2147483647?-1:plateGeneration-1;
#endif
    }
#ifdef CYBER_SCENE_SPANS
    if(data.mode==Scene&&scene3::spans.data&&frameprep::current){
        auto &plate=*frameprep::current;
        if(!plate.copy)plate.copy=static_cast<uint16_t*>(ps_malloc(W*H*2));
        if(plate.prepare(plateGeneration,worldPixels,W*H*2))return true;
    }
#endif
    memcpy(canvas,worldPixels,W*H*2);
    return true;
}
static void background(){
    const auto &g=view();const int m=data.mode;
    const int total=scenes[m]-3;
    if(hasWorld(m)&&g.bg<total&&worldBackdrop(worldId(m,g.bg)))return;
    if(m<=Pets&&g.bg<total){
        const unsigned id=3*(m-1)+g.bg;
        auto *p=picture(id);
        if(p&&art->images[id].w==W&&art->images[id].h==H){memcpy(canvas,p,W*H*2);return;}
    }
    const uint16_t c=m==Space||g.bg==total+2?0:g.bg==total+1?65535:rgb(9,35,52);
#if defined(CYBERBOX_S3) && defined(CONFIG_IDF_TARGET_ESP32S3) && defined(__XTENSA__)
    if(m==Space&&!c&&frameprep::current&&frameprep::current->black())return;
#endif
    if(!c||c==65535)memset(canvas,c&255,W*H*2);
    else for(int i=0;i<W*H;i++)canvas[i]=c;
    if(m==Farm)for(int i=0;i<12;i++)sprite(134,49+i%4*46,138+i/4*32);
}
// 装饰共享同一套位置。与网页拖动使用相同的未镜像场景坐标，后绘制的点缀优先命中。
static bool tapProp(int x,int y){
    const auto &g=decor();
    for(int j=g.num-1;j>=0;j--){
        const auto &p=g.props[j];
        if(propHit(p,x,y)){
            lit=p.k;flashAt=t();
            return true;
        }
    }
    return false;
}
#include "festspan.h"
#include "boxstatic.h"
static bool hasDecor(){return data.fest||decor().num||packages::overlay();}
static void drawDecor(){
    if(!art)return;
    const bool sky=data.mode==Space;
    if(data.fest)festival(t(),sky);
    if(decor().num)props(t(),sky);
    if(packages::overlay()){
        int y0=50+int(4*sinf(t()*3));
        for(int y=0;y<64;y++)for(int x=0;x<64;x++){
            uint16_t c=packages::privateArt[y*64+x];
            if(c!=0xf81f)canvas[(y+y0)*W+x+88]=c;
        }
    }
}
// 鱼缸换景会重置自身计时，试映也会暂停鱼群。点缀单独用帧间隔推进。
static void fishOverlay(float elapsed){
    if(burstActive)drawGlobalFire(elapsed);
    if(!hasDecor())return;
    float &now=clockAt[Fish];
    now+=pond::limit(elapsed,0,.16f);
    if(now>=7200){
        now-=7200;
        if(lit>=0)flashAt-=7200;
    }
    drawDecor();
}
#include "boxfire.h"
#include "skyart.h"
#ifdef CYBER_PLAY_ABI
#include "worlddraw.h"
#include "modulerun.h"
#else
struct Meteor {float born;int x,y,dir;bool huge;};
static Meteor trails[28];
static unsigned trailIndex;
static void shoot(int x,int y,int dir,float delay,bool huge=false){
    trails[trailIndex++%28]={t()+delay,x,y,dir,huge};
}
static void meteorRain(int n){
    int dir=rnd(2)?1:-1;
    for(int i=0;i<n;i++)shoot(14+rnd(212),19+rnd(125),dir,i*.105f);
}
#include "boxsky.h"
#include "boxfarm.h"
#include "worlddraw.h"
static void pets(){worldDraw(0.f);}
#endif
static void start(int op,int x,int y,int target){
    int m=data.mode;auto &g=view();
    focus[m]=target;effectAt[m]=t();action[m]=op;aimX[m]=x;aimY[m]=y;
    const auto *plan=packages::policy();
    nextAuto[m]=t()+(plan?plan->autoMs*.001f+rnd(plan->spread):6+rnd(5));
    if(m==Scene)scene3::player.emit(op,x,y);
#ifdef CYBER_PLAY_ABI
    if(m==Scene)packages::trigger(op);
    else modules::call(playabi::Action,op,target);
#else
    if(m==Fireworks)showFire(op,x,y);
    packages::trigger(op==8?1:op,m==Fireworks?unsigned((showEnd-t())*1000+.5f):0);
    if(m==Farm)farmOp(op,target);
    if((m==Pets)&&op==1)data.pats[0]+=target<0?__builtin_popcount(g.mask):1;
    if(m==Space){
        if((op<=2||op>=6)&&!skySet(current).count())return;
        if(op<=1){
            skySelect(skySet(current).step(data.star,op!=0));
        }
        if(op==2)skyNext();
        if(op==3)meteorRain(21);
        if(op==4)shoot(126,95,rnd(2)?1:-1,0,true);
        if(op==5){shoot(105,73,-1,0);shoot(149,110,-1,.19f);}
        if(op==7){
            if(quiz){quiz=false;glowUntil=t()+8;starAt=t()+12;}
            else{skyNext();quiz=true;}
        }
    }
#endif
}
static void tap(int x,int y){
    if(tapProp(x,y))return;
    if(const auto *plan=packages::policy()){
        unsigned target=plan->taps[x*4/240+(y>120?4:0)];
        if(target<8){
            if(data.mode==City&&view().bg!=target/2){changeBg(target/2);resetTour(millis());}
            start(target,x,y);return;
        }
    }
    auto &g=view();
    switch(data.mode){
        case Scene:{
            if(scene3::player.fault==2)return;
            const int feedback=scene3::player.emit(10,x,y);
            const auto op=scene3::spec().click;
            if(op<8)start(op,x,y);
            else if(feedback>=0)packages::trigger(feedback);
            break;
        }
#ifdef CYBER_PLAY_ABI
        default:{
            int op=modules::call(playabi::Touch,x,y);
            const auto &s=modules::vars;
            if(op>=0&&op<=8)start(op,s.x,s.y,s.target);
            break;
        }
#else
        case Fireworks:start(0,bounded(x,10,230),bounded(y,15,g.bg<3?137:223));break;
        case Farm:{
            int j=bounded((x-26)/46,0,3)+4*bounded((y-122)/32,0,2);
            if(y<115){start(6);break;}
            auto &p=data.plots[j];start(!p.crop?0:p.age>=100?3:1,x,y,j);break;
        }
        case Pets:{
            const int id=worldink::petHit(x,y);
            if(id>=0){start(1,x,y,id);return;}
            start(8,x,y);break;
        }
        case Grass:case Market:case Faith:start(x*4/240+(y>120?4:0),x,y);break;
        case City:{
            unsigned pair=g.bg>=4?0:2*g.bg;
            start(pair+(x>119),x,y);break;
        }
        case Space:
            if(quiz)start(7);
            else if(skyHit(x,y))start(6);
            else {shoot(x,y,x>120?-1:1,0);packages::trigger(4);}
            break;
#endif
    }
}
static void draw(uint16_t *pixels,float elapsed){
    const int m=data.mode;canvas=pixels;const float dt=pond::limit(elapsed,0,.16f);
    clockAt[m]+=dt;
    if(pond::autoPlay&&m!=Space&&t()>=nextAuto[m]){
        if(m==Scene){
            unsigned mask=scene3::spec().automatic;
            if(mask&&view().extra&&scene3::player.fault!=2)start(pick(mask));
            else nextAuto[m]=t()+3;
        }
#ifdef CYBER_PLAY_ABI
        else{
            int op=modules::call(playabi::Auto);
            if(op>=0&&op<8)start(op);
        }
#else
        if(m==Fireworks)autoFire();
        if(m==Farm&&packages::pool(0xff))start(packages::policy()?pick(packages::pool(0xff)):4+rnd(4));
        if(m==Pets){
            if(view().mask&&packages::pool(0xff))start(packages::policy()?pick(packages::pool(0xff)):2+rnd(5));
            else nextAuto[m]=t()+6;
        }
        if(m==City){
            const int k=view().bg<4?view().bg*2:0;
            if((view().mask&(3u<<k))&&packages::pool(3u<<k)){
                unsigned op=action[m]<0?k+(k==0?1:0):action[m]^1;
                start(packages::pool(1u<<op)?op:pick(packages::pool(3u<<k)));
            }
            else nextAuto[m]=t()+6;
        }else if(m==Market||m==Grass||m==Faith){
            const unsigned pool=packages::pool(ambient(m,view().mask));
            if(pool)start(pick(pool));
            else nextAuto[m]=t()+6;
        }
#endif
    }
    if(m==Scene){
        auto &scene=scene3::player;
        scene.advance(unsigned(dt*1000.f+.5f));
        // 仅在显式互动、切换或五分钟检查点保存，避免逐秒写闪存。
        if(scene.ms-scene.lastSave>=300000u){scene.lastSave=scene.ms;packages::dirty();}
        if(!worldBackdrop(view().bg)){
            memset(canvas,0,W*H*2);scene.fault=2;
        }
        unsigned left=packages::remaining(millis());
        scene.sprites(canvas,view().mask,view().bg,view().style,left?packages::cue.action:-1,
                      packages::cue.duration-left,packages::cue.duration);
    }else background();
#ifdef CYBER_PLAY_ABI
    if(m!=Scene&&m!=Space)modules::call(playabi::Paint,0,0,dt);
#else
    if(m==Fireworks)fireworks();
    if(m==Farm)farm(dt);
    if(m==Pets)pets();
    if(m==Grass||m==Market||m==City||m==Faith)worldDraw(dt);
#endif
    // 星图与流星始终压在点缀上方。镜像只处理画面，文字、组件保持正向。
    if(burstActive)drawGlobalFire(dt);
    if(hasDecor())drawDecor();
#ifdef CYBER_PLAY_ABI
    if(m==Space)modules::call(playabi::Foreground);
#else
    if(m==Space)stars();
#endif
    if(pond::mirror)for(int y=0;y<H;y++)for(int x=0;x<W/2;x++){
        uint16_t &a=pixels[y*W+x],&b=pixels[y*W+W-x-1];uint16_t tmp=a;a=b;b=tmp;
    }
#ifdef CYBER_PLAY_ABI
    if(m==Space)modules::call(playabi::Caption);
#else
    if(m==Space)starText();
#endif
    notes::draw();
    widgets::draw(int(ascii::timeOfDay));
}
#if defined(__GNUC__) && defined(__XTENSA__)
#pragma GCC pop_options
#endif
} // namespace boxgame
