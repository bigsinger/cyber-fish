#pragma once
#include "actorpath.h"
// 赛博盒子世界前景。和 boxdraw.h 一样，在 boxgame 内引入。
// 物体使用相对坐标与分层的椭圆、线段、梯形生成。固件不分配纹理或额外画布。
// 本地试玩入口在 tools/worldview.cpp，使用同一绘制核心和逻辑分辨率。
namespace worldink {
using Ink=unsigned;
constexpr Ink dark=0x18223a,cream=0xffefce,white=0xfff8ef,amber=0xffad49,
              teal=0x5ee9dc,rose=0xff6380,sky=0x62dfff,coal=0x0d162c;
inline int ir(float x){return int(x+(x<0?-.5f:.5f));}
inline float ease(float x){x=unit(x);return x*x*(3-2*x);}
inline float pulse(float a,float duration=6.f){
    return ease(a*1.6f)*ease((duration-a)*1.4f);
}
inline float cycle(float t){return t-floorf(t);}
inline uint16_t color(Ink ink,int style){
    unsigned r=ink>>16,g=(ink>>8)&255,b=ink&255;
    if(!style)return rgb(r,g,b);
    if(style==1)return rgb((r&224)+16,(g&224)+16,(b&224)+16);
    if(style==3)return rgb((3*r+255)>>2,(3*g+223)>>2,(3*b+246)>>2); // 萌宠粉彩
    int l=(r+2*g+b)/4;
    if(l>211)return rgb(212,253,255);
    if(l<63)return rgb(13,13,46);
    // 暖色发光粉紫，冷色发光蓝青，暗部保留结构线。
    if(r>g+16&&r>b+10)return rgb(bounded(l+70,0,255),l/2,bounded(l+32,0,255));
    return rgb(l/3,bounded(l+32,0,255),bounded(l+90,0,255));
}
inline void fill(int x,int X,int y,uint16_t c,int a=255){
    if((unsigned)y>=H||X<0||x>=W||a<=0)return;
    x=x<0?0:x;X=X>=W?W-1:X;
#ifdef WORLDVIEW
    for(int i=x;i<=X;i++)blend(i,y,c,a);
#else
    uint16_t *row=canvas+W*y;
    if(a>=255){
        for(int i=x;i<=X;i++)row[i]=c;
    }else if(a>2){
        // 逐通道按 mix565 的舍入方式计算。目标色与权重在一条扫描线内不变。
        // 权重 1 和 2 的最大变化分别为 63/256、126/256，舍入后均为原色。
        const uint32_t rb0=((c&31u)|((c&0xf800u)<<3))*a+0x200080u;
        const uint32_t g0=(c&0x7e0u)*a+0x1000u;
        const uint32_t inv=256-a;
        for(int i=x;i<=X;++i){
            const uint32_t p=row[i];
            const uint32_t rb=rb0+((p&31u)|((p&0xf800u)<<3))*inv;
            const uint32_t g=g0+(p&0x7e0u)*inv;
            row[i]=((rb>>11)&0xf800u)|((g>>8)&0x7e0u)|((rb>>8)&31u);
        }
    }
#endif
}
struct Mark{
    int x,y,s,dir,style,tilt;
    Mark(int x0,int y0,int scale=256,int look=0,bool flip=false):
        x(x0),y(y0),s(scale),dir(flip?-1:1),style(look),tilt(0){}
    int len(int v) const {return (v*s+128)>>8;}
    int px(int i) const {return x+dir*len(i);}
    int py(int i) const {return y+len(i);}
    int tiltY(int u)const{return ((u-x)*tilt+128)>>8;}
    void span(int a,int b,int j,uint16_t c,int o)const{
        if(!tilt){fill(a,b,j,c,o);return;}
        if(a<0)a=0;
        if(b>=W)b=W-1;
        int pos=(a-x)*tilt+128;
#ifndef WORLDVIEW
        if(o>=255){
            for(int i=a;i<=b;++i,pos+=tilt){
                int y=j+(pos>>8);
                if((unsigned)y<H)canvas[y*W+i]=c;
            }
            return;
        }
#endif
        for(int i=a;i<=b;++i,pos+=tilt)blend(i,j+(pos>>8),c,o);
    }
    uint16_t tint(Ink c) const {return color(c,style);}
    void pin(int a,int b,Ink c,int o=255)const{blend(px(a),py(b)+tiltY(px(a)),tint(c),o);}
    // 矩形端点包含在内，缩小的图标保留单像素高光。
    void box(int a,int b,int d,int e,Ink c,int o=255)const{
        int l=px(dir>0?a:d),r=px(dir>0?d:a),end=py(e);
        uint16_t q=tint(c);
        for(int j=py(b);j<=end;j++)span(l,r,j,q,o);
    }
    void oval(int a,int b,int rx,int ry,Ink c,int o=255)const{
        int l=px(a),h=py(b),w=len(rx),k=len(ry);
        if(l+w<0||l-w>=W)return;
        uint16_t q=tint(c);
        if(!k){span(l-w,l+w,h,q,o);return;}
        int v=0;
        // 从极点到赤道走一次，使用整数椭圆方程，不在像素内求根。
        int w2=w*w,k2=k*k;
        for(int j=k;j>=0;j--){
            while(v<w && ((2*v+1)*(2*v+1))*k2<=4*w2*(k2-j*j))++v;
            span(l-v,l+v,h-j,q,o);
            if(j)span(l-v,l+v,h+j,q,o);
        }
    }
    void disk(int a,int b,int r,Ink c,int o=255)const {oval(a,b,r,r,c,o);}
    void bar(int a,int b,int d,int e,Ink c,int o=255)const{
        const int x0=px(a),x1=px(d),y0=py(b)+tiltY(x0),y1=py(e)+tiltY(x1);
        if(y0==y1)fill(x0<x1?x0:x1,x0<x1?x1:x0,y0,tint(c),o);
        else line(x0,y0,x1,y1,tint(c),o);
    }
    // 上下宽度分别可控的平行截面。高度任意，适合车窗、帆、机翼和蹄部。
    void fan(int a,int d,int b,int l,int r,int e,Ink c,int o=255)const{
#ifndef WORLDVIEW
        if(o<=2)return;
#endif
        const int top=py(b),high=py(e)-top;
        int first=px(dir>0?a:d),last=px(dir>0?d:a);
        const uint16_t q=tint(c);
        if(high<=0){span(first,last,top,q,o);return;}
        int dx=(px(dir>0?l:r)-first)*256/high,dy=(px(dir>0?r:l)-last)*256/high;
        int i=first*256+128,j=last*256+128;
        for(int k=0;k<=high;++k,i+=dx,j+=dy)span(i>>8,j>>8,top+k,q,o);
    }
    void glow(int a,int b,int r,Ink c,int strength)const{
        if(strength<4)return;
        disk(a,b,r,c,strength/8);
        disk(a,b,r*2/3,c,strength/5);
        disk(a,b,r/3,c,strength/3);
        disk(a,b,1,c,strength);
    }
};
static void glint(int x,int y,int r,Ink c,int a){
    Mark m(x,y);
    m.bar(0,-r,0,r,c,a);
    m.bar(-r/2,0,r/2,0,c,a);
    if(r>3)m.glow(0,0,r,c,a);
}

// 振翅时先改变腕部高度，翼尖延迟约四分之一周期。折叠羽片围绕肩膀转动。
// 整个角色都在屏幕外才跳过。边距按模型最大水平跨度计算，并给模型缩放留出取整余量。
inline bool outside(int x,int scale,int extent){
    const int margin=(scale*extent+255)>>8;
    return x+margin<0||x-margin>=W;
}
static void flight(int x,int y,int scale,float phase,bool eagle,int style,bool flip,Ink feather=0){
    if(outside(x,scale,30))return;
    Mark m(x,y,scale,style,flip);
    Ink back=feather?0xadbbcf:eagle?0x382f31:0x284360,front=feather?feather:eagle?0x543a2c:0x426587;
    int wrist=ir(9*sinf(phase))-6,tip=ir(15*sinf(phase-.9f))-5;
    for(int side=-1;side<=1;side+=2){
        Ink col=side<0?back:front;
        int u=side*12,v=side*25;
        for(int j=0;j<6;j++){
            m.bar(0,j-3,u,wrist+j,col);
            m.bar(u,wrist+j,v-side*j,tip+j*2,col);
        }
        for(int k=0;k<4;k++)m.bar(u,wrist+2+k,v+side*(3-k),tip+3*k,back);
        m.bar(side*2,-2,u,wrist,feather?white:0xad824e);
        m.bar(u,wrist,v,tip,feather?white:0xbda686);
    }
    m.fan(-8,-2,2,-14,-6,7,back);
    m.oval(-1,0,9,4,front);m.oval(3,2,6,2,feather?cream:0xd6a05a);
    m.disk(7,-2,4,eagle||feather?white:back);
    m.fan(10,11,-2,10,14,0,amber);m.pin(8,-3,coal);
}
static void petal(int x,int y,int r,float t,Ink bright,Ink shade){
    int f=ir(r*cosf(t));
    Mark p(x,y);
    p.oval(0,0,r,abs(f),shade,175);
    p.bar(-r,-f,r,f,bright,232);
    p.bar(-r,-f+1,0,0,bright,202);
}
static void drift(float now,int pieces,Ink bright,Ink shade,int alpha=255){
    for(int i=0;i<pieces;i++){
        float r=i*43.21f+now*(1.9f+i%4*.27f);
        int x=int(cycle(now*.042f+.317f*i)*270-15+9*sinf(r)),y=int(cycle(now*(.13f+.017f*(i%6))+i*.457f)*262-10);
        if(alpha>38)petal(x,y,1+(i%4==0),r,bright,shade);
    }
}
// 牛、羊、马、鹿以身体中心接地位置为原点。四拍步态落蹄顺序为同侧后、前、对侧后、前。
// 抬蹄时弯曲腕与飞节，奔跑时前后足改为成对收展。
static void grazer(int k,int x,int ground,int scale,float gait,float lift,bool flip,int style,bool gallop=false,float walk=1){
    if(outside(x,scale,56))return;
    const bool cow=k==0,sheep=k==1,horse=k==2,stag=k==5;
    int tall=cow?26:sheep?21:30;
    int bob=ir((gallop?3.f:1.f)*walk*sinf(gait*2));
    Mark m(x,ground,scale,style,flip);
    Ink edge=cow?0x37272a:sheep?0x5b412a:horse?0x492219:0x632d1e;
    Ink shadow=cow?0xab8a6c:sheep?0xab866b:horse?0x753320:0x965026;
    Ink hide=cow?0xffefcb:sheep?0xf5dbb5:horse?0xaf5730:0xcc7633;
    Ink sun=cow?0xfffcf1:sheep?0xfff6df:horse?0xe68b4c:0xffb957;
    Ink mane=horse?0x2d2026:0x44302b;
    int body=-tall+bob;
    m.oval(-2,0,27,3,0x141c18,58);m.oval(-2,-1,17,2,0x1a2117,62);
    // 近侧轮廓撑起肩、腹，尾端以较长的相位延迟甩动。
    int rump=sheep?14:19;
    int swish=ir(3*sinf(gait*.45f)+3*sinf(gait*.8f));
    if(!sheep){
        int width=horse?6:cow?2:4;
        for(int i=0;i<width;i++){
            int a=-rump-i,b=body-6;
            int u=a-8,v=b+(horse?4:9);
            int tx=u+swish-(horse?9:0),ty=v+(horse?13:cow?10:-4);
            Ink hair=i==1?shadow:stag?cream:mane;
            m.bar(a,b,u,v,hair);m.bar(u,v,tx,ty,hair);
            if(horse)m.bar(tx,ty,tx+3,ty+4-i/2,hair);
            if(cow)m.oval(tx,ty,1,3,mane);
        }
    }else m.disk(-17,body-4,4,cream);
    for(int side=0;side<2;side++){
        for(int fore=0;fore<2;fore++){
            int pin=(fore?1:-1)*(sheep?10:14)+(side?2:-2);
            float step=gait+(gallop?(fore?3.14f:0)+side*.6f:fore*1.57f+side*3.14f);
            int travel=ir(walk*(gallop?14.f:5.f)*ActorPath::stride(cosf(step)));
            int high=ir(walk*(gallop?8.f:4.f)*unit(sinf(step)));
            int toe=pin+travel;
            int knee=pin+travel/2+(fore?1:-1)*(3+high/2);
            int start=body+3,middle=(start-high)/2;
            Ink leg=side?(sheep?0x775639:hide):shadow;
            m.oval(pin,start,3,6,leg);
            for(int i=-1;i<=1;i++){
                m.bar(pin+i,start,knee+i,middle,i==-1?edge:leg);
                m.bar(knee+i,middle,toe+i,-high-1,i==0?shadow:edge);
            }
            m.disk(knee,middle,1,leg);
            if(!sheep)m.box(toe-1,-high-4,toe+1,-high-2,side?cream:0xc2a786);
            m.box(toe-1,-high-1,toe+2,-high,edge);
        }
        if(side)break;
        int depth=stag?8:horse?9:11;
        m.oval(0,body,21,depth,shadow);
        m.oval(-2,body-2,rump+2,depth-1,hide);
        m.oval(-11,body,9,depth,hide);m.oval(12,body,7,depth,hide);
        m.oval(-10,body-depth+2,7,2,sun);m.oval(9,body-depth+2,7,1,sun);
        m.oval(1,body+depth-2,9,2,shadow,144);
        if(sheep){
            for(int i=0;i<9;i++){
                int a=-15+(i%5)*7,b=body-5+(i/5)*10;
                m.disk(a,b,6,hide);m.oval(a,b-2,5,4,sun);m.disk(a-2,b-4,1,white);
            }
        }else if(cow){
            m.oval(-14,body-2,6,8,edge);m.oval(-8,body-6,5,3,edge);
            m.oval(3,body+2,6,6,edge);m.oval(6,body+6,4,3,edge);
            m.oval(12,body-6,5,4,edge);m.oval(-15,body-6,3,2,0x654234);
            m.oval(-8,body+9,5,2,0xeeb294);
        }else if(stag){
            for(int i=0;i<8;i++)m.disk(-15+i*3,body-1-(i%3)*2,1,cream);
            m.oval(-17,body,2,5,cream);
        }else{
            m.oval(-13,body-4,4,2,sun,161);m.oval(9,body,3,5,sun,109);
        }
    }
    // 俯颈时头部、吻部、耳和角共用一个局部支点。
    int n=horse||stag?18:cow?7:5;
    int hx=(horse||stag?23:20)+ir(lift*(horse||stag?9.f:4.f));
    int hy=body-n+ir(lift*(n+tall-(horse?11.f:9.f)));
    int neckHalf=stag?3:sheep?4:6;
    for(int j=-neckHalf;j<=neckHalf;j++){
        Ink c=j<=-neckHalf+1?horse?mane:sun:j>=neckHalf-1?shadow:hide;
        m.bar(12+j,body+j/2,hx+j*2/3,hy+j/2,c);
        m.bar(12+j+1,body+j/2,hx+j*2/3,hy+j/2,c);
        if(horse&&j<-1)m.bar(13+j,body+j,hx+j-2,hy+j/2,mane);
    }
    Ink face=sheep?edge:hide;
    if(stag)for(int j=0;j<2;j++){
        int a=hx-1+j*4,b=hy-3;
        m.bar(a,b,a-9,b-11,edge);m.bar(a-9,b-11,a-8,b-16,edge);
        m.bar(a-5,b-6,a-4,b-12,edge);m.bar(a-6,b-8,a-11,b-9,edge);
        m.pin(a-8,b-16,cream);
    }
    if(cow){
        m.bar(hx,hy-4,hx+7,hy-8,edge);m.bar(hx,hy-5,hx+7,hy-9,cream);
        m.bar(hx,hy-4,hx-7,hy-8,cream);face=edge;
    }
    m.oval(hx-4,hy-2,4,2,edge);
    if(!cow&&!sheep)m.fan(hx-3,hx-2,hy-9,hx-4,hx+2,hy-2,edge);
    m.oval(hx,hy,6,5,face);
    m.oval(hx+4,hy+3,5,4,face);
    if(horse||cow)m.bar(hx+3,hy-3,hx+7,hy+3,cream);
    int snout=hx+(horse?8:6),low=hy+(horse?7:5);
    m.oval(snout,low,horse?4:3,3,cow?0xeeae9e:edge);
    m.pin(snout+2,low-1,coal);m.bar(snout-2,low+2,snout+1,low+2,shadow);
    m.disk(hx+1,hy-1,1,coal);m.pin(hx+1,hy-2,white);
}
static void pasture(float now,int op,float age,unsigned mask,int look,bool extra,int x,int y){
    float w=pulse(age,7);
    if(age<0||age>=7)op=-1;
    int tracks[4]={0,1,5,2},index=0,n=__builtin_popcount(mask&39);
    // 鹰缓慢盘旋，小鸟扇翼换位，互动时飞近镜头。
    if((mask&8)||op==3){
        float u=op==3?age/7:cycle(now*.061f);
        int dx=ir(326*u-43),dy=ir(48-17*sinf(u*tau));
        flight(dx,dy,op==3?265+ir(109*w):165,now*2.5f+.6f*sinf(now*2),true,look,false);
    }
    if((mask&16)||op==4)for(int i=0;i<(op==4?11:4);i++){
        float u=cycle(now*.095f+.037f*i);
        int a=op==4?ir((age-.19f*i)*65-20):ir(284-310*u);
        int b=ir(67+4*(i%4)+8*sinf(now*1.34f-i*.8f)-(op==4?25*w:0));
        flight(a,b,op==4?100:64,now*8.f+i,false,look,op!=4);
    }
    // 远景牧群处在地平线之下。主角的局部位置在入场时平滑回归。
    if(op==1||op==2){
        for(int i=0;i<(op==1?7:4);i++){
            int pos=ir(age*(op==1?72:92)-52-i*(op==1?30:65));
            int yy=139+(i%3)*11;
            grazer(op==1?1:2,pos,yy,op==1?154:186,age*(op==1?13.f:11.f)+i,0,false,look,op==2);
        }
    }
    for(int id:tracks)if(mask&(1u<<id)){
        int row=n>2?index/2:0,col=n>2?index%2:index;
        int across=n==1||(n==3&&row)?1:2;
        int a=across==1?120:col?174:66;
        int b=n>2?(row?216:165):198;
        float p=now*.43f+id*4.3f;
        ActorPath path{a+12*sinf(p),5.16f*cosf(p)};
        int scale=n==1?443:n==2?320:row?297:245;
        if(id==1)scale=scale*82/100;
        float wave=unit((sinf(now*.91f+id*3.8f)-.15f)*1.75f);
        if(op==0)wave+=w*(1-wave);
        if(op==7){
            path.toward(bounded(x,50,190)+(2*col+1-across)*39,0,w*.79f,ActorPath::slope(age,7)*.79f);
            b+=ir((bounded(y,151,209)+row*21-b)*w*.65f);wave*=1-w;
        }
        float speed=(1-wave)*unit(fabsf(path.vx)/5.16f);
        grazer(id,ir(path.x),b,scale,now*3.3f+1.83f*id,wave,path.left(col!=0),look,false,speed);
        ++index;
    }
    if(extra||op==0){
        Mark m(0,0);
        for(int j=0;j<30;j++){
            int a=(j*137)%240,b=228+(j*83)%16;
            int p=ir(sinf(now*2.f+j*.7f)*3);
            m.bar(a,b,a-2+p,b-7-j%8,0x8cb743,208);
            m.bar(a,b,a+3+p,b-5-j%6,0xbcd66c);
            if(j%4==0)m.disk(a-2+p,b-7-j%8,1,cream);
        }
        for(int i=0;i<11;i++){
            int a=ir(cycle(now*.081f+.19f*i)*264-12);
            int b=ir(117+6*i+9*sinf(now*1.4f+i));
            m.disk(a,b,i%3==0,cream,144);
        }
    }
    if(op==5){
        int alpha=ir(w*190);
        for(int j=0;j<88;j++){
            int b=int(cycle(now*.93f+.19f*j)*252)-7;
            int a=(j*113-b/4+245)%246;
            line(a,b,a-2,b+6,color(0xd6f7ff,0),alpha);
        }
    }
    if(op==6)drift(age,57,0xfff8e9,0xf6b4ae,ir(w*255));
}
// 夜市共用六块小招牌，11 × 11 像素，依次为串、面、茶、花、果、玩。
static void sign(const Mark &m,int k,int a,int b,int zoom=1){
    static const uint16_t rows[6][11]={
        {32,508,292,508,32,1022,546,1022,32,32,32},
        {2047,64,1022,682,682,762,682,762,682,682,1022},
        {264,2047,264,32,80,396,1571,508,32,168,292},
        {264,2047,264,0,272,528,1586,540,560,529,527},
        {508,292,508,292,508,32,2047,112,428,1571,32},
        {1950,520,520,575,1938,530,530,530,1941,36,68}
    };
    for(int j=0;j<11;j++)for(int i=0;i<11;i++)if(rows[k][j]&(1024u>>i))
        m.box(a+i*zoom,b+j*zoom,a+i*zoom+zoom-1,b+j*zoom+zoom-1,cream);
}
static void lantern(const Mark &m,int x,int y,Ink ink,int strength=200){
    m.glow(x,y,12,0xff8626,strength);
    m.oval(x,y,6,8,0x802335);
    m.oval(x,y,5,7,ink);m.oval(x-1,y,3,7,0xffb442,160);
    m.oval(x-2,y-2,1,4,cream,160);
    for(int i=-7;i<=7;i+=14)m.box(x-3,y+i-1,x+3,y+i,0xf2bd53);
    m.bar(x,y+8,x,y+12,0xff7830);
}
static void goods(const Mark &m,int k,int x,int y){
    switch(k){
    case 0:
        m.bar(x-3,y+3,x+2,y-11,cream);
        m.disk(x-2,y-1,2,0xd95d28);m.disk(x,y-4,2,0xf4932c);m.disk(x+1,y-7,2,0xbc4527);
        m.pin(x-3,y-2,white);m.pin(x,y-5,cream);m.pin(x,y-8,amber);
        break;
    case 1:
        m.fan(x-7,x+7,y-5,x-3,x+3,y,0xe55b3c);
        m.oval(x,y-5,7,2,cream);m.oval(x,y-5,5,1,0xe08a2d);
        m.pin(x-1,y-5,0x569247);m.pin(x+3,y-4,0x477939);
        m.bar(x+1,y-5,x+5,y-11,0xf9da8b);m.bar(x+2,y-5,x+8,y-10,0xf9da8b);
        break;
    case 2:
        m.bar(x,y-8,x+2,y-15,0xe63a6e);
        m.fan(x-4,x+4,y-9,x-3,x+3,y,0xfbd4ab);
        m.box(x-4,y-10,x+4,y-9,0xfff6de);
        m.oval(x,y-5,2,1,0xd37079);
        for(int a=-2;a<=2;a+=2)m.pin(x+a,y-1-((a+2)/2%2),0x512441);
        break;
    case 3:
        m.fan(x-5,x+5,y-7,x-2,x+2,y,0xc0e3e7);
        m.oval(x,y-8,6,3,0x5ea658);
        m.disk(x-3,y-9,3,0xff6a89);m.disk(x+3,y-9,3,0xffb733);
        m.disk(x,y-11,3,cream);m.disk(x,y-11,1,amber);
        break;
    case 4:
        m.disk(x,y-4,4,0xa32744);m.disk(x-1,y-5,3,0xff6342);
        m.pin(x-2,y-6,cream);m.oval(x+2,y-9,2,1,0x8cd74e);break;
    case 5:
        m.disk(x-4,y-8,3,0xffbc73);m.disk(x+4,y-8,3,0xffbc73);
        m.oval(x,y-5,6,5,0xffdc8e);m.oval(x,y-3,3,2,cream);
        m.pin(x-2,y-6,coal);m.pin(x+2,y-6,coal);m.pin(x,y-4,coal);break;
    }
}
static void stall(int x,int y,int size,int k,int style,float now,int op,float age,float strength){
    const Ink awning[6]={0xea4c34,0xf48831,0x24bdb2,0xf26b9d,0x61b140,0x9560e0};
    auto c=awning[k];
    Mark m(x,y,size,style);
    m.oval(0,1,35,3,0x100c29,135);
    // 原来五个不透明矩形层层覆盖。只画最终可见的色带，每个摊位底板写一遍。
    // 先换算实际像素边界，保持不同摊位尺寸下的接缝与原有绘制顺序一致。
    const int a=m.px(-31),b=m.px(-28),l=m.px(-27),r=m.px(27),d=m.px(28),e=m.px(31);
    const int top=m.py(-64),end=m.py(-6),p=m.py(-61),q=m.py(-55),u=m.py(-40),v=m.py(-22);
    const uint16_t edge=m.tint(0x341630),shelf=m.tint(0x913d38),
                   counter=m.tint(0xcc6828),awningLight=m.tint(0xffbb47),signColor=m.tint(0xffde82);
    for(int row=m.py(-71);row<=m.py(-2);++row){
        if(row<top||row>end){fill(a,e,row,edge);continue;}
        fill(a,b-1,row,edge);fill(d+1,e,row,edge);
        if(row<p||row>v){fill(b,d,row,shelf);continue;}
        fill(b,l-1,row,shelf);fill(r+1,d,row,shelf);
        fill(l,r,row,row<=q?signColor:row<=u?awningLight:counter);
    }
    for(int i=-22;i<=22;i+=7){
        m.box(i-1,-47,i+1,-42,i%3?0xb55225:cream);
        m.pin(i,-48,cream);
    }
    m.bar(-27,-41,27,-41,0x843439);
    int px=ir(5*sinf(now*.96f+k)),py=-41-ir((op==2||op==3)?2*strength:0);
    m.oval(px,py+11,10,9,0x333459);
    m.box(px-4,py+6,px+4,py+13,0xd7593d);
    m.oval(px,py,7,7,coal);m.oval(px,py+1,6,6,0xffc68a);
    m.oval(px,py-4,7,3,0x473343);
    m.oval(px-3,py-2,3,2,0x473343);
    m.pin(px-2,py+1,coal);m.pin(px+3,py+1,coal);m.bar(px,py+4,px+1,py+4,0xbf5747);
    m.box(px-6,py-6,px+6,py-4,c);m.bar(px-6,py-6,px+6,py-6,cream);
    if(op==2||op==3)m.disk(px+9,py+5-ir(4*sinf(age*8)),3,0xffb26f);
    for(int i=-29;i<=29;i+=58){
        m.box(i-1,-63,i+1,-22,0x632231);m.bar(i-1,-62,i-1,-22,amber);
    }
    if(k==0||k==1||op==5){
        for(int r=0;r<(op==5?9:4);r++){
            int xx=-23+(17*r)%48,yy=-30-ir(cycle(now*.77f+.23f*r)*20);
            int size=(op==5?3:2);
            m.oval(xx+ir(2*sinf(now*4+r)),yy,size,3,cream,bounded(190+6*(yy+30),20,200));
        }
    }
    for(int i=0;i<4;i++)goods(m,k,-20+13*i,-21);
    int door=ir(41*strength);
    if(op==7&&door>0){
        m.box(-27,-62,27,-62+door,0x492e50);
        for(int i=0;i<door;i+=4)m.bar(-26,-62+i,26,-62+i,0x916070);
        m.bar(-26,-62+door,26,-62+door,amber);
    }
    // 双色波浪篷布，檐下每一节单独压暗。
    m.fan(-26,26,-79,-35,35,-64,0x5a1b35);
    for(int a=-4;a<=4;a++){
        Ink ribbon=a%2?cream:c;
        m.fan(a*6-3,a*6+3,-79,a*8-3,a*8+3,-65,ribbon);
        m.disk(a*8,-64,4,0x802336);
        m.oval(a*8,-65,4,3,ribbon);
    }
    m.bar(-25,-79,25,-79,0xffe09c);
    m.box(-34,-21,34,-16,0x482133);m.box(-33,-21,33,-20,0xffdc8f);
    m.box(-28,-16,28,-5,c);m.box(-27,-15,27,-6,coal,85);
    for(int a=-24;a<27;a+=6)m.bar(a,-15,a,-6,0x632943,100);
    m.bar(-27,-5,27,-5,amber);
    for(int a=-24;a<=24;a+=48){m.disk(a,-3,4,coal);m.disk(a,-3,1,amber);}
    for(int a=-28;a<=28;a+=56)lantern(m,a,-54,0xed4938);
    m.box(-11,-84,11,-65,0x522034);m.box(-10,-83,10,-66,0xffd475);
    m.box(-9,-82,9,-67,0x872637);sign(m,k,-5,-80);
    if(op==2||op==3){
        int oy=-26-ir(63*strength);
        if(op==3){
            m.disk(0,oy-7,5,cream);m.disk(0,oy-7,3,0x532644);m.box(-8,oy-7,8,oy+6,0xffca68);
            m.bar(0,oy-7,0,oy+6,c);m.bar(-8,oy,8,oy,c);
        }else{
            m.disk(0,oy,14,cream,245);Mark item(m.px(0),m.py(oy+6),size*3/2,style);
            goods(item,k,0,0);
        }
    }
}
static void shopper(int k,int x,int y,int size,int style,float phase,bool flip,int mood,bool pair=false){
    Mark m(x,y,size,style,flip);
    if(outside(x,size,32))return;
    const Ink clothes[]={0x4da7bd,0xf35a74,0x78b9ea,0xa888db,0xad5563,0xffc732};
    Ink shirt=pair?(k==1?0x6dcab1:0xffbe36):clothes[k];
    Ink hair=k==4?0xddd4c5:pair||k==1?0x552d35:dark;
    int v=ir(4*sinf(phase)),b=ir(1.4f*fabsf(sinf(phase)));
    m.oval(0,0,11,2,coal,117);
    if(k==5){
        b=5;v=1;
        for(int i=-9;i<=9;i+=18){
            m.disk(i,-4,4,dark);m.disk(i,-4,2,cream);
            m.bar(i,-4,1,-8,amber);
        }
        m.box(-9,-11,0,-7,0xf07c35);m.bar(9,-5,6,-17,amber);m.bar(12,-11,13,-11,cream);
        m.box(-16,-20,-7,-11,0xef7519);m.box(-16,-21,-7,-16,0xffd936);
    }else{
        for(int i=-1;i<=1;i+=2){
            int step=i*v,lift=ir(unit(cosf(phase)*i)*2);
            m.bar(i*2,-12-b,step,-2-lift,0x18213c);
            m.bar(i*2-1,-12-b,step-1,-2-lift,0x233960);
            m.box(step-1,-2-lift,step+2,-1-lift,cream);
        }
        if(k==4){m.bar(7,-14,9,-1,0x603931);m.bar(6,-15,8,-15,cream);}
    }
    m.oval(-1,-16-b,5,7,shirt);
    if(k==1&&!pair)m.fan(-3,3,-17-b,-6,6,-9-b,shirt);
    if(k==0||k==2)m.oval(-5,-17-b,3,6,k==2?0xe45a54:0xe08d4d);
    m.bar(-2,-19-b,ir(v*.6f),-13-b,cream,205);
    m.bar(4,-18-b,7,-14-b,shirt);m.disk(7,-14-b,1,0xffc896);
    if(k==1||k==2)m.oval(-4,-23-b,5,7,hair);
    m.disk(0,-26-b,7,hair);
    m.oval(2,-25-b,6,5,0xffca9a);
    m.oval(0,-30-b,7,4,hair);
    m.oval(-4,-26-b,3,4,hair);
    m.pin(3,-26-b,dark);m.pin(7,-26-b,dark);m.pin(2,-24-b,0xe68374);m.pin(5,-23-b,0xcb5b61);
    if(k==0||k==2||k==5){
        m.oval(0,-31-b,7,4,shirt);m.bar(-4,-29-b,9,-29-b,cream);
    }
    if(k==4){m.oval(4,-26-b,2,1,0x584252);m.pin(5,-26-b,white);}
    if(mood>=0&&mood<6){
        m.bar(0,-37-b,1,-39-b,cream);m.disk(0,-47-b,10,cream,244);
        goods(m,mood,0,-42-b);
    }
}
// 夜市入场、驻足、跟随摊位与散场共用连续的路段。换向不交换同行两人的位置。
static ActorPath marketWalk(float now,int op,float age,int i,int row,int count,int k,bool laneLeft,float w){
    if(op==6&&row==1)return {(age-.85f*i)*77-22,77};
    float speed=k==5?.125f:.064f;
    float phase=now*speed+.113f+.338f*row+.217f*i;
    float sign=laneLeft?-1.f:1.f;
    const bool gather=op>=0&&op<=3;
    // 互动期间按入场或离场端点展开循环，避免从画外绕回时在画面内突然反向。
    float dt=gather||op==7?(age<3.5f?age:age-7.f)*speed:0.f;
    float base=(cycle(phase-dt)+dt)*322.f-40.f;
    ActorPath path{laneLeft?240-base:base,sign*speed*322};
    if(gather){
        float a=1.45f*age+i*2.f;
        float goal=op==1?108+83*sinf(a):float((i+1)*240/(count+1));
        path.toward(goal,op==1?120.35f*cosf(a):0.f,w,ActorPath::slope(age,7));
    }
    if(op==7){
        // 离场先走出屏幕，返回时从另一侧入场。
        float leave=sign*(age<3.5f?336.f:-336.f);
        path.x+=leave*w;
        path.vx+=leave*ActorPath::slope(age,7);
    }
    return path;
}
static void market(float now,int op,float age,unsigned mask,int style,bool extra){
    float w=pulse(age,7);
    if(age<0||age>7)op=-1;
    if(extra||op==4){
        Mark m(0,0);
        int oldx=0,oldy=12;
        for(int i=0;i<11;++i){
            int a=i*23+5,b=11+ir(12*sinf(i*.32f)+2*sinf(now*1.9f+i));
            m.bar(oldx,oldy,a,b,0xffc75a);
            if(i&1)m.glow(a,b+2,5,cream,199);
            else lantern(m,a,b+11,0xf84549);
            oldx=a;oldy=b;
        }
        if(op==4)for(int i=0;i<15;i++){
            int x=14+i*37%216,y=ir(87-135*cycle(age*.16f+i*.27f));
            lantern(m,x,y,i%2?0xe95842:0xff9543);
        }
    }
    int n=__builtin_popcount(mask&63),j=0,lane=0;
    for(int k=0;k<6;k++)if(mask&(1u<<k)){
        int cx=n?(2*j+1)*120/n:120;
        int size=n==1?396:n==2?339:265;
        int cy=162+(j&1)*9;
        // 4～6 个摊位分成近、远两排，避免商品与摊主相互覆盖。
        if(n>3){
            int back=n/2;
            bool far=j<back;
            int across=far?back:n-back;
            cx=(2*(far?j:j-back)+1)*120/across;
            size=far?184:219;
            cy=far?103:174;
        }
        if(op==0)cy-=ir(4*fabsf(sinf(age*5+j))*w);
        stall(cx,cy,size,k,style,now,op,age,w);
        ++j;
    }
    int customer[6],count=0;
    for(int k=0;k<6;k++)if(mask&(64u<<k))customer[count++]=k;
    int copies=op==6?2:1;
    for(int r=0;r<copies;r++)for(int i=0;i<count;i++){
        int k=customer[i];
        const bool laneLeft=((i+r)%2)==1;
        int y=192+(lane++%3)*15+r*4;
        int size=221+(y-192)*2;
        ActorPath path=marketWalk(now,op,age,i,r,count,k,laneLeft,w);
        int x=ir(path.x);
        bool flip=path.left(laneLeft);
        if(op>=0&&op<=3)y-=ir(w*(op==1?11:8));
        int mood=-1;
        if(n&&(op==1||op==2)&&w>.3f){
            int p=bounded(x*n/240,0,n-1);
            for(int a=0;a<6;a++)if(mask&(1u<<a))if(!p--){mood=a;break;}
        }
        float phase=now*(k==4?5.f:7.f)+i;
        if(k==1||k==3){
            int px=x+(laneLeft?-14:14);
            shopper(k,px,y-1,k==1?size:3*size/4,style,phase-.6f,flip,-1,true);
            line(x,y-13,px,y-12,color(cream,0));
        }
        shopper(k,x,y,size,style,phase,flip,mood);
    }
}
// 各类交通只使用帧时钟。多块缓冲渲染同一帧时，调度顺序、方向和颜色必须完全相同。
static bool inStrip(int top,int end){
    return top<H&&end>=0;
}
static unsigned traffic(unsigned id){
    id^=id>>16;id*=0x7feb352du;id^=id>>15;id*=0x846ca68bu;return id^(id>>16);
}
// 08 图轨道内侧从 (0,132) 延伸至 (239,169)。停靠线、车门、旅客脚下共用同一条线。
// 站台透视下等长车厢的投影宽度与景深平方成反比。沿轨道推进一个列车坐标，
// 再逐列反投影到等距的车厢空间。绝不单独挪动车厢，也不在屏幕坐标上直接缩放。
static int platform(int x){return 132+((x*40+128)>>8);}
static int stationX(int track){
    return (210*track+39600)/(330-track);
}
static void train(int nose,bool local,int style,int door){
    if(!inStrip(100,170))return;
    const auto rim=color(0x647eab,style),roof=color(0xdef5ff,style),metal=color(0x91aeda,style);
    const auto whiteBody=color(0xf4fbff,style),shell=color(0xc4d8f1,style),lip=color(0x648bba,style);
    const auto band=color(local?0xf745aa:0x2165b9,style),glass=color(0x152753,style);
    const auto base=color(0x0b1736,style),shine=color(0xbbfcff,style),light=color(0xffde90,style);
    const auto seat=color(local?0xe88945:0x2075a7,style),window=color(local?0xffcf77:0x71dfff,style);
    constexpr int carriage=111,last=carriage*4-1;
    for(int x=0;x<W;++x){
        // 拱桥立柱在轨道之前，保留真实底图的遮挡。
        if(x>=21&&x<34)continue;
        int u=nose-(330*(x-120))/(x+210);
        if(u<0||u>last)continue;
        int dist=u<last-u?u:last-u;
        int foot=platform(x)-1,height=23+((x*37)>>8);
        auto stripe=[&](int a,int b,uint16_t c){
            int first=foot-((b*height)>>6),end=foot-((a*height)>>6);
            for(int y=first;y<end;y++)blend(x,y,c,255);
        };
        const int k=u%carriage;
        stripe(0,7,base);
        if(dist>=25&&(k<2||k>108)){stripe(7,58,glass);continue;}
        // 两端对称的流线车头。顶部渐低，挡风玻璃和灯带沿鼻锥收窄。
        if(dist<25){
            const int high=63-((25-dist)*(25-dist)*38+312)/625;
            stripe(7,14,lip);stripe(14,high-3,whiteBody);stripe(high-3,high,rim);
            if(dist>=6&&dist<21){
                int a=30+dist/2;
                stripe(a,high-4,glass);stripe(high-6,high-4,shine);
            }
            stripe(14,17+dist/5,band);
            if(dist>=2&&dist<=8)stripe(20,25,u<carriage?light:band);
            continue;
        }
        stripe(7,13,lip);stripe(13,17,shell);stripe(17,22,band);stripe(22,33,whiteBody);
        stripe(33,50,glass);stripe(50,56,whiteBody);stripe(56,59,metal);stripe(59,62,roof);stripe(62,63,rim);
        int d=k-69;
        if(d>=-7&&d<=7){
            bool opening=d>=-door&&d<door;
            stripe(12,55,opening?glass:metal);
            if(opening){stripe(13,51,light);stripe(51,53,whiteBody);stripe(12,15,seat);}
            else if(d==-7||d==7||d==0)stripe(13,54,glass);
            else{stripe(18,53,shell);stripe(33,47,glass);stripe(44,47,window);}
        }else if(k>=80&&k<=89){
            stripe(37,47,base);if(k%3)stripe(40,44,light);
        }else if(k%9>1){
            stripe(37,46,window);stripe(45,47,shine);
            if(k%9>=5&&k%9<=7)stripe(36,k%9==6?42:40,seat);
        }
    }
    int n=stationX(bounded(nose,-210,100));
    if(n>=34&&n<236&&nose<90)Mark(n,platform(n)-((23+((n*37)>>8))*22>>6)).glow(-5,0,5,cream,230);
}
static void traveller(int k,int x,int y,int size,int style,float phase,bool left){
    if(!inStrip(y-size*40/256-3,y+2)||x<-18||x>258)return;
    shopper(k%5,x,y,size,style,phase,left,-1,k%4==3);
    if(k%4==0||k%4==1){
        Mark luggage(x,y,size,style,left);
        luggage.bar(-4,-16,-12,-8,cream);
        luggage.box(-16,-10,-9,-2,dark);luggage.box(-15,-9,-10,-3,k%4?rose:teal);
        luggage.bar(-13,-8,-13,-4,white,126);luggage.pin(-10,-1,coal);luggage.pin(-15,-1,coal);
    }
}
static void station(float now,float age,int op,int selected,int style){
    // 默认列车停站，自动事件或手动命令分别触发进站和离站。关门后才允许加速。
    bool leave=op==5,arrive=op==4;
    float sec=leave?age:arrive?age-2.95f:now;
    int nose=77;
    if(leave){float u=unit((age-.9f)/4.5f);nose+=ir(469*u*u);}
    if(arrive){float u=1.f-unit(age/2.95f);nose-=ir(275*u*u);}
    float opened=leave?1.f-ease((age-.12f)/.70f):ease(sec/.48f);
    if(selected){
        // 远处弧柱与近处黄线之间只有一条轨道，两种车型轮流使用。
        bool local=selected==2||(selected==3&&op>=0&&((int((now-age+(leave?24.f:32.f))/16.f)&1)!=0));
        train(nose,local,style,ir(7*opened));
        if(inStrip(112,200)){
            Mark led(0,0);
            for(int i=42;i<240;i+=17)led.bar(i,platform(i)+1,i+4,platform(i+4)+1,opened>.7f?teal:amber,193);
            // 两扇门，先下后上。用最短 6 秒调度周期校准脚程。
            // 上车的人从画外走到门前，下车的人踏上月台后接着走出画面。
            if(!leave){
                float walk=arrive?sec:cycle((now+4.f)/12.f)*12.f-4.f;
                for(int j=0;j<2;j++){
                    const int x=stationX(77-69-j*111),y=platform(x)-2;
                    for(int i=0;i<4;i++){
                        bool boarding=i>=2;
                        float u=(walk-.32f-.44f*(i%2)-(boarding?1.04f:0.f))/1.14f;
                        if(boarding)u=1.f-u;
                        if(u<0||u>6.5f)continue;
                        float f=unit(u),out=u-f;
                        float offset=f*(22+9*(i%2))+out*46;
                        // 上车从左侧走向车门，时间和路段同时反转。
                        ActorPath path{x+(boarding?-offset:offset),(u<1?22.f+9*(i%2):46.f)/1.14f};
                        int a=ir(path.x);
                        int b=y+ir(f*(24+7*(i%2)))+(a-x)/14;
                        int size=ir((j?91:115)*unit(f*6)+55*f)+(a-x)/6;
                        traveller(i+2*j,a,b,size,style,now*9+i,path.left());
                    }
                }
            }
        }
    }
    // 独立于列车调度的站厅人流，离站后仍可看到旅客与拉杆箱。
    for(int lane=0;lane<3;lane++){
        int n=lane==2?2:3;
        for(int i=0;i<n;i++){
            const float rate=.055f+.014f*lane;
            const float signedSpan=lane==1?-306.f:306.f;
            ActorPath path{(lane==1?272.f:-33.f)+cycle(now*rate+i/float(n)+.17f*lane)*signedSpan,rate*signedSpan};
            int x=ir(path.x);
            int y=177+21*lane+((x*16)>>8)+(i&1)*4;
            traveller(i+3*lane,x,y,155+40*lane,style,now*(6.7f+lane)+i,path.left());
        }
    }
}
static void wheels(const Mark &m,int x,int y,int r,float spin,Ink rim){
    m.disk(x,y,r+1,coal);m.disk(x,y,r,0x302940);m.disk(x,y,r-1,rim);
    m.disk(x,y,r-2,dark);
    for(int j=0;j<4;j++){
        float a=spin+j*1.5708f;
        m.bar(x,y,x+ir((r-1)*sinf(a)),y+ir((r-1)*cosf(a)),rim);
    }
    m.pin(x,y,white);
}
static void jet(int x,int y,int scale,int style,float now,bool cargo,float pitch,float travel,bool reverse){
    if(outside(x,scale,64))return;
    Mark m(x,y,scale,style,reverse);
    Ink accent=cargo?0xff875c:0x2c77d7,detail=cargo?0xfec753:0x83faff;
    int gear=ir(6*unit(1.f-pitch*1.5f));
    if(gear>0){
        int pos=m.py(8+gear);
        Mark floor(x,pos,scale);
        floor.oval(-2,1,54,3,0x191433,96);
        floor.oval(0,3,38,2,accent,90);
        floor.oval(20,7,15,1,detail,70);
    }
    m.tilt=(reverse?1:-1)*ir(83*pitch);
    // 远侧机翼、尾翼、主机身、舷窗和近侧机翼按遮挡顺序绘制。
    m.fan(-19,-10,-17,-4,21,-1,0x6b8ecd);
    m.bar(-19,-17,-10,-17,detail);
    m.fan(-56,-48,-31,-50,-30,-2,accent);
    m.fan(-54,-46,-25,-51,-39,-18,detail);
    m.bar(-56,-31,-48,-31,cream);
    m.fan(-49,30,-7,-53,43,5,0x889cc7);
    m.fan(-39,31,-8,-48,43,-4,0xe1eefa);
    m.oval(36,0,15,7,0xb8d2ec);m.oval(46,1,9,5,0xe8faff);
    m.box(-42,-6,41,2,0xe4f5fe);
    m.bar(-39,-8,32,-8,cream);
    m.box(-39,3,41,5,accent);m.box(-34,6,37,7,0x7484b3);
    m.bar(-34,5,40,5,detail);
    m.fan(38,43,-5,37,48,-2,0x182955);
    m.bar(41,-5,43,-2,0x96eafe);
    for(int j=-28;j<35;j+=57){
        m.box(j,-5,j+4,3,0x9ab6d9);m.box(j+1,-4,j+3,2,0xd0ecfa);
        m.pin(j+2,-2,dark);
    }
    if(!cargo)for(int j=-20;j<29;j+=4){
        m.box(j,-3,j+1,-1,0x1c336d);m.pin(j,-3,0x4abdda);
    }else{
        m.box(-17,-5,-3,2,0x96afce);m.box(-16,-4,-4,1,0xf7e5ce);
        for(int j=0;j<3;j++)m.fan(2+7*j,5+7*j,-4,6+7*j,9+7*j,1,accent);
    }
    m.fan(-49,-40,-3,-62,-49,2,0x6379ba);
    m.bar(-50,-3,-60,1,cream);
    // 起飞后收起起落架，接地时展开。
    if(gear)for(int j=-8;j<=39;j+=47){
        m.box(j,6,j+1,7+gear,coal);m.disk(j,7+gear,2,coal);m.pin(j,7+gear,cream);
        if(j<0)m.disk(j-4,7+gear,2,coal);
    }
    m.fan(-4,20,0,-35,-21,14,0x91a8cd);
    m.fan(-5,16,0,-34,-25,13,0xcce5f6);
    m.bar(-34,13,-5,0,white);m.bar(-35,14,-37,9,accent);
    m.oval(9,9,10,4,0x324387);m.box(4,5,15,11,accent);m.bar(3,5,16,5,white);
    m.oval(16,8,3,4,0xb6d6e9);m.oval(17,8,2,3,dark);m.pin(17,8,white);
    if(travel>.1f){
        for(int i=0;i<4;i++){
            int n=ir(travel*cycle(now*2.1f+.25f*i)*32);
            m.bar(-7-n,10+i,-2-n,10+i,detail,126);
        }
        m.glow(48,4,10,white,217);
    }
    m.glow(-36,11,5,rose,213);
    if(cycle(now*1.4f)<.17f)m.glow(-53,-31,6,white,230);
}
static void vehicle(int x,int y,int s,int style,float now,bool bus,float move,int door,bool reverse,unsigned variant){
    Mark m(x,y,s,style,reverse);
    if(outside(x,s,89))return;
    int width=bus?54:38;
    static constexpr Ink paints[]={0x3587dc,0xf84877,0xfdb23d,0x28ccbb,0xa574ff,0x818dee,0xee6644,0xddf4ff};
    Ink paint=paints[variant%8];
    m.oval(0,1,width,4,coal,164);
    m.oval(1,4,width-8,2,paint,107);m.oval(9,8,width-15,1,sky,77);
    if(bus){
        m.box(-53,-40,49,-5,0x202758);
        m.fan(49,49,-40,49,53,-9,0x324b7c);
        m.box(-52,-38,48,-11,0x213868);m.box(-53,-41,48,-39,0xddfaff);
        m.box(-35,-44,-12,-42,0x7b91cd);
        m.box(-52,-18,51,-6,paint);m.box(-52,-13,51,-12,sky);
        m.box(-52,-9,51,-6,0x2b2b6b);m.bar(-52,-15,51,-15,white);
        for(int i=-49;i<=39;i+=13){
            m.box(i,-36,i+10,-21,0x1b3961);m.box(i,-36,i+10,-30,0x285c89);
            m.bar(i,-34,i+10,-34,0x71dcf5);
            m.disk(i+5,-26,2,0x182149);m.oval(i+5,-22,4,2,0x172344);
        }
        m.box(29,-36,44,-7,dark);
        for(int d=0;d<2;d++){
            int a=(d?37:30)+(d?door:-door);
            m.box(a,-34,a+6,-9,0x4289a4);m.box(a,-30,a+6,-16,0x294570);
            m.pin(a+3,-12,white);
        }
        m.box(22,-37,47,-32,0x221b3b);
        for(int i=25;i<46;i+=3)m.bar(i,-35,i+1,-34,amber);
        m.box(-50,-15,-46,-10,0xff5369);
    }else{
        m.fan(-18,4,-27,-29,24,-15,paint);
        m.fan(-17,5,-25,-25,20,-16,0x17274b);
        m.fan(-16,4,-25,-18,7,-22,0x3363a1);
        m.bar(-9,-25,-12,-16,paint);m.bar(4,-25,18,-16,sky);
        m.bar(-19,-27,5,-27,0xff9ed3);
        m.fan(-31,22,-16,-37,36,-12,paint);
        m.box(-37,-12,37,-5,paint);m.box(-36,-7,36,-5,0x6a245e);
        m.bar(-35,-15,25,-15,0xffb7de);m.bar(-15,-7,13,-7,sky);
        m.bar(-11,-15,-11,-7,0xb22a80);m.bar(-7,-12,-2,-12,cream);
        m.fan(27,37,-12,31,36,-9,white);
        m.bar(16,-15,18,-17,rose);m.oval(19,-17,2,1,rose);
        m.box(-36,-12,-31,-11,0xffde60);
    }
    int ax=bus?32:23,r=bus?6:5;
    for(int j=-ax;j<=ax;j+=2*ax)wheels(m,j,-5,r,now*move*8,sky);
    m.glow(width-2,-10,7,white,233);m.glow(1-width,-10,7,rose,226);
    if(move>.05f){
        m.fan(width-2,width+3,-9,width+1,width+24,1,sky,60);
        m.bar(-width-ir(32*move),-8,-width,-8,rose,147);
        m.bar(-width-ir(24*move),-5,-width,-5,sky,106);
    }
}
static void vessel(int x,int y,int scale,int style,float now,bool cargo,float speed,bool reverse){
    if(outside(x,scale,118))return;
    Mark m(x,y+ir(1.5f*sinf(2.1f*now+scale)),scale,style,reverse);
    if(cargo){
        static constexpr Ink colors[]={0xe96449,0x38b4c3,0xf3aa2f,0x5367cd,0xe04881,0x1a899d};
        for(int row=0;row<3;row++)for(int i=0;i<5;i++){
            if(row==2&&(i==0||i==4))continue;
            int a=-27+i*16,b=-18-row*9;
            m.box(a,b-7,a+14,b,colors[(i+2*row)%6]);
            for(int j=2;j<14;j+=3)m.bar(a+j,b-6,a+j,b-1,coal,94);
            m.bar(a,b-7,a+14,b-7,cream,146);
        }
        m.box(-53,-46,-33,-15,0xc4e7f5);
        m.box(-56,-43,-30,-37,0x243760);
        for(int i=-55;i<-31;i+=5)m.box(i,-42,i+2,-40,sky);
        m.box(-50,-51,-44,-47,0xee5472);m.bar(-39,-56,-39,-45,cream);m.glow(-39,-57,4,rose,198);
    }else{
        m.box(-12,-45,2,-25,0x222b5e);m.box(-12,-43,2,-40,rose);
        m.bar(16,-53,16,-37,white);m.bar(14,-49,21,-49,white);
        m.glow(16,-53,5,amber,216);
        for(int i=0;i<3;i++){
            int b=-13-9*i,a=-53+13*i,e=53-12*i;
            m.fan(a+3,e-6,b-9,a,e,b,0xe7f3ff);
            m.box(a+3,b-7,e-5,b-3,0x214975);m.bar(a,b-1,e,b-1,sky);
            for(int j=a+6;j<e-5;j+=6)m.box(j,b-6,j+2,b-4,amber);
        }
    }
    m.fan(-64,66,-16,-52,53,0,0x14284a);
    m.bar(-62,-16,65,-16,cream);m.box(-53,-4,55,-2,cargo?rose:sky);
    m.bar(-48,-1,46,-1,white);
    for(int i=-40;i<=40;i+=10)m.disk(i,-10,1,amber);
    m.glow(58,-16,4,teal,196);m.glow(-61,-16,4,rose,217);
    for(int j=0;j<30;j++){
        int d=ir(cycle(now*.53f+.415f*j)*25);
        int p=(j*43)%120-60-ir(10*speed)+ir(4*sinf(3*now+j));
        m.bar(p,2+d,p+9,2+d,(j%3==0)?rose:sky,125-d*4);
    }
    for(int j=0;j<14;j++){
        float pct=cycle(now*.89f+j*.217f);
        int a=-53-ir(pct*(9+48*speed));
        m.oval(a,ir(1+4*pct+2*sinf(now*3+j)),5,1,white,ir(143*(1-pct)));
    }
}
static bool secondary(int selected,unsigned serial){
    return selected==2||(selected==3&&(serial&1));
}
static void parking(float now,float age,int op,int selected,int style){
    if(!inStrip(137,239))return;
    Mark lot(0,0);
    // 车位、车道和道闸共用两条基线。保留楼体，重铺地面以避免叠着两套车位线。
    for(int y=141;y<240;y++){
        int lift=(y-141)/4;
        fill(0,W-1,y,rgb(19+lift,32+lift,62+lift));
        int shimmer=(traffic(y)%7);
        for(int x=0;x<4;x++){
            int ax=x*72+13+shimmer;
            fill(ax-20,ax+20,y,x<2?rgb(23,218,255):rgb(238,52,136),12+3*shimmer);
        }
    }
    for(int row=0;row<2;row++){
        int base=row?208:161,lane=base+20;
        if(!inStrip(base-22,lane+9))continue;
        lot.box(0,base+5,239,lane+5,0x06082d,118);
        for(int x=0;x<240;x+=24)lot.bar(x,lane-3,x+10,lane-3,cream,131);
        lot.bar(0,lane+6,239,lane+6,sky,144);
        for(int i=0;i<6;i++){
            int x=2+47*i;
            lot.bar(x+5-i*2,base-18,x,base+3,sky,170);
            lot.bar(x,base+3,x+(i==5?-6:6),base+3,white,210);
            if(i)lot.bar(x,base+3,x-6,base+3,white,210);
        }
        // 每个车位周期 30 秒。5 个车位错开 6 秒，确保每条车道只通过一辆车。
        // 到达和离开共用车辆编号，换车时才抽取色彩、车型、转向和泊车偏移。
        int barrierX=-100;
        for(int pass=0;pass<2;pass++)for(int i=0;i<5;i++){
            bool command=row&&op>=0;
            int slot=(3*i+4)%5;
            float clock=command?age+(op==3?21.f:0.f):now+1.5f+2.8f*row;
            float t=clock+slot*6.f;
            unsigned n=unsigned(t/30.f);
            float p=t-30.f*n;
            bool empty=p>=24.f||!selected,depart=p>=21.f,rolling=p<3.f||depart;
            unsigned id=traffic(91*i+37*row+317*n+41+(command?unsigned((now-age+4.f)*8.f+.5f):0));
            int x=25+i*47+int(id%5)-2;
            if(!pass){
                lot.bar(21+i*47,base-16,29+i*47,base-16,empty?teal:rose);
                lot.bar(14+i*47,base-14,36+i*47,base-14,coal,198);
            }
            if(empty||rolling!=bool(pass))continue;
            bool bus=secondary(selected,id>>7),left=(id&16)!=0;
            float u=depart?ease((p-21.f)/3.f):1.f-ease(p/3.f);
            int target=(left==depart)?-34:274;
            int px=x+ir((target-x)*ease((u-.095f)*1.1f));
            int py=base+ir(20*ease(u*5.f))+int((id>>5)%3)-1;
            if(rolling)barrierX=px;
            int scale=(bus?84:95)+row*6+int((id>>13)%11)+ir(16*ease(5*u));
            vehicle(px,py,scale,style,now,bus,unit(5*u),ir(4*ease(1.f-u*9.f)),left,id>>8);
        }
        for(int side=0;side<2;side++){
            Mark gate(side?235:4,lane+6,256,0,side!=0);
            int dx=barrierX-gate.x;
            float lift=ease((64-abs(dx))/27.f);
            gate.box(-2,-8,2,0,0x2664ac);gate.box(-1,-7,1,-4,cream);
            int ax=ir(12*cosf(1.46f*lift)),ay=ir(12*sinf(1.46f*lift));
            for(int j=0;j<4;j++)gate.bar(ax*j/4,-7-ay*j/4,ax*(j+1)/4,-7-ay*(j+1)/4,j%2?white:rose);
            gate.glow(0,-10,3,lift>.5f?teal:rose,233);
        }
    }
}
static void helicopter(float now,int style){
    float u=cycle(now/16.f+.21f);
    bool left=(int(now/16.f+.21f)&1)==0;
    int x=ir(u*350)-55,y=52+ir(11*sinf(now*.82f)+4*sinf(now*.41f));
    if(!inStrip(y-32,y+80))return;
    Mark h(left?239-x:x,y,205,style,left);
    h.fan(10,13,10,6,60,91,cream,24);
    h.bar(-16,4,-13,14,coal);h.bar(7,6,10,14,coal);
    h.bar(-24,15,17,15,coal);h.bar(17,15,21,12,coal);h.bar(-21,14,16,14,cream);
    h.fan(-53,-12,-8,-50,-11,-2,0xd47824);
    h.fan(-55,-50,-21,-50,-40,-5,amber);
    h.bar(-50,-7,-11,-7,white);
    int a=ir(8*sinf(43*now)),b=ir(8*cosf(43*now));
    h.bar(-51-a,-10-b,-51+a,-10+b,cream);h.bar(-51-b,-10+a,-51+b,-10-a,cream);
    h.disk(-51,-10,2,rose);
    h.oval(-6,-10,13,6,dark);h.bar(-5,-14,-5,-22,coal);
    h.bar(-38,-21,32,-21,white,104);h.oval(-5,-21,41,2,sky,45);
    int spread=ir(43*sinf(36*now));h.bar(-5-spread,-22,-5+spread,-21,white);
    h.oval(0,-1,24,12,coal);h.oval(0,0,23,10,amber);
    h.oval(8,-4,14,7,0x174471);h.box(-14,-8,-4,2,0x12345b);
    h.bar(11,-10,15,2,amber);h.bar(14,-8,19,-3,teal);
    h.bar(-16,4,19,4,white);h.bar(-11,-6,-6,-6,sky);
    h.glow(14,9,5,cream,213);
    if(cycle(now*2)<.3f)h.glow(-54,-21,5,rose,227);
}
static void airport(float now,float age,int op,int selected,int style,bool extra){
    Mark apron(0,0);
    int chase=int(now*7)%16;
    for(int row=0;row<3;row++){
        int y=row==0?145:row==1?192:222;
        if(!inStrip(y-6,y+14))continue;
        for(int i=0;i<16;i++){
            int x=7+i*15;
            Ink c=i<2?teal:i>=14?rose:row==2?amber:sky;
            int v=(chase+16-i)%16;
            int level=v<3?247-43*v:136;
            apron.bar(x,y+2,x-1,y+8,c,level/3);
            apron.glow(x,y,v==0?5:3,c,level);apron.pin(x,y,white);
        }
    }
    if(selected){
        // 远跑道连续起降。主跑道交给调度，接地后慢行，前景另有反向滑行的航班。
        for(int i=0;i<2;i++){
            float t=now/13.f+i*.5f+.21f,u=cycle(t);
            int x=ir(336*u)-48;
            bool takeoff=(int(t)+i)%2;
            float air=ease((takeoff?u-.31f:.65f-u)*1.65f);
            int y=137-ir(61*air);
            if(inStrip(y-28,y+14))jet(x,y,118,style,now,secondary(selected,i+int(t)),air*(takeoff?.7f:.34f),.7f,false);
        }
        // 没有命令时按降落、停靠、起飞的顺序循环。
        float loop=cycle((now+3.f)/17.f)*17;
        bool leaving=op>=0?op==0:loop>=10.f;
        float seconds=op>=0?age:leaving?loop-10.f:loop;
        float p=unit(seconds/5.f);
        float u=leaving?p:1-p;
        float speed=u*u;
        float rise=ease((u-.22f)*1.31f);
        int x=108+ir(speed*(leaving?204.f:-182.f)),y=168-ir(speed*(leaving?125.f:98.f));
        if(inStrip(y-60,y+33))jet(x,y,246,style,now,secondary(selected,op<0?int((now+3.f)/17.f):0),rise*(leaving?1.f:.47f),unit(u*2),false);
        int tx=307-ir(370*cycle(now/19.f+.36f));
        if(inStrip(185,226))jet(tx,209,171,style,now,secondary(selected,1+int(now/19.f+.36f)),0,.18f,true);
    }
    if(extra)helicopter(now,style);
}
static void motorboat(float now,int x,int y,int size,int style,bool left,bool cruise){
    if(!inStrip(y-22,y+7)||x<-44||x>285)return;
    Mark s(x,y+ir(1.5f*sinf(x*.13f+now)),size,style,left);
    for(int i=0;i<12;i++){
        int distance=ir(31*cycle(1.4f*now+.358f*i));
        int dx=-13-distance,dy=distance*(i%3)/10;
        s.bar(dx,dy,dx+5,dy,white,192-distance*5);
    }
    if(cruise){
        s.box(-12,-10,6,-4,amber);s.bar(-15,-11,8,-11,cream);
        for(int k=-10;k<6;k+=4)s.box(k,-9,k+2,-7,coal);
        s.bar(-1,-18,-1,-11,white);s.glow(-1,-18,3,rose,235);
    }else{
        s.fan(-4,2,-10,-11,9,-4,cream);s.fan(-2,1,-9,-4,6,-5,dark);
        s.bar(-10,-11,-10,-4,coal);
    }
    s.fan(-18,23,-5,-14,13,1,cruise?0xa93048:0x275495);
    s.bar(-18,-5,22,-5,white);s.bar(-13,1,12,1,sky);s.glow(17,-6,3,cream,212);
}
static void harbor(float now,float age,int op,int selected,int style){
    if(!inStrip(94,239))return;
    Mark h(0,0);
    // 江面光带分段闪动。远处小轮渡、两条主航道、近处快艇按景深分层。
    for(int i=0;i<94;i++){
        unsigned hash=traffic(i*37);
        int y=119+int(hash%119);
        if(!inStrip(y,y))continue;
        int x=int((hash>>9)%234)+ir(4*sinf(now*1.74f+i));
        int p=ir(68+53*sinf(now*2+i*2.6f));
        h.bar(x,y,x+3+i%10,y,i%3==0?amber:i%3==1?sky:rose,p);
    }
    if(!selected)return;
    if(selected&1)for(int i=0;i<3;i++)motorboat(now,ir(294*cycle(now/(29.f+3*i)+i/3.f))-27,124+i*5,96+13*i,style,false,true);
    for(int i=0;i<2;i++){
        int x=297-ir(356*cycle(now/24.f+.39f+.5f*i));
        vessel(x,158,147,style,now,secondary(selected,i+1),.5f,true);
    }
    bool depart=op==7;
    float progress=op>=0?unit(age/6.f):1.f;
    float u=depart?progress:1.f-progress;
    int pos=op>=0?105+ir((depart?216:-193)*u*u):ir(404*cycle(now/28.f+.36f))-82;
    vessel(pos,199,215,style,now,secondary(selected,0),op>=0?unit(u*2):.72f,false);
    if(selected&1){
        motorboat(now,283-ir(326*cycle(now/9.f+.35f)),211,211,style,true,false);
        motorboat(now,ir(338*cycle(now/14.f+.19f))-48,229,273,style,false,true);
    }
    for(int i=0;i<3;i++){
        int u=i*21;
        h.box(u,218,u+2,239,dark);h.box(u,217,u+20,221,0x271d43);
        h.bar(u,217,u+20,217,sky);
    }
    h.box(11,200,14,216,0x172343);h.glow(12,199,6,amber,231);
}
static void city(float now,int op,float age,unsigned mask,int bg,int style,bool extra){
    int scene=bg>=4?0:bg;
    int selected=(mask>>(scene*2))&3;
    if(age<0||op<0||op/2!=scene)op=-1;
    if(bg>=4){
        Mark road(0,0);road.box(0,141,239,239,0x181b39,92);road.bar(0,141,239,141,sky,118);
    }
    if(extra&&scene!=0){
        for(int j=0;j<3;j++){
            int x=ir(cycle(now*.096f+.37f*j)*318)-51,y=44+17*j;
            Mark d(x,y,151);d.bar(-19,0,-2,0,sky,105);d.oval(4,0,6,3,dark);
            d.bar(-6,-4,14,-4,white);d.glow(9,1,5,j&1?rose:teal,204);
        }
    }
    if(scene==0)airport(now,age,op,selected,style,extra);
    else if(scene==1)parking(now,age,op,selected,style);
    else if(scene==2)station(now,age,op,selected,style);
    else harbor(now,age,op,selected,style);
}
#include "faith.h"
// 萌宠使用 80 格局部坐标，眼睛、耳、翼、尾分别响应呼吸和眨眼。
static void eye(const Mark &m,int x,int y,bool shut,int r=4){
    if(shut){m.bar(x-r,y,x+r,y,0x532a2b);m.bar(x-r+1,y+1,x+r-1,y+1,0x532a2b);return;}
    m.disk(x,y,r+1,0x83452f);m.disk(x,y,r,coal);
    m.disk(x-1,y-2,1,white);m.pin(x+1,y+2,0x9defff);
}
static void bunny(const Mark &m,float phase,bool shut){
    // 垂耳兔
    m.oval(0,11,19,21,0xb2635c);m.oval(0,11,18,20,0xffedcf);
    m.disk(-21,17,6,white);
    m.oval(0,17,13,14,white);
    for(int i=-1;i<=1;i+=2){
        m.oval(12*i,25,10,7,0xd08a78);m.oval(12*i,24,9,6,cream);
        m.oval(12*i,25,6,3,0xf6b9aa);
        m.oval(12*i,12,5,7,0xd79a77);m.oval(11*i,10,5,7,white);
    }
    m.oval(0,-9,23,20,0x9d6751);
    m.oval(0,-9,22,19,0xfad3ba);
    m.oval(0,-12,21,16,white);
    for(int i=-1;i<=1;i+=2){
        int wiggle=ir(1.6f*sinf(phase*2.2f+i*.6f));
        m.oval((23+wiggle)*i,-9,9,20,0xa46464);
        m.oval((23+wiggle)*i,-10,8,19,0xf8c69b);
        m.oval((24+wiggle)*i,-8,5,14,0xef927e);
        m.oval((25+wiggle)*i,-8,3,9,0xf8ac98);
        eye(m,10*i,-9,shut);
        m.oval(14*i,-2,5,3,0xffb0a8);
        m.disk(i*4,1,5,white);
        m.bar(0,0,2*i,2,0x6b4440);m.bar(2*i,2,4*i,1,0x6b4440);
    }
    m.oval(0,-2,3,2,0xa15f65);m.oval(0,-3,2,1,0xf69591);
    m.fan(-4,4,13,-1,1,24,0xff852d);m.oval(1,11,2,3,0x58af44);
}
static void hamster(const Mark &m,float phase,bool shut){
    m.oval(0,10,22,22,0x81402d);m.oval(0,10,21,20,0xffb35a);
    m.oval(0,15,17,17,cream);
    for(int i=-1;i<=1;i+=2){
        m.disk(i*18,-20,9,0x77362b);m.disk(i*18,-20,8,0xfdb061);
        m.disk(i*18,-20,6,0xf59888);m.oval(i*11,29,7,4,0xe78f71);
    }
    m.oval(0,-6,26,22,0x84452f);m.oval(0,-6,25,21,0xf5aa4f);
    m.oval(0,-11,22,15,0xffc377);
    m.fan(-2,2,-26,-9,9,0,cream);
    m.oval(0,3,23,12,cream);
    for(int i=-1;i<=1;i+=2){
        m.oval(i*14,2,12,10,0xfff2dc);
        eye(m,i*12,-8,shut);
        m.oval(17*i,0,4,2,0xf79b81);
        m.bar(19*i,3,30*i,1,0xa9604c);m.bar(18*i,5,30*i,7,0xa9604c);
        m.bar(0,1,2*i,3,0x783638);
    }
    m.oval(0,0,3,2,0x883d3d);m.oval(0,-1,2,1,0xf39186);
    int rise=ir(1.4f*cosf(phase*4));
    m.oval(0,13+rise,7,10,0x8b4d31);m.oval(0,13+rise,6,9,0xd89642);
    m.bar(1,6+rise,2,18+rise,cream);m.bar(-2,8+rise,-2,19+rise,amber);
    for(int i=-1;i<=1;i+=2)m.oval(i*8,12+rise,4,4,0xf6bc8f);
}
static void parrot(const Mark &m,float phase,bool shut,float fly){
    int tip=ir(3*sinf(phase*2));
    m.fan(-24+tip,-11+tip,-8,-13,4,14,0x164856);
    m.fan(-18,2,9,-31+tip,-27+tip,31,0x2353a0);
    m.fan(-11,4,9,-22+tip,-17+tip,32,0x3bcd9a);
    m.oval(0,5,20,22,0x16464b);
    m.oval(0,5,19,21,0x4cb467);m.oval(5,4,13,19,0xafe23c);
    m.oval(9,5,9,14,0xfce456);
    m.oval(-11,5,13,15,0x16568d);
    m.oval(-10,0,12,13,0x37abab);m.oval(-9,-2,10,9,0x61d885);
    for(int i=0;i<3;i++)m.bar(-18+i*5,3,-20+i*5,11,0x8df6cf);
    m.oval(4,-13,18,16,0x26504a);m.oval(4,-13,17,15,0xffbd32);
    m.oval(2,-16,15,13,0xffe664);
    m.oval(7,-13,9,9,cream);eye(m,8,-14,shut,4);
    m.oval(3,-6,5,3,0xed6934);
    m.fan(17,21,-18,16,29,-10,0xfe763a);
    m.fan(16,28,-9,24,25,-4,0xa54b38);
    m.bar(18,-16,24,-13,cream);
    if(fly>.08f){
        int wing=ir((10+24*sinf(phase*13))*fly);
        for(int j=0;j<4;j++){
            int x=-28-j*2,y=7-wing-j*4;
            m.oval(x+9,y,10,5,0x1f5884);
            m.oval(x+10,y-1,10,4,j>1?0x44d0ad:0x4895c9);
            m.bar(x+4,y,-12,1,0x97efcc);
        }
        return;
    }
    m.oval(3,26,21,3,0x8b4c34);m.bar(-18,24,24,24,0xca9b55);
    for(int i=-1;i<=1;i+=2)for(int j=0;j<3;j++){
        int x=i*7+j*3;m.bar(x,21,x,26,0xff9341);m.pin(x,26,cream);
    }
}
static void snake(const Mark &m,float phase,bool shut){
    int turn=ir(3*sinf(phase*1.3f));
    // 盘绕的躯干轮廓不变，只有颈部随头摆动。
    static constexpr int8_t coil[][2]={{0,25},{4,25},{8,25},{12,24},{15,23},{18,22},{20,21},{22,20},{23,19},{23,18},{22,16},{21,15},{19,14},{17,13},{13,12},{10,12},{6,11},{2,11},{-2,11},{-6,11},{-10,12},{-14,12},{-17,13},{-19,14},{-21,15},{-22,17},{-23,18},{-23,19},{-22,20},{-20,21},{-18,22},{-15,23},{-11,24},{-8,25},{-4,25},{0,25},{4,25},{8,25},{12,24},{15,23}};
    // 每层先围一圈轮廓再铺连续的鳞片，避免蛇身呈一节一节的黑色环纹。
    int8_t neck[16];
    for(int i=0;i<16;++i)neck[i]=ir(12*sinf(1.4f+i*.24f)+turn);
    for(int pass=0;pass<4;++pass){
        for(int k=pass<2?0:40;k<(pass<2?40:56);++k){
            int x=k<40?coil[k][0]:neck[k-40];
            int y=k<40?coil[k][1]:18-(k-40)*2;
            int r=k<12?2+k/3:7;
            if(!(pass&1)){m.disk(x,y,r+1,0x733023);continue;}
            m.disk(x,y,r,0xffb24d);
            m.disk(x-1,y-1,r-1,k%8<4?0xd34522:0xff8532);
            if(k%8==0)m.disk(x-2,y-3,r/3,cream);
        }
    }
    int x=ir(12*sinf(5.0f))+turn+4;
    m.oval(x,-15,15,12,0x733023);m.oval(x,-15,14,11,0xf4782e);
    m.oval(x+2,-10,12,5,0xffdf98);
    m.oval(x-3,-22,6,3,0xcc3f20);
    eye(m,x-6,-15,shut,3);eye(m,x+9,-15,shut,3);
    m.pin(x+2,-11,0x8d3121);m.pin(x+5,-11,0x8d3121);
    int length=ir(3+8*unit(2*sinf(phase*3)));
    m.bar(x+6,-8,x+9+length,-7,rose);
    m.bar(x+9+length,-7,x+12+length,-5,rose);m.bar(x+9+length,-7,x+12+length,-9,rose);
}
#include "petworld.h"
} // namespace worldink
#if !defined(FISH_VIEWER)
static void companion(int k,int x,int y,int w,int h,int style,bool flip,int turn){
    worldink::pet(k,x,y,w,h,style,flip,turn,t());
}
static void worldDraw(float dt){
    const auto &g=view();
    int m=data.mode,op=action[m];
    float now=t(),age=now-effectAt[m];
    switch(m){
        case Pets:worldink::petScene(now,op,age,g.mask,g.bg,g.style,g.extra,aimX[m],aimY[m],focus[m]);break;
        case Grass:worldink::pasture(now,op,age,g.mask,g.style,g.extra,aimX[m],aimY[m]);break;
        case Market:worldink::market(now,op,age,g.mask,g.style,g.extra);break;
        case City:worldink::city(now,op,age,g.mask,g.bg,g.style,g.extra);break;
        case Faith:worldink::faith(now,op,age,g.mask,g.bg,g.style,g.extra,aimX[m],aimY[m]);break;
    }
    (void)dt;
}
#endif

