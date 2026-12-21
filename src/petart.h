#pragma once
#include <math.h>
#if defined(CONFIG_IDF_TARGET_ESP32S3)
#include "packedart.h"
#else
#include "petdata.h"
#endif

// Order matches fish-ui-32 in the supplied aquarium data. The web atlas and
// the new renderer both use three poses per cel group, with extra groups for
// paddling and for feeding. The high-resolution atlas has a separate index.
namespace petatlas {
struct Pose {
    int pixel, hd, next, fraction;
    float pulse;
};
inline float unit(float n){return n-floorf(n);}
inline Pose selectPose(int k,float phase,float meal){
    static constexpr uint8_t hdFirst[]={0,8,16,24,32,40,58,61,79,82,88,94,100,118};
    static constexpr uint8_t stroke[]={0,0,0,0,0,14,0,22,0,0,0,0,18,0};
    static constexpr uint8_t feeding[]={0,0,0,0,0,26,0,27,0,28,29,30,31,32};
    static constexpr float rate[]={1.52f,1.52f,1.4f,1.12f,1.12f,.76f,1.48f,.72f,.84f,.36f,.52f,.88f,.88f,.64f};
    const float beat=unit(phase*(rate[k]*.159154943f));
    const float wave=beat<.5f ? 4*beat : 4-4*beat;
    int root=k*3;
    float frame=wave,pulse=0;
    int hd=hdFirst[k], count=3;
    bool eating=meal>=0 && meal<1;
    if(eating && feeding[k]){
        root=3*feeding[k];hd+=stroke[k]?15:3;
        frame=meal*2;
    }else if(k<5){
        root+=int(wave+.5f);
        count=8;frame=beat*8;
    }else if(stroke[k]){
        const float rest=k==5?.53f:.16f;
        if(beat>=rest){
            root=3*stroke[k];hd+=3;count=12;
            frame=11.f*(beat-rest)/(1.f-rest);
        }else frame=wave;
    }else if(k==9 && !eating){
        frame=beat<.65f?0:(beat<.825f?beat-.65f:1-beat)*11.42857f;
    }else if(k==6 && eating)frame=meal>.15f && meal<.8f?2.f:0.f;
    else if(k==8 || k==11){
        const float t=eating?meal:beat;
        float u=t<.28f?t/.28f:(1.f-t)/.72f;
        pulse=u*u*(3.f-2.f*u);
        frame=2*pulse;
    }
    int n=int(frame),next=(n+1)%count;
    if(n>=count)n=0;
    int f=int(frame+.5f);
    if(f>=count)f=0;
    if(k>=5)root+=f;
    return {root,hd+n,hd+next,int((frame-floorf(frame))*256),pulse};
}

// Each photo pose has 45 UV offsets, measured in eighths of a texel. Blend
// between two poses once per pet. The inner loop uses fixed-point bilinear
// interpolation for the displacement field, including during a turn.
struct Surface {
    int16_t grid[90];
    void pose(const Pose &p){
        const int8_t *a=motion+90*p.hd,*b=motion+90*p.next;
        for(int i=0;i<90;++i)
            grid[i]=int16_t((a[i]*(256-p.fraction)+b[i]*p.fraction)/8);
    }
    static inline int offset(const int16_t *nodes,int x,int y){
        int a=nodes[0]*256+x*(nodes[2]-nodes[0]);
        int b=nodes[18]*256+x*(nodes[20]-nodes[18]);
        return (a*256+(b-a)*y)>>16;
    }
    inline int texel(const Span *row,int u,int v)const{
        const int16_t *p=grid+(v>>12)*18+(u>>12)*2;
        const int x=(u>>4)&255,y=(v>>4)&255;
        int ix=(u+offset(p,x,y))>>8, iy=(v+offset(p+1,x,y))>>8;
        if((unsigned)iy>=64u)return 0;
        const Span &s=row[iy];
        ix-=s.left;
        return (unsigned)ix<s.count ? photoCells[s.start+ix] : 0;
    }
};

// Keep the mouth of each swimming fish near x + .4 * length. Some HD pets
// have a much taller profile than the others, with wide transparent margins.
struct Scale { uint8_t cx,cy,span; };
static constexpr Scale hdMetrics[]={
    {76,32,124},{76,32,124},{76,32,124},{72,32,78},{68,30,52},
    {55,36,100},{64,35,115},{64,32,124},{64,32,83},{64,33,117},
    {64,32,63},{64,32,105},{64,32,120},{64,32,106}
};
static constexpr Scale pixelMetrics[]={
    {19,9,30},{19,9,30},{19,9,30},{19,9,30},{20,10,27},
    {17,10,30},{16,10,31},{16,11,29},{16,10,27},{16,12,27},
    {16,10,27},{16,10,31},{16,10,30},{17,10,30}
};
static constexpr Scale lineMetrics[]={
    {19,9,28},{16,9,25},{19,9,27},{17,9,29},{18,9,22},
    {16,9,32},{16,10,32},{17,10,30},{17,10,19},{17,13,22},
    {16,10,20},{16,10,20},{16,10,27},{16,10,26}
};
inline int pixel(const uint8_t *sheet,int x,int y){
    return sheet[y*16+(x>>1)]>>((x&1)*4)&15;
}
inline int cartoon(const uint8_t *sheet,int x,int y){
    return sheet[y*8+(x>>2)]>>((x&3)*2)&3;
}
inline uint16_t tint(uint16_t a,uint16_t b,unsigned weight){
    return mix565(a,b,int(weight));
}
struct Neon {
    uint16_t ink[16],lamp;
    int shimmer;
    void init(int color,float phase){
        static constexpr uint16_t accent[]={0xfc40,0xf850,0x169f,0x074f,0x99ff,0xfaa7,0xff62,0xbfff,0x51df,0x0615};
        const uint16_t light=accent[color];
        lamp=color==2||color==3||color==7||color==9?0xf95e:0x37ff;
        const uint16_t low=tint(0x0010,light,68);
        const uint16_t mid=tint(0x0007,light,162);
        const uint16_t high=tint(light,0xffff,126);
        uint16_t values[]={0,light,mid,high,mid,low,mid,high,lamp,0xffff,low,light,lamp,low,0xffff,0};
        for(int i=0;i<16;++i)ink[i]=values[i];
        shimmer=int(34*unit(phase*.07639437f));
    }
    inline void sample(int x,int y,int i,int j,int level,int alpha){
        if(level==1 || level==12){
            int a=alpha/6;
            blend(x-1,y,lamp,a);blend(x+1,y,lamp,a);
            blend(x,y-1,lamp,a);blend(x,y+1,lamp,a);
        }
        uint16_t tone=ink[level];
        if(i==shimmer && level!=9)tone=tint(tone,0xffff,155);
        if(level==6 && ((i+2*j)&7)==0)tone=lamp;
        blend(x,y,tone,alpha);
    }
};
template<int style>
inline void draw(int k,int color,float cx,float cy,float length,float facing,
                 float pitch,float phase,int alpha,const Pose &pose){
    const bool hd=style==0;
    const int w=hd?128:32,h=hd?64:19;
    const Scale &m=hd?hdMetrics[k]:(style==3?lineMetrics[k]:pixelMetrics[k]);
    const bool fixed=k==6||k==8||k==9||k==10||k==11;
    if(fixed){pitch=0;facing=1;}
    else if(k>=5)pitch*=.45f;
    float dir=facing<0?-1.f:1.f;
    float yaw=sqrtf(.16f+.84f*facing*facing);
    float pulse=(k==8?.16f:k==11?.10f:0)*pose.pulse;
    float sx=length*yaw*(1-.48f*pulse)/m.span;
    float sy=length*(1+pulse)/m.span;
    float cs=cosf(pitch),sn=sinf(pitch);
    // Clip out fully transparent side columns on tall narrow pets.
    int pad=hd && k==4?32:hd && (k==3 || k==10)?14:0;
    float hx=(w/2-pad)*sx*fabsf(cs)+.5f*h*sy*fabsf(sn);
    float hy=(w/2-pad)*sx*fabsf(sn)+.5f*h*sy*fabsf(cs);
    float mx=cx+dir*((w*.5f-m.cx)*sx*cs-(h*.5f-m.cy)*sy*sn);
    float my=cy+(w*.5f-m.cx)*sx*sn+(h*.5f-m.cy)*sy*cs;
    int x0=int(mx-hx)-1,x1=int(mx+hx)+1,y0=int(my-hy)-1,y1=int(my+hy)+1;
    if(x0<0)x0=0;
    if(y0<0)y0=0;
    if(x1>=240)x1=239;
    if(y1>=240)y1=239;
    if(x0>x1 || y0>y1)return;
    int ux=int(256.f*cs*dir/sx),uy=int(256.f*sn/sx);
    int vx=int(-256.f*sn*dir/sy),vy=int(256.f*cs/sy);
    int u0=int((x0+.5f-cx)*ux+(y0+.5f-cy)*uy)+m.cx*256;
    int v0=int((x0+.5f-cx)*vx+(y0+.5f-cy)*vy)+m.cy*256;
    Surface motionField;
    Neon neon;
    if(hd)motionField.pose(pose);
    if(style==1)neon.init(color,phase);
    const uint16_t *ink=hd?photoInk+(k*10+color)*96:style==3?lineInk+color*4:pixelInk+color*16;
    const uint8_t *sheet=style==3?lineCells+pose.pixel*152:pixelCells+pose.pixel*304;
    for(int y=y0;y<=y1;++y,u0+=uy,v0+=vy){
        int u=u0,v=v0;
        for(int x=x0;x<=x1;++x,u+=ux,v+=vx){
            if((unsigned)u>=w*256u || (unsigned)v>=h*256u)continue;
            int i=u>>8,j=v>>8;
            int shade=hd?motionField.texel(photoRows+k*64,u,v):
                style==3?cartoon(sheet,i,j):pixel(sheet,i,j);
            if(!shade)continue;
            if(style==1)neon.sample(x,y,i,j,shade,alpha);
            else {
                int a=alpha;
                if(k==8 && hd)a=alpha*(((photoInk[k*960+shade]>>5)&63)>=43?192:129)>>8;
                // 边界已在扫描线外裁过，常驻像素鱼无需回读底色。
                uint16_t &dst=canvas[y*W+x];
                if(a>=255)dst=ink[shade];
                else if(a>0)dst=mix565(dst,ink[shade],a);
            }
        }
    }
}
} // namespace petatlas

inline void paintPet(int species,int color,int style,float cx,float cy,float length,
                     float facing,float pitch,float phase,int alpha,float mealProgress=-1.f){
    if((unsigned)species>=14 || (unsigned)color>=10 || alpha<=0 || length<2.f)return;
    using namespace petatlas;
    Pose pose=selectPose(species,phase,mealProgress);
    switch(style){
    case 0:draw<0>(species,color,cx,cy,length,facing,pitch,phase,alpha,pose);break;
    case 1:draw<1>(species,color,cx,cy,length,facing,pitch,phase,alpha,pose);break;
    case 2:draw<2>(species,color,cx,cy,length,facing,pitch,phase,alpha,pose);break;
    case 3:draw<3>(species,color,cx,cy,length,facing,pitch,phase,alpha,pose);break;
    }
}
