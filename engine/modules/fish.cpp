// 仅供已签名的 CBM1 模式 0。与非模块版共用运动、钓鱼、事件及特效源码。
#define CYBER_FISH_MODULE 1
#define CYBERBOX_S3 1
#define CB_FISH_POLICY 1
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "fishapi.h"

#define sinf(x) (fishabi::api->sine(x))
#define cosf(x) (fishabi::api->cosine(x))
#define sqrtf(x) (fishabi::api->root(x))
#define floorf(x) (fishabi::api->roundDown(x))
#define fmodf(a,b) (fishabi::api->modulo(a,b))
#define fabsf(x) __builtin_fabsf(x)

extern "C" void *memcpy(void *p,const void *q,size_t n){return fishabi::api->copy(p,q,n);}
extern "C" void *memset(void *p,int c,size_t n){return fishabi::api->fill(p,c,n);}
extern "C" size_t strlen(const char *p){const char *q=p;while(*q)++q;return q-p;}
namespace widgets {static struct {uint8_t mask;} config;}
static float fishEventDelay();
#include "swim.h"

static float fishEventDelay(){return fishabi::api->delayAfter(pond::state);}
namespace fishabi {
#define LOCAL_SIZE(v) sizeof(v),
static constexpr uint16_t sizes[]={FISH_SHARED(LOCAL_SIZE)};
#undef LOCAL_SIZE
static void *local[fields];
static bool bind(const Host *s){
    for(unsigned i=0;i<fields;i++)if(s->sizes[i]!=sizes[i])return false;
    unsigned index=0;
#define LOCAL_ADDRESS(v) local[index++]=&v;
    FISH_SHARED(LOCAL_ADDRESS)
#undef LOCAL_ADDRESS
    return true;
}
static void exchange(bool out){
    for(unsigned i=0;i<fields;i++){
        void *a=local[i],*b=api->values[i];
        if(out)api->copy(b,a,sizes[i]);
        else api->copy(a,b,sizes[i]);
    }
}
}
#undef FISH_SHARED

extern "C" int play(const fishabi::Host *s,uint16_t *dst,int op,int arg,float dt){
    using namespace fishabi;
    if(!s||(!api&&!bind(s)))return -1;
    api=s;
    exchange(false);
    int result=1;
    switch(op){
        case Frame:if(!dst)return -1;pond::frame(dst,dt);break;
        case Start:pond::start(pond::Action(arg));break;
        case Scare:pond::scare();break;
        case Nap:result=pond::nap();break;
        case Visit:pond::visit(arg!=0);break;
        case Encounter:result=pond::encounter();break;
        default:return -1;
    }
    exchange(true);
    return result;
}