#if !defined(CYBER_PLAY_MODULE)
#include "hearth.h"

// 32–39 是群体点缀。由共同时钟和触摸进度推导每只个体的位置，
// 不占用角色槽、随机数或逐帧状态。实屏、浏览器和试玩共用同一队形。
namespace worldink {
namespace flock {
// 雁的长颈、鸥的黑翼尖、燕的剪尾。翼腕先动，外侧飞羽稍后收拢。
static void flyer(int x,int y,int size,int kind,float phase,int tilt,bool flip){
    const bool goose=kind==0,gull=kind==1;
    const Ink top=goose?0xb59b7b:gull?0xf5ffff:0x304f82;
    const Ink rear=goose?0x533c38:gull?0x93b9d9:0x122248;
    const Ink edge=goose?0xffdda1:gull?white:0x82cedc;
    Mark m(x,y,size,0,flip);m.tilt=tilt;
    const int wrist=ir(4*sinf(phase))-3,tip=ir((gull?4:7)*sinf(phase-.82f))-2;
    for(int s=-1;s<=1;s+=2){
        int j=s*6,end=s*(gull?14:12);
        for(int n=3;n>=0;--n){
            m.bar(0,n-1,j,wrist+n,n==3?rear:top);
            m.bar(j,wrist+n,end-s*n,tip+n*2,n==3?rear:top);
        }
        m.bar(s,-2,j,wrist,edge);m.bar(j,wrist,end,tip,edge);
        if(gull){m.bar(s*11,tip+1,end,tip,coal);m.pin(s*12,tip+2,coal);}
        else if(goose)m.bar(j,wrist+2,s*10,tip+2,0x85634c);
    }
    if(!gull&&!goose){
        m.bar(-1,1,-5,8,rear);m.bar(1,1,5,8,rear);
        m.bar(-1,1,-3,5,top);m.bar(1,1,3,5,top);
    }else m.fan(-1,1,2,-3,3,5,rear);
    m.oval(0,0,2,4,rear);m.oval(0,1,1,2,gull?cream:edge);
    int h=goose?-7:-3;
    if(goose){m.bar(0,-2,1,h,coal);m.bar(-1,-2,0,h,cream);}
    m.disk(1,h,2,gull?white:coal);m.pin(1,h+1,goose?cream:0xff7342);
    m.bar(3,h,4,h-1,amber);m.pin(2,h-1,gull?coal:white);
}
static void birds(int k,int x,int y,float t,float kick){
    int kind=k-32;
    for(int i=kind?4:6;i>=0;--i){
        float a=t*(.76f+kind*.21f)+i*(kind==2?tau/5:1.96f);
        float wave=sinf(a),bank=cosf(a);
        int s=i%2?1:-1,rank=(i+1)/2;
        int u,v,size;
        if(!kind){
            u=s*rank*(14+ir(kick))+ir(2*wave+3*sinf(t*.81f));
            v=-18+rank*12+ir(2*bank+kick*(rank*3-5));
            size=282-rank*29;
        }else if(kind==1){
            // 两层海鸥在同一股上升气流中交错滑翔。
            u=s*rank*18+ir(8*wave);
            v=ir(7*bank)+(i==0?7:i<3?-11:13)+ir((rank-1)*kick*6);
            size=264-rank*38;
        }else{
            // 同一条倾斜的回旋轨道上错开五只燕子，避免掠过时重叠成一团。
            u=ir((34+6*kick)*wave);
            v=ir((19+kick*4)*bank+6*wave);
            size=202+ir(33*bank);
        }
        float beat=t*(kind==0?5.4f:kind==1?3.25f:8.8f)+i*1.42f+kick*2;
        float velocity=kind==0?1.52f*bank+2.43f*cosf(t*.81f):bank;
        flyer(x+u,y+v,size,kind,beat,ir((kind==2?72:32)*bank),ActorPath{float(x+u),velocity}.left());
    }
}
// 前后翅分色。翅膀收起时仍保留触须、眼斑和细长的身体。
static void butterfly(int x,int y,int size,int hue,float phase,int tilt){
    static constexpr Ink shell[]={0xff921c,0x238bff,0xf34d91,0x65daa5,0xb780ff};
    static constexpr Ink glaze[]={0xffdf51,0x62f5ff,0xffb6be,0xe6f98e,0xffc2ef};
    Mark m(x,y,size);
    m.tilt=tilt;
    const int w=ir(3+7*fabsf(sinf(phase)));
    for(int side=-1;side<=1;side+=2){
        int mid=(w+1)/2,px=side*mid;
        m.oval(px,3,mid,4,coal);m.oval(px,3,mid-1,3,shell[hue]);
        m.disk(px,4,1,glaze[hue]);m.pin(px+side,5,white);
        m.oval(px,-4,mid,5,coal);m.oval(px,-4,mid-1,4,shell[hue]);
        m.oval(px,-5,mid/2,2,glaze[hue]);
        m.bar(side,-1,side*(w-2),-6,coal,156);
        m.pin(px+side,-8,white);m.pin(side*(2*mid-1),-4,white);
        m.bar(0,-2,3*side,-6,coal);m.pin(3*side,-6,cream);
    }
    m.oval(0,1,1,5,coal);m.pin(0,-3,cream);
}
static void butterflies(int k,int x,int y,float t,float kick){
    const int count=k==37?7:5;
    // 一只近蝶，余下围绕它逐对舒展。金蝶侧重飘升，蓝蝶侧重盘旋。
    for(int i=count-1;i>=0;--i){
        float phase=t*(.89f+(i%3)*.13f)+i*2.36f;
        float wing=t*(5.8f+i*.42f)+i*1.47f+kick*3;
        float p=sinf(phase),q=cosf(phase);
        int u=ir(8*p),v=ir(6*q-7*kick);
        if(i){
            float arc=t*(k==35?.27f:k==36?-.5f:.41f)+tau*(i-1)/(count-1);
            u=ir(((k==37?38:31)+kick*6)*cosf(arc)+4*p);
            v=ir(((k==37?24:19)+kick*4)*sinf(arc)+5*q);
        }
        int hue=k==37?(i+2)%5:k-35;
        int size=i?168+(i*41)%64:278;
        if(i&&p>.42f)glint(x+u-6,y+v+6,2,cream,ir(224*p));
        butterfly(x+u,y+v,size,hue,wing,ir(58*p));
    }
}
static void blossom(int x,int y,Ink face){
    Mark m(x,y);
    m.disk(0,-3,2,face);m.disk(-3,-1,2,face);m.disk(3,-1,2,face);
    m.disk(-2,2,2,face);m.disk(2,2,2,face);
    m.disk(0,0,2,0xee8126);m.disk(0,-1,1,0xffea6d);m.pin(-1,-2,white);
}
static void bee(int x,int y,int size,float phase,bool flip){
    Mark m(x,y,size,0,flip);
    int f=ir(2+3*fabsf(sinf(phase)));
    m.oval(-4,-f,3,f,0x8ed8fb,166);
    m.oval(0,-f-1,3,f,0xe5fbff,206);m.bar(0,-2,2,-f-2,white);
    m.bar(-8,2,-5,1,coal);m.oval(-1,1,6,4,coal);
    m.oval(-1,1,5,3,0xffbc25);m.bar(-4,-1,-4,3,coal);
    m.box(-1,-2,0,4,coal);m.pin(-3,-1,cream);
    m.disk(4,0,3,coal);m.pin(5,-1,white);m.pin(6,1,rose);
    m.bar(4,-2,6,-5,coal);m.pin(6,-5,amber);m.disk(2,4,1,amber);
}
static void apiary(int k,int x,int y,float t,float kick){
    const bool ring=k==39;
    static constexpr Ink petals[]={0xffadc4,cream,0xc5abff,0xffca62};
    Mark m(x,y);
    if(ring){
        for(int i=0;i<12;i++){
            float a=t*.17f+tau*i/12;
            int u=ir(20*cosf(a)),v=ir(19*sinf(a));
            if(i%2)blossom(x+u,y+v,petals[(i/2)%4]);
            else{m.oval(u,v,5,3,0x358a53);m.oval(u-1,v-1,3,1,0xa7e277);}
        }
        glint(x,y,ir(3+4*kick),0xffed86,ir(160+75*sinf(t*3)));
    }else{
        for(int i=-1;i<=1;i++){
            int u=i*28,v=i?25:16,dx=ir(2*sinf(t*1.6f+i));
            m.bar(u,33,u+dx,v,0x52ad64);m.oval(u-3,30,4,2,0x4c9e62);
            m.oval(u+3,29,3,2,0x9ed863);
            blossom(x+u+dx,y+v,petals[i+1]);
        }
    }
    for(int i=0;i<(ring?6:5);++i){
        float a=t*1.2f+i*2.04f,p=sinf(a),q=cosf(a);
        int u,v;bool flip;
        if(ring){
            float arc=t*.76f+tau*i/6+kick*.48f;
            float cs=cosf(arc),sn=sinf(arc),radius=32+5*kick+2*p;
            u=ir(radius*cs);v=ir((radius-3)*sn);
            flip=ActorPath{float(x+u),2.4f*q*cs-.76f*radius*sn}.left();
        }else{
            u=(i-2)*17+ir((7+kick*3)*p);
            v=(i%2?-17:1)+ir(8*q-kick*5);
            flip=ActorPath{float(x+u),q}.left();
        }
        if(i%2==0)glint(x+u+(flip?8:-8),y+v+1,1,0xffe768,192);
        bee(x+u,y+v,174+13*i,t*15+i*2.7f+kick*5,flip);
    }
}
static void draw(int k,int x,int y,float time,float tap){
    float kick=4*tap*(1-tap);
    if(k<=34)birds(k,x,y,time,kick);
    else if(k<=37)butterflies(k,x,y,time,kick);
    else apiary(k,x,y,time,kick);
}
} // namespace flock
// 大片积云由远、中、近三层错开移动。每朵云在同一行只算一次色阶，
// 亮边向左上收，底部保留半透明的阴影。没有逐帧分配或外部位图。
namespace cloudbank {
struct Palette {Ink light,middle,shadow,edge;};
static Ink gradient(Ink a,Ink b,unsigned f){
    unsigned g=256-f;
    return ((((a&0xff00ff)*g+(b&0xff00ff)*f)>>8)&0xff00ff)|
           ((((a&0xff00)*g+(b&0xff00)*f)>>8)&0xff00);
}
static void billow(int x,int y,int a,int b,const Palette &p,int strength){
    if(x+a<0||x-a>=W||y+b<0||y-b>=H)return;
    const int a2=a*a,b2=b*b;
    for(int d=b,w=0;d>=0;--d){
        while(w<a&&(2*w+1)*(2*w+1)*b2<=4*a2*(b2-d*d))++w;
        unsigned t=unsigned(d*256/b);
        const int l=x-w,r=x+w;
        // 云顶的暖边和透光的下沿在重叠处形成不同深度。
        Ink tint=gradient(p.middle,p.light,t);
        fill(l,r,y-d,color(tint,0),strength);
        if(t>=96&&w>3){
            int rim=1+(t-96)*w/480;
            fill(l,l+rim,y-d,color(p.edge,0),strength*5/8);
        }
        if(d)fill(l,r,y+d,color(gradient(p.middle,p.shadow,t),0),strength-(t*strength>>10));
    }
}
static void draw(int k,int x,int y,float time,float touch){
    static constexpr Palette sky[]={
        {0xf3ffff,0xc3e5f8,0x6a91c1,0xffffff},
        {0xffe794,0xffa17e,0xab618b,0xfff3bc},
        {0xffffff,0xe8f6ff,0x9fb6dc,0xfffdeb},
        {0xf7bdeb,0xb198e7,0x5458ac,0xffdbc5}};
    const int v=k-40;
    const Palette &p=sky[v];
    const float t=time*(.29f+.027f*v)+v*2.3f;
    const int push=ir(4*sinf(t)+3*unit(touch)),bob=ir(2*cosf(t*.85f));
    const int span=v==2?60:v==1?73:84;
    Mark wind(x,y);
    for(int i=0;i<5;i++){
        int sign=i&1?1:-1;
        int u=ir((span-24+i*2)*sinf(t*.64f+i*2.43f));
        wind.oval(u,sign*(14+i*2)+bob,22+(i%3)*4,1+i%2,i==2?p.edge:p.middle,76+i*12);
    }
    struct Puff {int8_t dx,dy,rx,ry;};
    static constexpr Puff forms[4][9]={
        {{-67,-5,27,9},{46,-9,33,12},{-28,-9,26,16},{4,-4,28,17},{-44,4,31,13},{72,3,25,8},{29,5,30,12},{-3,10,39,12},{-70,12,26,6}},
        {{62,-8,22,7},{29,-13,25,12},{-4,-7,25,12},{-61,0,22,7},{-32,2,25,14},{51,0,29,10},{12,4,30,14},{-12,11,33,9},{-58,13,28,6}},
        {{-50,-6,20,12},{43,-10,19,14},{-12,-12,25,22},{15,-3,23,21},{-32,3,21,19},{-56,11,19,10},{47,9,24,15},{0,14,33,16},{-29,19,22,10}},
        {{-68,-11,27,5},{-22,-10,33,9},{27,-5,26,8},{64,-5,31,6},{-53,0,40,9},{-3,4,36,12},{48,6,37,8},{-39,12,34,7},{67,14,29,4}}};
    for(int i=0;i<9;i++){
        auto a=forms[v][i];
        int sx=x+a.dx+(i<3?-push:push)+ir(2*sinf(t+i*1.7f));
        int sy=y+a.dy+ir(1.4f*cosf(t*1.35f+i*.6f));
        billow(sx,sy,a.rx,a.ry,p,i<3?158:i<7?232:207);
    }
    wind.oval(-span/2+push,17+bob,span/2,2,p.light,123);
    wind.oval(span/2-push,12-bob,span/2-7,1,p.edge,164);
    wind.oval(span/3+push,21+bob,span/3,1,p.middle,112);
}
}
} // namespace worldink

