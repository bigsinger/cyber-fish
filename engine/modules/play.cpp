// 八个目标使用相同的宿主接口。每个目标只链接所选玩法能到达的函数。
#include "moduleapi.h"
#include "pixels.h"
#include "skypick.h"
#include <stdlib.h>

using namespace playabi;
using boxgame::SkySet;
static const Host *api;
static State *s;
extern "C" void *memcpy(void *d,const void *p,size_t n){return api->copy(d,p,n);}
extern "C" void *memset(void *d,int c,size_t n){return api->fill(d,c,n);}
#define fmodf(x,y) (api->mod(x,y))
#define sinf(x) (api->sin(x))
#define cosf(x) (api->cos(x))
#define floorf(x) (api->floor(x))
#define sqrtf(x) (api->root(x))
#define fabsf(x) __builtin_fabsf(x)
#define CYBER_PLAY_MODULE 1
#define CYBERBOX_S3 1
#define FISH_VIEWER 1
enum Mode {Fish,Fireworks,Farm,Pets,Grass,Space,Market,City,Faith};
constexpr int m=PLAY_ID;
static_assert(m>=1&&m<=8,"compiled package");
static constexpr float tau=6.2831853f;
template<class T> static T min(T x,T y){return x<y?x:y;}
template<class T> static T max(T x,T y){return x>y?x:y;}
static int bounded(int x,int a,int b){return min(b,max(a,x));}
static float unit(float t){return t<0?0:t>1?1:t;}
static float squareF(float t){return t*t;}
static float t(){return s->now;}
static unsigned rnd(unsigned n){return n?api->random(n):0;}
static int pick(unsigned mask){
    if(!mask)return 0;
    unsigned n=rnd(__builtin_popcount(mask));while(n--)mask&=mask-1;
    return __builtin_ctz(mask);
}
static const Choice &view(){return s->choice;}
static void change(){api->save();}
static void sprite(unsigned id,int x,int y,int w=0,int h=0,int style=0,bool flip=false,int turn=0,int a=255,int reveal=100){
    api->sprite(id,x,y,w,h,style,flip,turn,a,reveal);
}
static void dot(int x,int y,int r,uint16_t c,int a=255){
    for(int j=-r;j<=r;j++)for(int i=-r;i<=r;i++)if(i*i+j*j<=r*r)blend(x+i,y+j,c,a);
}
static void line(int x,int y,int X,int Y,uint16_t c,int a=255){
    int dx=abs(X-x),dy=abs(Y-y),n=max(dx,dy),sx=x<X?1:-1,sy=y<Y?1:-1,u=0,v=0;
    for(int i=0;i<=n;i++){
        blend(x,y,c,a);
        if((u+=dx)>=n){u-=n;x+=sx;}
        if((v+=dy)>=n){v-=n;y+=sy;}
    }
}
#include "worlddraw.h"
#define data (*s)
#define water (s->water)
#define rainUntil (s->rain)
static constexpr int lastAction=m==Space?Space:Farm;
static int focus[Farm+1],action[lastAction+1];
static float effectAt[lastAction+1];
#include "boxfarm.h"
#include "farmops.h"
#undef water
#undef rainUntil
static SkySet skySet(int){return {{s->sky[0],s->sky[1],s->sky[2]}};}
static bool skyMultiple(){return skySet(0).count()>1;}
static void skySelect(unsigned id){
    s->star=id;s->starAt=t()+s->delay;s->quiz=false;
    api->select(id);
}
static void skyNext(){api->select(-1);}
static void drawSkyCaption(int id,int y,int style){api->caption(id,y,style);}
static unsigned trailIndex;
static void shoot(int x,int y,int dir,float delay,bool huge=false){
    s->trails[trailIndex++%28]={t()+delay,x,y,dir,huge};
}
static void meteorRain(int n){
    int dir=rnd(2)?1:-1;
    for(int i=0;i<n;i++)shoot(14+rnd(212),19+rnd(125),dir,i*.105f);
}
static bool hasDecor(){return s->decor;}
namespace widgets {
    static bool on(int k){return s->positions[k]!=255;}
    static struct {uint8_t *pos;} config;
}
namespace pond {static bool autoPlay;}
namespace packages {
    static bool remaining(unsigned){return s->busy;}
    static void trigger(int i,int ms=0){api->trigger(i,ms);}
}
static uint8_t scratch[4800];
static unsigned used;
static void *ps_malloc(unsigned n){
    if(used+n>sizeof(scratch))return nullptr;
    used+=n;return scratch+used-n;
}
using SkyFigure=Figure;
struct Charts {Figure operator[](int k)const{return api->figure(k);}};
static const Charts skyFigures={};
static const int current=0;
#define millis() 0
#define CYBER_NATIVE_PACKS 1
#define burstActive false
#define quiz (s->quiz)
#define glowUntil (s->glowUntil)
#define meteorAt (s->meteorAt)
#define starAt (s->starAt)
#define trails (s->trails)
#include "boxsky.h"
#undef quiz
#undef glowUntil
#undef meteorAt
#undef starAt
#undef trails
#undef data
#include "events.h"

// 单一同步入口，返回值为 -1 或交给宿主排队的动作号。无跨线程回调。
extern "C" int play(const Host *services,State *state,int event,int a,int b,float dt){
    api=services;s=state;canvas=s->pixels;
    const auto &g=view();
    if(event==Choose){if(m==Farm)chooseCrops(g.mask);return -1;}
    if(event==Pool)return ambient(m,g.mask);
    if(event==Touch)return touch(a,b);
    if(event==Action){act(a,b);return -1;}
    if(event==Auto)return automatic();
    if(event==Available)return available(a);
    if(event==Reset)return -1;
    if(g.pad==0x71)elementink::active=s->colors;
    float now=t(),age=now-s->effect;
    if(m==Space){
        action[Space]=s->op;effectAt[Space]=s->effect;
        widgets::config.pos=s->positions;pond::autoPlay=s->autoPlay;
        if(event==Foreground){stars();s->entered=nightsky::entered;}
        if(event==Caption)starText();
        return -1;
    }
    if(event!=Paint)return -1;
    switch(m){
        case Fireworks:api->display((g.bg==4?1:0)|(g.bg<3?2:0)|(g.extra&&g.bg<3?4:0));break;
        case Farm:
            focus[Farm]=s->target;action[Farm]=s->op;effectAt[Farm]=s->effect;
            farm(dt);break;
        case Pets:worldink::petScene(now,s->op,age,g.mask,g.bg,g.style,g.extra,s->x,s->y,s->target);break;
        case Grass:worldink::pasture(now,s->op,age,g.mask,g.style,g.extra,s->x,s->y);break;
        case Market:worldink::market(now,s->op,age,g.mask,g.style,g.extra);break;
        case City:worldink::city(now,s->op,age,g.mask,g.bg,g.style,g.extra);break;
        case Faith:worldink::faith(now,s->op,age,g.mask,g.bg,g.style,g.extra,s->x,s->y);break;
    }
    return -1;
}
