#pragma once
namespace boxgame {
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
// 静态底图直接整帧拷贝。角色采用定点采样，点阵风、粉彩风共用动作图。
static void sprite(unsigned id,int cx,int cy,int w=0,int h=0,int style=0,bool flip=false,int turn=0,int alpha=255,int reveal=100){
    auto *src=picture(id);if(!src)return;
    const auto &im=art->images[id];
    if(w<=0)w=im.w;
    if(h<=0)h=(w*im.h+im.w/2)/im.w;
    if(h<1||w<1||alpha<=0)return;
    const int a=style==1&&id<50?2:1;
    const int xs=im.w*65536/w,ys=im.h*65536/h;
    const int stride=a*xs,step=a*ys;
    const int left=cx-w/2,top=cy-h/2;
    const float si=turn?sinf(turn*.01745329f):0,co=turn?cosf(turn*.01745329f):1;
    const int spin=int(si*65536),cosine=int(co*65536);
    for(int y=0,yf=ys/2;y<h;y+=a,yf+=step){
        if(y*100>=h*reveal)break;
        if(!turn&&(top+y>=H||top+y+a<=0))continue;
        const uint16_t *row=src+(yf>>16)*im.w;
        int px=cx*65536-(w/2)*cosine-(y-h/2)*spin;
        int py=cy*65536-(w/2)*spin+(y-h/2)*cosine;
        for(int x=0,xf=xs/2;x<w;x+=a,xf+=stride,px+=a*cosine,py+=a*spin){
            auto c=row[flip?im.w-1-(xf>>16):(xf>>16)];
            if(c==0xf81f)continue;
            if(style==2&&id<50)c=mix565(c,rgb(255,214,232),64);
            if(style>0&&id>=50&&id<98){
                int v=max(int(c&31),int(c>>11));
                c=style==1?rgb(v*8,v*6,v*3):rgb(v*3,v*8,v*7);
            }
            const int X=turn?px>>16:left+x,Y=turn?py>>16:top+y;
            blend(X,Y,c,alpha);
            if(a==2){blend(X+1,Y,c,alpha);blend(X,Y+1,c,alpha);blend(X+1,Y+1,c,alpha);}
        }
    }
}
static void background(){
    const auto &g=view();const int m=data.mode;
    if(m!=Space&&g.bg<3){
        const unsigned id=3*(m-1)+g.bg;
        auto *p=picture(id);
        if(p&&art->images[id].w==W&&art->images[id].h==H){memcpy(canvas,p,W*H*2);return;}
    }
    const uint16_t c=m==Space||g.bg==5?0:g.bg==4?65535:rgb(9,35,52);
    for(int i=0;i<W*H;i++)canvas[i]=c;
    if(m==Farm)for(int i=0;i<12;i++)sprite(134,49+i%4*46,138+i/4*32);
}
static void festival(float time){
    if(!art||!data.fest||data.mode==Space)return;
    sprite(43+data.fest,120,120);
    for(int i=0;i<16;i++){
        int x=(i*131+int(6*sinf(i+time)))%240;
        int y=int(time*(7+i%8)+i*121)%240;
        dot(x,y,i%3==0,data.fest==2?65535:rgb(255,211,90),152);
    }
}
static void props(){
    auto &g=view();
    for(int i=0;i<g.num;i++){
        auto p=g.props[i];int k=p.k;
        float u=lit==k?unit((t()-flashAt)*1.2f):1;
        int y=p.y-int(10*fabsf(sinf(u*tau)))+int(1.7f*sinf(t()*2+i));
        const int widths[]={78,45,39,42,45,42};
        sprite(38+k,p.x,y,widths[k],0,0,false,k==0?0:int(3*sinf(2*t()+i)));
        if(k==0)for(int a=0;a<6;a++)
            dot(p.x+int(sinf(a*12.2f)*(5+3*a)),y-15+8*a,1,65535,int(139+107*sinf(t()*4+a)));
        if(u<1)sprite(140,p.x+16,y-16-int(16*u),13);
    }
}
struct Burst {float born;int x,y,kind,radius,seed;};
static Burst shells[12];
static unsigned fireIndex;
static void fire(int x,int y,int kind,int size,float delay=0){
    auto &f=shells[fireIndex++%12];
    f={t()+delay,x,y,kind,size,int(rnd(4096))};
}
static void showFire(int op,int x,int y){
    int type=pick(view().mask);
    int n=op==1?3:op==2||op==6?5:op==4?4:op==5?2:op==7?9:1;
    for(int i=0;i<n;i++){
        int X=n==1?x:35+(i%5)*170/(min(5,n)-1);
        int Y=n==1?y:47+int(rnd(54));
        int kind=op==3?3:op==4?4:op==5?2:op==6?0:pick(view().mask);
        fire(X,Y,n==1&&op==0?type:kind,n==1?54:n==9&&i==8?61:28+rnd(17),
            i*(op==1?.22f:op==6?.13f:op==7?.19f:.034f));
    }
    nextAuto[Fireworks]=t()+(op==7?2.8f:1.1f);
}
static void fireworks(){
    const auto &g=view();const bool white=g.bg==4;
    const uint16_t palette[3][4]={
        {rgb(255,164,45),rgb(255,235,153),rgb(242,69,32),rgb(255,215,83)},
        {rgb(254,76,159),rgb(84,242,255),rgb(166,106,255),rgb(255,208,45)},
        {rgb(94,144,255),rgb(129,249,255),65535,rgb(134,172,255)}};
    const uint16_t bright[]={rgb(222,53,20),rgb(23,75,234),rgb(144,25,195),rgb(0,147,113)};
    for(auto &f:shells){
        float u=t()-f.born;
        if(!f.radius||u<0||u>2.84f)continue;
        const uint16_t c=white?bright[f.seed%4]:palette[g.style][f.seed%4];
        if(u<.56f){
            for(int j=0;j<12;j++){
                float h=unit((u-j*.012f)/.56f);
                int x=f.x+(1-h)*((f.seed%47)-23),y=f.y+(g.bg<3?163-f.y:238-f.y)*squareF(1-h);
                dot(x,y,j<2,c,250-18*j);
            }
            continue;
        }
        u-=.56f;
        float r=f.radius*(1-squareF(1-unit(u*.84f)));
        int alpha=255*unit((2.28f-u)*.86f);
        if(u<.13f)dot(f.x,f.y,5,white?c:65535,alpha);
        int count=f.kind==0?70:52;
        for(int k=0;k<count;k++){
            float a=tau*k/count+f.seed*.17f;
            float dx=cosf(a),dy=sinf(a);
            if(f.kind==3){dx=squareF(dy)*dy;dy=-(13*cosf(a)-5*cosf(2*a)-2*cosf(3*a)-cosf(4*a))/17;}
            if(f.kind==5){float z=.27f+.8f*fabsf(sinf(2*a));dx*=z;dy*=z;}
            if(f.kind==2){dy*=.55f;dy+=dx*.29f;}
            if(f.kind==4){dy=.56f+dy*.48f;dx*=.8f;}
            float d=r*(f.kind==0||f.kind==1?.38f+.62f*((k*37+f.seed)%71)/70:1);
            float gravity=squareF(u)*(f.kind==0?19:9);
            int x=f.x+dx*d,y=f.y+dy*d+gravity;
            if(g.bg<3&&y>=169)continue;
            uint16_t ink=(k&3)?c:white?bright[(f.seed+1)%4]:palette[g.style][(f.seed+1)%4];
            if(f.kind==0||f.kind==4||u<.75f)line(x,y,x-int(dx*4),y-int(dy*4+u*3),ink,alpha/2);
            dot(x,y,k%8==0&&u<1.5f,ink,alpha);
            if(!white&&(k%5==0))blend(x,y,65535,alpha);
            if(g.extra&&g.bg<3&&y<167){
                int yy=168+(167-y)*42/100;
                int xx=x+int(3*sinf(t()*7+yy*.45f));
                line(xx-1,yy,xx+2,yy,ink,alpha/2);
            }
        }
    }
}
struct Meteor {float born;int x,y,dir;bool huge;};
static Meteor trails[28];
static unsigned trailIndex;
static void shoot(int x,int y,int dir,float delay,bool huge=false){
    trails[trailIndex++%28]={t()+delay,x,y,dir,huge};
}
static void meteorRain(int n){
    int dir=rnd(2)?1:-1;
    for(int i=0;i<n;i++)shoot(14+rnd(212),19+rnd(125),dir,i*.105f);
}
static void stars(){
    const float now=t();
    if(pond::autoPlay){
        if(!quiz&&now>=starAt)skyNext();
        if(now>=meteorAt){
            unsigned r=rnd(12);
            if(!r)shoot(125,64,-1,0,true);
            else meteorRain(r<3?6:r<6?2:1);
            meteorAt=now+1.15f+rnd(170)*.01f;
        }
    }else {starAt=now+12;meteorAt=now+1;}
    for(unsigned i=1;i<=520;i++){
        uint32_t seed=i*2654435769U;seed^=seed>>12;seed*=16777619;
        int x=seed%240,y=(seed>>16)%240;
        int level=40+int((seed>>19)&127);
        if(i<46)level=bounded(level+int(69*sinf(i+now*1.4f)),9,234);
        blend(x,y,rgb(level*3/4,level*7/8,level),y>154?133:255);
    }
    for(auto &b:trails){
        float u=now-b.born;
        if(!b.dir||u<0||u>1.4f)continue;
        int x=b.x+b.dir*int((u-.61f)*254),y=b.y+int((u-.61f)*(130+b.x%93));
        int a=255*unit(u*5)*unit((1.4f-u)*3);
        for(int j=1;j<67;j++){
            int yy=y-(j*(130+b.x%93))/254;
            dot(x-j*b.dir,yy,b.huge&&j<26,b.huge?rgb(255,155,60):rgb(154,208,255),a*(67-j)/67);
        }
        dot(x,y,b.huge?2:1,65535,a);
    }
    const int style=view().style;
    bool info=quiz||view().extra||now<glowUntil;
    float d=now-effectAt[Space];
    int pct=action[Space]==6?int(100*unit(d/2.5f)):100;
    float fade=pond::autoPlay&&!quiz&&__builtin_popcount(view().mask)>1?unit((starAt-now)*3):1;
    sprite(50+data.star,120,info?86:116,info?180:216,0,style,false,0,int(255*fade),pct);
}
static void starText(){
    if(quiz||view().extra||t()<glowUntil){
        bool low=false;
        for(int k=0;k<3;k++)if(widgets::on(k)&&widgets::config.pos[k]>=3)low=true;
        sprite(quiz?98:74+data.star,120,low?171:184);
    }
}
static void farm(float dt){
    const auto &g=view();const float now=t(),age=now-effectAt[Farm];int op=action[Farm];
    static float fraction[12],saveAt;
    for(int i=0;i<12;i++){
        auto &p=data.plots[i];const int x=49+i%4*46,y=138+i/4*32;
        water[i]=max(0.f,water[i]-dt);
        bool wet=water[i]>0||g.extra||now<rainUntil;
        if(p.crop&&p.age<100){
            fraction[i]+=dt*(wet?3.8f:.8f);
            int n=int(fraction[i]);fraction[i]-=n;p.age=min(100,p.age+n);
        }
        if(p.crop){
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
    if(now>=saveAt+90){saveAt=now;change();}
    if(now<rainUntil)for(int i=0;i<80;i++){
        int y=(int(now*190)+i*61)%243,x=(i*173-y/5+240)%240;
        line(x,y,x-1,y+4,rgb(148,220,255),160);
    }
    if(age<6&&op==4)for(int k=0;k<3;k++)
        sprite(135,270-int(age*59)+k*21,112-int(4*fabsf(sinf(age*9+k))),18,18,0,true);
    if(age<7&&op==6)for(int k=0;k<5;k++)
        sprite(136,int(age*51-k*22),81+int(24*sinf(age*4+k)),16,12+int(sinf(age*20)*4));
    if(age<5&&op==7)for(int i=0;i<45;i++){
        int x=(i*101+int(sinf(age*3+i)*7)+240)%240,y=(i*83+int(age*62))%253;
        dot(x,y,1,i%2?rgb(255,225,76):rgb(255,123,148));
    }
}
struct Pose {int x,y,w,id;};
static Pose poses[8];
static int actors;
static void pets(){
    int m=data.mode;
    const bool dog=m==Dogs;
    const auto &g=view();const float now=t(),age=now-effectAt[m];
    int n=__builtin_popcount(g.mask),op=age<5?action[m]:-1;
    bool asleep=op==(dog?6:4),photo=op==7,summon=op==8;
    float u=unit(age/2.7f),wave=sinf(3.141593f*u);
    float amount=unit(age*2.5f)*unit((5-age)*1.55f);
    int tx=120+int(sinf(now*.9f)*92),ty=78+int(sinf(now*2.1f)*28);
    if(op==2||op==3||(!dog&&op==6)){
        tx=int(18+204*u);ty=op==2?int(137-90*wave):int(179-38*fabsf(sinf(3.141593f*u*3))*(1-u));
    }
    if(g.extra&&!dog)sprite(143,201,35,25,0,0,false,int(sinf(now*2)*5));
    const int cols=n<=3?n:(n+1)/2;
    int p=0;
    for(int i=0;i<int(sizes[m]);i++)if(g.mask&(1u<<i)){
        int row=p/cols,col=p%cols,across=row?n-cols:cols;
        int size=n==1?124:n==2?96:n==3?80:n<=6?68:56;
        int x=120+(2*col+1-across)*((n<=2?208:233)/across)/2;
        int y=n<=3?(n==3&&col!=1?165:193):row?219:145;
        float phase=now*(2+i%3*.17f)+i*2.4f;
        bool active=(focus[m]<0||focus[m]==i);
        bool joy=active&&(((op==1||op==0)&&age<2.4f)||op==7||(op==4&&dog));
        x+=int(sinf(phase*.43f)*(n<4?6:2));y+=int(1.5f*sinf(phase));
        if(op==2||op==3||(!dog&&op==6)){
            x+=int((tx-x)*wave*(n>3?.23f:.56f));
            y-=int(wave*(1+fabsf(sinf(age*6+i)))*15);
            joy=wave>.55f;
        }else if(summon){
            x+=int((aimX[m]-x)*amount*.53f);
            y+=int((aimY[m]+size/2-y)*amount*.55f);
        }else if(photo){
            x+=int((120-x)*amount*.14f);
        }else if(joy)y-=int(12*fabsf(sinf(age*6))*amount);
        if(dog&&g.extra&&op<0)x+=int(sinf(now+i)*4);
        int id=(dog?6:0)+i;
        bool nap=asleep||(!joy&&op<0&&fmodf(now+1.87f*i,7)<.13f);
        int pic=(nap?100:joy?114:24)+id;
        int h=nap?size*62/90:size+int(2*sinf(phase));
        if(op==5&&!dog){h+=int(11*wave);size+=int(12*wave);}
        int turn=op==5&&dog?int(360*unit((age-.09f*p)/1.8f)):joy?int(7*sinf(phase*3)):0;
        x=bounded(x,size/2,239-size/2);y=bounded(y,h+5,226);
        poses[p++]={x,y-h/2,size,i};
        sprite(pic,x,y-h/2,size,h,g.style,(op==2||op==3)&&tx<x,turn);
        if(asleep)for(int k=0;k<2;k++){
            int xx=x+9+8*k,yy=y-h-5-k*9-int(2*sinf(now*3));
            line(xx,yy,xx+5,yy,65535);line(xx+5,yy,xx,yy+5,65535);line(xx,yy+5,xx+5,yy+5,65535);
        }
        if(op==1&&active)sprite(140,x,y-h-4-int(19*fmodf(age,1)),14);
        if(op==4&&dog&&active){
            int xx=x+size/4,yy=y-size/4-int(7*sinf(phase*3));
            dot(xx,yy,8,rgb(120,73,42));dot(xx,yy,6,rgb(253,222,164));dot(xx,yy,3,rgb(193,109,94));
        }
    }
    actors=p;
    if(op==0)sprite(dog?139:142,120,204-int(7*wave),37);
    if(op==2||op==3)sprite(dog?(op==2?137:138):(op==2?136:141),tx,ty,op==2?31:24,0,0,false,int(14*sinf(age*11)));
    else if(dog&&g.extra&&!asleep&&op<0)sprite(136,tx,ty,20,int(13+sinf(now*12)*6));
    if(!dog&&op==6){dot(tx,ty,5,rgb(255,66,48),80);dot(tx,ty,2,rgb(255,67,48));}
    if(photo){
        if(age<.25f)for(int i=0;i<W*H;i++)canvas[i]=mix565(canvas[i],65535,int((.25f-age)*840));
        for(int k=0;k<4;k++){
            int x=k%2?225:14,y=k/2?223:14;
            line(x,y,x+(k%2?-18:18),y,65535);line(x,y,x,y+(k/2?-18:18),65535);
        }
    }
}
static void start(int op,int x,int y,int target){
    int m=data.mode;auto &g=view();
    focus[m]=target;effectAt[m]=t();action[m]=op;aimX[m]=x;aimY[m]=y;
    nextAuto[m]=t()+6+rnd(5);
    if(m==Fireworks)showFire(op,x,y);
    if(m==Farm)farmOp(op,target);
    if((m==Cats||m==Dogs)&&op==1)data.pats[m-Cats]+=target<0?__builtin_popcount(g.mask):1;
    if(m==Space){
        if(op<=1){
            int id=data.star;
            do{id=(id+(op?1:23))%24;}while(!(g.mask&(1u<<id)));
            skySelect(id);
        }
        if(op==2)skyNext();
        if(op==3)meteorRain(21);
        if(op==4)shoot(126,95,rnd(2)?1:-1,0,true);
        if(op==5){shoot(105,73,-1,0);shoot(149,110,-1,.19f);}
        if(op==7){
            if(quiz){quiz=false;glowUntil=t()+8;starAt=t()+12;}
            else{skyNext();quiz=true;}
        }
    }
}
static void tap(int x,int y){
    auto &g=view();
    for(int j=g.num-1;j>=0;j--){
        auto p=g.props[j];
        if(squareF(p.x-x)+squareF(p.y-y)<squareF(p.k?22:36)){lit=p.k;flashAt=t();return;}
    }
    switch(data.mode){
        case Fireworks:start(0,bounded(x,10,230),bounded(y,15,g.bg<3?137:223));break;
        case Farm:{
            int j=bounded((x-26)/46,0,3)+4*bounded((y-122)/32,0,2);
            if(y<115){start(6);break;}
            auto &p=data.plots[j];start(!p.crop?0:p.age>=100?3:1,x,y,j);break;
        }
        case Cats:case Dogs:{
            for(int i=actors-1;i>=0;i--){
                auto &p=poses[i];
                if(abs(p.x-x)<=p.w/2&&abs(p.y-y)<=p.w/2){start(1,x,y,p.id);return;}
            }
            start(8,x,y);break;
        }
        case Space:
            if(quiz)start(7);
            else if(abs(x-120)<80&&abs(y-86)<56)start(6);
            else shoot(x,y,x>120?-1:1,0);
            break;
    }
}
static void draw(uint16_t *pixels,float elapsed){
    const int m=data.mode;canvas=pixels;const float dt=pond::limit(elapsed,0,.16f);
    clockAt[m]+=dt;
    if(pond::autoPlay&&m!=Space&&t()>=nextAuto[m]){
        if(m==Fireworks)start(0,40+rnd(160),42+rnd(74));
        if(m==Farm)start(4+rnd(4));
        if(m==Cats||m==Dogs)start(2+rnd(5));
    }
    background();
    if(m==Fireworks)fireworks();
    if(m==Farm)farm(dt);
    if(m==Cats||m==Dogs)pets();
    if(m==Space)stars();
    festival(t());
    if(m!=Space)props();
    if(pond::mirror)for(int y=0;y<H;y++)for(int x=0;x<W/2;x++){
        uint16_t &a=pixels[y*W+x],&b=pixels[y*W+W-x-1];uint16_t tmp=a;a=b;b=tmp;
    }
    if(m==Space)starText();
    notes::draw();
    widgets::draw(int(ascii::timeOfDay));
    if(pond::brightness<100)pond::dimFrame(pixels,pond::brightness);
}
} // namespace boxgame
