#pragma once
#include "actorpath.h"
#if defined(CONFIG_IDF_TARGET_ESP32S3)
#pragma GCC push_options
#pragma GCC optimize ("O3")
#endif
#include "pond.h"
#if defined(CYBERBOX_S3) && !defined(CYBER_FISH_MODULE)
#include "frameprep.h"
#endif
#ifndef CYBER_FISH_ABI
#include "encounters.h"
#endif
#ifndef CYBER_FISH_MODULE
#include "notes.h"
#endif
#include "celebrate.h"
#if defined(CYBERBOX_S3) && !defined(CYBER_FISH_MODULE)
namespace boxgame { static void fishOverlay(float); }
#elif defined(FISH_VIEWER)
namespace fishDecor { static void overlay(); }
#endif

namespace pond {
#ifndef CYBER_FISH_ABI
void onLine(Body &f,float dt) {
    float r=actionTime-reelT;
    if(r<swimBackAt) {
        float align=ease(r/.17f);
        float kick=sinf(r*19.f)*.19f*(1.f-ease((r-1.4f)*1.3f));
        f.pitch=interp(fight.startPitch,-.19f-.59f*ease((r-.28f)/1.5f)+kick,align);
        f.yaw=approach(f.yaw,fight.dir>0?0.f:pi,dt*6.f);
        float reach=.395f*f.length;
        fight.drawX=interp(fight.startX,hookX+2-fight.dir*reach*cosf(f.pitch),align);
        fight.drawY=interp(fight.startY,hookY-reach*sinf(f.pitch),align);
        f.phase+=dt*(13+5*sinf(9*r));
        f.vx=0;f.vy=0;
    }else{
        // Re-enter from below the nearest end of the bank, decelerating
        // to cruising speed before normal steering takes over.
        float k=limit((r-swimBackAt)/returnSpan,0,1);
        f.dir=fight.resultX<120?1:-1;
        float distance=.95f*f.length+22;
        float travel=distance*k*(1.55f-.55f*k);
        fight.drawX=(f.dir==1?0.f:240.f)+f.dir*(travel-.46f*f.length-3);
        fight.drawY=f.home+9*(1.f-k)+2*sinf(5*k);
        f.yaw=f.dir>0?0.f:pi;
        f.pitch=-.12f+.09f*cosf(5*k);
        f.phase+=dt*(9-4*k);
        f.vx=f.dir*distance*(1.55f-1.1f*k)/returnSpan;
        f.vy=(-9+10*cosf(5*k))/returnSpan;
        f.patience=0;f.boost=0;
    }
    // Retain a bounded collision proxy as the rendered pose leaves the tank.
    f.x=limit(fight.drawX,0,240);
    f.y=limit(fight.drawY,0,239);
    if(f.phase>50.f*pi) f.phase-=50.f*pi;
}
void POND_FAST swim(int i,float dt) {
    Body &f=group[i];
    f.length=petSize(care::data.tank[i]);
    if(f.bite>=0){f.bite+=dt*1.25f;if(f.bite>1)f.bite=-1;}
    f.reaction=limit(f.reaction-dt,0,1);
    if(i==biting && hooked()){onLine(f,dt);return;}
    bool chasing=i==biting && action==FISHING && reelT<0;
    bool fleeing=i==biting && action==FISHING && fight.resolved && !fight.land;
    // 固着的伙伴不追逐饲料或掉头。保留饿度、互动爱心和枝梢摆动。
    if(anchored(f.kind)){
        if(action==FEED)for(auto &p:food){
            if(!p.active||p.delay>actionTime||p.y<f.y-18||fabsf(f.x-p.x)>.33f*f.length)continue;
            p.active=false;meals++;f.bite=0;care::meal(i);ripple(p.x,p.y);break;
        }
        f.vx=f.vy=f.yaw=f.pitch=0;
        f.phase+=dt*1.6f;
        if(f.phase>50*pi)f.phase-=50*pi;
        return;
    }
    bool small=f.kind==2,ground=bottom(f.kind);
    bool meeting=pair.type && (i==pair.a||i==pair.b);
    float margin=f.length*.46f+6;
    float osc=sinf(seconds*.75f+f.drift);
    f.boost=limit(f.boost-dt,0,2);
    f.patience-=dt;
#ifndef FISH_C3
    // 长距离巡游中只调整速度和深度。按鱼身长度预留转弯空间，避免贴墙停住。
    const bool gold=f.kind==23;
    const bool startled=ascii::shake>0&&action==CRUISE&&!meeting;
    const bool cruising=!startled&&fishbody::swimmer(f.kind)&&!meeting&&!chasing&&!fleeing&&action!=FEED;
    if(gold){
        if(f.patience<0){
            f.patience=range(5.5f,10.5f);
            f.pace=range(5.4f,7.4f);
            f.seekY=f.home+range(-8,8);
        }
    }else
#endif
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
#ifndef FISH_C3
    if(cruising){
        const float room=gold?.62f*f.length+6.5f:margin+8.f;
        if(f.x<room && f.dir<0){f.dir=1;f.seekX=W-room;}
        if(f.x>W-room && f.dir>0){f.dir=-1;f.seekX=room;}
    }
#endif
    float speed=f.pace*(1+.15f*osc+.12f*sinf(1.64f*seconds+i))*(1+f.boost);
    float dx=f.dir*speed;
    float dy=limit((f.seekY-f.y)*.8f+osc*5,-13,13);
    if(f.kind==8){dx*=.38f;dy+=13*sinf(seconds*2.4f+f.drift);}
    // Free swimming: short shrimp darts, a ray's long glides and a whale's slow heave.
    // 25 拍时相位回绕。以下各频率恰好在此期间走完整数个周期。
    const float beat=f.phase+f.drift;
    switch(f.kind){
    case 14:dx*=.48f+1.7f*ease((sinf(beat)-.73f)*4);dy+=3*sinf(2*beat);break;
    case 15:dx*=.81f;dy+=7*sinf(beat*.48f);break;
    case 16:dx*=1.38f;dy*=.66f;break;
    case 17:dx*=.68f;dy+=4.5f*sinf(beat*.40f);break;
    case 18:dx*=1.09f+.33f*cosf(beat);dy+=6*sinf(beat*.88f);break;
    case 21:dx*=1.2f+.20f*cosf(beat);dy+=5*sinf(beat*.8f);break;
#ifndef FISH_C3
    case 23:
        // 转弯先收力，再顺着头部转向蹬尾。纵向只追随深度目标和缓慢的浮沉。
        dx=interp(f.face(),float(f.dir),.45f)*f.pace*(1+.13f*osc+.08f*sinf(beat*.48f))*(1+f.boost);
        dx*=1.f-.006f*(f.length-106.f);
        dy=limit((f.seekY-f.y)*.38f+1.32f*osc+.74f*sinf(beat*.40f),-4.4f,4.4f);
        break;
#endif
    case 19:dx*=.79f;dy+=8*sinf(beat*.60f);break;
    }
    if(ground){dx*=f.kind==6?.8f:f.kind==13?.28f:.10f;dy=0;}
    int leader=-1;
    if(small)for(int j=0;j<i;j++)if(group[j].kind==2){leader=j;break;}
    if(leader>=0) {
        Body &lead=group[leader];
        float sep=(i-leader)*21;
        dx=limit(lead.vx+(lead.x-lead.face()*sep-f.x)*1.15f,-43,43);
        dy=limit((lead.y+(i==4?10:-4)-f.y)*1.4f+osc*4,-23,23);
    }
    float gap=1.f;
    bool tracking=false;
    if(meeting){
        steerPair(i,dx,dy);tracking=true;
    }else if(action==FEED){
        int goal=-1;float best=1e9f;
        const float face=f.face(),nose=ground?f.x:f.x+.399f*f.length*face;
        for(int j=0;j<12;j++){
            Drop &p=food[j];
            if(!p.active || p.delay>actionTime) continue;
            float cost=squared(p.x-nose)+squared(p.y-f.y);
            if(cost<(ground?230.f:52.f)) {
                p.active=false; meals++; ripple(p.x,p.y);
                f.bite=0;care::meal(i);
                f.boost=.6f;f.patience=0;goal=-1;break;
            }
            // Nearby crumbs in front take priority over a sudden U-turn.
            if((p.x-f.x)*face<0) cost+=1100;
            if((j%care::data.count)!=i) cost+=560;
            if(bottom(visibleKind(j%care::data.count)) && !ground && p.y<186)continue;
            if(cost<best) {goal=j;best=cost;}
        }
        if(goal!=-1){
            Drop &p=food[goal];
            float hunger=ease((actionTime-.18f*i)/.8f);
            dx=ground?limit((p.x-f.x)*2,-28,28):interp(dx,limit((p.x-nose)*2.9f,-50,50),hunger);
            dy=interp(dy,limit((p.y-f.y)*2.25f+p.speed*.85f,-36,36),hunger);
            gap=.56f;tracking=true;
        } else {
            dy+=(f.home-f.y)*.4f;
        }
    }else if(chasing) {
        dx=limit((hookX+2-.399f*f.length*fight.dir-f.x)*3.6f,-54,54);
        dy=limit((hookY-f.y)*3.6f,-54,54);
        gap=.21f;tracking=true;
    }else if(fleeing) {
        float u=actionTime-reelT-fight.resultTime;
        float strength=1.f-ease((u-.57f)/.64f);
        dx=interp(dx,54*fight.dir+11*sinf(19*u),strength);
        dy=interp(dy,limit((181.f-f.y)*3.f,0,74)+7*sinf(23*u),strength);
        gap=.55f;tracking=true;
    }
#ifndef FISH_C3
    if(startled){
        // 分批反应，快速俯冲后减速滑行。用实际速度推动鱼、朝向与尾拍，不挪动画布。
        float t=frightSpan-ascii::shake-.039f*((i*3)%5);
        float power=ease(t/.085f)*(1-ease((t-.22f)/1.18f));
        if(f.x<margin+5 && f.dir<0)f.dir=1;
        if(f.x>235-margin && f.dir>0)f.dir=-1;
        float side=f.dir*(ground?22.f:gold?37.f:small?98.f:73.f);
        float dive=f.home>126?-1.f:1.f;
        float curve=(i%2?1.f:-1.f)*16.f*sinf(5.3f*t);
        dx=interp(dx,side,power);
        if(!ground)dy=interp(dy,(gold?44.f:59.f)*dive+curve,power);
        tracking=power>.03f;gap=.72f;
    }
#endif
    // Elliptical separation. Move apart vertically rather than blocking
    // another swimmer for the entire length of the tank.
    for(int j=0;j<care::data.count;j++) if(i!=j && !chasing && !meeting && !(j==biting && hooked())){
        const Body &o=group[j];
        float lx=.55f*(f.length+o.length)*gap;
        float ly=lx*.49f+3;
#ifdef CARE_ELEMENTS
        // 24 个元素仅为邻近个体做两次除法。
        if(fabsf(f.x-o.x)>=lx||fabsf(f.y-o.y)>=ly)continue;
#endif
        float rx=(f.x-o.x)/lx,ry=(f.y-o.y)/ly;
        float d2=rx*rx+ry*ry;
        if(d2<1){
            float k=(1-d2)*(small?38:25);
#ifndef FISH_C3
            // 大鱼惯性大，混养时让小鱼多避一些，避免擦身而过就突然改变航向。
            if(gold&&!tracking)k*=.23f;
#endif
            dy+=(ry+(i>j?.24f:-.24f))*k;
            dx+=rx*k*.65f;
        }
    }
    if(!chasing && f.x<margin+8) dx=limit(dx+(margin+8-f.x)*3,-20,50);
    if(!chasing && f.x>232-margin) dx=limit(dx-(f.x+margin-232)*3,-50,20);
    if(ascii::sleep>0&&ascii::sleepy==i&&action==CRUISE){dx=0;dy=sinf(seconds*2)*3;}
    if(ground){dy=(f.home-f.y)*3;dx=limit(dx,-32,32);}
    if(!chasing && !fleeing && !meeting && care::data.oxygen<35){dx*=.72f;dy*=.72f;}
    float gain=tracking?5.6f:small?3.2f:2.15f;
#ifndef FISH_C3
    if(startled&&tracking)gain=8.5f;
    if(gold&&!tracking){
        gain=1.33f;
        float top=8.6f*(1.f+f.boost);
        dx=limit(dx,-top,top);
        dy=limit(dy,-5,5);
    }
#endif
    f.vx+=(dx-f.vx)*dt*gain;
    f.vy+=(dy-f.vy)*dt*gain;
    ActorPath path{f.x,f.vx};
    f.y=limit(f.y+dt*f.vy,small?16:22,ground?218:194);
    float old=f.yaw;
#ifndef FISH_C3
    // 进入弯道时锁定弯曲方向。迎面时速度短暂波动不会让尾巴突然换边。
    if(old==0.f||old==pi)f.turningLeft=old==0.f;
    if(cruising&&leader<0){
        // 先转头再让速度过零。起弯与收尾放缓，中段维持连贯的弧线。
        const float progress=old*(1.f/pi);
        const float ramp=.60f+2.16f*progress*(1-progress);
        const float turn=gold?1.56f:small?4.6f:3.23f;
        f.yaw=approach(old,f.dir>0?0.f:pi,dt*turn*ramp);
    }else
#endif
    if(chasing){
        int face=fabsf(dx)>9.f?path.heading(fight.dir):fight.dir;
        f.yaw=approach(f.yaw,face>0?0.f:pi,dt*6.1f);
    }else if(fabsf(f.vx)>.35f)
        f.yaw=approach(f.yaw,f.vx>=0?0:pi,dt*(tracking?6.1f:small?6:f.kind==23?2.85f:3.95f));
    // 最后贴近鱼钩时保留对齐鱼嘴的微调，普通游动先转身再向前。
    float next=chasing&&fabsf(dx)<=9.f?f.x+dt*f.vx:path.glide(dt,f.yaw>pi*.5f);
    f.x=limit(next,margin-7,247-margin);
    float inclination=limit(f.vy/(18+fabsf(f.vx)),-.46f,.46f);
#ifndef FISH_C3
    if(gold&&!tracking){
        inclination=limit(f.vy*.035f,-.14f,.14f);
        f.pitch+=(inclination-f.pitch)*dt*2.05f;
    }else
#endif
    f.pitch+=(inclination-f.pitch)*dt*4.5f;
    float rate=f.kind==23?.46f:f.kind==17?.52f:f.kind==15?.66f:f.kind==14?1.44f:f.kind==18?1.27f:1.f;
#ifndef FISH_C3
    if(gold&&!tracking)rate=.58f;
    if(startled&&tracking)rate*=gold?1.88f:1.36f;
#endif
    f.phase+=dt*rate*((small?6.7f:3.25f)+.104f*(fabsf(f.vx)+fabsf(f.vy)))+fabsf(old-f.yaw)*.45f;
    // Pectoral fins make 18 strokes for 25 tail beats. Wrap both together
    // so the near fin never jumps back at the end of a tail beat.
    if(f.phase>50.f*pi) f.phase-=50.f*pi;
}

void POND_FAST step(float dt){
    seconds+=dt; if(seconds>7200)seconds-=7200;
    care::step(dt);ascii::tick(dt);
    if(autoPlay && (classic()||style==4)
#ifdef CYBER_PORTABLE_BANK
       && (portableplay::store.meta().autoBits&64)
#endif
#ifdef CARE_ELEMENTS
       && care::data.count
#endif
       && (nextSurprise-=dt)<=0){
#ifdef CARE_ELEMENTS
        if(!(care::elementMask()&(1u<<17)))nap();
        else
#endif
        if(pick(3)||!nap())ascii::whale=0;
        nextSurprise=range(28,54);
    }
    airTail=care::data.aerator?4.f:limit(airTail-dt,0,4);
    if(pair.type){
        pair.age+=dt;
        if(pair.age>4.2f){
            for(int i=0;i<care::data.count;i++)if(i==pair.a || i==pair.b){
                group[i].dir=group[i].x<pair.x?-1:1;
                group[i].seekX=group[i].dir==1?200:40;
                group[i].boost=.65f;
            }
            pair={};nextPair=range(7,14);
        }
    }else if(autoPlay && action==CRUISE
#ifdef CYBER_PORTABLE_BANK
             && (portableplay::store.meta().autoBits&8)
#endif
             && care::data.count>1 && (nextPair-=dt)<=0 && nextAction>5)encounter();
    updateEvent(dt);
    for(int i=0;i<care::data.count;i++) swim(i,dt);
    for(Burst &b:wake)b.age=limit(b.age+dt,0,1.5f);
}
#endif
inline void drawFish(int k,float x,float y,float length,float dir,float pitch,float phase,int alpha){
#ifdef CYBER_FISH_MODULE
    fishabi::api->visitor(k,x,y,length,dir,pitch,phase,alpha);
#else
    y=surfaceY(y);
#ifdef FISH_C3
    drawResident(k,k,style,x,y,length,dir,pitch,phase,alpha,-1,50,false);
#else
#ifdef __wasm__
    SpritePass pass(x,y,length,style!=4);
#endif
    if(style>=6)life::paint(k,0,style,x,y,length,dir,pitch,phase,alpha,-1);
    else if(style==5)paintMeadowPet(k,0,style,x,y,length,dir,pitch,phase,alpha,-1);
    else if(style==4)ascii::fish(k,k,x,y,length,dir,pitch,phase,alpha,-1,50,false);
    else if(style==1)paintCyberFish(k,x,y,length,dir,pitch,phase,alpha);
    else if(!style)paintFish(k,x,y,length,dir,pitch,phase,alpha);
    else paintPet(k,k,style,x,y,length,dir,pitch,phase,alpha);
#endif
#endif
}
#ifndef CYBER_FISH_ABI
void POND_FAST visitors() {
#ifndef FISH_C3
    if(school.count>1){
        // 前导鱼、两翼和尾队共享一条弯曲的泳道。每列延迟转向，各条鱼的相位不完全一致。
        constexpr int8_t slots[][2]={{0,0},{1,-1},{1,1},{2,0},{2,-2},{2,2},{3,-1},{3,1},
                                      {3,-3},{3,3},{4,-2},{4,2},{4,0},{5,1},{5,-1},{6,0}};
        for(int j=school.count-1;j>=0;--j){
            int column=slots[j][0],row=slots[j][1];
            float sway=school.phase*.155f-column*.72f;
            float a=school.phase*.27f+j*2.35f;
            float scale=.82f+.039f*((j*11)%8);
            float behind=column*(style==4?43.f:26.f)+2.7f*sinf(a)+fabsf(float(row))*1.8f;
            float x=school.x-school.dir*behind;
            if(x< -36.f||x>276.f)continue;
            float y=school.y+row*(10.4f+2.5f*cosf(sway*.7f))+13*sinf(sway)+3*cosf(a);
            float tilt=.26f*cosf(sway)-.09f*sinf(a);
            drawFish(school.kind,x,y,school.length*scale,float(school.dir),tilt,
                     school.phase+.91f*j,255-11*column);
        }
        return;
    }
#endif
    for(int i=0;i<school.count;i++){
        float x=school.x-school.dir*i*21;
        float y=school.y+(i%2?7:-4)+5*sinf(school.phase*.24f-i*.85f);
        drawFish(school.kind,x,y,school.length*(i?(.83f+.039f*i):1.f),float(school.dir),
                  .078f*cosf(school.phase*.24f-i*.85f),school.phase+i*1.8f,
                  school.near?255:198);
    }
}

void suspended(float x,float y,uint16_t ink,int a){
    water::glint(rnd(x*16),rnd(y*16),ink,a);
}
#ifndef FISH_C3
// 两端共用 whale / shake / school 的动画时钟，预览不用额外传粒子坐标。
inline void whalePass(){
    const float age=ascii::whale;
    if(age<0.f)return;
    // 先上浮，呼气后滑入深水。背部出水时推进速度放缓，尾鳍仍有余摆。
    float rise=ease((age-.55f)/3.35f)-ease((age-6.35f)/3.55f);
    float x=283-32*age+35*ease((age-3)/4.f);
    float y=surfaceY(132-57*rise+3.2f*cosf(age*2.08f));
    float size=109.f+30.f*rise;
    float pitch=.039f*cosf(age*2.3f)-.31f*sinf(pi*limit((age-.55f)/3.35f,0,1))
               +.36f*sinf(pi*limit((age-6.35f)/3.55f,0,1));
    const float beat=age*2.68f;
    bool letters=style==4;
    if(letters){
        // 字符鱼缸保留字符鲸，大号多行轮廓随呼吸上下浮动。
        auto p=ascii::pal;
        int offset=rnd(3*sinf(beat));
        ascii::row(x-4,y-15,"   _______   ",p->light,218,2);
        ascii::row(x-4,y-7," /         \\ ",p->main,238,2);
        ascii::row(x-4,y,"( O         )",p->main,255,2);
        ascii::row(x-4,y+7," \\___  ____/ ",p->light,245,2);
        ascii::row(x,y+15,"     \\/     ",p->accent,237,2);
        ascii::row(x+67,y+offset,"><",p->light,248,2);
    }else{
#ifdef __wasm__
        SpritePass pass(x,y,size);
#endif
#ifdef CYBER_FISH_MODULE
        fishabi::api->animal(17,0,x,y,size,-1,pitch,beat,246,-1,style);
#else
        shoal::animal(17,0,x,y,size,-1,pitch,beat,246,-1,style);
#endif
    }
    // 尾涡气泡按尾拍逐个脱落，离开鲸尾后上升并消散。
    for(int i=0;i<22;i++){
        float u=fmodf(age*.81f+i*.41421f,1.f);
        float bx=x+size*(letters?.48f:.52f)+28*u+4*sinf(i*1.8f+age);
        float by=y+6*cosf(beat-1.7f*u)-pitch*size*.46f-29*u*u;
        water::bead(rnd(bx*16),rnd(by*16),11+i%4*6,int(164*(1-u)),0xd7ff);
    }
    // 喷气孔分两次呼气。各束水珠沿抛物线散开，初段密、末段化成薄雾。
    const float ox=x-size*.155f,oy=y-size*(letters?.11f:.158f);
    for(int puff=0;puff<2;puff++){
        float t=age-3.5f-puff*1.7f;
        if(t<0||t>1.92f)continue;
        // 喷柱先向上收束再分叉，侧面给一层青蓝阴影，在明亮的水草缸里也能看清。
        float force=ease(t/.27f)*(1-ease((t-.72f)/.61f));
        int height=rnd((puff?21:29)*force);
        for(int j=0;j<height;j++){
            float h=j/30.f;
            float width=.75f+12.f*h*h*h;
            float drift=.45f*sinf(7*t+h*2);
            int a=int(248*force*(1-.47f*h));
            for(int sign=-1;sign<=1;sign+=2){
                float px=ox+drift+sign*width;
                suspended(px+sign,oy-j,0x049b,a*2/3);
                suspended(px,oy-j,0xffff,a);
                if(j<14)suspended(px-sign*.85f,oy-j,0xdfff,a);
            }
        }
        for(int j=0;j<108;j++){
            float u=t-((j*47)%109)*.009f;
            if(u<=0||u>=.91f)continue;
            float strength=(j%9)*.027f+.79f;
            float spread=float((j*13)%59-29);
            float px=ox+u*(spread*1.55f+5);
            float py=oy-(puff?142.f:168.f)*strength*u+181.f*u*u;
            if(py>oy)continue;
            int a=int((245-137*u)*(1-.19f*t));
            water::bead(rnd(px*16),rnd(py*16),13+(j%4)*4,a,j%3?0xdfff:0xffff);
            if(u<.27f)suspended(px,py+1,0xffff,a);
        }
    }
}
inline void startledWater(){
    if(ascii::shake<=0)return;
    float t=frightSpan-ascii::shake;
    for(int ring=0;ring<3;ring++){
        float u=t-ring*.16f;
        if(u<0||u>1.04f)continue;
        float r=9+151*u;
        for(int i=0;i<=144;i++){
            unsigned phase=unsigned(i*512/144);
            float x=120+r*water::wave(phase+256)/256.f;
            float y=11+r*water::wave(phase)/256.f;
            int a=int((1-u*.94f)*(i%7?202:235));
            suspended(x,surfaceY(y)+1,0x0413,a/2);
            suspended(x,surfaceY(y),0xefff,a);
        }
    }
    for(int i=0;i<care::data.count;i++){
        const auto &f=group[i];if(anchored(f.kind))continue;
        // 依据已发送到浏览器的偏航角、俯仰角和反应时间计算尾流。
        // 无需另传九条鱼的实时速度，也不会在预览丢失这一层。
        float age=t-.039f*((i*3)%5);
        if(age<=.05f||age>=1.6f)continue;
        float power=ease((age-.05f)/.18f)*(1-ease((age-.45f)/1.15f));
        float extent=f.kind==23?10.f:bottom(f.kind)?5.f:f.kind==2?19.f:15.f;
        float heading=f.face();
        for(int j=0;j<8;j++){
            float u=fmodf(t*2.6f+j*.127f,1.f);
            float x=f.x-heading*(.44f*f.length+extent*u);
            float y=f.y-f.pitch*(.35f*f.length+extent*u)+4*sinf(i+j*8+t*5);
            water::bead(rnd(x*16),rnd(surfaceY(y)*16),13+4*(j%3),
                        int(220*(1-u)*power),0xcfff);
        }
    }
}
#endif
void prizeSplash(float age){
    if(age<0 || age>=1.6f)return;
    if(age<.92f){
        float k=age/.92f;
        for(int j=0;j<13;j++){
            float v=(j-6)/6.f;
            float y=surfaceY(15)-k*(38+8*(j%3))+k*k*76;
            water::bead(rnd((fight.resultX+v*(4+36*k))*16),rnd(y*16),
                        j%3==0?25:16,rnd(224*(1-k)),0xdfff);
        }
    }
    // Gold five-point stars with a bright upper facet and amber outline.
    static constexpr uint16_t star[11]={
        0x020,0x020,0x070,0x0f8,0x7ff,0x3fe,0x1fc,0x0f8,0x0d8,0x18c,0x104
    };
    for(int n=-1;n<=1;n++){
        float k=(age-(n+1)*.09f)/1.33f;
        if(k<0 || k>=1)continue;
        int alpha=rnd(255*ease(k*6.f)*ease((1-k)*3.4f));
        int x=rnd(fight.resultX+n*(9+19*ease(k*2)));
        int y=rnd(surfaceY(8)+(n?35:22)*ease(k*3)-11*k);
        for(int j=0;j<11;j++)for(int i=0;i<11;i++)if(star[j]&(1u<<i)){
            bool edge=i==0 || i==10 || j==0 || j==10 ||
                !(star[j]&(1u<<(i-1))) || !(star[j]&(1u<<(i+1))) ||
                !(star[j-1]&(1u<<i)) || !(star[j+1]&(1u<<i));
            uint16_t ink=edge?rgb(198,96,3):i+j<10?rgb(255,253,152):rgb(255,202,12);
            blend(x+i-5,y+j-5,ink,alpha);
        }
        blend(x-1,y-1,0xffff,alpha);
    }
}
void POND_FAST effects() {
    if(action==FISHING && fight.resolved && fight.land)
        prizeSplash(actionTime-reelT-fight.resultTime);
    for(const Burst &b:wake) if(b.age<1.1f){
        float k=b.age/1.1f;
        int alpha=rnd(157*(1-k)*(1-k));
        if(b.y<21) {
            float r=2+16*k;
            for(int n=0;n<42;n++){
                float q=n*(6.2831853f/42);
                suspended(b.x+r*cosf(q),surfaceY(b.y)+r*.21f*sinf(q),0xdfff,alpha);
            }
        } else {
            for(int j=0;j<5;j++){
                float phi=j*2.39996f;
                float u=b.x+cosf(phi)*k*11;
                float v=surfaceY(b.y)-11*k+sinf(phi)*k*8;
                water::bead(rnd(u*16),rnd(v*16),j%2?16:10,alpha,0xbfff);
            }
        }
    }
    if(action==FEED) {
        for(const Drop &p:food){
            if(!p.active||actionTime<p.delay) continue;
            int alpha=int(255*ease((210.f-p.y)/10.f)*ease((12.f-actionTime)*1.25f));
            float x=p.x,y=surfaceY(p.y);
            if(style==4){ascii::letter(x,y,'*',ascii::pal->accent,alpha,1);continue;}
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
void POND_FAST tackle(){
    if(action!=FISHING)return;
    float x=hookX-3*sinf(2.2f*actionTime), y=surfaceY(topY);
    const float hookY=surfaceY(pond::hookY);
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
    if(fight.resolved && !fight.land)return;
    for(int j=-2;j<=2;j++) for(int i=-2;i<=2;i++) if(i*i+j*j<=5)
        blend(rnd(hookX)+2+i,rnd(hookY)+j,j<0?0xff08:0xfb23,255);
    suspended(hookX+1,hookY-1,0xffff,226);
}
// A short, read-only exhibit can run even when the tank and storage are full.
// The actual tank and its event clock are paused, never replaced or serialized.
#endif
constexpr float demoDuration=30.f;
#ifndef CYBER_FISH_ABI
inline void exhibit(float t){
#if defined(FISH_C3) && !FISH_EXTRA
    const int species[]={0,4,2,8,5,7};
#else
    const int species[]={17,16,15,19,18,14};
#endif
    const float xs[]={76,171,75,169,100,183}, ys[]={87,118,148,169,192,207};
    const float span[]={32,26,27,23,29,25};
    const float rates[]={.31f,.63f,.39f,.43f,.76f,.67f};
    const float offset[]={-.9f,2.9f,1.9f,-.7f,-1.8f,1.2f};
    for(int i=0;i<6;i++){
        float a=t*rates[i]+offset[i],x=xs[i]+span[i]*sinf(a);
        float y=ys[i]+(i==5?3:6)*sinf(1.7f*a+i);
        float facing=limit(5*cosf(a),-1,1),pitch=.085f*cosf(a*1.7f+i);
        care::Pet model={};model.species=species[i];model.level=1;
        drawResident(species[i],0,style,x,y,petSize(model),facing,pitch,
                     t*(2.7f+.82f*i)+i,255,-1,40,false);
    }
}
#endif
inline void paintWater(uint16_t *target,float t){
#ifdef CYBER_FISH_MODULE
    ascii::pal=ascii::palettes+(classic()?scene-19:0);
    fishabi::api->plate(target,t,fade,ascii::shake);
#else
#ifdef __wasm__
    // 仿真背景仅在换景时解码一次。水面光斑仍按逻辑坐标叠加在高清底图上。
    if(retina::enabled && scene==retina::photoScene && (scene<3 || (scene>=13 && scene<19))){
        ascii::pal=ascii::palettes;
        previous=scene;
        canvas=retina::frame;retina::hi=true;
        memcpy(canvas,retina::photo,sizeof(retina::photo));
        if(scene<3)water::light(t,scene);
        else themes::light(t,themeId(scene),themeType(scene));
        return;
    }
#endif
    if(classic()){
        ascii::pal=&ascii::palettes[scene-19];
        const uint16_t c=ascii::pal->back;
        if(!c)memset(target,0,W*frameRows*2);
#if defined(CYBERBOX_S3) && defined(CONFIG_IDF_TARGET_ESP32S3)
        else{
            // 外部帧按缓存行对齐。一次填两格，避免每个像素都做一次半字写入。
            uint16_t *dst=(uint16_t*)__builtin_assume_aligned(target,4);
            const uint32_t pair=uint32_t(c)*0x10001u;
            for(int i=0;i<W*frameRows;i+=2)memcpy(dst+i,&pair,sizeof(pair));
        }
#else
        else for(int i=0;i<W*frameRows;i++)target[i]=c;
#endif
        ascii::seabed(scene-19,t);
        previous=scene;
    }else{
    ascii::pal=ascii::palettes;
#if defined(FISH_C3)
#ifdef __wasm__
    memcpy(target,back,W*H*2);
#else
    if(!stripeart::paint(scene,target))memset(target,0,W*frameRows*2);
#endif
    previous=scene;
#if FISH_EXTRA
    if(scene>=25)habitat::animate(scene,t,int(ascii::timeOfDay));
    else if(inValley())meadow::animate(t);
    else
#endif
    themes::light(t,themeId(scene),0);
#else
    if(previous!=scene && fade<1){
        // 渐变帧不复用，直接写入显示缓冲，省去一次整屏的外部内存读写。
        int a=rnd(ease(fade)*256.f);
        const auto from=background(previous),to=background(scene);
        for(int i=0;i<W*H;i++)
            target[i]=mix565(backdropAt(previous,from,i),backdropAt(scene,to,i),a);
    }else{
#if defined(CONFIG_IDF_TARGET_ESP32S3)
        const auto *plate=background(scene);
#ifdef CYBERBOX_S3
        if(!frameprep::current||!frameprep::current->water(scene,plate,W*H*2))
#endif
            memcpy(target,plate,W*H*2);
        previous=scene;
#else
        if(previous!=scene){
            if(scene<25)memcpy(back,background(scene),W*H*2);
            else for(int i=0;i<W*H;i++)back[i]=backdropAt(scene,nullptr,i);
            previous=scene;
        }
        memcpy(target,back,W*H*2);
#endif
    }
    if(scene>=25)habitat::animate(scene,t,int(ascii::timeOfDay));
    else if(inValley())meadow::animate(t);
    else if(scene==3)cyber::light(t);
    else if(scene<3)water::light(t,scene);
    else themes::light(t,themeId(scene),themeType(scene));
#endif
    }
#ifdef __wasm__
    if(retina::enabled){
        // 像素背景、字符主题和未取得高清底图时保留原像素格。
        canvas=retina::frame;retina::hi=true;
        for(int y=0;y<H;y++){
            auto *out=canvas+y*960;
            for(int x=0;x<W;x++)out[x*2]=out[x*2+1]=target[y*W+x];
            memcpy(out+480,out,480*2);
        }
    }
#endif
#endif
}

#ifndef CYBER_FISH_MODULE
// RGB565 只有 32 + 64 + 32 个分量值。提前计算亮度，精确保留 mix565 的舍入规则。
inline void dimPixels(uint16_t *target,int count,int percent){
    uint16_t red[32],green[64],blue[32];
    const unsigned gain=percent*256/100;
    for(unsigned i=0;i<64;++i){
        unsigned v=(i*gain+128)>>8;
        green[i]=v<<5;
        if(i<32){red[i]=v<<11;blue[i]=v;}
    }
    for(int i=0;i<count;++i){
        unsigned p=target[i];
        target[i]=red[p>>11]|green[(p>>5)&63]|blue[p&31];
    }
}
inline void dimFrame(uint16_t *target,int percent){
    dimPixels(target,spriteSide()*bufferHeight(),percent);
}

// 统一条带与整帧的收尾顺序。先镜像场景，时间和文字仍从左向右显示。
inline void finishFrame(uint16_t *target){
    const int side=spriteSide();
    if(mirror)for(int y=0;y<bufferHeight();y++)for(int x=0;x<side/2;x++){
        uint16_t &a=target[y*side+x],&b=target[y*side+side-x-1],c=a;a=b;b=c;
    }
    notes::draw();
    widgets::draw(int(ascii::timeOfDay));
#if !defined(CYBERBOX_S3)
    if(brightness<100)dimFrame(target,brightness);
#endif
}
#endif
#ifdef CYBER_FISH_ABI
// frame 由 fishhost.h 派发给当前安装的签名模块。
void frame(uint16_t *target,float elapsed);
#else
void POND_FAST frame(uint16_t *target,float elapsed) {
    canvas=target;
#ifdef __wasm__
    retina::hi=false;
#endif
    float dt=limit(elapsed,0,.16f);
    heartsLeft=limit(heartsLeft-dt,0,durationFx);
    treasureLeft=limit(treasureLeft-dt,0,durationFx);
    fade=limit(fade+dt*1.45f,0,1);
    // 最后一个试映帧仍冻结养成与事件，下一帧才恢复。五段共用同一次判定。
    static bool exhibitFrame;
    if(frameTop==0)exhibitFrame=showcase>0;
    if(exhibitFrame){
        showcase=limit(showcase-elapsed,0,demoDuration);
        paintWater(target,seconds+demoDuration-showcase);
        exhibit(demoDuration-showcase);
    }else{
    while(dt>.017f){step(.01667f);dt-=.01667f;}
    if(dt>0) step(dt);
    paintWater(target,seconds);
#ifdef FISH_C3
    ascii::drawWhale(inValley()?46.f:0.f);
#else
    whalePass();
    startledWater();
#endif
    if(school.count && !school.near)visitors();
    tackle();
    const uint8_t order[]={
#ifdef CARE_ELEMENTS
        22,20,9,10,11,12,13,14,15,16,17,18,19,21,
#endif
        3,4,5,6,7,8,2,1,0
#ifdef CARE_ELEMENTS
        ,23
#endif
    };
    static_assert(sizeof(order)/sizeof(order[0])==care::tankLimit,"draw every resident");
    for(int i:order) {
        if(i>=care::data.count)continue;
        Body &f=group[i];
        bool carried=hooked() && i==biting;
        float wiggle=f.reaction>0?sinf(23*f.reaction)*f.reaction:0;
        const auto &p=care::data.tank[i];
        float x=carried?fight.drawX:f.x,y=carried?fight.drawY:f.y-4*wiggle;
        bool asleep=ascii::sleep>0&&ascii::sleepy==i;
        drawResident(f.kind,0,style,x,surfaceY(y),f.length,f.face(),f.pitch+.19f*wiggle,
                     f.phase,255,f.bite,p.hunger,asleep
#ifndef FISH_C3
                     ,f.turningLeft
#endif
                     );
    }
    effects();
    if(school.count && school.near)visitors();
    if(scene<valley&&!classic()&&(scene==3||themeId(scene)!=6))water::bubbles(seconds,scene<3?scene:2);
    signals();
    celebrate::draw();
    }
#ifndef CYBER_FISH_MODULE
#ifdef CYBERBOX_S3
    boxgame::fishOverlay(elapsed);
#elif defined(FISH_VIEWER)
    fishDecor::overlay();
#endif
    finishFrame(canvas);
#endif
}
#endif
} // namespace pond
#if defined(CONFIG_IDF_TARGET_ESP32S3)
#pragma GCC pop_options
#endif
