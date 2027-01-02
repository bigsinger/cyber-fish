#pragma once
#include "actorpath.h"
static void farm(float dt){
    const auto &g=view();const float now=t(),age=now-effectAt[Farm];int op=action[Farm];
#ifndef WORLDLIVE
    static float fraction[12],saveAt;
#endif
    for(int i=0;i<12;i++){
        auto &p=data.plots[i];const int x=49+i%4*46,y=138+i/4*32;
#ifndef WORLDLIVE
        water[i]=max(0.f,water[i]-dt);
#endif
        bool wet=water[i]>0||g.extra||now<rainUntil;
        // 保留旧档地块；新版仅显示和生长已选作物。
        const bool visible=p.crop&&(g.mask&(1u<<(p.crop-1)));
#ifndef WORLDLIVE
        if(visible&&p.age<100){
            fraction[i]+=dt*(wet?3.8f:.8f);
            int n=int(fraction[i]);fraction[i]-=n;p.age=min(100,p.age+n);
        }
#endif
        if(visible){
            int w=12+p.age*17/100;
            int id=(p.age<40?128:18)+p.crop-1;
            sprite(id,x,y+9-w/2,w,w,g.style,false,int(sinf(now*2+i)*3));
            if(p.age==100&&sinf(now*3+i)>0){
                line(x+12,y-9,x+16,y-9,65535);line(x+14,y-11,x+14,y-7,rgb(255,250,137));
            }
        }
        if(wet)line(x-15,y+10,x-10,y+10,rgb(121,216,255));
        if(age<1.5f&&(op==1||op==2||op==3)&& (focus[Farm]==-1||focus[Farm]==i)){
            int k=int(age*28);
            if(op==3)sprite(140,x,y-3-k,10);
            else dot(x-8,y+(op==1?(k%17)-15:-k),2,op==1?rgb(85,189,255):rgb(255,246,70));
        }
    }
#ifndef WORLDLIVE
    if(now>=saveAt+90){saveAt=now;change();}
#endif
    if(now<rainUntil)for(int i=0;i<80;i++){
        int y=(int(now*190)+i*61)%243,x=(i*173-y/5+240)%240;
        line(x,y,x-1,y+4,rgb(148,220,255),160);
    }
    if(age<6&&op==4)for(int k=0;k<3;k++){
        ActorPath path{270-age*59+k*21,-59};
        sprite(135,int(path.x),112-int(4*fabsf(sinf(age*9+k))),18,18,0,path.left());
    }
    if(age<7&&op==6)for(int k=0;k<5;k++)
        sprite(136,int(age*51-k*22),81+int(24*sinf(age*4+k)),16,12+int(sinf(age*20)*4));
    if(age<5&&op==7)for(int i=0;i<45;i++){
        int x=(i*101+int(sinf(age*3+i)*7)+240)%240,y=(i*83+int(age*62))%253;
        dot(x,y,1,i%2?rgb(255,225,76):rgb(255,123,148));
    }
}
