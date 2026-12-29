#pragma once
#include "pixels.h"
#include "meadowpets.h"

// 以身体中轴为基准生成六种鱼的轮廓。每列只计算一次摆幅、鳍缘和着色范围。
// 其余生物保留各自的结构与关节动画，使用同一组环境配色和材质。
namespace life {
struct Slice {int8_t shift,radius,fin,tail,notch;};
inline void POND_FAST paint(int k,int color,int style,float x,float y,float len,float facing,
                  float pitch,float phase,int alpha,float bite){
    using namespace meadowpets;
    if((unsigned)k>=20||alpha<=0||!(len>=1&&len<=1024))return;
    if(k>4&&k!=18){
        paintMeadowPet(k,color,style,x,y,len,facing,pitch,phase,alpha,bite);
        return;
    }
    const bool garden=style==6,deep=style==7,reef=style==8;
    const float dir=facing<0?-1.f:1.f,cs=cosf(pitch),sn=sinf(pitch);
    float beat=sinf(phase),flutter=cosf(phase*1.32f);
    float meal=bite>=0&&bite<1?sinf(3.14159265f*bite):0.f;
    float sx=len*(1.f/47)*sqrtf(.14f+.86f*facing*facing),sy=len*(1.f/47);
    float hx=30*sx*fabsf(cs)+26*sy*fabsf(sn),hy=30*sx*fabsf(sn)+26*sy*fabsf(cs);
    if(x+hx<0||y+hy<0||x-hx>spriteSide()-1||y-hy>spriteSide()-1)return;
    int x0=int(x-hx)-1,y0=int(y-hy)-1,x1=int(x+hx)+1,y1=int(y+hy)+1;
    if(x0<0)x0=0;
    if(y0<0)y0=0;
    if(x1>=spriteSide())x1=spriteSide()-1;
    if(y1>=spriteSide())y1=spriteSide()-1;
    if(frameRows!=H){
        if(y1<frameTop||y0>=frameTop+frameRows)return;
        if(y1>=frameTop+frameRows)y1=frameTop+frameRows-1;
    }
    uint16_t p[16]={};paints(p,k,color,style);
    int ht=k==1?6:k==2?5:k==4?12:k==3?7:9;
    ht+=reef?3:deep?1:-1;
    Slice form[50]={};
    float wave=sinf(phase-2.6f),co=cosf(phase-2.6f);
    int span=k==1||k==3?16:13;
    for(int i=-28;i<=21;++i){
        auto &s=form[i+28];
        float t=i<6?(6-i)/34.f:0;
        s.shift=int((k==3?7.5f:5.5f)*wave*t*t);
        float next=wave*.99281f+co*.11971f;
        co=co*.99281f-wave*.11971f;wave=next;
        float z=(i-(20-span))/float(span);
        if(z*z<=1){
            s.radius=int(.95f+ht*sqrtf(1-z*z)*(1+z*(garden?.24f:.10f)));
            if(k==4&&i>=-5&&i<10)s.fin=(10-i)*2/3;
            else if(i>=-8&&i<=6)s.fin=int((k==3?8:5)*(1-(i+1)*(i+1)/56.f)+.5f);
        }
        if(i<=-7){
            int d=-7-i;
            int fan=k==1||k==3?15:k==2?7:10;
            int edge=19-int(beat*beat*2);
            if(d<=edge){
                s.tail=2+(d*fan)/20;
                if(k==1||k==3||reef){
                    if(d>edge-4)s.tail-=(d-edge+4)*(d-edge+4)/3;
                }else if(d>edge-7)s.notch=(d-edge+7)*fan/10;
            }
        }
    }
    int ux=int(dir*cs*256/sx),uy=int(sn*256/sx),vx=int(-dir*sn*256/sy),vy=int(cs*256/sy);
    int u0=int((x0+.5f-x)*ux+(y0+.5f-y)*uy)+128;
    int v0=int((x0+.5f-x)*vx+(y0+.5f-y)*vy)+128;
    if(frameRows!=H&&y0<frameTop){
        u0+=(frameTop-y0)*uy;
        v0+=(frameTop-y0)*vy;
        y0=frameTop;
    }
    int glint=int(beat*9)+4,eye=reef?4:deep?3:2;
    int cheek=2+int(flutter*1.8f);
    uint16_t rim=p[Edge],stripe=k==18?p[White]:deep?p[Sky]:p[Cream];
    uint16_t finColor=k==1||k==2?p[Accent]:p[Mid];
    for(int py=y0;py<=y1;++py,u0+=uy,v0+=vy){
        int u=u0,v=v0;
        for(int px=x0;px<=x1;++px,u+=ux,v+=vx){
            int i=u>>8;
            if(i< -28||i>21)continue;
            const auto &s=form[i+28];
            int j=(v>>8)-s.shift,h=s.radius,a=alpha,q=j<0?-j:j;
            uint16_t tone;
            if(h&&q<=h){
                int z=i+(j*j)/17;
                tone=p[Body];
                if(garden){
                    if(j<0)tone=mix565(tone,p[Mid],-j*130/h);
                    else tone=mix565(tone,p[Cream],j*177/h);
                    if(k==0&&((i+3)*(i+3)+(j+3)*(j+3)<25||(i-9)*(i-9)+j*j<9))tone=p[Cream];
                    if(((i+30)*5+q*7)%19<2&&j<2)tone=mix565(tone,p[Sky],90);
                    if(j==-h/2)tone=mix565(tone,p[White],i==glint?238:84);
                }else if(deep){
                    if(j>1)tone=p[Mid];
                    if(j< -h/2)tone=p[Sun];
                    if(i<9&&i>=-9&&((i+9)%5)<2&&q<2)tone=p[Sky];
                }else{
                    if(j>h/2)tone=p[Sun];
                    if(j< -h/2)tone=mix565(tone,p[White],75);
                    if((k==0||k==1)&&i<8&&((z+21)%9)<3)tone=p[Gold];
                }
                if(k==4&&((z+21)%9)<3&&i<12)tone=p[Dark];
                if(k==2&&q<=1&&i<13)tone=j<1?p[Sky]:p[Rose];
                if(k==18){
                    int d=(z+19)%10;
                    if(i<12&&d<=4)tone=d==0||d==4?p[Ink]:stripe;
                }
                if((i-2)*(i-2)+(j-cheek)*(j-cheek)*3<20&&j>cheek-2)
                    tone=mix565(tone,finColor,garden?126:192);
                if(q==h||i==20)tone=rim;
                int e=(i-13)*(i-13)+(j+2)*(j+2);
                if(e<=(eye+1)*(eye+1))tone=e<=eye*eye?p[Ink]:p[White];
                if((i-14)*(i-14)+(j+3)*(j+3)<=(reef?2:0))tone=p[White];
                if(i>=17&&q<=int(2*meal)&&j>=0)tone=p[Ink];
                if(reef&&j==3&&i>14&&i<19)tone=p[Ink];
            }else if((s.tail>0&&q>=s.notch&&q<=s.tail)||(s.fin&&q<=h+s.fin&&(j<0||k==3||k==4))){
                tone=finColor;
                if((j*3+i+128)%6<2)tone=p[Sun];
                if(q==s.tail||q==h+s.fin)tone=deep?p[Sky]:rim;
                if(garden)a=a*2/3;
            }else continue;
            blend(px,py,tone,a);
        }
    }
}
} // namespace life
