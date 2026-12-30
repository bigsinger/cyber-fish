#pragma once
#include "elementink.h"
// 实屏和网页共用，p 指向校验后的精灵表。只遍历裁切后可见的像素。
// 图集固定 512 像素行距，实屏变量为 int，SLV1 快照变量为 uint8_t。
namespace scene3 {
inline void spritePosition(const uint8_t *p,unsigned age,unsigned duration,int &x,int &y){
    using packages::u16;
    x=int16_t(u16(p+8));y=int16_t(u16(p+10));
    const unsigned motion=p[20];
    if(!motion)return;
    const unsigned cycle=u16(p+26);
    float f=float(age%cycle)/cycle+p[21]*(1.f/256.f);
    if(f>=1)f-=1;
    const float rad=f*6.28318530718f;
    if(motion==5)f=float(age)/duration;
    const float fx=(motion==1||motion==4)?sinf(rad):f;
    const float fy=(motion==1||motion==3)?cosf(rad):f;
    x+=int(lroundf(int16_t(u16(p+22))*fx));
    y+=int(lroundf(int16_t(u16(p+24))*fy));
}

template<bool Fade>
inline void blitSprite(const uint8_t *p,const uint16_t *atlas,uint16_t *dst,
                       int x,int y,unsigned age,int alpha);
#if defined(__GNUC__) && defined(__XTENSA__)
#pragma GCC push_options
#pragma GCC optimize ("O3")
#endif
#include "scenefx.h"
#ifdef CYBER_SCENE_SPANS
#include "scenespans.h"
#endif
#ifdef SCENE_EXTENDED_DRAW
#include "sceneproject.h"
#endif

template<bool Fade>
inline void blitSprite(const uint8_t *p,const uint16_t *atlas,uint16_t *dst,
                       int x,int y,unsigned age,int alpha){
    using packages::u16;
    const int w=u16(p+4),h=u16(p+6);
    if(x>=240||y>=240||x+w<=0||y+h<=0)return;
    int frame=0;
    if(p[12]>1){
        unsigned interval=u16(p+28);
        float phase=p[21]*(1.f/256.f);
        frame=((age/interval)+unsigned(float(age%interval)/interval+phase*p[12]))%p[12];
    }
    // 同一块素材能被不同元素复用。按记录的元素号挑选颜色，255 的公共层不染色。
    const unsigned variant=elementink::get(p[13]);
#ifdef CYBER_SCENE_SPANS
    if(spans.data&&x>=0&&y>=0&&x+w<=240&&y+h<=240&&
       spans.draw<Fade>(p,frame,dst+y*240+x,alpha,atlas,variant))return;
#endif
    const int left=x<0?-x:0,right=x+w>240?240-x:w;
    const int top=y<0?-y:0,bottom=y+h>240?240-y:h;
    const uint16_t *tile=atlas+u16(p)+u16(p+2)*512+frame*w;
    for(int j=top;j<bottom;j++){
        const uint16_t *s=tile+j*512+left;
        uint16_t *d=dst+(y+j)*240+(x+left);
        if(variant){
            for(int k=left;k<right;k++,d++,s++)if(*s!=0xf81f){
                const uint16_t ink=elementink::tint(*s,variant);
                *d=Fade&&alpha!=255?fx::blend565(*d,ink,alpha):ink;
            }
        }else if(Fade&&alpha!=255){
            for(int k=left;k<right;k++,d++,s++)if(*s!=0xf81f)*d=fx::blend565(*d,*s,alpha);
        }else{
            // 不透明路径每次处理四个像素，保留精灵边缘不足四个的尾段。
            int k=left;
            for(;k+3<right;k+=4,s+=4,d+=4){
                if(s[0]!=0xf81f)d[0]=s[0];
                if(s[1]!=0xf81f)d[1]=s[1];
                if(s[2]!=0xf81f)d[2]=s[2];
                if(s[3]!=0xf81f)d[3]=s[3];
            }
            for(;k<right;k++,d++,s++)if(*s!=0xf81f)*d=*s;
        }
    }
}

#if defined(__GNUC__) && defined(__XTENSA__)
#pragma GCC pop_options
#endif

template<bool Effects,class Value>
inline void drawLayers(const uint8_t *p,const packages::SceneInfo &info,const uint16_t *atlas,
                       const Value *vars,uint32_t ms,uint16_t *dst,unsigned mask,
                       unsigned bg,unsigned style,int op,unsigned elapsed,unsigned duration){
    unsigned remaining=Effects?info.fxCount:0;
    const uint8_t *next=Effects?p+30*info.sprites+8*info.rules+5:nullptr;
#ifdef SCENE_EXTENDED_DRAW
    if(Effects)next+=info.extension;
#endif
    const unsigned count=info.sprites;
    for(unsigned i=0;i<count;++i,p+=30){
        const uint8_t *track=nullptr;
        if(Effects&&remaining&&next[0]==i){
            track=next;next+=packages::fxStride(track);--remaining;
        }
        if((p[13]!=255&&!(mask&(1u<<p[13])))||
           (p[14]!=255&&(vars[p[14]]<p[15]||vars[p[14]]>p[16]))||
           (p[17]!=255&&(op!=p[17]||elapsed>=duration))||
           (p[18]&&!(p[18]&(1u<<bg)))||(p[19]&&!(p[19]&(1u<<style))))continue;
        const unsigned age=p[17]==255?ms:elapsed;
        if(Effects&&track&&track[3]){
            fx::emit(p,track,atlas,dst,age,duration);
            continue;
        }
        int x,y;
        spritePosition(p,age,duration,x,y);
        if(Effects&&track){
            int alpha=fx::keyframe(track,age,x,y);
            if(alpha)blitSprite<true>(p,atlas,dst,x,y,age,alpha);
        }else blitSprite<false>(p,atlas,dst,x,y,age,255);
    }
}

// 每帧只选择一次。未带 FX01 的场景不在逐精灵、逐像素循环中查表或计算透明度。
template<class Value>
inline void drawSprites(const uint8_t *p,const packages::SceneInfo &info,const uint16_t *atlas,
                        const Value *vars,uint32_t ms,uint16_t *dst,unsigned mask,
                        unsigned bg,unsigned style,int op,unsigned elapsed,unsigned duration){
#ifdef SCENE_EXTENDED_DRAW
    if(info.features&2)projection::draw(p+30*info.sprites+8*info.rules,vars,ms,dst,mask,style);
#endif
    if(info.fxCount)drawLayers<true>(p,info,atlas,vars,ms,dst,mask,bg,style,op,elapsed,duration);
    else drawLayers<false>(p,info,atlas,vars,ms,dst,mask,bg,style,op,elapsed,duration);
}
} // namespace scene3