// 9–29 及 32–43 为动态点缀。30、31 是自定义位图槽，不能当作火焰。
static void livingProp(int k,int x,int y,float time,float tap){
    using namespace worldink;
    if(k>=40&&k<44){cloudbank::draw(k,x,y,time,tap);return;}
    if(k>=32&&k<40){flock::draw(k,x,y,time,tap);return;}
    if(k<9||k>=30)return;
    int kind=(k-9)/3,v=(k-9)%3;
    const float p=time*(1.45f+v*.25f)+k*.83f+tap*3;
    if(kind==0){
        Mark m(x,y,256);
        if(v==0){
            m.glow(0,0,26,amber,215);
            for(int i=0;i<10;i++){
                float a=p*.19f+tau*i*.1f;
                float c=cosf(a),s=sinf(a);
                int r=ir(22+2*sinf(p+i));
                m.bar(ir(17*c),ir(17*s),ir(r*c),ir(r*s),0xffcf5f);m.disk(ir(r*c),ir(r*s),1,cream);
            }
            m.disk(0,0,14,0xff9b31);m.disk(0,-1,13,0xffd844);m.disk(-3,-4,8,0xffee7e);
        }else{
            bool snow=v==2;
            m.oval(0,-9,26,9,0x557eaa);
            m.disk(-13,-12,10,0x9bb7d5);m.disk(1,-16,14,snow?0xebeaff:0x9cc4e8);
            m.disk(15,-10,10,snow?cream:0x70a1cb);
            m.oval(0,-6,21,6,snow?0xccd6ec:0x5f81b1);
            for(int j=0;j<14;j++){
                float progress=cycle(time*(snow?.63f:1.37f)+j*.46f);
                int xx=-24+j*19%51,yy=2+ir(progress*24);
                if(snow)glint(x+xx+ir(2*sinf(p+j)),y+yy,2+(j%3==0),0xddf8ff,227);
                else m.bar(xx,yy,xx-2,yy+6,sky,234);
            }
            if(!snow&&cycle(time*.48f)<.33f){
                m.fan(-2,4,-8,-6,0,7,amber);m.fan(-6,5,6,-5,-4,19,cream);
            }
        }
    }else if(kind==1){
        Mark m(x,y,146+v*47);
        Ink body[]={0xf8a935,0x51cde9,0xe574db},tip[]={0xffea89,0xb1fffe,0xffbbdf};
        int spread=ir(14+10*fabsf(sinf(4*p))),a=ir(2*sinf(p));
        m.tilt=ir(47*sinf(1.9f*p));
        for(int s=-1;s<=1;s+=2){
            int px=s*spread/2;
            m.oval(px,-8+a,spread/2,13,0x202042);
            m.oval(px,-7+a,spread/2-1,10,body[v]);
            m.oval(px,9,spread*2/5,9,0x202042);
            m.oval(px,9,spread/3,7,body[v]);
            m.oval(px+s*2,-11+a,spread/5,6,tip[v]);
            m.bar(0,-4,s*spread,-12,0x1a2745,139);
            m.disk(px+s*4,9,3,0x191937);m.disk(px+s*4,9,1,cream);
            m.bar(0,-7,6*s,-17,coal);m.disk(6*s,-17,1,cream);
        }
        m.oval(0,2,2,12,coal);m.disk(0,-7,3,coal);m.pin(0,-8,cream);
    }else if(kind==2){
        Mark m(x,y+ir(1.8f*sinf(p)),180+v*54);
        Ink shadow[]={0xa7cde6,0xf4b990,0x9f9bd6},face[]={0xf7ffff,0xffebbd,0xf6d6ff};
        m.oval(0,4,33,8,shadow[v],204);
        m.disk(-16,1,9,face[v],238);m.disk(0,-3,14,face[v],238);m.disk(13,1,10,face[v],238);
        m.oval(2,6,24,6,shadow[v],181);
        m.oval(-3,-11,8,3,white,160);m.bar(-23,13,12,13,face[v],150);
        if(v==1||v==2)m.bar(2,15,27,15,face[v],126);
    }else if(kind==3){
        if(v<2)flight(x,y,151+v*62,3*p,v==1,0,false,v?white:0);
        else for(int j=0;j<3;j++)flight(x+22*(j-1),y+(j==1?-9:8),137,3*p-j*.9f,false,0,false,white);
    }else{
        hearth::fire(x,y,v,time,tap,kind-4);
    }
}
#endif // !CYBER_PLAY_MODULE
