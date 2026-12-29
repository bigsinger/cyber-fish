// 与实体屏复用绘制代码。只在已收到的真实位姿之间插值，不在浏览器运行养成或事件逻辑。
#include "bundle.h"
#include "motion.h"
using motion::Sample;
static Sample incoming,frames[8];
static int count,head;
static uint16_t base[W*H],screen[W*H];
static notes::Book cards;
static double received,painted;
static float lag,interval,jitter;
static bool atLatest=false;
static uint32_t rgbaBuffer[480*480],color32[65536];
#define API(name) extern "C" __attribute__((export_name(#name)))
#ifdef FISH_VIEWER
// 仅 S3 的浏览器模块启用。控制台用 /state 的坐标驱动装饰，不扩展 /motion 位姿包。
namespace fishDecor {
constexpr float tau=6.2831853f;
inline int bounded(int x,int lo,int hi){return x<lo?lo:x>hi?hi:x;}
inline float unit(float x){return x<0?0:x>1?1:x;}
static void line(int x,int y,int X,int Y,uint16_t c,int a=255){
    int dx=abs(X-x),dy=abs(Y-y),n=dx>dy?dx:dy;
    const int sx=x<X?1:-1,sy=y<Y?1:-1;
    int u=0,v=0;
    for(int k=0;k<=n;k++){
        blend(x,y,c,a);
        if((u+=dx)>=n){u-=n;x+=sx;}
        if((v+=dy)>=n){v-=n;y+=sy;}
    }
}
// 高清预览的 blend 在 480 × 480 画布上混合对应的四个底图像素。
#define WORLDVIEW 1
#include "worlddraw.h"
#undef WORLDVIEW
static float now;
static unsigned slots[9];
static void overlay(){
    static constexpr uint8_t radius[]={WORLD_PROP_HEIGHTS};
    static_assert(sizeof(radius)==35,"invalid decoration bounds");
    for(int i=0;i<9;++i){
        const unsigned item=slots[i],k=item&255;
        if(k<9||k==30||k==31||k>=9+int(sizeof(radius)))continue;
        const int x=(item>>8)&255,y=(item>>16)&255,r=radius[k-9];
        const int cy=bounded(k>=21?y:y+int(1.7f*sinf(now*2+i)),r,H-r);
        livingProp(k,x,cy,now,0);
    }
}
}
API(decor) void decor(float time,unsigned prop0,unsigned prop1,unsigned prop2,
                      unsigned prop3=0,unsigned prop4=0,unsigned prop5=0,
                      unsigned prop6=0,unsigned prop7=0,unsigned prop8=0){
    fishDecor::now=time;
    const unsigned props[]={prop0,prop1,prop2,prop3,prop4,prop5,prop6,prop7,prop8};
    memcpy(fishDecor::slots,props,sizeof(props));
}
#endif
API(sprites) void *sprites(){return &bundle;}
API(spriteBytes) unsigned spriteBytes(){return sizeof(bundle);}
API(plate) void *plate(){return base;}
#ifdef FISH_C3
// 用浏览器已有的工作区解压。不要覆盖 base，选其他场景的缩略图不应改变当前背景。
API(artPlate) uint16_t *artPlate(int id){
    return pond::supportsScene(id)&&!pond::isAscii(id)&&stripeart::paint(id,screen)?screen:nullptr;
}
#endif
API(photo) uint16_t *photo(int id){
    retina::photoScene=id;
    return retina::photo;
}
#ifdef CARE_ELEMENTS
static Sample wire;
API(input) void *input(){return &wire;}
#else
API(input) void *input(){return &incoming;}
#endif
API(capacity) unsigned capacity(){return sizeof(incoming);}
API(size) int size(){return retina::enabled?480:240;}
API(reset) void reset(){count=head=0;interval=65;lag=jitter=0;atLatest=false;}
// 离线回归测试通过此入口按原屏分辨率逐像素比对；控制页默认双倍采样。
API(nativePixels) void nativePixels(int original){retina::enabled=!original;reset();}
static Sample &past(int i){return frames[(head-i+8)%8];}

