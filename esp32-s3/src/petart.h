#pragma once
#include <math.h>
#include "smallpet.h"
#if defined(CONFIG_IDF_TARGET_ESP32S3)
#include <esp_heap_caps.h>
#include "packedart.h"
#else
#include "petdata.h"
#endif

// Order matches fish-ui-32 in the supplied aquarium data. The web atlas and
// the new renderer both use three poses per cel group, with extra groups for
// paddling and for feeding. The high-resolution atlas has a separate index.
namespace petatlas {
constexpr int stride=132, plane=stride*66, pets=14;
static constexpr uint8_t hdFirst[]={0,8,16,24,32,40,58,61,79,82,88,94,100,118,124};
struct Cache {
    uint8_t atlas[pets*plane];
    uint32_t visible[hdFirst[pets]][16];
};
static Cache *cache=nullptr;

// 双线性位移在每个小块、两帧之间的取值均被八个顶点包围。
// 预先排除始终透明的 4 × 4 小块，可跳过整段变形、取样和调色。
inline int corner(const int8_t *v,int x,int y){
    return ((4-x)*v[0]+x*v[2])*(4-y)+((4-x)*v[18]+x*v[20])*y;
}
inline int nextFrame(int k,int frame){
    int start=hdFirst[k],n=hdFirst[k+1]-start;
    // 基本游姿八拍，另一些生物按静息三拍、划水十二拍、进食三拍分别循环。
    if(n==8)return frame==start+7?start:frame+1;
    if(n==18&&frame>=start+3&&frame<start+15)return frame==start+14?start+3:frame+1;
    return (frame-start)%3==2?frame-2:frame+1;
}
// 只给小型细纹生物增加覆盖。大体型及透明水母保持原始的四邻域。
inline bool fineDetail(int k){
    return k==1 || k==2 || k==5 || k==6 || k==9 || k==13;
}
inline void buildMask(int k,int frame){
    const int pad=fineDetail(k)?2:1;
    const int next=nextFrame(k,frame);
    for(int y=0;y<16;++y)for(int x=0;x<32;++x){
        int l=32767,t=32767,r=-32768,b=-32768;
        for(int pose=0;pose<2;++pose){
            auto m=motion+(pose?next:frame)*90+(y/4)*18+(x/4)*2;
            for(int j=0;j<=1;++j)for(int i=0;i<=1;++i){
                int u=(x+i)*512+corner(m,x%4+i,y%4+j);
                int v=(y+j)*512+corner(m+1,x%4+i,y%4+j);
                if(u<l)l=u;
                if(u>r)r=u;
                if(v<t)t=v;
                if(v>b)b=v;
            }
        }
        // 顶点单位为 1/128 纹素。额外取样会多访问一圈纹素。
        l=(l>>7)-pad;r=(r>>7)+pad;
        t=(t>>7)-pad;b=(b>>7)+pad;
        for(int row=t<0?0:t;row<=b&&row<64;++row){
            const Span &s=photoRows[k*64+row];
            if(s.count && s.left<=r && s.left+s.count>l){
                cache->visible[frame][y]|=1u<<x;
                break;
            }
        }
    }
}

// 将逐行索引展开为带一圈透明边的图集。保留原图包与所有色阶。
// 若外部内存不足，仍能从原始行区间取样。
inline bool prepare(){
    if(cache)return true;
#if defined(CONFIG_IDF_TARGET_ESP32S3)
    cache=static_cast<Cache*>(heap_caps_malloc(sizeof(Cache),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(!cache)return false;
#else
    static Cache data;
    cache=&data;
#endif
    memset(cache,0,sizeof(Cache));
    for(int k=0;k<pets;++k)for(int y=0;y<64;++y){
        const Span &s=photoRows[k*64+y];
        if(s.count)memcpy(cache->atlas+plane*k+(y+1)*stride+1+s.left,photoCells+s.start,s.count);
    }
    for(int k=0;k<pets;++k)for(int i=hdFirst[k];i<hdFirst[k+1];++i)buildMask(k,i);
    return true;
}

struct Pose {
    int pixel, hd, next, fraction;
    float pulse;
};
inline float unit(float n){return n-floorf(n);}
inline Pose selectPose(int k,float phase,float meal){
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
#if defined(__GNUC__)
    __attribute__((always_inline))
#endif
    static inline int offset(const int16_t *nodes,int x,int y){
        int a=nodes[0]*256+x*(nodes[2]-nodes[0]);
        int b=nodes[18]*256+x*(nodes[20]-nodes[18]);
        return (a*256+(b-a)*y)>>16;
    }
#if defined(__GNUC__)
    __attribute__((always_inline))
#endif
    inline void displace(int &u,int &v)const{
        const int16_t *p=grid+(v>>12)*18+(u>>12)*2;
        int x=(u>>4)&255,y=(v>>4)&255;
        u+=offset(p,x,y);
        v+=offset(p+1,x,y);
    }
};

inline uint8_t texel(const Span *rows,int x,int y){
    if((unsigned)y>=64u)return 0;
    const auto &s=rows[y];
    return (unsigned)(x-s.left)<s.count?photoCells[s.start+x-s.left]:0;
}

// 每通道留出 5 位分数，四点插值权重之和恰为 32，三色可用一次乘加共同处理。
inline uint32_t spread(unsigned c){
    return ((c&0xf800)<<10)|((c&0x07e0)<<5)|(c&31);
}
struct Photo {
    const uint8_t *map;
    const Span *rows;
    uint32_t colors[96],visible[16];
    int k;
    smallpet::Footprint footprint;
    void init(int kind,int color,const Pose &pose){
#if !defined(CONFIG_IDF_TARGET_ESP32S3)
        if(!cache)prepare();
#endif
        if(cache&&pose.next==nextFrame(kind,pose.hd))
            memcpy(visible,cache->visible[pose.hd],sizeof(visible));
        else memset(visible,255,sizeof(visible));
        k=kind;
        map=cache?cache->atlas+plane*k+stride+1:nullptr;
        rows=photoRows+k*64;
        const uint16_t *ink=photoInk+(k*10+color)*96;
        // 仅在准备自然色色板时提亮偏暗的中间调。两端保持原样，换色方案不变。
#if defined(PET_ICON_SHEET)
        // 保持离线图鉴源文件的原色，避免重复烘焙板端显示修正。
        const bool liftDark=false;
#else
        const bool liftDark=!color&&(k==3||k==6||k==7||k==9||k==11||k==13);
#endif
        for(int i=0;i<96;++i){
            uint16_t c=ink[i];
            if(liftDark){
                unsigned r=c>>11,g=(c>>5)&63,b=c&31;
                const unsigned l=(r*3+g*3+b)/10;
                const unsigned lift=(l<16?l:31-l)*5/16;
                r+=lift;g+=2*lift;b+=lift;
                c=(r<32?r:31)*2048+(g<64?g:63)*32+(b<32?b:31);
            }
            colors[i]=spread(c);
        }
    }
    int jelly(int shade,unsigned weight)const{
        // 水母的透明度取自原色亮度，与表皮换色无关。
        return (weight*(((photoInk[8*960+shade]>>5)&63)>=43?192:129)+128)>>8;
    }
#if defined(__GNUC__)
    __attribute__((always_inline))
#endif
    inline void sample(int x,int y,int u,int v,int alpha)const{
        unsigned sum,cover;
        if(footprint.rx&&map){
            if(!footprint.filter<stride,64,true>(map,colors,nullptr,u,v,sum,cover))return;
        }else{
            // 以纹理格中心为原点。半格偏移 128，另加 4 做 1/32 格的就近舍入。
            u-=124;v-=124;
            int ix=u>>8,iy=v>>8;
            if((unsigned)(ix+1)>=129u||(unsigned)(iy+1)>=65u)return;
            unsigned a,b,c,d;
            if(map){
                auto p=map+iy*stride+ix;
                a=p[0];b=p[1];c=p[stride];d=p[stride+1];
            }else{
                a=texel(rows,ix,iy);b=texel(rows,ix+1,iy);
                c=texel(rows,ix,iy+1);d=texel(rows,ix+1,iy+1);
            }
            if(!(a|b|c|d))return;
            unsigned fx=(u>>3)&31,fy=(v>>3)&31;
            unsigned wd=(fx*fy+16)>>5,wb=fx-wd,wc=fy-wd,wa=32-fy-wb;
            if(k==8){wa=jelly(a,wa);wb=jelly(b,wb);wc=jelly(c,wc);wd=jelly(d,wd);}
            sum=colors[a]*wa+colors[b]*wb+colors[c]*wc+colors[d]*wd;
            cover=(a?wa:0)+(b?wb:0)+(c?wc:0)+(d?wd:0);
            if(!cover)return;
        }
#if defined(PET_ICON_SHEET)
        // 图鉴使用独立透明通道，交给离线脚本做后续缩小。
        unsigned r=((sum>>21)+cover/2)/cover,g=(((sum>>10)&2047)+cover/2)/cover;
        unsigned blue=((sum&1023)+cover/2)/cover;
        blend(x,y,(r<<11)|(g<<5)|blue,(cover*alpha+16)>>5);
#else
        auto &dst=canvas[y*spriteSide()+x];
        if(cover<32)sum+=spread(dst)*(32-cover);
        sum+=(16u<<21)|(16u<<10)|16u;
        uint16_t ink=((sum>>15)&0xf800)|((sum>>10)&0x07e0)|((sum>>5)&31);
        dst=alpha>=255?ink:mix565(dst,ink,alpha);
#endif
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
    if(x1>=spriteSide())x1=spriteSide()-1;
    if(y1>=spriteSide())y1=spriteSide()-1;
    if(x0>x1 || y0>y1)return;
    // 用 12 位小数累加逆变换，防止缓慢俯仰时远端鱼鳍因斜率取整而闪动。
    int ux=int(4096.f*cs*dir/sx),uy=int(4096.f*sn/sx);
    int vx=int(-4096.f*sn*dir/sy),vy=int(4096.f*cs/sy);
    int u0=int((x0+.5f-cx)*ux+(y0+.5f-cy)*uy)+m.cx*4096;
    int v0=int((x0+.5f-cx)*vx+(y0+.5f-cy)*vy)+m.cy*4096;
    Surface motionField;
    Photo photo;
    Neon neon;
    if(hd){
        motionField.pose(pose);
        photo.init(k,color,pose);
        if(fineDetail(k) && sy<(k==2?.55f:.46f))photo.footprint.reduce(sx,sy);
    }
    if(style==1)neon.init(color,phase);
    const uint16_t *ink=style==3?lineInk+color*4:pixelInk+color*16;
    const uint8_t *sheet=style==3?lineCells+pose.pixel*152:pixelCells+pose.pixel*304;
    for(int y=y0;y<=y1;++y,u0+=uy,v0+=vy){
        int u=u0,v=v0;
        for(int x=x0;x<=x1;++x,u+=ux,v+=vx){
            if((unsigned)u>=w*4096u || (unsigned)v>=h*4096u)continue;
            if(hd){
                int a=u>>4,b=v>>4;
                if(!(photo.visible[b>>10]&(1u<<(a>>10))))continue;
                motionField.displace(a,b);
                photo.sample(x,y,a,b,alpha);
                continue;
            }
            int i=u>>12,j=v>>12;
            int shade=style==3?cartoon(sheet,i,j):pixel(sheet,i,j);
            if(!shade)continue;
            if(style==1)neon.sample(x,y,i,j,shade,alpha);
            else {
#if defined(PET_ICON_SHEET)
                blend(x,y,ink[shade],alpha);
#else
                uint16_t &dst=canvas[y*spriteSide()+x];
                if(alpha>=255)dst=ink[shade];
                else dst=mix565(dst,ink[shade],alpha);
#endif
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
