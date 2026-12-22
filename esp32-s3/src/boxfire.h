#pragma once
// 队列仅记录发射参数。粒子从经过时间重建，掉帧时仍保持与演出时间同步。
struct Burst {
    float born;
    uint8_t x,y,kind,radius;
    uint16_t seed;
};
static Burst shells[12];
static unsigned fireIndex;
static void fire(int x,int y,int kind,int size,float delay=0){
    auto &f=shells[fireIndex++%12];
    f={t()+delay,uint8_t(x),uint8_t(y),uint8_t(kind),uint8_t(size),uint16_t(rnd(4096))};
}
static void showFire(int op,int x,int y){
    int n=op==1?3:op==2||op==6||op==7?5:op==4?4:op==5?2:1;
    for(int i=0;i<n;i++){
        int X=n==1?x:35+i*170/(n-1);
        int Y=n==1?y:47+int(rnd(54));
        int kind=op==3?3:op==4?4:op==5?2:op==6?0:pick(view().mask);
        fire(X,Y,kind,n==1?54:28+rnd(17),i*(op==1?.22f:op==6?.13f:op==7?.24f:.034f));
    }
    if(op==7){
        fire(52,81,6,42,1.39f);
        fire(188,81,6,42,1.39f);
        fire(120,83,7,49,1.56f);
        fire(120,64,8,61,2.32f);
    }
    nextAuto[Fireworks]=t()+(op==7?4.3f:1.1f);
}

struct FireLight {
    uint16_t color,accent,core;
    bool white,water,mirror;
    int flicker;
    // 所有花型共用水线裁剪与波纹倒影。三角波横移省掉逐粒子正弦。
    void spark(int x,int y,uint16_t c,int alpha,bool hot) const {
        if(alpha<1||y<0||x<0||x>=W||y>=(water?168:H))return;
        if(hot){
            dot(x,y,1,c,alpha*2/3);
            blend(x,y,core,alpha);
        }else blend(x,y,c,alpha);
        if(mirror){
            int h=168+(167-y)*42/100;
            int u=x+abs(((h*5+flicker)&15)-8)-4;
            line(u-1,h,u+2,h,c,alpha*2/5);
        }
    }
    void flash(int x,int y,float age,int size) const {
        float p=1-unit(age*4);
        if(p<=0)return;
        int r=1+int(p*size);
        dot(x,y,r,color,int(60*p));
        line(x-r,y,x+r,y,core,int(210*p));
        line(x,y-r,x,y+r,core,int(210*p));
        spark(x,y,color,255,true);
    }
};

static void launchFire(const Burst &f,const FireLight &light,float age){
    const int pad=light.water?163:233;
    const int origin=bounded((f.x+120)/2+f.seed%39-19,9,230);
    const uint16_t flame=light.white?rgb(215,49,19):rgb(255,178,55);
    // 引信先迸出一簇火花，起飞后余火继续衰减。
    if(age<.46f){
        int a=int(255*unit((.46f-age)*4));
        dot(origin,pad,3,flame,a/2);
        for(int j=0;j<12;j++){
            float q=age*4+j*.37f;q-=int(q);
            int x=origin+(j*7%15-7)*q,y=pad-(6+j%5)*q*(1.6f-q);
            light.spark(x,y,flame,int(a*(1-q)),j%4==0);
        }
        light.spark(origin,pad,flame,a,true);
    }
    if(age<.22f)return;
    // 连续的金色尾迹和逐渐散开的火屑。
    int x=origin,y=pad;
    for(int j=15;j>=0;j--){
        float q=(age-.22f-j*.015f)/.72f;
        if(q<0)continue;
        int X=origin+(f.x-origin)*q;
        int Y=pad+(f.y-pad)*q*(1.7f-.7f*q);
        if(j<15)line(x,y,X,Y,j<5?light.core:flame,245-j*15);
        if(j&1)light.spark(X+(j%5-2)*j/7,Y+1,flame,240-j*13,false);
        x=X;y=Y;
    }
    dot(x,y,3,flame,82);
    light.spark(x,y,flame,255,true);
}

// 火树银花从塔心逐层分叉，每根弧形枝条末端再喷出银色星屑。
static void silverTree(const Burst &f,const FireLight &light,float age){
    const uint16_t silver=light.white?rgb(32,66,175):rgb(183,222,255);
    const int r=f.radius;
    for(int i=0;i<9;i++){
        const int side=i==8?0:i%2?1:-1;
        const float u=age-.075f*(i/2);
        if(u<=0)continue;
        const int a=int(255*unit((2.18f-u)*1.25f));
        if(!a)continue;
        const int base=f.y-int(r*.15f*(i/2));
        const float dx=r*side*(.82f-.12f*(i/2)),dy=r*(side?.42f:.5f);
        int X=f.x,Y=base;
        if(i%2==0&&i)line(f.x,base,f.x,base+int(r*.15f)+1,silver,a/2);
        for(int j=1;j<=8;j++){
            float p=unit(u*2.4f)*j*.125f;
            int x=f.x+dx*p,y=base-dy*p*(2-p);
            line(X,Y,x,y,silver,a/2);
            light.spark(x,y,(j%3)?silver:light.accent,a,(light.flicker+j+i)%7==0);
            X=x;Y=y;
        }
        if(u<.4f)continue;
        for(int k=0;k<9;k++){
            float q=u-.4f-(k%3)*.08f;
            if(q<=0)continue;
            float vx=r*.084f*(k-4),vy=r*(.23f+.08f*((k*7+i)%5));
            float p=1-squareF(1-unit(q)),fall=r*.84f*q*q;
            int x=X+vx*p,y=Y-vy*p+fall;
            if(light.water&&y>=168)continue;
            int alpha=int(a*unit(1.57f-q));
            line(x,y,x-int(vx*.12f*(1-unit(q))),y+int(vy*.12f*(1-unit(q))-q*5),silver,alpha/2);
            light.spark(x,y,k%3?silver:light.accent,alpha,((k+i+light.flicker)&3)==0);
        }
    }
}