static bool valid(const Sample &s,unsigned length){
    if(length<motion::header || length!=s.bytes() || s.version!=1 || s.scene>=pond::sceneCount ||
       s.style>=pond::styleCount || s.count>care::tankLimit || s.rows>7 || s.glyphCount>64 ||
       unsigned(s.schoolKind)>4 || unsigned(s.schoolCount)>16 || s.category>=6)return false;
    for(int i=0;i<s.count;i++)
        if(s.fish[i].kind>=care::speciesCount||s.fish[i].color>=care::colorCount)return false;
    for(int i=0;i<s.rows;i++)if(s.lines[i].limit>s.glyphCount)return false;
    for(int i=0;i<s.glyphCount;i++)if(s.ink[i].width>20)return false;
    return true;
}
API(push) int push(unsigned length,double now){
#ifdef CARE_ELEMENTS
    if(!incoming.unpack(wire,length))return 0;
#endif
    if(!valid(incoming,length))return 0;
    const Sample &last=past(0);
    unsigned dt=incoming.stamp-last.stamp;
    if(!count || now-received>500 || dt>500 || incoming.scene!=last.scene ||
       incoming.style!=last.style || incoming.count!=last.count || (incoming.showcase>0)!=(last.showcase>0)){
        reset();painted=now;
    }
    if(count){
        if(!dt)return 1;
        // 上次已经播到队尾时，等待网络的空档不能再从新的插值时间中扣掉。
        // 尖峰后先恢复连续出帧，再缓慢追上实屏。连续迟到的包适当多留一些余量。
        if(atLatest)painted=now;
        lag+=dt;
        float deviation=float(dt)-interval;
        jitter+=.16f*((deviation<0?-deviation:deviation)-jitter);
        interval+=.2f*deviation;
    }
    atLatest=false;
    if(count<8)++count;
    head=(head+1)%8;
    memcpy(&frames[head],&incoming,length);received=now;
    return 1;
}

