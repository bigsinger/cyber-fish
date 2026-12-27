#pragma once
#include <algorithm>
#include "c3gameart.h"

// 与鱼缸共用 240 × 48 的输出缓冲。控制命令在帧间执行，只有首段推进时钟、
// 作物和随机数。余下四段以同一时刻绘制，避免跨段的物体出现断层。
namespace c3games {
using std::min;
using std::max;
using c3modes::view;
using c3modes::mode;
enum {Fireworks=1,Farm=2,Grass=4,Space=5,Market=6,
#ifdef CYBERBOX_C3_EXPANDED
    Pets=3,City=7,Faith=8,Slots=9
#else
    Slots=7
#endif
};
constexpr float tau=6.2831853f;
static float now,starAt,meteorAt,glowUntil,effectAt[Slots],nextAuto[Slots],showEnd;
static int action[Slots],aimX,aimY,showAction;
static int loaded=-1;
static bool quiz;
static struct {int star;} data;
static float t(){return now;}
static float squareF(float x){return x*x;}
static float unit(float x){return x<0?0:x>1?1:x;}
static int bounded(int x,int lo,int hi){return x<lo?lo:x>hi?hi:x;}
static unsigned rnd(unsigned n){return n?pond::random32()%n:0;}
static unsigned pick(unsigned bits){
    if(!bits)return 0;
    for(unsigned n=rnd(__builtin_popcount(bits));n;--n)bits&=bits-1;
    return __builtin_ctz(bits);
}
static void dot(int x,int y,int radius,uint16_t c,int a=255){
    int lo=max(-radius,frameTop-y),hi=min(radius,frameTop+frameRows-1-y);
    for(int j=lo;j<=hi;++j)for(int i=-radius;i<=radius;++i)
        if(i*i+j*j<=radius*radius)blend(x+i,y+j,c,a);
}
static void line(int x,int y,int X,int Y,uint16_t c,int a=255){
    if(max(y,Y)<frameTop||min(y,Y)>=frameTop+frameRows)return;
    int dx=abs(X-x),dy=abs(Y-y),n=max(dx,dy),sx=x<X?1:-1,sy=y<Y?1:-1,u=0,v=0;
    for(int k=0;k<=n;++k){
        blend(x,y,c,a);
        if((u+=dx)>=n){u-=n;x+=sx;}
        if((v+=dy)>=n){v-=n;y+=sy;}
    }
}
// 每行一条索引，背景直接解到当前输出段，精灵只取可见行。无整帧缓存和运行时分配。
static void background(){
    int bg=view().bg;
#ifdef CYBERBOX_C3_EXPANDED
    if(mode==Pets||mode==City||mode==Faith){
        // 扩展包的 20 张底图按菜单顺序排列，三个纯色选项不占图包空间。
        const int first=mode==Pets?0:mode==City?6:10;
        const int count=mode==Pets?6:mode==City?4:10;
        if(bg<count)decodeExtraRows(first+bg,frameTop,frameRows,canvas);
        else std::fill_n(canvas,W*frameRows,bg==count?rgb(9,35,52):bg==count+1?65535:0);
        return;
    }
#endif
    if(mode==Space||bg>=3){
        std::fill_n(canvas,W*frameRows,mode==Space||bg==5?0:bg==4?65535:rgb(9,35,52));
        return;
    }
    const int index=(mode==Fireworks?0:mode==Farm?3:mode==Grass?6:9)+bg;
    for(int y=0;y<frameRows;y++){
        const auto *src=backgrounds+rows[index*H+frameTop+y];
        uint16_t *out=canvas+y*W,*end=out+W;
        while(out<end){
            unsigned n=*src++;
            if(n&0x8000){n&=0x7fff;std::fill_n(out,n,*src++);}
            else{memcpy(out,src,n*2);src+=n;}
            out+=n;
        }
    }
}

#include "boxfire.h"
#include "worlddraw.h"

// 24 个星座的选择、流星与认星。矢量图和文字复用 S3 的原始星表。
static unsigned starsMask(){return view().mask&0xffffffu;}
static bool skyMultiple(){unsigned m=starsMask();return (m&(m-1))!=0;}
struct Meteor {float born;int x,y,dir;bool huge;};
static Meteor trails[28];
static unsigned trailIndex;
static void shoot(int x,int y,int dir,float delay,bool huge=false){
    trails[trailIndex++%28]={now+delay,x,y,dir,huge};
}
static void meteorRain(int n){
    int dir=rnd(2)?1:-1;
    for(int i=0;i<n;i++)shoot(14+rnd(212),19+rnd(125),dir,i*.105f);
}
static void selectStar(int step){
    unsigned mask=starsMask();
    if(!mask)return;
    if(step){
        do{data.star=(data.star+step+24)%24;}while(!(mask&(1u<<data.star)));
    }else data.star=pick(skyMultiple()?mask&~(1u<<data.star):mask);
    starAt=now+12;quiz=false;
}
#include "boxsky.h"
static void skyText(int y){
    const uint16_t accents[]={rgb(130,210,255),rgb(255,204,103),rgb(104,250,211)};
    const auto *mask=captions+(quiz?24:data.star)*44*114;
    const int top=y-22;
    for(int j=max(0,frameTop-top);j<min(44,frameTop+frameRows-top);++j){
        uint16_t c=j<(quiz?21:16)?65535:quiz||j<30?accents[view().style]:rgb(229,239,255);
        for(int i=0;i<114;i++){
            uint8_t pair=mask[j*114+i];
            if(!pair)continue;
            // 问答文字与时钟一样保持正向。finishFrame 稍后镜像整幅场景。
            int x=6+i*2;
            blend(pond::mirror?W-1-x:x,top+j,c,(pair&15)*17);
            blend(pond::mirror?W-2-x:x+1,top+j,c,(pair>>4)*17);
        }
    }
}
static void stars(){
    auto w=nightsky::layout();
    const auto &ink=nightsky::inks[view().style];
    nightsky::field(now,w);nightsky::meteors(now,ink);
    if(starsMask()){
        nightsky::chart(now,w,ink);
        if(w.info)skyText(w.caption);
    }
}

// 农场的作物与水分在切换玩法时保留，离开农场暂停生长。
struct Plot {uint8_t crop;float age,wet;};
static Plot plots[12];
static bool planted;
static float rain;
static int focus;
static void sow(Plot &p,int age){
    unsigned seeds=view().mask&63;
    p={uint8_t(1+pick(seeds?seeds:63)),float(age),4.f};
}
static void cultivate(int op,int target){
    for(int i=0;i<12;++i){
        if(target>=0&&target!=i)continue;
        auto &p=plots[i];
        if(op==0&&!p.crop)sow(p,5);
        if(op==1)p.wet=16;
        if(op==2&&p.crop)p.age=min(100.f,p.age+32);
        if(op==3&&p.age>=100)p={};
    }
    if(op==5)rain=rain>0?0:8;
}
static void sprite(int id,int cx,int cy,int w=0,int h=0,int style=0){
    const auto &s=sprites[id];
    if(w<=0)w=s.w;
    if(h<=0)h=(w*s.h+s.w/2)/s.w;
    int left=cx-w/2,top=cy-h/2,step=style==1?2:1;
    int first=max(0,frameTop-top),end=min(h,frameTop+frameRows-top);
    if(first>=end||left>=W||left+w<=0)return;
    for(int y=first;y<end;++y){
        auto *src=atlas+s.offset+(((y/step*step)*2+1)*s.h/(2*h))*s.w;
        for(int x=max(0,-left);x<min(w,W-left);++x){
            uint16_t c=src[((x/step*step)*2+1)*s.w/(2*w)];
            if(c==0xf81f)continue;
            if(style==1)c=mix565(c,rgb(255,214,232),75);
            if(style==2){
                int l=((c>>11)*3+((c>>5)&63)*3+(c&31))>>1;
                c=rgb(l,l*3/2,l/2);
            }
            canvas[(top+y-frameTop)*W+left+x]=c;
        }
    }
}
static void farm(float age,int op){
    int style=view().style;
    for(int i=0;i<12;i++){
        auto &p=plots[i];int x=49+i%4*46,y=138+i/4*32;
        if(view().bg>=3)sprite(12,x,y);
        if(p.crop){
            int w=12+int(p.age*.17f);
            sprite((p.age<40?6:0)+p.crop-1,x+int(1.1f*sinf(now*2+i)),y+9-w/2,w,w,style);
            if(p.age>=100&&sinf(now*3+i)>0){
                line(x+12,y-9,x+16,y-9,65535);line(x+14,y-11,x+14,y-7,rgb(255,250,137));
            }
        }
        if(p.wet>0||rain>0||view().extra)line(x-15,y+10,x-10,y+10,rgb(121,216,255));
        if(age<1.5f&&op>=1&&op<=3&&(focus<0||focus==i)){
            int k=int(age*28);
            if(op==3)sprite(15,x,y-3-k,10);
            else dot(x-8,y+(op==1?(k%17)-15:-k),2,op==1?rgb(85,189,255):rgb(255,246,70));
        }
    }
    if(rain>0)for(int i=0;i<80;i++){
        int y=(int(now*190)+i*61)%243,x=(i*173-y/5+240)%240;
        line(x,y,x-1,y+4,rgb(148,220,255),160);
    }
    if(age<6&&op==4)for(int k=0;k<3;k++)
        sprite(13,270-int(age*59)+k*21,112-int(4*fabsf(sinf(age*9+k))),18,18);
    if(age<7&&op==6)for(int k=0;k<5;k++)
        sprite(14,int(age*51-k*22),81+int(24*sinf(age*4+k)),16,12+int(sinf(age*20)*4));
    if(age<5&&op==7)for(int i=0;i<45;i++){
        int x=(i*101+int(sinf(age*3+i)*7)+240)%240,y=(i*83+int(age*62))%253;
        dot(x,y,1,i%2?rgb(255,225,76):rgb(255,123,148));
    }
}
#ifdef CYBERBOX_C3_EXPANDED
// C3 首段建立落脚点和绘制次序，复用 S3 与试玩的动作、道具和触摸范围。
static auto &pets=worldink::petLayouts;
static int &petCount=worldink::petActors;
static void companions(float age,int op){
    const auto &g=view();
    worldink::petScene(now,op,age,g.mask,g.bg,g.style,g.extra,aimX,aimY,focus);
}
#endif
static void reset(){
    loaded=mode;
    if(!mode)return;
    action[mode]=-1;effectAt[mode]=now-12;nextAuto[mode]=now+5;
    if(mode==Fireworks){resetShow();nextAuto[Fireworks]=now;}
#ifdef CYBERBOX_C3_EXPANDED
    if(mode==Pets)petCount=0;
#endif
    if(mode==Space){
        quiz=false;glowUntil=0;starAt=now+12;meteorAt=now+.5f;
        for(auto &m:trails)m={};
        if(!(starsMask()&(1u<<data.star)))selectStar(0);
    }
    if(mode==Farm&&!planted){
        for(int k=0;k<12;k+=2)sow(plots[k],(k*23+20)%100);
        planted=true;
    }
}
static void trigger(unsigned op,int x,int y){
    if(!mode||op>8)return;
    if(loaded!=mode)reset();
    x=bounded(x,0,239);y=bounded(y,0,239);focus=-1;
    if(op==8){
        if(mode==Fireworks)op=0;
#ifdef CYBERBOX_C3_EXPANDED
        else if(mode==Pets){
            focus=worldink::petHit(x,y);
            if(focus>=0)op=1;
        }else if(mode==City)op=(view().bg>=4?0:2*view().bg)+(x>119);
#endif
        else if(mode==Farm){
            if(y<115)op=6;
            else{
                focus=bounded((x-26)/46,0,3)+4*bounded((y-122)/32,0,2);
                auto &p=plots[focus];op=!p.crop?0:p.age>=100?3:1;
            }
        }else if(mode==Space){
            if(quiz)op=7;
            else if(starsMask()&&skyHit(x,y))op=6;
            else{shoot(x,y,x>120?-1:1,0);return;}
        }else op=x*4/240+(y>120?4:0);
    }
    aimX=x;aimY=y;action[mode]=op;effectAt[mode]=now;nextAuto[mode]=now+7+rnd(4);
    if(mode==Fireworks)showFire(op,bounded(x,10,230),bounded(y,15,view().bg<3?137:223));
    if(mode==Farm)cultivate(op,focus);
    if(mode==Space){
        if(op<=2)selectStar(op==0?-1:op==1?1:0);
        if(op==3)meteorRain(21);
        if(op==4)shoot(126,95,rnd(2)?1:-1,0,true);
        if(op==5){shoot(105,73,-1,0);shoot(149,110,-1,.19f);}
        if(op==6){glowUntil=now+4;starAt=now+12;}
        if(op==7&&starsMask()){
            if(quiz){quiz=false;glowUntil=now+8;starAt=now+12;}
            else{selectStar(0);quiz=true;}
        }
    }
}
static void advance(float dt){
    now+=dt;
    if(mode==Space){
        if(!(starsMask()&(1u<<data.star))){quiz=false;selectStar(0);}
        if(!pond::autoPlay){starAt=now+12;meteorAt=now+1;return;}
        if(!quiz&&now>=starAt)selectStar(0);
        if(now>=meteorAt){
            unsigned r=rnd(12);
            if(!r)shoot(125,64,-1,0,true);
            else meteorRain(r<3?6:r<6?2:1);
            meteorAt=now+1.15f+rnd(170)*.01f;
        }
        return;
    }
    if(pond::autoPlay&&now>=nextAuto[mode]){
        if(mode==Fireworks){if(view().mask)autoFire();}
#ifdef CYBERBOX_C3_EXPANDED
        else if(mode==Pets)trigger(2+rnd(5),120,76);
        else if(mode==City){
            int pair=view().bg>=4?0:2*view().bg;
            int last=action[mode];
            if(view().mask&(3u<<pair))
                trigger(last>=0&&(last&~1)==pair?last^1:pair+(pair==0),120,76);
            else nextAuto[mode]=now+6;
        }
#endif
        else trigger(mode==Farm?4+rnd(4):rnd(7),120,76);
    }
    if(mode==Farm){
        rain=max(0.f,rain-dt);
        for(auto &p:plots){
            p.wet=max(0.f,p.wet-dt);
            if(p.crop)p.age=min(100.f,p.age+dt*((p.wet>0||rain>0||view().extra)?3.8f:.8f));
        }
    }
}
static void draw(uint16_t *pixels,float elapsed){
    canvas=pixels;
    if(!frameTop){
        if(loaded!=mode)reset();
        advance(pond::limit(elapsed,0,.16f));
    }
    background();
    const auto &g=view();
    float age=now-effectAt[mode];int op=action[mode];
    switch(mode){
        case Fireworks:fireworks();break;
        case Farm:farm(age,op);break;
        case Grass:worldink::pasture(now,op,age,g.mask,g.style,g.extra,aimX,aimY);break;
        case Space:stars();break;
        case Market:worldink::market(now,op,age,g.mask,g.style,g.extra);break;
#ifdef CYBERBOX_C3_EXPANDED
        case Pets:companions(age,op);break;
        case City:worldink::city(now,op,age,g.mask,g.bg,g.style,g.extra);break;
        case Faith:worldink::faith(now,op,age,g.mask,g.bg,g.style,g.extra,aimX,aimY);break;
#endif
    }
    pond::finishFrame(pixels);
}
}