// 用单位向量递推整圈，不为每颗火星调用三角函数。第二级小花沿第一级弹道开花。
static void petals(const Burst &f,const FireLight &light,int cx,int cy,float u,int kind,int radius,int count,float angle){
    if(u<0)return;
    const bool crown=kind==8;
    const float speed=crown?.97f:kind==7?2.6f:1.24f;
    float r=radius*(1-squareF(1-unit(u*speed)));
    const float tail=unit((u-(crown?.46f:kind==0?.29f:.14f))/3)*3;
    float r0=radius*(1-squareF(1-unit(tail*speed)));
    float gravity=crown?25:kind==0||kind==4?18:9;
    float fall=gravity*u*u,fall0=gravity*tail*tail;
    float dx=cosf(angle),dy=sinf(angle);
    const float co=cosf(tau/count),si=sinf(tau/count);
    for(int k=0;k<count;k++){
        float vx=dx,vy=dy;
        dx=vx*co-vy*si;dy=vy*co+vx*si;
        float noise=((k*37+f.seed)%71)/70.f;
        if(kind<=1){
            float z=kind==1?.87f+.13f*noise:.39f+.61f*noise;
            vx*=z;vy*=z;
        }else if(kind==2){
            vy=vy*.55f+vx*.29f;
        }else if(kind==3){
            float c=vx,c2=2*c*c-1;
            vx=vy*vy*vy;
            vy=-(13*c-5*c2-2*(4*c*c-3)*c-(2*c2*c2-1))/17;
        }else if(kind==4){
            vx=2.f*k/(count-1)-1;
            vy=(-.74f+.47f*vx*vx)*(.63f+.45f*noise);
        }else if(kind==5){
            float z=.27f+1.6f*fabsf(vx*vy);
            vx*=z;vy*=z;
        }else if(crown){
            vx*=.84f+.27f*noise;vy=vy*(.52f+.35f*noise)-.28f;
        }
        const float life=(kind==7?1.15f:crown?2.32f:1.94f)+noise*.34f;
        int alpha=int(255*unit((life-u)*1.66f));
        if(!alpha)continue;
        int x=cx+vx*r,y=cy+vy*r+fall;
        if(light.water&&y>=168)continue;
        uint16_t ink=(k&3)?light.color:light.accent;
        if(crown&&!light.white)ink=k%4?rgb(255,185,55):rgb(255,242,151);
        int X=cx+vx*r0,Y=cy+vy*r0+fall0;
        if(crown){
            // 锦冠的长金丝在最高点弯折，末端碎金垂落。
            float m=(tail+u)*.5f,b=radius*(1-squareF(1-unit(m*speed)));
            int mx=cx+vx*b,my=cy+vy*b+gravity*m*m;
            line(X,Y,mx,my,ink,alpha/4);
            line(mx,my,x,y,ink,alpha/2);
            light.spark(mx+1,my,ink,alpha/2,false);
        }else line(X,Y,x,y,ink,alpha/2);
        light.spark(x,y,ink,alpha,((k+light.flicker/2)&7)==0);
    }
}
static void fireworks(){
    const auto &g=view();const bool white=g.bg==4;
    const uint16_t palette[3][4]={
        {rgb(255,164,45),rgb(255,235,153),rgb(242,69,32),rgb(255,215,83)},
        {rgb(254,76,159),rgb(84,242,255),rgb(166,106,255),rgb(255,208,45)},
        {rgb(94,144,255),rgb(129,249,255),65535,rgb(134,172,255)}};
    const uint16_t bright[]={rgb(222,53,20),rgb(23,75,234),rgb(144,25,195),rgb(0,147,113)};
    const auto *colors=white?bright:palette[g.style];
    for(const auto &f:shells){
        float u=t()-f.born;
        if(!f.radius||u<0||u>3.61f)continue;
        uint16_t c=colors[f.seed%4];
        FireLight light{c,colors[(f.seed+1)%4],white?c:uint16_t(65535),white,g.bg<3,g.extra&&g.bg<3,int(u*24)};
        if(u<.94f){launchFire(f,light,u);continue;}
        u-=.94f;
        light.flash(f.x,f.y,u,7);
        if(f.kind==6){silverTree(f,light,u);continue;}
        float angle=f.seed*.17f;
        if(f.kind==7){
            petals(f,light,f.x,f.y,u,7,f.radius/2,28,angle);
            for(int j=0;j<5;j++){
                float age=u-.41f-j*.063f;
                if(age<0||age>1.5f)continue;
                float a=angle+tau*j/5;
                int x=f.x+.61f*f.radius*cosf(a),y=f.y+.61f*f.radius*sinf(a);
                if(light.water&&y>=164)continue;
                light.color=colors[(f.seed+j+1)%4];
                light.flash(x,y,age,4);
                petals(f,light,x,y,age,7,f.radius*2/5,14,a);
            }
        }else petals(f,light,f.x,f.y,u,f.kind,f.radius,f.kind==0?70:52,angle);
    }
}
