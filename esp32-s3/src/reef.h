#pragma once
#include "pixels.h"
#include "smallpet.h"
#if defined(CONFIG_IDF_TARGET_ESP32S3)
#include "packedart.h"
#else
#include "reefdata.h"
#endif

namespace shoal {
// 仿真画风单独使用 128×96 素材。每列一个逆变换，尾部推动水流，头部保持稳定。
// 色板放在内部 RAM。RGB 三通道之间预留五位，混色时可共用一次乘加。
inline uint32_t spread(unsigned c){
    return ((c&0xf800)<<10)|((c&0x07e0)<<5)|(c&31);
}
struct Strip {int16_t x,gain;int32_t bias;};
#if defined(CYBERBOX_S3) && defined(CONFIG_IDF_TARGET_ESP32S3)
// 海底小镇没有游姿变形。只缓存它自身的色值与透明度，仍逐帧合成水面与游鱼。
// 不透明点直接写 RGB565，边缘保留插值的全部中间位，避免换背景时产生色边。
struct Town {
    static constexpr int capacity=120*96;
    uint32_t ink[capacity];
    uint8_t weight[capacity];
    float x,y,len;
    int color,look,alpha;
    void draw(int left,int top,int w,int h)const{
        for(int j=0,n=0;j<h;++j){
            auto *row=canvas+(top+j)*W+left;
            for(int i=0;i<w;++i,++n){
                const uint32_t v=ink[n];
                if(v&0x80000000u)row[i]=uint16_t(v);
                else if(v){
                    uint32_t sum=v+spread(row[i])*weight[n];
                    row[i]=((sum>>15)&0xf800)|((sum>>10)&0x07e0)|((sum>>5)&31);
                }
            }
        }
    }
};
#endif
inline void animal(int k,int color,float x,float y,float len,float facing,float pitch,float phase,
                   int alpha,float bite,int look=0){
    if((k!=11&&(k<14||k>23))||len<1||alpha<=0)return;
    unsigned id=k==11?10:k-14;
    const bool fixed=k==20||k==22;
    if(fixed){facing=1;pitch=0;}
    if(look==3&&k>=20)len*=1.08f;
    float dir=facing>=0?1.f:-1.f;
    float sn=sinf(pitch),cs=cosf(pitch);
    float beat=sinf(phase),flutter=cosf(phase),meal=bite>=0&&bite<1?sinf(3.14159265f*bite):0;
    float sy=len*(1.f/112),sx=sy*sqrtf(.16f+.84f*facing*facing);
    if(look==3)sx*=.80f;
    float cx=x-.094f*len*facing*cs,cy=y-.094f*len*sn;
    if(fixed)cx=x;
    // 金龙鱼的实际纹理只占中部 40 行，留出脊线运动余量即可。
    float radiusY=(k==23?30:50)*sy;
    float hx=66*sx*fabsf(cs)+radiusY*fabsf(sn),hy=66*sx*fabsf(sn)+radiusY*fabsf(cs);
    int x0=int(cx-hx)-1,x1=int(cx+hx)+1,y0=int(cy-hy)-1,y1=int(cy+hy)+1;
    const int width=spriteSide();
    if(x0<0)x0=0;
    if(y0<0)y0=0;
    if(x1>=width)x1=width-1;
    if(y1>=width)y1=width-1;
    if(x1<x0||y1<y0)return;
#if defined(CYBERBOX_S3) && defined(CONFIG_IDF_TARGET_ESP32S3)
    Town *capture=nullptr;
    const int columns=x1-x0+1,lines=y1-y0+1;
    if(k==22&&columns*lines<=Town::capacity&&width==W){
        static Town *town=static_cast<Town*>(ps_calloc(1,sizeof(Town)));
        if(town){
            if(town->x==x&&town->y==y&&town->len==len&&town->color==color&&town->look==look&&town->alpha==alpha){
                town->draw(x0,y0,columns,lines);
                return;
            }
            capture=town;
            memset(town->ink,0,columns*lines*sizeof(uint32_t));
            town->x=x;town->y=y;town->len=len;town->color=color;town->look=look;town->alpha=alpha;
        }
    }
#endif
    Strip strips[128];
    const bool gold=k==23 && look==0;
    uint8_t sheen[128];
    const float crest=gold?68.f+31.f*sinf(.48f*phase+pitch):0;
    for(int i=0;i<128;i++){
        float lever=i<78?(78-i)*(1.f/78):0.f;
        float push=lever*lever, lift=push*(beat*(1-lever)+flutter*lever);
        float bend=(k==17?11.f:k==16?4.f:k==14?6.f:8.f)*lift;
        float gain=1.f+.10f*push*beat;
        // 宽胸鳍从身体两侧扇动，虾米尾扇向腹侧收拢。
        if(k==15){gain+=.29f*beat*lever;bend+=2.3f*lever*flutter;}
        if(k==14)bend+=5*push*meal;
        // 记录亚像素偏移，让触须和尾鳍能够连续摆动。
        float shift=-push*5.f*beat*beat;
        if(k==23||k==16||k==17||k==18||k==21){
            // 从鳃盖到尾扇传递半个周期的体波。用两端斜率为零的余弦近似与
            // 对称正弦近似组合，每列无需再调用三角函数。
            float t=i<96?(96-i)*(1.f/96):0.f;
            float m=t*(1-t);
            float c=1-2*t*t*(3-2*t),s=m*(3.14159f+3.43f*m);
            float wave=beat*c-flutter*s,side=flutter*c+beat*s;
            float drive=t*t;
            float amplitude=k==23?6.9f:k==17?11.f:k==16?5.2f:8.f;
            bend=drive*amplitude*wave;
            // 尾扇划到最外侧时缩短投影，回摆时打开。中身起伏小，头部稳定。
            shift=-drive*(k==23?8.f:6.f)*side*side;
            gain=1.f+drive*(k==23?.13f:.10f)*side;
        }
        if(i>94)shift+=(i-94)*.095f*meal;
        if(gold){
            float amount=1.f-fabsf(i-crest)*.044f;
            sheen[i]=amount>0 && i>25 && i<94?uint8_t(42*amount*amount):0;
        }
        if(k==11){bend=flutter*sinf(i*.14f)*3;shift*=.2f;}
        if(fixed){
            shift=k==20?1.3f*beat:0;gain=1;bend=k==20?.45f*flutter:0;
        }
        strips[i]={int16_t(256*shift),int16_t(256*gain+.5f),int32_t((48-bend)*65536.f)};
    }
    // 生成器会验证第 4 行之前和第 83 行之后均为空。使用原图坐标做变形，
    // 取样时才扣掉顶部空行。调色板索引 0 表示透明。
    constexpr int top=4,rows=80,inks=192;
    const auto *palette=tones+id*inks;
    // 换色保留深色描边、眼睛高光和珍珠白。
    static constexpr uint16_t tint[]={0,0xfb11,0x475f,0x3e96,0xa41e,0xf2ea,0xfe44,0xd7ff,0x6237,0x19b0};
    uint32_t dyed[inks];
    uint8_t opacity[inks];
    for(int n=0;n<inks;n++){
        unsigned a=palette[n];uint16_t c=a;
        if(color>0&&color<10){
            int l=((c>>11)*3+((c>>5)&63)*3+(c&31))/10;
            c=mix565(c,tint[color],(l<16?l:31-l)*11);
        }
        if(look>0 && look<9){
            // 复用一张透明索引图，按画风换色，不重复存放整套高分辨率图块。
            static constexpr uint16_t water[]={0,0x47bf,0,0xfd98,0,0xff48,0x6f52,0x257f,0x3fdf};
            if(water[look])c=mix565(c,water[look],look==1?100:look==7?74:39);
            if(look==2||look==5)c=(c&0xe71c)|0x0841;
        }
        dyed[n]=spread(c);
        opacity[n]=((a>>16)*(alpha+1))>>8;
    }
    int ux=int(4096*cs*dir/sx),uy=int(4096*sn/sx),vx=int(-4096*dir*sn/sy),vy=int(4096*cs/sy);
    int u0=64*4096+int((x0+.5f-cx)*ux+(y0+.5f-cy)*uy);
    int v0=int((x0+.5f-cx)*vx+(y0+.5f-cy)*vy);
    smallpet::Footprint footprint;
    if(k==14&&sy<.64f)footprint.reduce(sx,sy);
    const auto *skin=marks+id*128*rows;
    for(int j=y0;j<=y1;j++,u0+=uy,v0+=vy){
        int u=u0,v=v0;
        auto *row=canvas+j*width;
        for(int i=x0;i<=x1;i++,u+=ux,v+=vx){
            if((unsigned)u>=128*4096u)continue;
            const auto &s=strips[u>>12];
            int tx=(u>>4)+s.x,ty=(s.bias+(v>>4)*s.gain)>>8;
            ty-=top*256;
            if(look==2||look==5){
                tx=(tx&~511)+128;ty=(ty&~511)+128;
            }
            unsigned sum,cover;
            if(footprint.rx){
                if(!footprint.filter<128,rows,false>(skin,dyed,opacity,tx,ty,sum,cover))continue;
            }else{
                tx-=124;ty-=124;
                int ix=tx>>8,iy=ty>>8;
                if((unsigned)ix>=127||(unsigned)iy>=rows-1)continue;
                // 四邻点的透明度分别作用于权重，避免轮廓出现黑边。
                auto p=skin+iy*128+ix;
                unsigned a=p[0],b=p[1],c=p[128],d=p[129];
                if(!(a|b|c|d))continue;
                unsigned fx=(tx>>3)&31,fy=(ty>>3)&31;
                unsigned wd=(fx*fy+16)>>5,wb=fx-wd,wc=fy-wd,wa=32-fy-wb;
                wa=(wa*opacity[a]+128)>>8;wb=(wb*opacity[b]+128)>>8;
                wc=(wc*opacity[c]+128)>>8;wd=(wd*opacity[d]+128)>>8;
                cover=wa+wb+wc+wd;
                if(!cover)continue;
                sum=dyed[a]*wa+dyed[b]*wb+dyed[c]*wc+dyed[d]*wd;
            }
            sum+=(16u<<21)|(16u<<10)|16u;
#if defined(CYBERBOX_S3) && defined(CONFIG_IDF_TARGET_ESP32S3)
            if(capture&&cover<32){
                const int index=(j-y0)*columns+i-x0;
                capture->ink[index]=sum;
                capture->weight[index]=32-cover;
            }
#endif
            if(cover<32)sum+=spread(row[i])*(32-cover);
            row[i]=((sum>>15)&0xf800)|((sum>>10)&0x07e0)|((sum>>5)&31);
#if defined(CYBERBOX_S3) && defined(CONFIG_IDF_TARGET_ESP32S3)
            if(capture&&cover==32)capture->ink[(j-y0)*columns+i-x0]=0x80000000u|row[i];
#endif
            if(gold&&cover==32&&sheen[u>>12]){
                int height=9-abs((ty>>8)-39);
                if(height>0)row[i]=mix565(row[i],0xfff2,(sheen[u>>12]*height)>>3);
            }
        }
    }
}
} // namespace shoal
