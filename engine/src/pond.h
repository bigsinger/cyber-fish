#pragma once
#include "pixels.h"
#include "water.h"
#ifdef CYBER_FISH_MODULE
#include "care.h"
#include "ascii.h"
#include "fishbody.h"
#else
#ifndef FISH_C3
#include "natural.h"
#include "cyber.h"
#include "cyberscene.h"
#endif
#include "care.h"
#include "widgets.h"
#if defined(FISH_C3)
#include "stripeart.h"
#elif __has_include("petdata.h")
#include "petart.h"
#else
#include "freepets.h"
#endif
#include "ascii.h"
#include "meadowpets.h"
#ifndef FISH_C3
#include "reef.h"
#include "fishbody.h"
#include "meadowdata.h"
#endif
#include "meadow.h"
#include "habitats.h"
#include "life.h"
#include "themes.h"
#endif

namespace pond {
constexpr float pi=3.14159265f;
inline float limit(float x,float lo,float hi){return x<lo?lo:(x>hi?hi:x);}
inline float squared(float x){return x*x;}
inline float ease(float x){ x=limit(x,0,1);return x*x*(3-2*x); }
inline int rnd(float x){return (int)floorf(x+.5f);}
inline float sgn(float x){return x>=0?1.f:-1.f;}
inline float interp(float a,float b,float w){return a+(b-a)*w;}
inline float approach(float a,float b,float amount){return a+limit(b-a,-amount,amount);}
static uint32_t state;
uint32_t random32(){
    state ^= state<<13; state ^= state>>17; state ^= state<<5;
    return state;
}
float range(float lo,float hi){return interp(lo,hi,(random32()>>8)*(1.f/16777216.f));}
int pick(int n){return int(random32()%n);}

enum Action { CRUISE, FEED, FISHING };
struct Body {
    uint32_t id;
    float reaction, bite;
    float x,y,vx,vy;
    float length, home, pace, yaw, pitch, phase, drift;
    float seekY, seekX, patience, boost;
    int kind, dir;
#ifndef FISH_C3
    bool turningLeft;
#endif
    float face() const {return yaw==0.f?1.f:yaw==pi?-1.f:cosf(yaw);}
    float nose() const {return x+.399f*length*face();}
};
struct Drop { float x,y,speed,delay; bool active; };
struct Passage {
    float x,y,speed,vy,phase,length;
    int kind,dir,count;
    bool near;
};
struct Burst { float x,y,age; };
static Body group[care::tankLimit];
static Drop food[12];
static Burst wake[10];
static Passage school;
static int scene,previous,jump,biting,lastEvent;
static float seconds,actionTime,nextAction,nextSwim,castX,depth,hookX,hookY,topY,fade;
static Action action;
static unsigned feeds,casts,visits,meals,caught,escaped;
static int lastResult,lastKind;
static bool extrasReady=true,autoPlay=true,mirror=false;
static int style=0,brightness=100;
constexpr int valley=24,styleCount=9;
#ifdef FISH_C3
constexpr int sceneCount=28;
#else
// 固件编号与旧存档共享，24 / 28 已从目录下架，不能把余下编号整体前移。
constexpr int sceneCount=29;
constexpr uint8_t fishScenes[]={19,20,21,22,23,4,5,6,7,8,9,10,11,12,3,26,27,0,1,2,13,14,15,16,17,18,25};
inline bool retiredScene(int id){return id==24||id==28;}
inline unsigned activeSceneCount(){return extrasReady?unsigned(sizeof(fishScenes)):unsigned(valley);}
inline int sceneIdAt(unsigned position){
    for(uint8_t id:fishScenes)if(extrasReady||id<valley){
        if(!position)return id;
        --position;
    }
    return fishScenes[0];
}
inline unsigned scenePosition(int id){
    unsigned i=0;
    for(uint8_t item:fishScenes)if(extrasReady||item<valley){
        if(item==id)return i;
        ++i;
    }
    return 0;
}
inline int nextScene(int id){return sceneIdAt((scenePosition(id)+1)%activeSceneCount());}
#endif
static float showcase=0;
inline bool isAscii(int index){return index>=19&&index<valley;}
inline bool inValley(){return scene==valley;}
// Keep physics in tank coordinates, map the water surface down beneath the sky.
inline float surfaceY(float y){return inValley()?56.f+y*.75f:scene==27&&widgets::config.mask?26.f+y*.88f:y;}
inline void drawResident(int k,int color,int look,float x,float y,float len,float facing,
                         float pitch,float phase,int alpha,float bite,int hunger,bool asleep,bool turningLeft=false){
#ifdef CYBER_FISH_MODULE
    fishabi::api->resident(k,color,look,x,y,len,facing,pitch,phase,alpha,bite,hunger,asleep,turningLeft);
#else
    if(look==4){
        ascii::fish(k,color,x,y,len,facing,pitch,phase,alpha,bite,hunger,asleep);
        return;
    }
    {
#ifdef __wasm__
    SpritePass pass(x,y,len);
#endif
#if defined(FISH_C3)
#if FISH_EXTRA
    if(look>=6)life::paint(k,color,look,x,y,len,facing,pitch,phase,alpha,bite);
    else
#endif
    if(look==5||k>=speciesCountC3)paintMeadowPet(k,color,look,x,y,len,facing,pitch,phase,alpha,bite);
    else stripeart::pet(k,color,x,y,len,facing,pitch,phase,alpha,bite);
#else
    auto side=[&](float x,float y,float facing,float pitch,int alpha){
        if(k>=20 || (look==0 && (k>=14||k==11)))
            shoal::animal(k,color,x,y,len,facing,pitch,phase,alpha,bite,look);
        else if(look>=6)life::paint(k,color,look,x,y,len,facing,pitch,phase,alpha,bite);
        else if(look==5 || k>=14)paintMeadowPet(k,color,look,x,y,len,facing,pitch,phase,alpha,bite);
        else paintPet(k,color,look,x,y,len,facing,pitch,phase,alpha,bite);
    };
    if(!fishbody::project(side,k,look,x,y,len,facing,pitch,phase,alpha,turningLeft))
        side(x,y,facing,pitch,alpha);
#endif
    }
    if(asleep)ascii::row(x+6,y-21,"zZ",0xffff);
#endif
}
static float feedX=-1, nextSurprise=17;
inline bool classic(){return isAscii(scene);}
inline int themeId(int i){return i<3?i:i<=12?i-4:i-10;}
inline int themeType(int i){return i>=4&&i<=12?0:1;}
#ifndef CYBER_FISH_MODULE
#if !defined(FISH_C3) || defined(__wasm__)
static uint16_t *back;
#endif
#if defined(FISH_C3)
// 单缓冲渲染直接解码到目标，浏览器使用传入的底图。
#elif defined(CONFIG_IDF_TARGET_ESP32S3)
// 渐变只读出发景和目标景。两个槽位交替，第二次查找绝不淘汰刚返回的第一张。
// HTTP 使用调用方的独立输出，不能读取或置换渲染线程的缓存。
static uint16_t *slots[2];
static int tags[2]={-1,-1},recent;
inline bool readPlate(int id,uint16_t *out){
    if(id==3){cyber::backdrop(out);return true;}
    if(isAscii(id))return false;
    if(id>=valley)return sceneStorage::extra(id-valley,out);
    int kind=themeType(id),n=themeId(id);
    if(sceneStorage::book){
        if(!sceneStorage::read(kind*themes::count+n,out))return false;
        if(kind&&n!=6)themes::detail::enhancePhoto(out);
        return true;
    }
    if(auto *src=themes::frame(kind,n)){memcpy(out,src,W*H*2);return true;}
    return false;
}
inline const uint16_t *background(int id){
    if(isAscii(id))return nullptr;
    if(tags[recent]!=id){
        recent^=1;
        if(tags[recent]!=id){
            if(!readPlate(id,slots[recent]))cyber::backdrop(slots[recent]);
            tags[recent]=id;
        }
    }
    return slots[recent];
}
inline uint16_t backdropAt(int id,const uint16_t *data,int offset){
    return isAscii(id)?ascii::palettes[id-19].back:data[offset];
}
#else
static uint16_t *neon;
inline const uint16_t *background(int index){
    if(index==valley)return meadow::backdrop;
    return index>=25 || index==3 || isAscii(index) || !themes::assets ? neon : themes::frame(themeType(index),themeId(index));
}
// Extra scenes use indexed color in program flash. Decode only while changing backgrounds.
inline uint16_t backdropAt(int id,const uint16_t *data,int offset){
    if(id>=25){const auto &p=habitat::plates[id-25];return p.rgb[p.ink[offset]];}
    return isAscii(id)?ascii::palettes[id-19].back:data[offset];
}
#endif
#endif
static int currentBurst;
static float reelT;

struct Fight {
    bool land, resolved;
    int dir;
    float breakAt, hookStartX, hookStartY, startX, startY, startPitch;
    float resultTime, resultX, resultY, resultTop, drawX, drawY;
};
static Fight fight;
static uint32_t lastBiterId=0;
constexpr float swimBackAt=2.88f, returnSpan=1.54f;

inline int visibleKind(int i){return care::data.tank[i].species;}
inline bool anchored(int k){return k==20||k==22;}
inline bool bottom(int k){return k==6||k==9||k==10||k==13||anchored(k);}
inline bool fishable(int k){return unsigned(k)<=4 || k==15 || k==16 || k==18 || k==21 || k==23;}
inline bool canCast(){
    for(int i=0;i<care::data.count;i++)if(fishable(visibleKind(i)))return true;
    return false;
}
// 每条合格的常驻鱼各有一票。用永久 ID 避开上一竿的鱼，出入库换位后也有效。
// 只剩上一条时仍允许咬钩。小憩调用时不排除任何鱼。
inline int pickFish(uint32_t skipId=0){
    uint8_t choices[care::tankLimit];
    unsigned n=0;
    int previousSlot=-1;
    for(int i=0;i<care::data.count;i++){
        if(!fishable(visibleKind(i)))continue;
        if(care::data.tank[i].id==skipId)previousSlot=i;
        else choices[n++]=i;
    }
    if(!n)return previousSlot;
    if(n==1)return choices[0];
    // random32 的非零取值域可能无法整除候选数，舍去不完整的一组。
    const uint32_t ceiling=UINT32_MAX-UINT32_MAX%n;
    uint32_t roll;
    do {roll=random32();} while(roll>ceiling);
    return choices[roll%n];
}
struct Pair {int type,a,b; float age,x,y;};
static Pair pair;
static float nextPair,airTail;
static int recentPair;
bool hooked(){
    return action==FISHING && reelT>=0 && (!fight.resolved || fight.land);
}
bool landsThisCast(){
    // 非零 xorshift 状态共 2^32 - 1 个。舍去最大值后两半各有 2^31 - 1 个。
    // 每次有效抛竿只抽一次，不根据鱼种、上次结果或手动/自动改变概率。
    uint32_t roll;
    do {roll=random32();} while(roll==UINT32_MAX);
    return roll<0x80000000u;
}

void ripple(float x,float y){
    wake[currentBurst]={x,y,0.f};
    currentBurst=(currentBurst+1)%10;
}
void setScene(int id){
#ifdef FISH_C3
    if(!supportsScene(id))return;
#else
    if(retiredScene(id))id=25;
#endif
    if(!extrasReady&&id>=valley&&id<sceneCount)id=3;
    if(scene==id||id<0||id>=sceneCount) return;
    previous=scene;
    scene=id;
    fade=classic()?1.f:0.f;
}
void cycleTheme(){
#ifdef FISH_C3
    if(scene>=valley)setScene(scene==sceneCount-1?valley:scene+1);
#else
    // 像素组现在也包含赛博之夜、深海探照和珊瑚表盘。独立单景组轮换至下一类。
    if(scene==25)setScene(nextScene(scene));
    else if(scene==12)setScene(3);
    else if(scene==3)setScene(extrasReady?26:4);
    else if(scene==26)setScene(27);
    else if(scene==27)setScene(4);
#endif
    else if(classic())setScene(19+(scene-19+1)%5);
    else if(themeType(scene)==0)setScene(scene==12?4:scene+1);
#ifdef FISH_C3
    else if(scene==3)setScene(19);
#endif
    else {int i=(themeId(scene)+1)%9;setScene(i<3?i:i+10);}
}
// 毫秒差值自然跨越 millis() 回绕。计时与绘图步长、Wi-Fi 校时无关。
struct Rotation {
    uint32_t sceneAt=0,styleAt=0;
    uint16_t sceneMinutes=60,styleMinutes=30;
    bool styles=false;
    static bool valid(uint32_t n){return n>=1&&n<=32767;}
    uint32_t pack()const{return sceneMinutes|(uint32_t(styleMinutes)<<15)|(uint32_t(styles)<<30);}
    void restore(uint32_t word){
        if(valid(word&32767)&&valid((word>>15)&32767)&&!(word>>31)){
            sceneMinutes=word&32767;styleMinutes=(word>>15)&32767;styles=(word>>30)&1;
        }
    }
    void tick(uint32_t now){
        if(ascii::cycle&&now-sceneAt>=sceneMinutes*60000u){
            sceneAt=now;cycleTheme();
        }
        if(styles&&now-styleAt>=styleMinutes*60000u){
            // 跟随「布置」的展示顺序，星露谷紧随像素。
            constexpr uint8_t next[]={1,2,5,4,6,3,7,8,0};
            static_assert(sizeof(next)==styleCount,"missing style");
            styleAt=now;style=next[style];
#ifdef FISH_C3
            while(!supportsStyle(style))style=next[style];
#endif
        }
    }
};
static Rotation rotationPlan;
#ifdef CYBER_FISH_ABI
bool nap();
void scare();
void start(Action what);
void visit(bool summoned=true);
#else
bool nap(){
    if(action!=CRUISE)return false;
    int i=pickFish();
    if(i<0)return false;
    pair={};ascii::sleep=8;ascii::sleepy=i;
    return true;
}
constexpr float frightSpan=2.4f;
void scare(){
    ascii::sleep=0;pair={};
#ifdef FISH_C3
    ascii::shake=1.4f;
    for(int i=0;i<care::data.count;i++){
        Body &f=group[i];f.boost=1.85f;f.dir=f.x<120?-1:1;
        f.seekX=f.dir<0?30:210;f.patience=1.5f;
    }
#else
    ascii::shake=frightSpan;
    nextPair=range(6,11);
    for(int i=0;i<care::data.count;++i){
        Body &f=group[i];
        if(anchored(f.kind))continue;
        // 冲击在水面中央，先向两边散开。贴壁的鱼向内潜游，避免继续往缸壁上顶。
        float room=.46f*f.length+28;
        f.dir=f.x<room?1:f.x>240-room?-1:f.x<120?-1:1;
        f.boost=0;f.patience=1.55f;
        f.seekX=f.dir>0?240:0;f.seekY=f.home;
        ripple(f.x,f.y);
    }
#endif
    ripple(120,14);
}
void start(Action what){
    if(action!=CRUISE || what==CRUISE || !care::data.count || (what==FISHING&&!canCast())) return;
    pair={};
    ascii::sleep=0;action=what;actionTime=0;biting=-1;reelT=-1;
    lastEvent=what;
    if(what==FEED) {
        feeds++;
        float center=feedX<0?range(84,156):limit(feedX,22,218); bool spot=feedX>=0;feedX=-1;
        for(int i=0;i<12;i++){
            float u=(i%6-2.5f)*18+range(-8,8);
            food[i]={limit(center+u*(spot?.38f:1.f),14,226),5.f,range(19.5f,24.f),.16f*i+range(0,.18f),true};
        }
    }
    if(what==FISHING){
        casts++; castX=range(54,186); depth=range(65,113);
        hookX=castX;hookY=-12; topY=-20;
        fight=Fight{};
        fight.land=landsThisCast();
        fight.breakAt=range(.74f,1.48f);
    }
}
void visit(bool summoned=true){
    if(school.count) return;
#ifdef FISH_C3
    (void)summoned;
    int k=pick(7);
    school.kind=k<3?2:k==3?3:k==4?4:k==5?1:0;
    school.count=school.kind==2?3+pick(4):1;
#else
    // 手动召唤始终得到一群鱼。自动访客仍有机会单独路过。
    bool shoal=summoned||pick(5)<2;
    school.kind=shoal?(pick(3)?2:pick(3)):pick(5);
    school.count=shoal?11+pick(5):1;
#ifdef CARE_ELEMENTS
    if(!summoned){
        // 访客动画只有前五种鱼，不能自动派出被取消的种类。
        const uint32_t pool=care::elementMask()&31u;
        if(!pool){school.count=0;nextSwim=range(5,15);return;}
        if(!(pool&(1u<<school.kind))){
            int n=0;
            for(int i=0;i<5;++i)if((pool&(1u<<i))&&!pick(++n))school.kind=i;
        }
    }
#endif
#endif
    school.near=school.count==1 && pick(3)!=0;
    school.dir=pick(2)?1:-1;
    school.length=school.count>1?range(14,23):school.near?range(53,73):range(32,45);
    school.x=school.dir==1?-school.length:240+school.length;
    school.y=range(48,170);school.vy=range(-3,3);
    school.speed=school.count>1?range(37,54):range(24,39);
    school.phase=range(0,6.28f);
#ifndef FISH_C3
    if(shoal){
        school.length=range(18,23);
        school.y=range(76,147);
        school.vy=range(-1.15f,1.15f);
        school.speed=range(50,64);
    }
#endif
    visits++;
}
#endif
inline float petSize(const care::Pet& p){
    const uint8_t sizes[]={54,44,30,54,43,41,46,51,38,36,34,45,53,34,31,60,72,77,42,61
#ifndef FISH_C3
        ,68,54,83,106
#endif
    };
    static_assert(sizeof(sizes)==care::speciesCount,"missing pet length");
    float scale=1+.018f*(p.level-1);
#ifdef CARE_ELEMENTS
    // 保留旧版 1～9 条的画幅。拥挤时按接近恒定覆盖面积缓慢减小，金龙鱼保持主角比例。
    const int n=care::data.count;
    if(n>9)scale*=1.f/(1.f+(n-9)*(p.species==23?.023f:.036f));
#endif
    return sizes[p.species]*scale;
}
void syncPets(){
#ifdef CARE_ELEMENTS
    // 动画任务独占，24 条鱼的旧位姿不能临时压到任务栈。
    static Body prior[care::tankLimit];
#else
    Body prior[care::tankLimit];
#endif
    memcpy(prior,group,sizeof(prior));
    ascii::sleep=0;pair={};nextPair=range(4,7);
    const uint8_t levels[]={70,111,147,44,74,160,109,169,99
#ifdef CARE_ELEMENTS
        ,134,63,136,104,53,95,116,71,60,156,130,186,157,166,101
#endif
    };
    const uint8_t initial[]={62,174,104,117,192,47,52,181,115
#ifdef CARE_ELEMENTS
        ,84,29,210,142,145,98,69,140,54,151,29,47,204,184,135
#endif
    };
    static_assert(sizeof(levels)==sizeof(initial) && sizeof(levels)/sizeof(levels[0])==care::tankLimit,
                  "initial position for every tank slot");
    for(int i=0;i<care::data.count;i++){
        auto &p=care::data.tank[i];
        Body &f=group[i];f=Body{};
        for(auto &b:prior)if(p.id==b.id)f=b;
        if(f.id){
#ifdef CARE_ELEMENTS
            f.length=petSize(p);
#endif
            continue;
        }
        f.id=p.id;f.kind=p.species;f.length=petSize(p);
        bool low=f.kind==5||f.kind==7||f.kind==12||f.kind==14;
        f.home=bottom(f.kind)?202+i%3*6:low?159+i%3*8:levels[i];
        if(f.kind==23)f.home=58+12*(i%4);
        if(anchored(f.kind))f.home=f.kind==20?203:198;
        if(f.kind==17)f.home=47+9*(i%3);
        if(f.kind==15)f.home=111+12*(i%3);
        f.x=initial[i];f.y=f.home;f.bite=-1;
        if(anchored(f.kind)){
            // 每层优先左右两端，再居中。按坐标而非数组下标识别已经占用的位置。
            unsigned slots=0;
            const float places[]={48,192,120};
            for(int j=0;j<care::data.count;++j){
                if(j==i)continue;
                const Body *resident=j<i?group+j:nullptr;
                if(!resident)for(const auto &b:prior)if(b.id==care::data.tank[j].id){resident=&b;break;}
                if(!resident||!anchored(resident->kind))continue;
                const Body &other=*resident;
                for(unsigned n=0;n<9;++n){
                    float py=(other.kind==20?203:198)-float(n/3)*46;
                    if(other.x==places[n%3]&&other.home==py)slots|=1u<<n;
                }
            }
            unsigned at=0;while(at<8&&(slots&(1u<<at)))++at;
            f.x=places[at%3];f.home-=float(at/3)*46;f.y=f.home;
        }
        f.dir=i%2?-1:1; f.yaw=f.dir==1?0:pi;
        f.pace=range(13,19); f.vx=f.dir*f.pace; f.vy=range(-4,4);
#ifndef FISH_C3
        if(f.kind==23){
            // 大金龙鱼从第一帧就以巡游速度入缸，尾鳍靠墙时也留出摆动空间。
            f.pace=5.7f+.21f*(f.pace-13.f);
            f.vx=f.dir*f.pace;f.vy*=.28f;
            float room=.62f*f.length+6.5f;
            f.x=limit(f.x,room,W-room);
        }
#endif
        f.drift=range(0,6.28f); f.phase=range(0,6.28f);
        f.seekX=f.dir==1?199:41; f.seekY=f.y;f.patience=range(2.7f,6.f);
    }
    for(int i=care::data.count;i<care::tankLimit;i++)group[i]=Body{};
}
#ifdef CARE_ELEMENTS
inline bool selectElements(uint32_t mask){
    if(mask>>care::speciesCount)return false;
    if(care::elementMask()==mask)return true;
    // 改勾选时，已咬钩的鱼按稳定 ID 继续挣扎，只有目标被移除才中止本次钓鱼。
    const uint32_t caughtId=biting>=0&&biting<care::data.count?care::data.tank[biting].id:0;
    if(!care::select(mask))return false;
    biting=caughtId?care::slot(caughtId):-1;
    if(!mask||(action==FISHING&&(!canCast()||(caughtId&&biting<0)))){
        action=CRUISE;actionTime=0;reelT=-1;biting=-1;nextAction=range(10,16);
        for(auto &p:food)p.active=false;
    }
    if(!(mask&(1u<<school.kind)))school.count=0;
    if(!(mask&(1u<<17)))ascii::whale=-1;
    syncPets();
    return true;
}
#endif
#ifndef CYBER_FISH_MODULE
void init(uint16_t *bg,uint32_t seed,uint16_t *neonBackground){
    showcase=0;
#if defined(FISH_C3)
    (void)bg;(void)neonBackground;
#elif defined(CONFIG_IDF_TARGET_ESP32S3)
    slots[0]=bg;slots[1]=neonBackground;tags[0]=tags[1]=-1;
#else
    neon=neonBackground;
    cyber::backdrop(neon);
#endif
    state=seed?seed:1234567;
    feeds=casts=visits=meals=caught=escaped=0;
    lastResult=0;lastKind=-1;lastBiterId=0;reelT=-1;
    seconds=0;actionTime=0;action=CRUISE;nextAction=range(10,16);nextSwim=range(3,6);
    school.count=0;currentBurst=0;jump=pick(2);lastEvent=0;biting=-1;fade=1.f;
    scene=0;previous=0;
#if defined(FISH_C3)
    scene=previous=4;style=2;
#elif !defined(CONFIG_IDF_TARGET_ESP32S3)
    back=bg;memcpy(back,background(0),W*H*2);
#endif
    airTail=0;recentPair=0;nextSurprise=range(14,24);ascii::whale=-1;ascii::shake=0;
    for(Burst &b:wake) b.age=2.f;
    for(auto &b:group)b=Body{};
    syncPets();
}

#endif
#ifndef CYBER_FISH_ABI
void resolveCast(float r){
    fight.resolved=true;
    fight.resultTime=r;
    fight.resultX=hookX;
    fight.resultY=hookY;
    fight.resultTop=topY;
    lastKind=visibleKind(biting);
    lastBiterId=care::data.tank[biting].id;
    Body &f=group[biting];
    if(fight.land){
        ++caught;lastResult=1;
        ripple(hookX,13);ripple(hookX-6,17);ripple(hookX+7,14);
    }else{
        ++escaped;lastResult=2;
        ripple(f.x,f.y);ripple(hookX,hookY+6);
        f.dir=fight.dir;
        f.vx=52.f*f.dir; f.vy=67.f; f.boost=1.6f; f.patience=0;
    }
}

bool fishOnLine(float t,float dt){
    if(t>=.66f && t-dt<.66f) ripple(castX,15);
    topY=-22+ease(t/.72f)*39+1.8f*sinf(t*4.5f);
    if(reelT<0){
        hookX=castX+4*sinf(t*1.8f)+38*(1-ease(t/.9f));
        hookY=topY+6+depth*ease((t-.38f)/2.2f);
        if(t<1.7f) return false;
        if(biting<0){
            biting=pickFish(lastBiterId);
            if(biting<0)return true;
            // 大鱼必须有足够的调头空间。预留从口到尾的距离和浮漂左右摆动的余量。
            const Body &f=group[biting];
            const float room=.86f*f.length+8.f;
            fight.dir=hookX>=f.x?1:-1;
            if(castX<room)fight.dir=-1;
            if(castX>W-room)fight.dir=1;
        }
        Body &f=group[biting];
        if(t<2.45f || f.face()*fight.dir<.97f ||
           squared(f.nose()-(hookX+2))+squared(f.y-hookY)>36.f) return false;
        reelT=t;
        fight.hookStartX=hookX;fight.hookStartY=hookY;
        fight.startX=f.x;fight.startY=f.y;fight.startPitch=f.pitch;
        ripple(hookX,hookY);
    }
    float r=t-reelT;
    float pull=ease((r-.5f)/1.93f);
    float struggle=ease(r*6)*(1.f-ease((r-1.25f)*1.5f));
    float wrench=struggle*(7*sinf(16*r)+2*sinf(25*r));
    topY+=wrench-110*pull;
    hookX=fight.hookStartX+wrench+3*sinf(6*r)*struggle;
    hookY=interp(fight.hookStartY,-85,pull)+struggle*6*sinf(18*r);
    // 星露谷把水面下移 56 像素并缩短水深。收竿末段多提一截，
    // 确保满级鲨鱼的尾巴也离开画面，再从侧面回游。
    if(fight.land && (inValley()||group[biting].kind==23)){
        float extra=((inValley()?120.f:0.f)+(group[biting].kind==23?60.f:0.f))*ease((r-1.6f)/.83f);
        topY-=extra;hookY-=extra;
    }
    if(!fight.resolved && (fight.land ? hookY<9.f : r>=fight.breakAt))
        resolveCast(r);
    if(fight.land) return r>=swimBackAt+returnSpan;
    if(!fight.resolved) return false;
    // Tension releases: the empty hook springs up while the swimmer dives.
    float u=r-fight.resultTime;
    float slack=ease(u/.84f);
    hookY=interp(fight.resultY,inValley()?-100.f:-30.f,slack);
    hookX=fight.resultX+9*sinf(u*12)*(1-slack);
    topY=interp(fight.resultTop,inValley()?-158.f:-88.f,slack);
    Body &f=group[biting];
    if(u<.9f && int(u*8)!=int((u-dt)*8)) ripple(f.x-f.dir*5,f.y-3);
    return u>=2.f;
}

void POND_FAST updateEvent(float dt){
    if(!school.count){
        nextSwim-=dt;
        if(nextSwim<=0 && autoPlay
#ifdef CYBER_PORTABLE_BANK
           && (portableplay::store.meta().autoBits&4)
#endif
#ifdef CARE_ELEMENTS
           && care::data.count
#endif
        )visit(false);
    }else {
        school.x+=school.dir*dt*school.speed;
        school.y+=dt*school.vy;
        school.phase+=dt*(school.count>1?9:5);
        float margin=school.length+(school.count-1)*22;
#ifndef FISH_C3
        if(school.count>1)margin=school.length+6*(style==4?43:26);
#endif
        if(school.x< -margin-2 || school.x>242+margin){
            school.count=0;nextSwim=range(5,15);
        }
    }
    if(action==CRUISE) {
        nextAction-=dt;
        if(nextAction>0 || !autoPlay || !care::data.count)return;
#ifdef CYBER_PORTABLE_BANK
        runPortableEvent();
        if(action==CRUISE)return;
#else
        // Vary the timing without leaving one event out for a long time.
        if(!canCast())start(FEED);
        else if(lastEvent==0) start(jump?FEED:FISHING);
        else start(lastEvent==FEED?FISHING:FEED);
#endif
    }
    actionTime+=dt;
    float t=actionTime;
    if(action==FEED) {
        bool any=false;
        for(int i=0;i<12;i++){
            Drop &p=food[i]; if(!p.active) continue;
            if(t<p.delay){ any=true; continue; }
            if(t-dt<p.delay) ripple(p.x,7);
            p.y+=p.speed*dt;
            p.x+=dt*(3*sinf(t*2+i)+1.5f*cosf(i*.6f+t*.8f));
            if(p.y>208) p.active=false;
            else any=true;
        }
        if(any && t<12.f)return;
    } else if(action==FISHING) {
        if(!fishOnLine(t,dt)) return;
    }
    action=CRUISE;biting=-1;
#ifdef CB_FISH_POLICY
    nextAction=fishEventDelay();
#else
    nextAction=range(15,29);
#endif
}
#endif
} // namespace pond
