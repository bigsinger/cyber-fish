#pragma once
// 壁炉火。所有坐标以 96 × 80 的小号火为基准，温度沿高度向上输送。
// 每次只保留相邻两排热度，实屏、高清鱼缸、联机前景和离线试玩共用。
namespace hearth {
using namespace worldink;
#if defined(CYBERBOX_S3) && !defined(WORLDVIEW) && !defined(__wasm__)
#define HEARTH_PANEL
#endif
inline int curve(int phase){
    // 低成本正弦近似，幅度 64。对负相位取相同的循环余数。
    int n=phase&127,v=(n*(128-n)+32)>>6;
    return (phase&128)?-v:v;
}
#ifdef HEARTH_PANEL
// 由显示任务首次使用时填表，避免逐像素重复算抛物线。
static int8_t waves[256];
static inline __attribute__((always_inline)) int wave(int phase){return waves[phase&255];}
#else
inline int wave(int phase){return curve(phase);}
#endif
struct Shade {uint16_t c;uint8_t a;};
static void palette(Shade *ramp){
    static constexpr int stops[][5]={
        {0,230,54,6,0},{27,255,76,7,43},{57,255,56,5,88},
        {78,255,64,0,167},{104,255,106,3,232},{146,255,155,10,250},
        {188,255,202,36,255},{223,255,228,98,255},{255,255,247,174,255}
    };
    for(int k=0;k<8;k++){
        const int *a=stops[k],*b=stops[k+1];
        const int step=65536/(b[0]-a[0]);
        for(int i=a[0],u=0;i<=b[0];i++,u+=step){
            auto channel=[&](int j){return a[j]+(((b[j]-a[j])*u+32768)>>16);};
            ramp[i]={rgb(channel(1),channel(2),channel(3)),uint8_t(channel(4))};
        }
    }
}
// 先叠加多束不同相位的热羽流，再做逆向采样，焰尖随上升的涡流分叉。
static void heat(uint8_t *dst,int j,int t,int gust){
    const int rise=67-j;
    if(j<=0||j>=75){memset(dst,0,97);return;}
    int profile[97]={};
    static constexpr int height[]={31,42,32,56,43,61,38,50,34,26,30};
    for(int n=0;n<11;n++){
        int f=t-rise*3+109*n;
        int h=height[n]+((wave(f*2)+wave(f+77*n))>>4)+gust;
        int top=282-rise*222/h;
        if(top<=0)continue;
        int cx=12+n*7+((rise*(wave(f)+wave(3*f+123)/2))>>10);
        int fall=14+(n*7%9);
        for(int i=bounded(cx-top/fall,0,96);i<=cx+top/fall&&i<=96;i++){
            int value=top-abs(i-cx)*fall;
            if(value>profile[i])profile[i]=value;
        }
    }
    int drift=wave(t-3*rise)+wave(2*t-4*rise+15)/2;
    int fade=bounded((67-rise)*28,0,bounded((75-j)*34,0,256));
    for(int i=0;i<=96;i++){
        int d=i-48,u=t-rise*4;
        const int curl=wave(i*8+u)+wave(i*13-u*2+rise);
        int warp=(drift*(rise+5)+curl*26+wave(i*23+3*u)*14);
        int xf=bounded(i*1024+warp,0,95*1024+1023),k=xf>>10;
        int hot=profile[k]+(((profile[k+1]-profile[k])*(xf&1023))>>10);
        int fold=wave(16*i+u*2+curl/2)+wave(28*i-3*u+drift)/2+wave(43*i+u*4)/3;
        int flame=hot+((fold*bounded(hot,0,65))>>6);
        int halo=44-((d*d*3+(rise-15)*(rise-15)*2)>>7)+wave(t*2)/20;
        if(flame<halo)flame=halo;
        int a=bounded((46-abs(d))*42+((fold-14)>>1),0,fade);
        dst[i]=uint8_t(bounded(flame*a>>8,0,255));
    }
}
static unsigned grain(unsigned h){
    h=(h^(h>>16))*0x7feb352du;h=(h^(h>>15))*0x846ca68bu;
    return h^(h>>16);
}
// 炭化表皮沿木纹开裂，裂缝里透出亮红余烬。木柴留在原处，只有火光在变。
static void log(int x,int y,int length,int r,int slope,int t,int seed){
    for(int i=-length;i<=length;i++){
        int p=i+length,c=y+((slope*i)>>8),end=length-abs(i);
        int d=r-(end<3?3-end:0)-(int(grain(p/4+seed)&7)==1);
        int glow=wave(t*2+i*3+seed)/4;
        for(int j=-d;j<=d;j++){
            unsigned h=grain((j+24)*193u+seed+p/6);
            int rough=(h&31)+int(grain(p+j*731u)&15);
            int edge=d+j;
            int light=bounded(102-edge*16+glow,0,135);
            int red=17+rough+light,green=5+rough/3+light/4,blue=5+rough/6;
            int crack=(p+wave(j*6+seed+p/8)/9+seed+int(h&1))%23;
            if(((h>>7)&15)==1||crack==0||(edge==0&&rough>12)){
                red=bounded(163+rough*2+glow,0,255);
                green=bounded(16+rough*2+glow,0,154);blue=4;
            }
#ifdef HEARTH_PANEL
            canvas[(c+j)*W+x+i]=rgb(red,green,blue);
#else
            blend(x+i,c+j,rgb(red,green,blue),255);
#endif
        }
    }
}
#ifdef HEARTH_PANEL
// 只在固件的 240×240 原色帧缓冲启用。各档宽度均为边界表中的实际宽度。
// 把目标像素乘以源透明度的补值，保留 mix565 原有的逐通道舍入规则。
struct Prepared {
    uint32_t rb,g,inv;
    inline __attribute__((always_inline)) void over(uint16_t &dst)const{
        uint32_t q=dst;
        uint32_t a=rb+((q&31u)|((q&0xf800u)<<3))*inv;
        uint32_t b=g+(q&0x7e0u)*inv;
        dst=uint16_t(((a>>11)&0xf800u)|((b>>8)&0x7e0u)|((a>>8)&31u));
    }
};
static void compose(uint16_t *dst,const Prepared *ramp,int scale,int f,const uint8_t *a,const uint8_t *b){
    unsigned prev=0;
    int pos=0;
    for(int i=1;i<=96;++i){
        unsigned temp=a[i]+(((b[i]-a[i])*f)>>8);
        const int last=i*scale/2;
        if(prev+temp>5){
            if(last-pos>1)ramp[(prev+temp)>>1].over(dst[pos]);
            ramp[temp].over(dst[last-1]);
        }
        prev=temp;pos=last;
    }
}
#endif
static void fire(int x,int y,int v,float time,float tap){
    const int scale=2+v,t=ir(time*101.f)+v*377;
    const int w=48*scale,h=40*scale;
    const int left=x-w/2,top=y-h/2;
    const int gust=ir(tap*11.f);
#ifdef HEARTH_PANEL
    static Prepared ramp[256];
    static bool ready=false;
    if(!ready){
        for(int i=0;i<256;i++)waves[i]=curve(i);
        Shade shades[256];palette(shades);
        for(int i=0;i<256;i++){
            unsigned s=shades[i].c,a=shades[i].a;
            if(a==255)a=256;
            ramp[i]={((s&31u)|((s&0xf800u)<<3))*a+0x200080u,(s&0x7e0u)*a+0x1000u,256u-a};
        }
        ready=true;
    }
    if(left<0||top<0||left+w>W||top+h>H)return;
#else
    Shade ramp[256];palette(ramp);
#endif
    uint8_t rows[2][97];
    heat(rows[0],0,t,gust);
    int j=0;
    for(int py=0;py<38*scale;py++){
        const int q=py*512/scale,row=q>>8,f=q&255;
        while(j<=row){++j;heat(rows[j&1],j,t,gust);}
        const uint8_t *a=rows[row&1],*b=rows[(row+1)&1];
#ifdef HEARTH_PANEL
        compose(canvas+(top+py)*W+left,ramp,scale,f,a,b);
#else
        int prev=0,pos=0;
        for(int i=1;i<=96;i++){
            const int temp=a[i]+(((b[i]-a[i])*f)>>8);
            const int last=i*scale/2;
            if(prev+temp>5){
                if(last-pos>1){
                    auto cell=ramp[(prev+temp)>>1];
                    blend(left+pos,top+py,cell.c,cell.a);
                }
                auto cell=ramp[temp];
                blend(left+last-1,top+py,cell.c,cell.a);
            }
            prev=temp;pos=last;
        }
#endif
    }
    Mark m(x,y,128*scale);
    m.oval(0,33,44,6,0x591704,197);
    for(int n=0;n<84;n++){
        int dx=n*29%83-41,dy=30+(n*31%7);
        int c=wave(n*151+t*2)+64;
        m.oval(dx,dy,1+n%3,1,((108+c)<<16)|((17+c/3)<<8)|5,234);
    }
    log(x+scale*6,y+scale*13,14*scale,2*scale,-66,t,63);
    log(x-scale*7,y+scale*14,13*scale,2*scale,48,t,411);
    log(x+scale,y+scale*16,17*scale,scale*2,13,t,272);
    for(int n=0;n<29;n++){
        float a=cycle(time*(.31f+.053f*(n%8))+n*.618f);
        int dx=ir((n*71%60-30)+a*9*sinf(time*2.3f+n));
        int dy=ir(27-a*(48+n%18));
        int strength=ir(240.f*unit(5.f*a)*unit((1.f-a)*3.f));
        if(n>15)strength=ir(strength*tap);
        if(strength>8){
            m.disk(dx,dy,1,0xff6210,strength/2);
            m.bar(dx,dy,dx,dy+(n%3==0?2:1),0xffda71,strength);
        }
    }
}
#undef HEARTH_PANEL
} // namespace hearth
