// 只把交互前景带到离线试玩。背景、旋转、节庆叠加和宠物选择均由现有网页控制。
#include <stdint.h>
#include <math.h>
#include <string.h>
#define WORLDVIEW 1
#ifdef __wasm__
#define OUT(fn) extern "C" __attribute__((export_name(#fn)))
#else
#include <stdlib.h>
#define OUT(fn) extern "C"
#endif
namespace boxgame {
constexpr int W=240,H=240;
constexpr float tau=6.2831853f;
inline int bounded(int a,int lo,int hi){return a<lo?lo:a>hi?hi:a;}
inline float unit(float x){return x<0?0:x>1?1:x;}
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
static void line(int x,int y,int X,int Y,uint16_t c,int a=255){
    int dx=abs(X-x),dy=abs(Y-y),n=dx>dy?dx:dy;
    int sx=x<X?1:-1,sy=y<Y?1:-1,u=0,v=0;
    for(int k=0;k<=n;k++){
        blend(x,y,c,a);
        if((u+=dx)>=n){u-=n;x+=sx;}
        if((v+=dy)>=n){v-=n;y+=sy;}
    }
}
enum {Grass=4,Market=6,City=7,Faith=8};
struct {int mode;} data;
struct Preview {unsigned mask;int bg,style,extra;};
static Preview options;
static Preview &view(){return options;}
static float clockTime,effectAt[9];
static int action[9],aimX[9],aimY[9];
static float t(){return clockTime;}
#include "worlddraw.h"
OUT(frameAddress) unsigned char *frameAddress(){return frame;}
OUT(draw) void draw(int mode,int bg,int style,int extra,unsigned mask,float now,int op,float age,int x,int y){
    memset(frame,0,sizeof(frame));
    if(mode<0||mode>8)return;
    data.mode=mode;
    options={mask,bg,style,extra};
    clockTime=now;effectAt[mode]=now-age;action[mode]=op;aimX[mode]=x;aimY[mode]=y;
    worldDraw(0.f);
}
OUT(accent) void accent(int k,float now,float tap){
    memset(frame,0,sizeof(frame));
    livingProp(k,120,120,now,tap);
}
OUT(pet) void pet(int k,int w,int h,int style,int flip,int turn,float now){
    memset(frame,0,sizeof(frame));
    clockTime=now;
    companion(k,120,120,bounded(w,2,168),bounded(h,2,168),style,flip!=0,turn);
}
} // namespace boxgame
