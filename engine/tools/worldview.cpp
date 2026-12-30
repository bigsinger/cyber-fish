// 两个入口共享相同的绘制过程。试玩只输出透明前景，实机预览在 RGB565LE 底图上作画。
// 模型、时钟、互动参数由调用方提供。这里不推进事件或改变设备状态。
#include <stdint.h>
#include "elementink.h"
#include <math.h>
#include <string.h>
#ifdef WORLDLIVE
#include "pixels.h"
#include "paneltone.h"
#include "widgetart.h"
#include "worldhud.h"
#else
#define WORLDVIEW 1
#endif
#ifdef __wasm__
#define OUT(fn) extern "C" __attribute__((export_name(#fn)))
#else
#include <stdlib.h>
#define OUT(fn) extern "C"
#endif
namespace boxgame {
constexpr float tau=6.2831853f;
inline int bounded(int a,int lo,int hi){return a<lo?lo:a>hi?hi:a;}
inline float unit(float x){return x<0?0:x>1?1:x;}
#ifdef WORLDLIVE
// JS 只在切换底图时写入 base。屏幕画布始终与底图分离。
static uint16_t base[H*W],frame[H*W];
#else
constexpr int W=240,H=240;
constexpr uint16_t rgb(int r,int g,int b){
    return uint16_t((r&248)<<8|(g&252)<<3|(b>>3));
}
static uint8_t frame[H*W*4];
static void blend(int x,int y,uint16_t c,int alpha){
    if(unsigned(x)>=W||unsigned(y)>=H||alpha<=0)return;
    auto *p=frame+4*(x+y*W);
    unsigned red=((c>>11)*255+15)/31,green=((c>>5&63)*255+31)/63,blue=((c&31)*255+15)/31;
    if(alpha>=255||!p[3]){
        p[0]=red;p[1]=green;p[2]=blue;p[3]=alpha>=255?255:alpha;
        return;
    }
    int rear=(p[3]*(255-alpha)+127)/255,total=alpha+rear;
    p[0]=(red*alpha+p[0]*rear)/total;
    p[1]=(green*alpha+p[1]*rear)/total;
    p[2]=(blue*alpha+p[2]*rear)/total;
    p[3]=total;
}
#endif
static void line(int x,int y,int X,int Y,uint16_t c,int a=255){
    int dx=abs(X-x),dy=abs(Y-y),n=dx>dy?dx:dy;
    int sx=x<X?1:-1,sy=y<Y?1:-1,u=0,v=0;
    for(int k=0;k<=n;k++){
        blend(x,y,c,a);
        if((u+=dx)>=n){u-=n;x+=sx;}
        if((v+=dy)>=n){v-=n;y+=sy;}
    }
}
enum {Fish=0,Fireworks=1,Farm=2,Pets=3,Grass=4,Space=5,Market=6,City=7,Faith=8,Scene=9};
struct {
    int mode;
#ifdef WORLDLIVE
    int star,fest;
    struct Plot {uint8_t crop,age;} plots[12];
#endif
} data;
struct Preview {unsigned mask;int bg,style,extra;};
static Preview options;
static Preview &view(){return options;}
static float clockTime,effectAt[9];
static int focus[9],action[9],aimX[9],aimY[9];
static float t(){return clockTime;}
#include "worlddraw.h"
#ifdef WORLDLIVE
template<class T> static inline T max(T a,T b){return a>b?a:b;}
template<class T> static inline T min(T a,T b){return a<b?a:b;}
static float squareF(float x){return x*x;}
static void dot(int x,int y,int radius,uint16_t color,int alpha=255){
    for(int j=-radius;j<=radius;j++)for(int i=-radius;i<=radius;i++)
        if(i*i+j*j<=radius*radius)blend(x+i,y+j,color,alpha);
}
#include "boxfire.h"
static FirePacket fireData;
static FireStage stage;
OUT(fireAddress) void *fireAddress(){return &fireData;}
OUT(setFire) int setFire(){return fireData.unpack(stage);}
#include "worldplay.h"
#endif
static void render(int mode,int bg,int style,int extra,unsigned mask,float now,int op,float age,int x,int y){
    if(mode!=Pets&&mode!=Grass&&mode!=Market&&mode!=City&&mode!=Faith)return;
    // 在点按时确定目标。实机使用控制包，试玩使用最近一帧的命中结果。
    if(mode==Pets){focus[mode]=(extra>>1)-1;extra&=1;}
    data.mode=mode;
    options={mask,bg,style,extra};
    clockTime=now;effectAt[mode]=now-age;action[mode]=op;aimX[mode]=x;aimY[mode]=y;
    worldDraw(0.f);
}
OUT(frameAddress) void *frameAddress(){return frame;}
#ifdef WORLDLIVE
#if !defined(WORLD_MODE) || WORLD_MODE || defined(SCENE_EXTENSIONS)
OUT(inkAddress) void *inkAddress(){return &elementink::active;}
#endif
OUT(baseAddress) void *baseAddress(){return base;}
OUT(draw) void draw(int mode,int bg,int style,int extra,unsigned mask,float now,int op,float age,int x,int y,int brightness,int mirror,
                    uint32_t prop0,uint32_t prop1,uint32_t prop2){
#if defined(WORLD_MODE)
    // 实机把公共预览和各原生玩法分开链接，让编译器删除无关的绘制分支。
    if(WORLD_MODE?(mode!=WORLD_MODE):(mode!=Fish&&mode!=Scene))return;
#endif
    canvas=frame;
    memcpy(frame,base,sizeof(frame));
    if(unsigned(mode)>Scene||unsigned(style)>2)return;
    if(mode==Scene){
        data.mode=mode;options={mask,bg,style,extra};clockTime=now;
        scene3::draw(bg,style,mask,op,age);
    }else if(mode==Fireworks||mode==Farm||mode==Space||mode==Fish){
        data.mode=mode;options={mask,bg,style,extra};
        clockTime=now;effectAt[mode]=now-age;action[mode]=op;
        if(mode==Fireworks)drawStage(stage,now,bg==4,bg<3,extra&&bg<3,style,true);
        if(mode==Farm){
            if(bg>=3)for(int i=0;i<12;i++)sprite(134,49+i%4*46,138+i/4*32);
            farm(0);
        }
    }else render(mode,bg,style,extra,mask,now,op,age,x,y);
    drawProps(prop0,prop1,prop2);
    if(mode==Space)stars();
    // 星图标题、温馨提示及时间文字不参与镜像。亮度统一作用于最后的合成帧。
    panel::Tone tone;
    if(mirror){tone.prepare(100,false);tone.reflected<W>(frame,frame,H);}
    if(mode==Space)starText();
    worldhud::draw();
    if(brightness<100){tone.prepare(bounded(brightness,0,100),false);tone.copy(frame,frame,H*W);}
}
#else
OUT(draw) void draw(int mode,int bg,int style,int extra,unsigned mask,float now,int op,float age,int x,int y){
    memset(frame,0,sizeof(frame));
    render(mode,bg,style,extra,mask,now,op,age,x,y);
}
OUT(accent) void accent(int k,float now,float tap){
    memset(frame,0,sizeof(frame));
    livingProp(k,120,120,now,tap);
}
OUT(hitPet) int hitPet(int x,int y){return worldink::petHit(x,y);}
OUT(pet) void pet(int k,int w,int h,int style,int flip,int turn,float now){
    memset(frame,0,sizeof(frame));
    clockTime=now;
    companion(k,120,120,bounded(w,2,168),bounded(h,2,168),style,flip!=0,turn);
}
#endif
} // namespace boxgame
