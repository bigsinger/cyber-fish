#pragma once
// 由 boxdraw.h 在 boxgame 命名空间内引用。用星表坐标实时描线，
// 所有图共用一组光晕，不再把星图缩成固定高度后放大。
namespace nightsky {
struct Ink {uint16_t thread,rim,halo,core,pen;};
constexpr Ink inks[]={
    {rgb(127,209,255),rgb(71,124,255),rgb(59,121,255),rgb(169,235,255),rgb(255,198,88)},
    {rgb(255,200,98),rgb(243,120,51),rgb(247,91,31),rgb(255,230,144),rgb(151,236,255)},
    {rgb(95,247,209),rgb(25,167,205),rgb(25,166,177),rgb(158,255,230),rgb(255,168,197)}
};
struct Window { int top,bottom,caption;bool info; };
static Window layout(){
    bool low=false,high=false;
    for(int k=0;k<3;k++)if(widgets::on(k)){
        if(widgets::config.pos[k]>=3)low=true;else high=true;
    }
    bool info=quiz||view().extra||t()<glowUntil;
    int y=low?180:194;
    return {high?39:16,info?y-39:low?201:223,y,info};
}
struct Node {int x,y,level;};
struct Chart {
    Node nodes[26];
    int halfW,halfH;
    Chart(const SkyFigure &f,Window w){
        int xmax=1,ymax=1,xmin=254,ymin=254;
        for(int i=0;i<f.count;i++){
            const auto *p=f.dots+3*i;
            xmin=min(xmin,int(p[0]));xmax=max(xmax,int(p[0]));
            ymin=min(ymin,int(p[1]));ymax=max(ymax,int(p[1]));
        }
        int dx=max(1,xmax-xmin),dy=max(1,ymax-ymin);
        int scale=min((w.info?194:209)*256/dx,(w.bottom-w.top)*256/dy);
        halfW=(dx*scale+256)>>9;halfH=(dy*scale+256)>>9;
        for(int i=0;i<f.count;i++){
            const auto *p=f.dots+3*i;
            nodes[i]={120-halfW+(((p[0]-xmin)*scale+128)>>8),
                      (w.top+w.bottom)/2-halfH+(((p[1]-ymin)*scale+128)>>8),p[2]};
        }
    }
};
// 强度曲线按距离平方索引。所有星共用 1.5 KiB 表，PSRAM 紧张时直接算同一曲线。
static int glow(int tier,int d2){
    const int a=3+tier*tier;
    return bounded((266*a)/(a+d2)-24,0,255);
}
using Profile=uint8_t[256];
static const Profile *aura(){
#if defined(WORLDLIVE)
    static Profile storage[6];
    Profile *lut=storage;
#else
    static auto *lut=(Profile*)ps_malloc(6*sizeof(Profile));
#endif
    static bool ready;
    if(lut&&!ready){
        for(int s=0;s<=5;s++)for(int r=0;r<256;r++)lut[s][r]=glow(s,r);
        ready=true;
    }
    return lut;
}
static void lamp(int x,int y,int level,int spike,const Ink &ink,int alpha){
    if(alpha<=0)return;
    const int radius=5+level*2,core=5+level*3;
#if defined(CYBERBOX_S3) && !defined(WORLDLIVE)
    // 合成光晕、星核和白芯时保留每次 RGB565 舍入，只在最后写回外部帧。
    const int extent=max(radius,spike);
    if(x+extent<0||x-extent>=W||y+extent<0||y-extent>=H)return;
    const auto *lut=aura();
    const uint8_t *curve=lut?lut[level]:nullptr;
    for(int j=max(-radius,-y);j<=min(radius,H-1-y);++j){
        int rr=radius*radius-j*j,half=radius;
        while(half*half>rr)--half;
        const int left=max(-half,-x),right=min(half,W-1-x);
        auto *row=canvas+(y+j)*W;
        for(int i=left;i<=right;++i){
            const int d2=i*i+j*j;
            const int a=curve?curve[d2]:glow(level,d2);
            if(a<=4&&d2>20)continue;
            uint16_t c=row[x+i];
            if(a>4)c=mix565(c,ink.halo,(a*alpha)>>8);
            if(d2<=20){
                const int tint=bounded(255+core*23-d2*48,0,255);
                const int white=bounded((core*core+84-d2*64)*2,0,255);
                if(tint)c=mix565(c,ink.core,(tint*alpha)>>8);
                if(white)c=mix565(c,65535,(white*alpha)>>8);
            }
            row[x+i]=c;
        }
    }
#else
    const auto *lut=aura();
    for(int j=-radius;j<=radius;j++)for(int i=-radius;i<=radius;i++){
        int d2=i*i+j*j;
        if(d2>radius*radius)continue;
        int a=lut?lut[level][d2]:glow(level,d2);
        if(a>4)blend(x+i,y+j,ink.halo,(a*alpha)>>8);
        if(d2>20)continue;
        int c=bounded(255+core*23-d2*48,0,255);
        if(c>0)blend(x+i,y+j,ink.core,(c*alpha)>>8);
        int b=bounded((core*core+84-d2*64)*2,0,255);
        if(b>0)blend(x+i,y+j,65535,(b*alpha)>>8);
    }
#endif
    // 衍射芒以两根长短不同的轴突出最亮的几颗星。
    if(spike>0)for(int j=2;j<spike;j++){
        int v=alpha*(spike-j)/spike,h=max(0,v*5/4-alpha/4);
        blend(x,y-j,65535,v);blend(x,y+j,65535,v);
        blend(x-j,y,ink.core,h);blend(x+j,y,ink.core,h);
        if(j*2<spike){
            int d=(spike-2*j)*alpha/spike;
            blend(x-j,y-j,ink.core,d);blend(x+j,y-j,ink.core,d);
            blend(x-j,y+j,ink.core,d);blend(x+j,y+j,ink.core,d);
        }
    }
}
#if defined(CYBERBOX_S3) && !defined(WORLDLIVE)
// 前 42 颗会闪烁，后 798 颗只随字幕位置改变亮度。稳定地按行分桶，
// 既保留同像素的叠画顺序，又避免每帧随机读写跨越整幅画面的 PSRAM。
struct Dust {uint8_t x,y,shade,alpha;};
static Dust dustPoint(unsigned i){
    uint32_t s=i*2654435769U;s^=s>>12;s*=16777619;
    int x=s%240,y=(s>>16)%240,a=33+((s>>13)&127);
    if(i>460){
        y=166-x/2+((int(s>>9)&63)+(int(s>>17)&63)+(int(s>>25)&63)-94)/2;
        a=24+((s>>6)&63);
    }
    return {uint8_t(x),uint8_t(y),uint8_t((s>>9)&3),uint8_t(a)};
}
static Dust *orderedDust(){
    auto *points=(Dust*)ps_malloc((840-42)*sizeof(Dust));
    if(!points)return nullptr;
    uint16_t next[H+1]={};
    for(unsigned i=43;i<=840;++i)++next[dustPoint(i).y+1];
    for(unsigned y=1;y<H;++y)next[y]+=next[y-1];
    for(unsigned i=43;i<=840;++i){
        const Dust p=dustPoint(i);
        points[next[p.y]++]=p;
    }
    return points;
}
#endif
static void field(float now,Window w){
    // 稀疏冷暖星点与一带更暗的尘星。仅少数近星闪烁，静止星不产生预览差分。
    static constexpr uint16_t shades[]={rgb(160,191,255),rgb(186,230,255),rgb(246,208,169),rgb(205,191,255)};
#if defined(CYBERBOX_S3) && !defined(WORLDLIVE)
    static const Dust *points=orderedDust();
    for(unsigned i=1;i<=42;++i){
        const Dust p=dustPoint(i);
        int x=p.x,y=p.y;
        int a=bounded(p.alpha+int(79*sinf(i+now*(.88f+(i%7)*.22f))),18,222);
        if(w.info&&abs(y-w.caption)<26)a/=4;
        uint16_t color=shades[p.shade];
#else
    for(unsigned i=1;i<=840;i++){
        uint32_t s=i*2654435769U;s^=s>>12;s*=16777619;
        int x=s%240,y=(s>>16)%240;
        int a=33+((s>>13)&127);
        if(i>460){
            y=166-x/2+((int(s>>9)&63)+(int(s>>17)&63)+(int(s>>25)&63)-94)/2;
            a=24+((s>>6)&63);
        }
        if(i<43)a=bounded(a+int(79*sinf(i+now*(.88f+(i%7)*.22f))),18,222);
        if(w.info&&abs(y-w.caption)<26)a/=4;
        uint16_t color=shades[(s>>9)&3];
#endif
        blend(x,y,color,a);
        if(i<19&&a>90){
            blend(x-1,y,color,(a-90)/2);blend(x+1,y,color,(a-90)/2);
            blend(x,y-1,color,(a-90)/2);blend(x,y+1,color,(a-90)/2);
        }
    }
#if defined(CYBERBOX_S3) && !defined(WORLDLIVE)
    for(unsigned i=0;i<840-42;++i){
        const Dust p=points?points[i]:dustPoint(i+43);
        const int a=w.info&&abs(p.y-w.caption)<26?p.alpha/4:p.alpha;
        auto &pixel=canvas[p.y*W+p.x];
        pixel=mix565(pixel,shades[p.shade],a);
    }
#endif
}
static void meteors(float now,const Ink &ink){
    for(const auto &b:trails){
        float u=now-b.born;
        if(!b.dir||u<0||u>1.4f)continue;
        const int dy=130+b.x%93;
        int x=b.x+b.dir*int((u-.61f)*254),y=b.y+int((u-.61f)*dy);
        int a=int(255*unit(u*5)*unit((1.4f-u)*3));
        const auto &c=b.huge?inks[1]:ink;
        int len=b.huge?98:54+b.x%29;
        for(int j=1;j<len;j++){
            int xx=x-j*b.dir,yy=(y+128)*256-j*dy;
            int k=(yy>>8)-128,f=yy&255,v=a*(len-j)/len;
            blend(xx,k,c.core,v*(256-f)>>8);blend(xx,k+1,c.core,v*f>>8);
            if(b.huge){
                blend(xx,k-1,c.rim,v*2/3);blend(xx,k+1,c.rim,v/2);
                if(j%4==0)blend(xx,k+int(sinf(j*7+now*13)*(j*.09f)),65535,v);
            }
        }
        lamp(x,y,b.huge?3:0,b.huge?10:4,c,a);
    }
}
// 沿主轴每走一个像素，用 16.16 定点坐标在副轴的两侧分配线芯和光晕。
// 斜线按斜率补宽，避免越接近 45 度越细。
static int span(const Node &a,const Node &b){
    return max(abs(b.x-a.x),abs(b.y-a.y));
}
static void edge(const Node &a,const Node &b,const Ink &ink,int alpha,int head,bool trace){
    int dx=b.x-a.x,dy=b.y-a.y,n=span(a,b);
    if(!n)return;
    bool steep=abs(dy)>abs(dx);
    int major=steep?a.y:a.x,minor=(steep?a.x:a.y)*65536;
    int step=(steep?dy:dx)>0?1:-1,advance=(steep?dx:dy)*65536/n;
    int slope=abs(advance)>>8,wide=(slope*slope*3)>>11;
    int count=trace?min(n,head):n;
    for(int j=0;j<=count;j++,major+=step,minor+=advance){
        int i=minor>>16,frac=(minor>>8)&255;
        int p=abs(head-j),light=max(0,24-p);
        uint16_t c=light?mix565(ink.thread,trace?ink.pen:65535,light*(trace?10:6)):ink.thread;
        int strength=min(255,alpha+alpha*light/100);
#if defined(CYBERBOX_S3) && !defined(WORLDLIVE)
        // 线芯最远 407/256 像素，外晕最远 455/256 像素。
        for(int off=frac<200?-1:0;off<=(frac>56?2:1);++off){
#else
        for(int off=-2;off<=3;off++){
#endif
            int d=abs(off*256-frac);
            int coverage=bounded(311+wide-d,0,213)+max(0,57-(d>>3));
            if(!coverage)continue;
            blend(steep?i+off:major,steep?major:i+off,d<318?c:ink.rim,(min(255,coverage)*strength)>>8);
        }
    }
}
static float entered;
static void chart(float now,Window w,const Ink &ink){
    const auto &fig=skyFigures[data.star];
    Chart map(fig,w);
#ifndef WORLDLIVE
    static int last=-1;
    if(last!=data.star){last=data.star;entered=now;}
#endif
    float age=now-entered,dt=now-effectAt[Space];
    bool trace=action[Space]==6&&dt>=0&&dt<2.75f&&effectAt[Space]>=entered-.17f;
    float fade=unit(.30f+age*2.7f);
    if(pond::autoPlay&&!quiz&&skyMultiple())fade*=unit((starAt-now)*2.7f);
    int alpha=int(fade*255);
    auto at=[&](char letter)->Node {return map.nodes[letter-'a'];};
    int total=0;
    for(const char *p=fig.paths;*p;p++)if(*p!=' '&&p[1]&&p[1]!=' ')total+=span(at(*p),at(p[1]));
    // 自动时有一束微光沿星线流动。手动描星将笔尖与已走过的线分开。
    int head=trace?int(total*(dt/2.75f)):int((total+48)*fmodf(age,6.f)/6.f)-24;
    int tipX=-1,tipY=0;
    for(const char *p=fig.paths;*p;p++){
        if(*p==' '||!p[1]||p[1]==' ')continue;
        auto a=at(*p),b=at(p[1]);int n=span(a,b);
        edge(a,b,ink,alpha*7/8,head,trace);
        if(n&&head>=0&&head<n){
            tipX=a.x+(b.x-a.x)*head/n;tipY=a.y+(b.y-a.y)*head/n;
        }
        head-=n;
    }
    // 先暗后亮，密集星群里保留最亮的核心。最多三颗带长星芒。
    int leaders=min(3,1+fig.count/3),ranked=0;
    for(int level=1;level<=5;level++)for(int i=0;i<fig.count;i++){
        auto &p=map.nodes[i];
        if(p.level!=level)continue;
        float pulse=sinf(now*(1.7f+i%3*.4f)+i*4.6f);
        int rank=fig.count-(++ranked);
        int spike=rank<leaders?int(7+level+3*pulse+(rank==0?4:0)):0;
        if(tipX>=0&&trace){
            int dist=abs(tipX-p.x)+abs(tipY-p.y);
            spike=max(spike,18-dist);
        }
        lamp(p.x,p.y,level,spike,ink,alpha*(234+int(21*pulse))>>8);
    }
    if(tipX>=0&&trace){
        Ink pen={ink.pen,ink.pen,ink.pen,ink.pen,ink.pen};
        lamp(tipX,tipY,3,11,pen,255);
    }
}
} // namespace nightsky
#ifndef WORLDLIVE
static bool skyHit(int x,int y){
    if(!skySet(current).count())return false;
    auto w=nightsky::layout();
    nightsky::Chart map(skyFigures[data.star],w);
    // 控制台已将触点转换成未镜像的场景坐标。
    return abs(x-120)<=map.halfW+12&&abs(y-(w.top+w.bottom)/2)<=map.halfH+12;
}
#endif
static void stars(){
    const float now=t();
    const bool visible=skySet(current).count()!=0;
#ifndef WORLDLIVE
    if(pond::autoPlay){
        if(visible&&!quiz&&now>=starAt){
            skyNext();
#ifdef CYBER_NATIVE_PACKS
            packages::trigger(2);
#endif
        }
        if(now>=meteorAt){
            unsigned r=rnd(12);
            if(!r)shoot(125,64,-1,0,true);
            else meteorRain(r<3?6:r<6?2:1);
#ifdef CYBER_NATIVE_PACKS
            if(!packages::remaining(millis()))packages::trigger(!r?4:r<3?3:5,1700);
#endif
            meteorAt=now+1.15f+rnd(170)*.01f;
        }
    }else {starAt=now+12;meteorAt=now+1;}
#endif
    auto w=nightsky::layout();
    const auto &ink=nightsky::inks[view().style];
    nightsky::field(now,w);
    nightsky::meteors(now,ink);
    if(visible){
        const auto variant=elementink::get(data.star);
        auto color=[variant](uint16_t c){return elementink::tint(c,variant);};
        nightsky::chart(now,w,{color(ink.thread),color(ink.rim),color(ink.halo),color(ink.core),color(ink.pen)});
    }
}
static void starText(){
    if(!skySet(current).count())return;
    auto w=nightsky::layout();
    if(!w.info)return;
    if(hasDecor()||burstActive){
#if defined(CYBERBOX_S3) && !defined(WORLDLIVE)
        // 每次压暗两个像素。掩码清除每个分量的最低位，右移不会串色。
        for(int i=(w.caption-23)*W;i<(w.caption+23)*W;i+=2){
            uint32_t pair;
            memcpy(&pair,canvas+i,sizeof(pair));
            pair=(pair&0xf7def7deu)>>1;
            memcpy(canvas+i,&pair,sizeof(pair));
        }
#else
        for(int i=(w.caption-23)*W;i<(w.caption+23)*W;i++)canvas[i]=(canvas[i]&0xf7de)>>1;
#endif
    }
    drawSkyCaption(quiz?88:data.star,w.caption,view().style);
}
