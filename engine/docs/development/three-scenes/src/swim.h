#pragma once
#include "pond.h"

namespace pond {
void swim(int i,float dt) {
    Body &f=group[i];
    bool small=i>=3;
    float margin=f.length*.46f+6;
    float osc=sinf(seconds*.75f+f.drift);
    f.boost=limit(f.boost-dt,0,2);
    f.patience-=dt;
    if(f.patience<0 || (f.x-f.seekX)*f.dir>0){
        if((f.x-f.seekX)*f.dir>0 || pick(3)==0 || f.x<margin+12 || f.x>228-margin) {
            f.dir=(f.x>120)?-1:1;
        }
        f.patience=range(2.4f,6.8f);
        f.seekX=f.dir==1?range(176,238-margin):range(margin+2,64);
        float band=small?10.f:22.f;
        f.seekY=limit(f.home+range(-band,band),30,177);
        f.pace=small?range(20,30):range(10,23);
    }
    float speed=f.pace*(1+.15f*osc+.12f*sinf(1.64f*seconds+i))*(1+f.boost);
    float dx=f.dir*speed;
    float dy=limit((f.seekY-f.y)*.8f+osc*5,-13,13);
    if(small && i!=3) {
        Body &lead=group[3];
        float sep=(i==4?21:40);
        dx=limit(lead.vx+(lead.x-lead.face()*sep-f.x)*1.15f,-43,43);
        dy=limit((lead.y+(i==4?10:-4)-f.y)*1.4f+osc*4,-23,23);
    }
    float gap=1.f;
    bool tracking=false;
    if(action==FEED){
        int goal=-1;float best=1e9f;
        for(int j=0;j<12;j++){
            Drop &p=food[j];
            if(!p.active || p.delay>actionTime) continue;
            float cost=squared(p.x-f.nose())+squared(p.y-f.y);
            if(cost<52.f) {
                p.active=false; meals++; ripple(p.x,p.y);
                f.boost=.6f;f.patience=0;goal=-1;break;
            }
            // Nearby crumbs in front take priority over a sudden U-turn.
            if((p.x-f.x)*f.face()<0) cost+=1100;
            if((j%6)!=i) cost+=560;
            if(cost<best) {goal=j;best=cost;}
        }
        if(goal!=-1){
            Drop &p=food[goal];
            float hunger=ease((actionTime-.18f*i)/.8f);
            dx=interp(dx,limit((p.x-f.nose())*2.9f,-50,50),hunger);
            dy=interp(dy,limit((p.y-f.y)*2.25f+p.speed*.85f,-36,36),hunger);
            gap=.56f;tracking=true;
        } else {
            dy+=(f.home-f.y)*.4f;
        }
    }else if(action==FISHING && i==biting && (reelT<0 || actionTime-reelT<1.81f)) {
        float strength=reelT<0?2.6f:5.6f;
        dx=limit((hookX-f.nose())*strength,-54,54);
        dy=limit((hookY+1-f.y)*strength,-74,50);
        if(reelT>=0) {
            float tug=ease((actionTime-reelT)/.4f);
            f.x+=limit((hookX-f.nose())*dt*13*tug,-3.f,3.f);
            f.y+=limit((hookY+1-f.y)*dt*14*tug,-4.f,4.f);
        }
        gap=.21f;tracking=true;
    }
    // Elliptical separation. Move apart vertically rather than blocking
    // another swimmer for the entire length of the tank.
    for(int j=0;j<6;j++) if(i!=j){
        const Body &o=group[j];
        float lx=.55f*(f.length+o.length)*gap;
        float ly=lx*.49f+3;
        float rx=(f.x-o.x)/lx,ry=(f.y-o.y)/ly;
        float d2=rx*rx+ry*ry;
        if(d2<1){
            float k=(1-d2)*(small?38:25);
            dy+=(ry+(i>j?.24f:-.24f))*k;
            dx+=rx*k*.65f;
        }
    }
    if(f.x<margin+8) dx=limit(dx+(margin+8-f.x)*3,-20,50);
    if(f.x>232-margin) dx=limit(dx-(f.x+margin-232)*3,-50,20);
    float gain=tracking?5.6f:small?3.2f:2.15f;
    f.vx+=(dx-f.vx)*dt*gain;
    f.vy+=(dy-f.vy)*dt*gain;
    f.x=limit(f.x+dt*f.vx,margin-7,247-margin);
    f.y=limit(f.y+dt*f.vy,small?16:22,188);
    float old=f.yaw;
    if(fabsf(f.vx)>3.2f)
        f.yaw=approach(f.yaw,f.vx>=0?0:pi,dt*(tracking?6.1f:small?6:3.95f));
    float inclination=limit(f.vy/(18+fabsf(f.vx)),-.46f,.46f);
    f.pitch+=(inclination-f.pitch)*dt*4.5f;
    f.phase+=dt*((small?6.7f:3.25f)+.104f*(fabsf(f.vx)+fabsf(f.vy)))+fabsf(old-f.yaw)*.45f;
    // Pectoral fins make 18 strokes for 25 tail beats. Wrap both together
    // so the near fin never jumps back at the end of a tail beat.
    if(f.phase>50.f*pi) f.phase-=50.f*pi;
}

void step(float dt){
    seconds+=dt; if(seconds>7200)seconds-=7200;
    updateEvent(dt);
    for(int i=0;i<6;i++) swim(i,dt);
    for(Burst &b:wake)b.age=limit(b.age+dt,0,1.5f);
}
void visitors() {
    for(int i=0;i<school.count;i++){
        float x=school.x-school.dir*i*21;
        float y=school.y+(i%2?7:-4)+5*sinf(school.phase*.24f-i*.85f);
        paintFish(school.kind,x,y,school.length*(i?(.83f+.039f*i):1.f),float(school.dir),
                  .078f*cosf(school.phase*.24f-i*.85f),school.phase+i*1.8f,
                  school.near?255:198);
    }
}

void suspended(float x,float y,uint16_t ink,int a){
    water::glint(rnd(x*16),rnd(y*16),ink,a);
}
void effects() {
    for(const Burst &b:wake) if(b.age<1.1f){
        float k=b.age/1.1f;
        int alpha=rnd(157*(1-k)*(1-k));
        if(b.y<21) {
            float r=2+16*k;
            for(int n=0;n<42;n++){
                float q=n*(6.2831853f/42);
                suspended(b.x+r*cosf(q),b.y+r*.21f*sinf(q),0xdfff,alpha);
            }
        } else {
            for(int j=0;j<5;j++){
                float phi=j*2.39996f;
                float u=b.x+cosf(phi)*k*11;
                float v=b.y-11*k+sinf(phi)*k*8;
                water::bead(rnd(u*16),rnd(v*16),j%2?16:10,alpha,0xbfff);
            }
        }
    }
    if(action==FEED) {
        for(const Drop &p:food){
            if(!p.active||actionTime<p.delay) continue;
            int alpha=int(255*ease((194.f-p.y)/17.f)*ease((12.f-actionTime)*1.25f));
            float x=p.x,y=p.y;
            int u=rnd(x),v=rnd(y);
            for(int j=-1;j<=2;j++)for(int i=-1;i<=2;i++)
                if(i*i+j*j<=4) blend(u+i,v+j,rgb(109,51,14),alpha);
            blend(u,v,rgb(255,224,118),alpha);blend(u+1,v,rgb(241,153,38),alpha);
            blend(u,v+1,rgb(238,134,32),alpha);blend(u-1,v,rgb(255,188,64),alpha);
            suspended(x,y-1,0xfff9,alpha);
        }
    }
}
void line(float x0,float y0,float x1,float y1,uint16_t ink,int alpha){
    float dx=x1-x0,dy=y1-y0;
    int steps=1+int(fabsf(dx)+fabsf(dy));
    for(int j=0;j<=steps;j++){
        float a=(float)j/steps;
        suspended(x0+a*dx,y0+a*dy,ink,alpha);
    }
}
void tackle(){
    if(action!=FISHING)return;
    float x=hookX-3*sinf(2.2f*actionTime), y=topY;
    line(castX+8,-2,x,y-3,0xcfff,196);
    line(x,y+3,hookX,hookY-5,0xdbff,196);
    for(int j=-7;j<=7;j++) {
        int r=abs(j)>5?0:abs(j)>4?1:abs(j)>2?2:3;
        for(int i=-r;i<=r;i++){
            uint16_t c=j<0?rgb(241,57,28):rgb(247,245,206);
            if(abs(j)==1)c=0xfff9;
            if(j>=5 || j==-7) c=rgb(41,64,68);
            if(i==r || i==-r) c=mix565(c,rgb(21,61,61),112);
            if(i==-1 && j>=-4&&j<=3)c=mix565(c,0xffff,152);
            blend(rnd(x)+i,rnd(y)+j,c,255);
        }
    }
    line(hookX,hookY-7,hookX,hookY+1,0xf7ff,236);
    line(hookX,hookY+1,hookX+2,hookY+3,0xe7ff,230);
    line(hookX+2,hookY+3,hookX+4,hookY+2,0xdfff,230);
    line(hookX+4,hookY+2,hookX+4,hookY,0xffff,220);
    for(int j=-2;j<=2;j++) for(int i=-2;i<=2;i++) if(i*i+j*j<=5)
        blend(rnd(hookX)+2+i,rnd(hookY)+j,j<0?0xff08:0xfb23,255);
    suspended(hookX+1,hookY-1,0xffff,226);
}
void frame(uint16_t *target,float elapsed) {
    canvas=target;
    float dt=limit(elapsed,0,.16f);
    fade=limit(fade+dt*1.45f,0,1);
    while(dt>.017f){step(.01667f);dt-=.01667f;}
    if(dt>0) step(dt);
    if(previous!=scene){
        if(fade>=1){memcpy(back,scenery[scene],sizeof(scenery[0]));previous=scene;}
        else {
            int a=rnd(ease(fade)*256.f);
            for(int i=0;i<W*H;i++)back[i]=mix565(scenery[previous][i],scenery[scene][i],a);
        }
    }
    memcpy(target,back,sizeof(scenery[0]));
    water::light(seconds,scene);
    if(school.count && !school.near)visitors();
    tackle();
    const int order[]={3,4,5,2,1,0};
    for(int i:order) {
        Body &f=group[i];
        int kind=f.kind;
        if(scene==1 && i==0) kind=4;
        if(scene==2 && i==2) kind=4;
        paintFish(kind,f.x,f.y,f.length,f.face(),f.pitch,f.phase,i>=3?230:255);
    }
    effects();
    if(school.count && school.near)visitors();
    water::bubbles(seconds,scene);
}
} // namespace pond
