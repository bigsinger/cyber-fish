#pragma once
#include "pixels.h"
namespace pond {
// Positions are reached through the same velocity integrator as free swimming.
// Types: greeting, cleaning, orbit, touch, sideways pass.
bool encounter(){
    if(action!=CRUISE || pair.type || care::data.count<2)return false;
    int a=-1,b=-1,kind=0;
    float best=-1e5f;
    for(int i=0;i<care::data.count;i++)for(int j=i+1;j<care::data.count;j++){
        Body &u=group[i], &v=group[j];
        int k=1;
        if(u.kind==6||v.kind==6)k=5;
        else if(u.kind==5||v.kind==5||u.kind==14||v.kind==14)k=2;
        else if(bottom(u.kind)||bottom(v.kind)||u.kind==11||v.kind==11)k=4;
        else if(u.kind==8||v.kind==8||pick(4)==0)k=3;
        float score=range(0,180)-.6f*fabsf(u.x-v.x)-.45f*fabsf(u.y-v.y)-(k==recentPair?85:0);
        if(score>best){best=score;kind=k;a=i;b=j;}
    }
    if((kind==5&&group[b].kind==6)||(kind==2&&(group[b].kind==5||group[b].kind==14))||
       (kind==3&&group[a].kind==8)||(kind==4&&bottom(group[a].kind))){int tmp=a;a=b;b=tmp;}
    Body &u=group[a],&v=group[b];
    bool seabed=bottom(u.kind)||bottom(v.kind);
    float x=limit((u.x+v.x)*.5f,74,166),y=seabed?192:limit((u.y+v.y)*.5f,60,156);
    pair={kind,a,b,0,x,y}; recentPair=kind;
    return true;
}
void steerPair(int i,float &dx,float &dy){
    bool first=i==pair.a;
    Body &f=group[i];
    float t=pair.age,w=limit((t-1.35f)/2.7f,0,1),r=ease(w)*pi*2;
    float side=first?-1.f:1.f;
    float sep=(group[pair.a].length+group[pair.b].length)*.235f;
    float tx=pair.x+side*sep,ty=pair.y;
    if(pair.type==1){
        ty+=6*sinf(6.f*t+side);tx+=12*ease(w);
    }else if(pair.type==2){
        tx=pair.x+(first?-12+16*sinf(7*t):8);ty+=first?22+5*sinf(10*t):-5;
    }else if(pair.type==3){
        tx=pair.x+(first?-43*cosf(r):4);ty+=first?34*sinf(r):4*sinf(t*4);
    }else if(pair.type==4){
        tx+=side*(8*cosf(6*t)-1);ty+=first?-11+7*sinf(5*t):6;
    }else {
        tx=pair.x+(first?96*ease(w)-48:12);ty+=first?14:-19;
    }
    if(bottom(f.kind))ty=202+(first?5:-6);
    dx=limit((tx-f.x)*3.5f,-72,72);dy=limit((ty-f.y)*3.5f,-72,72);
    if(fabsf(dx)<7 && pair.type!=3)f.yaw=approach(f.yaw,first?0:pi,.065f);
}
void heart(int x,int y,int a){
    const uint16_t bits[]={0x66,0xff,0xff,0xff,0x7e,0x3c,0x18};
    for(int j=0;j<7;j++)for(int i=0;i<8;i++)if(bits[j]&(1<<i)){
        blend(x+i-4,y+j+1,0x702c,a);blend(x+i-4,y+j,j==1&&i==2?0xffdf:0xfa8f,a);
    }
}
void POND_FAST signals(){
    for(int i=0;i<care::data.count;i++){
        Body &f=group[i];
        if(f.reaction>0)heart(rnd(f.x),rnd(surfaceY(f.y)-f.length*.38f-23+f.reaction*13),rnd(255*ease(f.reaction*4)));
    }
    if(pair.type && pair.age>1.65f && pair.age<3.96f){
        float t=pair.age-1.65f;
        if(pair.type==1)heart(rnd(pair.x+8*t),rnd(surfaceY(pair.y)-14-t*10),rnd(255*ease(2.3f-t)));
        else for(int j=0;j<4;j++){
            float a=4*t+1.58f*j;
            water::glint(rnd((pair.x+cosf(a)*14)*16),rnd((surfaceY(pair.y)-8+sinf(a)*14)*16),0xffd4,220);
        }
    }
    if(airTail>0)for(int j=0;j<46;j++){
        float v=seconds*(.23f+(j%6)*.015f)+.283f*j;
        float k=v-floorf(v);
        if(!care::data.aerator && k<1-airTail*.25f)continue;
        float x=29+((j*17)%11)+sinf(v*19+j)*(1+6*k);
        water::bead(rnd(16*x),rnd(16*surfaceY(224-220*k)),11+j*31%42,193,0xbfff);
    }
}
} // namespace pond
