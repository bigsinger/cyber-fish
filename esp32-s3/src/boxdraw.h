#pragma once
namespace boxgame {
#if defined(__GNUC__) && defined(__XTENSA__)
#pragma GCC push_options
#pragma GCC optimize ("O2")
#endif
static constexpr float tau=6.2831853f;
static float squareF(float x){return x*x;}
static int bounded(int x,int lo,int hi){return x<lo?lo:x>hi?hi:x;}
static float unit(float x){return x<0?0:x>1?1:x;}
static void dot(int x,int y,int radius,uint16_t color,int alpha=255){
    for(int j=-radius;j<=radius;j++)for(int i=-radius;i<=radius;i++)
        if(i*i+j*j<=radius*radius)blend(x+i,y+j,color,alpha);
}
static void line(int x,int y,int X,int Y,uint16_t c,int a=255){
    int dx=abs(X-x),dy=abs(Y-y),n=max(dx,dy);
    const int sx=x<X?1:-1,sy=y<Y?1:-1;
    int u=0,v=0;
    for(int k=0;k<=n;k++){
        blend(x,y,c,a);
        if((u+=dx)>=n){u-=n;x+=sx;}
        if((v+=dy)>=n){v-=n;y+=sy;}
    }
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
    // 普通缩放点缀直接写不透明像素，保留旋转、镜像和半透明的通用路径。
    if(!turn&&!flip&&!style&&alpha==255&&reveal==100){
        int x0=max(0,-left),x1=min(w,W-left);
        if(x0>=x1)return;
        for(int y=max(0,-top);y<min(h,H-top);++y){
            const uint16_t *row=src+((ys/2+y*ys)>>16)*im.w;
            uint16_t *dst=canvas+(top+y)*W+(left+x0);
            for(int x=x0,xf=xs/2+x0*xs;x<x1;++x,xf+=xs,++dst){
                auto c=row[xf>>16];if(c!=0xf81f)*dst=c;
            }
        }
        return;
    }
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
// 新主题图片编入应用，按需解码一张，旧美术分区、声音库不变。
static bool worldBackdrop(int index){
    if(index<0||index>=20)return false;
    if(activeWorld!=index){
        if(!worldPixels){
            worldPixels=static_cast<uint16_t*>(ps_malloc(W*H*2));
            if(!worldPixels)return false;
            cached+=W*H*2;
        }
        const auto *a=worldArt::start;
        if(!sceneStorage::inflateInto(worldArt::bytes+a[index],a[index+1]-a[index],
                                       reinterpret_cast<uint8_t*>(worldPixels),W*H*2,true)){
            forgetWorld();return false;
        }
        activeWorld=index;
    }
    memcpy(canvas,worldPixels,W*H*2);
    return true;
}
static void background(){
    const auto &g=view();const int m=data.mode;
    const int total=scenes[m]-3;
    if(hasWorld(m)&&g.bg<total&&worldBackdrop(worldId(m,g.bg)))return;
    if(m<=Pets&&g.bg<total){
        const unsigned id=3*(m-1)+g.bg;
        auto *p=picture(id);
        if(p&&art->images[id].w==W&&art->images[id].h==H){memcpy(canvas,p,W*H*2);return;}
    }
    const uint16_t c=m==Space||g.bg==total+2?0:g.bg==total+1?65535:rgb(9,35,52);
    for(int i=0;i<W*H;i++)canvas[i]=c;
    if(m==Farm)for(int i=0;i<12;i++)sprite(134,49+i%4*46,138+i/4*32);
}
// 装饰共享同一套位置。与网页拖动使用相同的未镜像场景坐标，后绘制的点缀优先命中。
static bool tapProp(int x,int y){
    const auto &g=decor();
    for(int j=g.num-1;j>=0;j--){
        const auto &p=g.props[j];
        if(propHit(p,x,y)){
            lit=p.k;flashAt=t();
            return true;
        }
    }
    return false;
}
#include "festspan.h"
static void festival(float time,bool sky){
    // 图包在本次开机期间只读。缓存只含偏移，不持有解码图指针，换玩法可安全释放图片。
    static FestivalSpans *spans=nullptr;
    const unsigned id=43+data.fest;
    const auto &im=art->images[id];
    auto *src=picture(id);
    if(!spans)spans=(FestivalSpans*)ps_calloc(1,sizeof(FestivalSpans));
    if(!src||!spans||im.w!=W||im.h!=H||!spans->draw(id,src,sky))
        sprite(id,120,120,0,0,0,false,0,sky?125:255);
    for(int i=0;i<16;i++){
        int x=(i*131+int(6*sinf(i+time))+W)%W;
        int y=int(time*(7+i%8)+i*121)%H;
        dot(x,y,i%3==0,data.fest==2?65535:rgb(255,211,90),sky?76:152);
    }
}
// 蛋糕图保留烛焰轮廓。只给点亮的蜡烛叠加暖色晕光，避免反复生成整张图。
static void cakeLights(int k,int x,int y,float time,bool sky){
    const int n=k-firstCake,step=n==1?21:16,top=n==0?46:n==1?46:73;
    for(int j=-n;j<=n;++j){
        const int px=x+j*step,py=y-top+(n==2?7*abs(j)/2:3*abs(j));
        float wave=sinf(time*7+j*4);
        int strength=int((sky?90:135)+52*wave);
        dot(px,py,6+n,rgb(255,154,37),strength/3);
        dot(px,py,2,rgb(255,255,172),strength);
        blend(px,py-4-(wave>.25f),rgb(255,212,76),strength);
    }
}
static void livingProp(int k,int x,int y,float time,float tap);
static void props(float time,bool sky){
    const auto &g=decor();
    float progress=unit((time-flashAt)*1.2f);
    if(progress>=1)lit=-1;
    for(int i=0;i<g.num;i++){
        const auto &p=g.props[i];int k=p.k;
        float u=lit==k?progress:1;
        float sway=sinf(time*2+i);
        int y=k>=21?p.y:p.y-int(10*fabsf(sinf(u*tau)))+int(1.7f*sway);
        if(!k||k>=firstCake)y=propCenter(y,propBounds[k].y);
        if(k>=9){livingProp(k,p.x,y,time,1-u);}
        else if(k>=firstCake){
            sprite(144+k-firstCake,p.x,y,propWidths[k],0,0,false,0,sky?174:255);
            cakeLights(k,p.x,y,time,sky);
        }else sprite(38+k,p.x,y,propWidths[k],0,0,false,k==0?0:int(3*sway),sky?174:255);
        if(k==0){
            // 以原图的灯串坐标为准，亮点随树一起移动。
            for(int a=0;a<26;a+=2){
                int yy=-44+int(a*3.93f);
                int xx=int((18+(yy+36)*.42f)*sinf(43.f*a));
                dot(p.x+xx,y+yy+7,2,65535,int(135+106*sinf(time*4+a)));
            }
            dot(p.x,y-64,3,rgb(255,255,217),int(162+88*sinf(time*5)));
        }
        if(u<1){
            auto r=propBounds[k];
            sprite(140,bounded(p.x+int(r.x)*2/3,8,231),bounded(y-int(r.y)*2/3-int(15*u),8,231),15);
        }
    }
}
static bool hasDecor(){return data.fest||decor().num;}
static void drawDecor(){
    if(!art)return;
    const bool sky=data.mode==Space;
    if(data.fest)festival(t(),sky);
    if(decor().num)props(t(),sky);
}
// 鱼缸换景会重置自身计时，试映也会暂停鱼群。点缀单独用帧间隔推进。
static void fishOverlay(float elapsed){
    if(burstActive)drawGlobalFire(elapsed);
    if(!hasDecor())return;
    float &now=clockAt[Fish];
    now+=pond::limit(elapsed,0,.16f);
    if(now>=7200){
        now-=7200;
        if(lit>=0)flashAt-=7200;
    }
    drawDecor();
}
#include "boxfire.h"
#include "skyart.h"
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
#include "boxsky.h"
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
#include "worlddraw.h"
static Pose poses[18];
static int actors;
static void pets(){
    int m=data.mode;
    const bool dog=(view().mask&0x3fc0u)!=0;
    const auto &g=view();const float now=t(),age=now-effectAt[m];
    int n=__builtin_popcount(g.mask),op=age<5?action[m]:-1;
    bool asleep=op==4,photo=op==7,summon=op==8;
    float u=unit(age/2.7f),wave=sinf(3.141593f*u);
    float amount=unit(age*2.5f)*unit((5-age)*1.55f);
    int tx=120+int(sinf(now*.9f)*92),ty=78+int(sinf(now*2.1f)*28);
    if(op==2||op==3||(!dog&&op==6)){
        tx=int(18+204*u);ty=op==2?int(137-90*wave):int(179-38*fabsf(sinf(3.141593f*u*3))*(1-u));
    }
    if(g.extra&&!dog)sprite(143,201,35,25,0,0,false,int(sinf(now*2)*5));
    const int cols=n<=3?n:n<=8?(n+1)/2:(n+2)/3;
    int p=0;
    for(int i=0;i<int(sizes[m]);i++)if(g.mask&(1u<<i)){
        const bool canine=i>=6&&i<14;
        int row=p/cols,col=p%cols,across=min(cols,n-row*cols);
        int size=n==1?124:n==2?96:n==3?80:n<=6?68:n<=8?56:216/cols;
        int x=120+(2*col+1-across)*((n<=2?208:233)/across)/2;
        int y=n>8?92+row*64:n<=3?(n==3&&col!=1?165:193):row?219:145;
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
        int id=i;
        bool nap=asleep||(!joy&&op<0&&fmodf(now+1.87f*i,7)<.13f);
        int pic=(nap?100:joy?114:24)+id;
        int h=nap?size*62/90:size+int(2*sinf(phase));
        if(op==5&&!canine){h+=int(11*wave);size+=int(12*wave);}
        int turn=op==5&&canine?int(360*unit((age-.09f*p)/1.8f)):joy?int(7*sinf(phase*3)):0;
        x=bounded(x,size/2,239-size/2);y=bounded(y,h+5,226);
        poses[p++]={x,y-h/2,size,i};
        if(id>=14)companion(id,x,y-h/2,size,h,g.style,tx<x,turn);
        else sprite(pic,x,y-h/2,size,h,g.style,(op==2||op==3)&&tx<x,turn);
        if(asleep)for(int k=0;k<2;k++){
            int xx=x+9+8*k,yy=y-h-5-k*9-int(2*sinf(now*3));
            line(xx,yy,xx+5,yy,65535);line(xx+5,yy,xx,yy+5,65535);line(xx,yy+5,xx+5,yy+5,65535);
        }
        if(op==1&&active)sprite(140,x,y-h-4-int(19*fmodf(age,1)),14);
        if(op==6&&canine&&active){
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
    if((m==Pets)&&op==1)data.pats[0]+=target<0?__builtin_popcount(g.mask):1;
    if(m==Space){
        if(op<=1){
            skySelect(skySet(current).step(data.star,op!=0));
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
    if(tapProp(x,y))return;
    auto &g=view();
    switch(data.mode){
        case Fireworks:start(0,bounded(x,10,230),bounded(y,15,g.bg<3?137:223));break;
        case Farm:{
            int j=bounded((x-26)/46,0,3)+4*bounded((y-122)/32,0,2);
            if(y<115){start(6);break;}
            auto &p=data.plots[j];start(!p.crop?0:p.age>=100?3:1,x,y,j);break;
        }
        case Pets:{
            for(int i=actors-1;i>=0;i--){
                auto &p=poses[i];
                if(abs(p.x-x)<=p.w/2&&abs(p.y-y)<=p.w/2){start(1,x,y,p.id);return;}
            }
            start(8,x,y);break;
        }
        case Grass:case Market:case Faith:start(x*4/240+(y>120?4:0),x,y);break;
        case City:{
            unsigned pair=g.bg>=4?0:2*g.bg;
            if(!(g.mask&(3u<<pair))){g.mask|=1u<<pair;change();}
            start(pair+(x>119),x,y);break;
        }
        case Space:
            if(quiz)start(7);
            else if(skyHit(x,y))start(6);
            else shoot(x,y,x>120?-1:1,0);
            break;
    }
}
static void draw(uint16_t *pixels,float elapsed){
    const int m=data.mode;canvas=pixels;const float dt=pond::limit(elapsed,0,.16f);
    clockAt[m]+=dt;
    if(pond::autoPlay&&m!=Space&&t()>=nextAuto[m]){
        if(m==Fireworks)autoFire();
        if(m==Farm)start(4+rnd(4));
        if(m==Pets)start(2+rnd(5));
        if(m==City){
            const int k=view().bg<4?view().bg*2:0;
            if(view().mask&(3u<<k))start(action[m]<0?k+(k==0?1:0):action[m]^1);
            else nextAuto[m]=t()+6;
        }else if(m==Market||m==Grass||m==Faith)start(rnd(7));
    }
    background();
    if(m==Fireworks)fireworks();
    if(m==Farm)farm(dt);
    if(m==Pets)pets();
    if(m==Grass||m==Market||m==City||m==Faith)worldDraw(dt);
    // 星图与流星始终压在点缀上方。镜像只处理画面，文字、组件保持正向。
    if(burstActive)drawGlobalFire(dt);
    if(hasDecor())drawDecor();
    if(m==Space)stars();
    if(pond::mirror)for(int y=0;y<H;y++)for(int x=0;x<W/2;x++){
        uint16_t &a=pixels[y*W+x],&b=pixels[y*W+W-x-1];uint16_t tmp=a;a=b;b=tmp;
    }
    if(m==Space)starText();
    notes::draw();
    widgets::draw(int(ascii::timeOfDay));
}
#if defined(__GNUC__) && defined(__XTENSA__)
#pragma GCC pop_options
#endif
} // namespace boxgame
