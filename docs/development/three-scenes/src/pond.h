#pragma once
#include <stdint.h>
#include <math.h>
#include <string.h>

constexpr int W=240,H=240;
constexpr uint16_t rgb(int r,int g,int b) {
    return (uint16_t)(((r&248)<<8)|((g&252)<<3)|(b>>3));
}
static uint16_t *canvas;
inline uint16_t mix565(uint16_t a,uint16_t b,int w) {
    // Round in separate channels so small highlights don't change the hue.
    uint32_t ia=256-w;
    return (((ia*(a&0xf800)+w*(b&0xf800)+0x40000)>>8)&0xf800) |
           (((ia*(a&0x07e0)+w*(b&0x07e0)+0x1000)>>8)&0x07e0) |
           ((ia*(a&31)+w*(b&31)+128)>>8);
}
inline void blend(int x,int y,uint16_t c,int alpha) {
    if ((unsigned)x>=W || (unsigned)y>=H || alpha<=0) return;
    uint16_t &d=canvas[y*W+x];
    d=alpha>=255?c:mix565(d,c,alpha);
}
#include "scenes.h"
#include "water.h"
#include "natural.h"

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
    float x,y,vx,vy;
    float length, home, pace, yaw, pitch, phase, drift;
    float seekY, seekX, patience, boost;
    int kind, dir;
    float face() const {return cosf(yaw);}
    float nose() const {return x+.399f*length*face();}
};
struct Drop { float x,y,speed,delay; bool active; };
struct Passage {
    float x,y,speed,vy,phase,length;
    int kind,dir,count;
    bool near;
};
struct Burst { float x,y,age; };
static Body group[6];
static Drop food[12];
static Burst wake[10];
static Passage school;
static int scene,previous,jump,biting,lastEvent;
static float seconds,actionTime,nextAction,nextSwim,castX,depth,hookX,hookY,topY,fade;
static Action action;
static unsigned feeds,casts,visits,meals;
static bool autoPlay=true;
static int currentBurst;
static float reelT;
static uint16_t *back;

void ripple(float x,float y){
    wake[currentBurst]={x,y,0.f};
    currentBurst=(currentBurst+1)%10;
}
void setScene(int id){
    if(scene==id) return;
    previous=scene;
    scene=id%3;
    fade=0.f;
}
void start(Action what){
    action=what;actionTime=0;biting=-1;reelT=-1;
    lastEvent=what;
    if(what==FEED) {
        feeds++;
        float center=range(84,156);
        for(int i=0;i<12;i++){
            float u=(i%6-2.5f)*18+range(-8,8);
            food[i]={center+u,5.f,range(13.0f,20.5f),.16f*i+range(0,.18f),true};
        }
    }
    if(what==FISHING){
        casts++; castX=range(54,186); depth=range(65,113);
        hookX=castX;hookY=-12; topY=-20;
    }
}
void visit(){
    if(school.count) return;
    int k=pick(7);
    school.kind=k<3?2:k==3?3:k==4?4:k==5?1:0;
    school.count=school.kind==2?3+pick(4):1;
    school.near=school.count==1 && pick(3)!=0;
    school.dir=pick(2)?1:-1;
    school.length=school.count>1?range(14,23):school.near?range(53,73):range(32,45);
    school.x=school.dir==1?-school.length:240+school.length;
    school.y=range(48,170);school.vy=range(-3,3);
    school.speed=school.count>1?range(37,54):range(24,39);
    school.phase=range(0,6.28f);
    visits++;
}
void init(uint16_t *bg,uint32_t seed){
    state=seed?seed:1234567;
    seconds=0;actionTime=0;action=CRUISE;nextAction=range(10,16);nextSwim=range(3,6);
    school.count=0;currentBurst=0;jump=pick(2);lastEvent=0;biting=-1;fade=1.f;
    scene=0;previous=0;back=bg;memcpy(back,scenery[0],sizeof(scenery[0]));
    for(Burst &b:wake) b.age=2.f;
    const int kinds[]={0,1,3,2,2,2};
    const int lengths[]={58,44,47,23,20,22};
    const int levels[]={78,119,151,44,53,39};
    const int initial[]={78,154,99,108,130,152};
    for(int i=0;i<6;i++){
        Body &f=group[i];f=Body{};
        f.x=initial[i];f.y=f.home=levels[i]; f.kind=kinds[i]; f.length=lengths[i];
        f.dir=(i==0||i==2)?1:-1; f.yaw=f.dir==1?0:pi;
        f.pace=i<3?range(13,19):22; f.vx=f.dir*f.pace; f.vy=range(-4,4);
        f.drift=range(0,6.28f); f.phase=range(0,6.28f);
        f.seekX=f.dir==1?199:41; f.seekY=f.y;f.patience=range(2.7f,6.f);
    }
}

void updateEvent(float dt){
    if(!school.count){
        nextSwim-=dt;
        if(nextSwim<=0 && autoPlay) visit();
    }else {
        school.x+=school.dir*dt*school.speed;
        school.y+=dt*school.vy;
        school.phase+=dt*(school.count>1?9:5);
        float margin=school.length+(school.count-1)*22;
        if(school.x< -margin-2 || school.x>242+margin){
            school.count=0;nextSwim=range(5,15);
        }
    }
    if(action==CRUISE) {
        nextAction-=dt;
        if(nextAction>0 || !autoPlay)return;
        // Vary the timing without leaving one event out for a long time.
        if(lastEvent==0) start(jump?FEED:FISHING);
        else start(lastEvent==FEED?FISHING:FEED);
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
            if(p.y>194) p.active=false;
            else any=true;
        }
        if(any && t<12.f)return;
    } else if(action==FISHING) {
        // A weighted float splashes down; a leader pays out, bobs and reels in.
        if(t>=.66f && t-dt<.66f) ripple(castX,15);
        float drift=4*sinf(t*1.8f);
        topY=-22+ease(t/.72f)*39+1.8f*sinf(t*4.5f);
        hookX=castX+drift+38*(1-ease(t/.9f));
        hookY=topY+6+depth*ease((t-.38f)/2.2f);
        if(t>1.7f && biting<0){
            float best=1e8f;
            for(int i=0;i<3;i++){
                float d=squared(group[i].nose()-hookX)+squared(group[i].y-hookY);
                if(d<best){best=d;biting=i;}
            }
        }
        if(biting>=0 && reelT<0) {
            Body &f=group[biting];
            if((t>2.5f && squared(f.nose()-hookX)+squared(f.y-hookY)<80) || t>6.8f){
                reelT=t; ripple(hookX,hookY);
            }
        }
        if(reelT<0)return;
        float r=t-reelT;
        float tug=7*sinf(14*r)*ease(r*5)*(1-ease((r-1.1f)*2));
        topY+=tug;
        hookX+=tug;hookY+=tug;
        float pull=ease((r-.73f)/1.72f);
        hookY=interp(hookY,-22,pull);
        topY=interp(topY,-45,pull);
        if(r>=1.81f && r-dt<1.81f){
            ripple(hookX,hookY);ripple(hookX+3,17);
            Body &f=group[biting];
            f.dir=f.x>120?-1:1;
            f.vx=45*f.dir; f.vy=57;f.boost=1.8f;f.patience=0;
        }
        if(r<2.5f)return;
    }
    action=CRUISE;nextAction=range(15,29);biting=-1;
}
} // namespace pond
