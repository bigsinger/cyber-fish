#pragma once
// 实屏和网页共用，p 指向校验后的精灵表。只遍历裁切后可见的像素。
// 图集固定 512 像素行距，实屏变量为 int，SLV1 快照变量为 uint8_t。
namespace scene3 {
template<class Value>
inline void drawSprites(const uint8_t *p,unsigned count,const uint16_t *atlas,
                        const Value *vars,uint32_t ms,uint16_t *dst,unsigned mask,
                        unsigned bg,unsigned style,int op,unsigned elapsed,unsigned duration){
    using packages::u16;
    for(unsigned i=0;i<count;++i,p+=30){
        if((p[13]!=255&&!(mask&(1u<<p[13])))||
           (p[14]!=255&&(vars[p[14]]<p[15]||vars[p[14]]>p[16]))||
           (p[17]!=255&&(op!=p[17]||elapsed>=duration))||
           (p[18]&&!(p[18]&(1u<<bg)))||(p[19]&&!(p[19]&(1u<<style))))continue;
        const unsigned age=p[17]==255?ms:elapsed;
        int x=int16_t(u16(p+8)),y=int16_t(u16(p+10));
        const unsigned motion=p[20];
        float phase=p[21]*(1.f/256.f);
        if(motion){
            const unsigned cycle=u16(p+26);
            float f=float(age%cycle)/cycle+phase;
            if(f>=1)f-=1;
            const float rad=f*6.28318530718f;
            if(motion==5)f=float(elapsed)/duration;
            const float fx=(motion==1||motion==4)?sinf(rad):f;
            const float fy=(motion==1||motion==3)?cosf(rad):f;
            x+=int(lroundf(int16_t(u16(p+22))*fx));
            y+=int(lroundf(int16_t(u16(p+24))*fy));
        }
        const int w=u16(p+4),h=u16(p+6);
        if(x>=240||y>=240||x+w<=0||y+h<=0)continue;
        int frame=0;
        if(p[12]>1){
            unsigned interval=u16(p+28);
            frame=((age/interval)+unsigned(float(age%interval)/interval+phase*p[12]))%p[12];
        }
        const int left=x<0?-x:0,right=x+w>240?240-x:w;
        const int top=y<0?-y:0,bottom=y+h>240?240-y:h;
        const uint16_t *tile=atlas+u16(p+2)*512+u16(p)+frame*w;
        for(int j=top;j<bottom;j++){
            const uint16_t *s=tile+j*512+left;
            uint16_t *d=dst+(y+j)*240+(x+left);
            for(int k=left;k<right;k++,d++,s++)if(*s!=0xf81f)*d=*s;
        }
    }
}
} // namespace scene3