// 使用开发板时间作横轴，以少量播放延迟吸收 Wi-Fi 抖动。严重掉线时停在最新帧。
static void pose(const Sample &a,const Sample &b,float u) {
    using namespace pond;
    const Sample &s=u<.5f?a:b;
    scene=previous=s.scene;fade=1;style=s.style;back=base;
    mirror=s.mirror;brightness=s.brightness;
    const bool event=a.action==b.action && b.actionTime>=a.actionTime;
    action=Action(s.action);biting=s.biting;reelT=s.reelT;castX=s.castX;
    fight.land=s.flags&1;fight.resolved=s.flags&2;fight.resultX=s.resultX;fight.resultTime=s.resultTime;
#define TWEEN(key) interp(a.key,b.key,u)
    actionTime=event?TWEEN(actionTime):s.actionTime;
    topY=event?TWEEN(topY):s.topY;hookX=event?TWEEN(hookX):s.hookX;hookY=event?TWEEN(hookY):s.hookY;
    bool carried=event && a.reelT>=0 && b.reelT>=0;
    // 成功收竿后从侧边回游，两处都在屏外，不能沿对角线插回水里。
    if(carried && fight.land && a.actionTime-a.reelT<swimBackAt &&
       b.actionTime-b.reelT>=swimBackAt)carried=false;
    fight.drawX=carried?TWEEN(drawX):s.drawX;fight.drawY=carried?TWEEN(drawY):s.drawY;
    seconds=a.seconds>b.seconds?s.seconds:TWEEN(seconds);showcase=TWEEN(showcase);airTail=TWEEN(airTail);
    ascii::design=s.design;ascii::sleepy=s.sleepy;ascii::timeOfDay=s.timeOfDay;
    ascii::whale=a.whale>=0&&b.whale>=0?TWEEN(whale):s.whale;
    ascii::sleep=TWEEN(sleep);ascii::shake=TWEEN(shake);
    widgets::config.mask=s.mask&widgets::available;memcpy(widgets::config.pos,s.pos,3);
    widgets::date=s.date;widgets::weekday=s.weekday;
    auto effect=[&](int i){
        float x=a.fish[i].reserved,y=b.fish[i].reserved;
        return .025f*(x>=y?interp(x,y,u):s.fish[i].reserved);
    };
    heartsLeft=effect(0);treasureLeft=effect(1);
    care::data.aerator=s.aerator;care::data.count=s.count;
    for(int i=0;i<s.count;i++){
        const auto &p=a.fish[i],&q=b.fish[i],&f=s.fish[i];
        auto &g=group[i];auto &model=care::data.tank[i];
        model.color=f.color;model.hunger=f.hunger;g.kind=f.kind;g.length=f.length;
        const float v=p.id==q.id?u:(u<.5f?0.f:1.f);
        g.x=interp(p.x,q.x,v);g.y=interp(p.y,q.y,v);
#ifndef FISH_C3
        g.turningLeft=(s.fish[2+i/8].reserved&(1u<<(i%8)))!=0;
#endif
        g.yaw=interp(p.yaw,q.yaw,v);g.pitch=interp(p.pitch,q.pitch,v);
        float end=q.phase+(p.phase-q.phase>25*pi?50*pi:0);
        g.phase=interp(p.phase,end,v);
        g.bite=p.bite>=0&&q.bite>=0?interp(p.bite,q.bite,v):f.bite;
        g.reaction=interp(p.reaction,q.reaction,v);
    }
    for(int i=0;i<12;i++){
        auto &p=food[i];p.active=s.food[i].delay>=0;p.delay=s.food[i].delay;
        p.x=event?TWEEN(food[i].x):s.food[i].x;p.y=event?TWEEN(food[i].y):s.food[i].y;
    }
    for(int i=0;i<10;i++){
        wake[i]=s.wake[i];
        if(b.wake[i].age>=a.wake[i].age)wake[i].age=TWEEN(wake[i].age);
    }
    school.near=s.flags&4;school.count=s.schoolCount;school.kind=s.schoolKind;
    school.dir=s.schoolDir;school.length=s.schoolLength;
    bool pass=a.schoolCount==b.schoolCount;
    school.x=pass?TWEEN(schoolX):s.schoolX;school.y=pass?TWEEN(schoolY):s.schoolY;
    school.phase=pass?TWEEN(schoolPhase):s.schoolPhase;
    pair.type=s.meeting;pair.age=a.meeting==b.meeting?TWEEN(age):s.age;pair.x=s.pairX;pair.y=s.pairY;
    notes::playing=-1;
    if(s.rows){
        notes::book=&cards;notes::playing=s.category;notes::started=0;
        notes::last=a.rows&&b.rows&&a.elapsed<=b.elapsed?uint32_t(TWEEN(elapsed)):s.elapsed;
        auto &c=cards.card;
        c.glyphs=s.ink;c.rows=s.rows;c.width=s.width;c.height=s.height;c.durationMs=s.duration;
        c.category=s.category;c.direction=s.direction;memcpy(c.lines,s.lines,sizeof(c.lines));
    }
#undef TWEEN
}
#ifdef FISH_VIEWER
static bool rawLayer;
#endif
API(draw) uint16_t *draw(double now){
    if(!count||atLatest)return nullptr;
    const auto &newest=past(0);
    float goal=pond::limit(interval*1.45f+jitter*1.6f,94,220);
    float age=lag+float(now-received);
    float speed=pond::limit(1.f+(age-goal)*.004f,.8f,1.25f);
    lag=pond::limit(lag-speed*float(now-painted),0,goal+140);
    painted=now;
    atLatest=count==1||lag<=0;
    int i=0;
    while(i+1<count && newest.stamp-past(i+1).stamp<lag)++i;
    const auto &b=past(i),&a=past(i+1<count?i+1:i);
    float range=b.stamp-a.stamp;
    float u=range?pond::limit((float(newest.stamp-a.stamp)-lag)/range,0,1):1;
    pose(a,b,u);
#ifdef FISH_VIEWER
    if(rawLayer){
        pond::mirror=false;pond::brightness=100;
        widgets::config.mask=0;notes::playing=-1;decor(0,0,0,0);
    }
#endif
    pond::frame(screen,0.f);
    return canvas;
}
#ifdef FISH_VIEWER
API(layer) uint16_t *layer(double now){
    const bool prior=retina::enabled;
    rawLayer=true;retina::enabled=false;
    auto *p=draw(now);
    retina::enabled=prior;rawLayer=false;
    return p;
}
#endif
API(rgba) uint32_t *rgba(double now){
    auto *p=draw(now);
    if(!p)return nullptr;
    // 常驻色表，CPU 直接填充浏览器的 ImageData，无需每帧复制或转换到 JS 数组。
    if(!color32[0])for(unsigned i=0;i<65536;i++){
        color32[i]=0xff000000u|(((i&31)*255+15)/31<<16)|
            ((((i>>5)&63)*255+31)/63<<8)|(((i>>11)*255+15)/31);
    }
    int n=size()*size();
    for(int i=0;i<n;i++)rgbaBuffer[i]=color32[p[i]];
    return rgbaBuffer;
}
