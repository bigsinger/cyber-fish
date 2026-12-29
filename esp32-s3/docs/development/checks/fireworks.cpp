// 主机离线回归。运行实际的 S3 烟花绘制代码，检查颜色权重、生命周期、清空和专场分离。
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <cassert>
#define blend screenBlend
#include "pixels.h"
#undef blend
using std::max;
using std::min;
namespace pond{ static float limit(float t,float a,float b){return max(a,min(t,b));} }
static const int Fireworks=1,Fish=0,ModeCount=9;
static int writes=0;
static unsigned int mx=0;
struct Game{int bg,style,extra;unsigned mask;}g;
struct GameData{Game game[ModeCount];int mode;}data;
static Game& view(){return g;}
static int rnd(int n){return rand()%n;}
static int pick(unsigned n){for(int i=0;i<15;i++)if(n&(1<<i))return i; return 0;}
static int showAction=-1;
static float showEnd=0;
static float tick=0, nextAuto[ModeCount];static float t(){return tick;}
static void blend(int x,int y,uint16_t c,int alpha){
  assert(alpha>=0&&alpha<=255);if(x>=0&&x<W&&y>=0&&y<H&&alpha) writes++;screenBlend(x,y,c,alpha);
}
// 与 boxdraw.h 使用相同的 240 点画布和直线采样方法。
static constexpr float tau=6.2831853f;
static float squareF(float x){return x*x;}
static int bounded(int x,int lo,int hi){return x<lo?lo:x>hi?hi:x;}
static float unit(float x){return x<0?0:x>1?1:x;}
static void dot(int x,int y,int radius,uint16_t color,int alpha=255){
    for(int j=-radius;j<=radius;j++)for(int i=-radius;i<=radius;i++)
        if(i*i+j*j<=radius*radius)blend(x+i,y+j,color,alpha);
}
static void line(int x,int y,int X,int Y,uint16_t c,int a=255){
    int dx=X-x,dy=Y-y,n=max(abs(dx),abs(dy));if(n==0){blend(x,y,c,a);return;}
    for(int k=0;k<=n;k++)blend(x+k*dx/n,y+k*dy/n,c,a);
}
#define FIRE_PACKET_TEST 1
#include "boxfire.h"
static void verifyPacket(const FireStage &f){
    FirePacket p;FireStage copy;
    p.pack(f);assert(p.unpack(copy));
    assert(copy.count==f.count&&copy.op==f.op&&copy.start==f.start&&copy.end==f.end);
    for(unsigned i=0;i<f.count;i++){
        const auto &a=copy.shells[i],&b=f.shells[i];
        assert(a.born==b.born&&a.x==b.x&&a.y==b.y&&a.kind==b.kind&&a.radius==b.radius);
        assert(a.seed==b.seed&&a.fast==b.fast&&p.shots[i].pad==0);
    }
    for(unsigned i=f.count;i<8;i++)assert(!p.shots[i].radius&&!p.shots[i].seed);
    p.count=9;assert(!p.unpack(copy));
}
int main(){
 static uint16_t frame[W*H];canvas=frame;
 data.mode=Fireworks;int frames=0;
 for(int bg=0;bg<6;bg++)for(int kind=0;kind<15;kind++)for(int op=0;op<8;op++){
    g={bg,kind%3,op%2,unsigned(1<<kind)};tick+=10;float now=tick;
    showFire(op,120,85);
    verifyPacket(feature);
    for(int j=0;j<300;j++){
      writes=0;tick=now+j/50.f;fireworks();
      if(j==3||j==24||j==59)assert(writes>0);
      mx=max(mx,unsigned(writes));frames++;
    }
 }

 // 验证手动动作替换、目标坐标和时间。自动燃放不能覆盖手动演出。
 g={0,1,1,0x7fff};tick=0;
 for(int op=0;op<8;op++){
    const int shots[]={1,3,5,3,0,1,0,6};
    showFire(op,42,85);
    assert(showAction==op&&showEnd>tick+3&&nextAuto[Fireworks]>=showEnd);
    assert(feature.count==shots[op]);
    if(op==0)assert(feature.shells[0].x==42&&feature.shells[0].y==85);
    if(op==1)assert(feature.shells[0].born<feature.shells[1].born&&feature.shells[1].born<feature.shells[2].born);
    if(op==2)for(int i=0;i<5;i++)assert(feature.shells[i].born==tick);
    for(int j=0;j<130;j++){
        tick=feature.start+j*.02f;
        writes=0;fireworks();
        if(j>=2&&j<120)assert(writes>0);
    }
 }
 resetShow();assert(showAction<0&&!feature.count);
 g.mask=1u<<5;
 autoFire();assert(feature.count==1&&!feature.shells[0].fast);
 const int cards[8]={0,1,2,3,4,12,13,8};
 for(int i=0;i<8;i++){
    g.mask=1u<<cards[i];tick+=10;
    autoFire();
    assert(feature.op==i&&nextAuto[Fireworks]>=feature.end);
    showFire(7,120,85);
    clearGlobalFire();
    unsigned ms=globalFire(cards[i],120,85);
    assert(overlay.op==i&&feature.op==7&&feature.count==6);
    assert(ms>=3100&&ms<=6100);
    if(i==7){
        for(int j=0;j<51;j++)drawGlobalFire(.1f);
        writes=0;drawGlobalFire(.02f);
        assert(writes>0&&overlay.end>5.1f);
    }
 }
 g.mask=3;
 autoFire();int prev=feature.op;
 autoFire();assert(feature.op!=prev);
 assert(globalFire(15,0,0)==0);

 // 共享组件必须能在每个玩法独立播放，包括同屏有专场烟花的情况。
 for(int mode=0;mode<ModeCount;mode++)for(int kind=0;kind<15;kind++)for(int bg:{0,4,5}){
    data.mode=mode;g.bg=bg;clearGlobalFire();
    unsigned before=feature.count;
    globalFire(kind,120,85);
    assert(overlay.end>0&&before==feature.count);
    for(int j=0;j<315;j++){
        std::fill(frame,frame+W*H,bg==4?0xffff:0);
        writes=0;
        drawGlobalFire(.02f);
        if(j==3||j==24||j==64)assert(writes>0);
        if(j==314)assert(!overlay.end&&!writes);
    }
    for(int i=0;i<10;i++)globalFire(kind,i%2?0:239,i%3?0:239);
    verifyPacket(overlay);
    assert((programFor(kind)<0?overlay.count==8:overlay.op==programFor(kind))&&feature.count==before);
    for(int j=0;j<24;j++)drawGlobalFire(.1f);
    clearGlobalFire();writes=0;drawGlobalFire(.02f);
    assert(!writes&&!overlay.end&&before==feature.count);
 }
 printf("PASS %d frames, 405 overlay cases, max blend calls %u\n",frames,mx);
}
