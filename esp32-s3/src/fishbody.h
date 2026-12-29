#pragma once
#include "pixels.h"

// 侧面取样沿脊线包到一排椭圆截面上。x 是屏幕横向，z 朝向观察者。
// 绕竖轴转向时两侧面各有可见部分，按尾到头绘制，近处自然挡住远处。
namespace fishbody {
inline float clamp(float v,float a,float b){return v<a?a:v>b?b:v;}
inline int nearest(float v){
#if defined(CYBERBOX_S3)
    // 屏幕坐标范围有限。向零取整后补负小数的一格，避免每个截面两次调用 floorf。
    float x=v+.5f;
    int i=int(x);
    return i-int(x<float(i));
#else
    return int(floorf(v+.5f));
#endif
}
inline bool swimmer(int k){return unsigned(k)<5||k==15||k==16||k==17||k==18||k==21||k==23;}
struct Ring {float u,center,invScale,slope,depth;};
struct Workspace {
#ifdef __wasm__
    static constexpr int size=480;
#else
    static constexpr int size=W;
#endif
    uint16_t film[size*size];
    Ring spine[size];
};
inline Workspace *surface(){
#ifdef CONFIG_IDF_TARGET_ESP32S3
    // 在 PSRAM 共用一张侧面工作区。分配失败时沿用平游绘制器。
    static Workspace *buf=nullptr;
    static bool attempted=false;
    if(!attempted){
        attempted=true;
        buf=static_cast<Workspace*>(heap_caps_malloc(sizeof(Workspace),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    }
    return buf;
#else
    static Workspace buf;
    return &buf;
#endif
}
inline void mark(float x,float y,float radius,uint16_t ink,int opacity){
    for(int j=int(y-radius);j<=int(y+radius+1);j++)
        for(int i=int(x-radius);i<=int(x+radius+1);i++){
            const float a=i+.5f-x,b=j+.5f-y;
            float cover=clamp(radius+.5f-sqrtf(a*a+b*b),0,1);
            if(cover>0)blend(i,j,ink,int(cover*opacity));
        }
}
inline void filament(float x,float y,float dx,float dy,uint16_t ink,int opacity){
    int n=1+int(fabsf(dx)+fabsf(dy));
    for(int i=0;i<=n;i++){
        float p=float(i)/n;
        mark(x+p*dx,y+p*dy,.54f,ink,opacity);
    }
}
// 正面口线、瞳孔和成对胸鳍。保留原本的体色，在迎面角度才露出对侧眼睛。
inline void nose(int k,float x,float y,float len,float f,float depth,float height,
                 float phase,uint16_t skin,int opacity){
    bool gold=k==23;
    float eyeY=y-height*(gold?.26f:.12f),mouthY=y+height*(gold?.0f:.33f);
    float radius=clamp(len*(gold?.015f:.025f),.78f,4.6f);
    uint16_t shade=mix565(skin,rgb(24,12,9),159);
    uint16_t fin=mix565(skin,gold?rgb(232,140,35):rgb(166,193,195),92);
    for(int d=-1;d<=1;d+=2){
        // 鳍根在鳃盖之后，张开角小幅摆动，水平方向由近侧带动。
        float fx=x+d*depth*.72f-f*len*.20f;
        float fy=y+height*.30f;
        const float stretch=len*(gold?.112f:.096f)*(.96f+.18f*cosf(phase));
        for(int i=0;i<stretch;i++){
            float p=(i+.5f)/stretch;
            float yy=fy+height*((.38f+.18f*sinf(phase))*p+.16f*p*p);
            int w=int((1-p*p)*height*.28f);
            for(int j=0;j<=w;j++)blend(nearest(fx+d*i),nearest(yy)+j,
                j==0?mix565(fin,0xffff,76):fin,int(opacity*(.84f-.32f*p)));
        }
        float ex=x+d*depth*(gold?.66f:.78f)-f*len*(gold?.014f:.052f);
        mark(ex,eyeY,radius*1.35f,fin,opacity);
        mark(ex,eyeY,radius,rgb(13,13,19),opacity);
        if(radius>1.2f)mark(ex+.22f*radius,eyeY-.38f*radius,.5f,0xffff,opacity);
        float dx=depth*.52f*d;
        if(gold)filament(x,mouthY-1.f,dx,height*.065f,rgb(255,225,159),opacity);
        filament(x,mouthY,dx,height*.065f,shade,opacity);
        if(gold)filament(x+dx,mouthY,dx*.80f,-height*.32f,rgb(254,209,99),opacity);
    }
}
template<typename Side>
inline bool project(const Side &paint,int k,int style,float x,float y,float len,float f,
                    float pitch,float phase,int alpha,bool left){
    if(!swimmer(k)||style==4||style==5||alpha<=0||fabsf(f)>.9997f||len<12)return false;
    const int w=spriteSide(),c=w/2;
    auto *work=surface();
    if(!work||len>.7f*w)return false;
    auto *film=work->film;
    const bool gold=k==23,ray=k==15,reef=k>19||(k>=14&&style==0);
    const float edge=reef?.094f:0;
    const float reach=gold?.60f:.76f;
    int pad=int(len*reach)+4;
    if(pad>c)pad=c;
    int cx=nearest(x),cy=nearest(y);
    // 用与目标水体接近的底色作透明识别，保留边缘的混合色。
    uint16_t background=canvas[(cy<0?0:cy>=w?w-1:cy)*w+(cx<0?0:cx>=w?w-1:cx)];
    const int halfFilm=gold?int(len*.29f)+3:pad;
    for(int j=c-halfFilm;j<c+halfFilm;j++){
        auto row=film+j*w;
        for(int i=c-pad;i<c+pad;i++)row[i]=background;
    }
    uint16_t *target=canvas;
    canvas=film;
    paint(c+edge*len,float(c),1,0,255);
    canvas=target;
    const float towards=sqrtf(1.f-f*f);
    const float radius=len*(gold?.072f:ray?.18f:k==21?.099f:k==16?.086f:.122f);
    const float height=len*(gold?.114f:ray?.09f:k==21?.213f:k==4?.247f:.161f);
    // 鱼头先入弯，向尾端积分转角。尾部绕到身后，鱼头始终朝当前航向。
    const float bend=(left?-1.f:1.f)*towards*towards;
    const float cs=cosf(pitch),sn=sinf(pitch)*(1-.66f*towards*towards);
    const float mid=x-edge*len*f*cs,base=y-edge*len*sn;
    // 尾部仍沿原航向滑行。弯曲分布到中身，最末一段反向回摆，避免整条鱼同时翻面。
    // 头部越过正面后逐渐解开弯曲，让尾鳍从另一侧游出。
    const float release=clamp(1.f+(left?f:-f)*1.65f,0.f,1.f);
    const float tail=bend*(gold?.46f:.38f)*(.36f+.64f*release);
    const float sweep=(gold?.092f:.080f)*towards*cosf(phase);
    const float trim=tail*.092f+sweep*.030f;
    int half=int(len*(gold?.19f:k==16?.31f:.54f)+fabsf(sn)*len*.61f)+3;
    int y0=cy-half,y1=cy+half;
    if(y0<0)y0=0;
    if(y1>=w)y1=w-1;
    Ring *ribs=work->spine;
    const int span=2*pad;
    for(int ix=0;ix<span;ix++){
        float u=(ix+.5f-pad)/len;
        const float t=clamp((.42f-u)*1.06f,0,1);
        const float q=(u-.18f)/(u<.18f?.54f:.31f);
        float r=sqrtf(clamp(1.f-q*q,0,1));
        if(gold){
            // 窄尾柄、长后背、饱满的鳃盖和上翘的尖嘴，尾扇接近薄片。
            r*=.82f+.18f*r;
            r*=clamp((u+.37f)*10,.055f,1.f);
        }
        float t2=t*t;
        float px=u*f*cs+tail*t2*(.54f+.46f*t)+sweep*t2*(2*t-1)-trim;
        float scale=1+.29f*u*towards;
        ribs[ix]={u,mid+len*px*scale,1.f/scale,u*len*sn,radius*towards*r};
    }
    // 每行的两个侧面在真正的鼻尖、下颌和鳍缘闭合。逐段取样，不跨过透明的鱼鳍间隙。
    const float invHeight=1.f/height,seal=(gold?12.f:8.f)/len;
    for(int j=y0;j<=y1;j++){
        auto dst=canvas+j*w;
        const float v=j+.5f-base;
        int first=0,last=span-1;
        auto sample=[&](int i){
            auto &r=ribs[i];
            int offset=int(c+(v-r.slope)*r.invScale);
            return unsigned(offset-c+halfFilm)<unsigned(2*halfFilm)?film[offset*w+c-pad+i]:background;
        };
        while(first<last&&sample(first)==background)++first;
        while(last>first&&sample(last)==background)--last;
        if(first==last)continue;
        bool live=false;
        int prev[2]={};
        for(int i=first;i<=last;i++){
            unsigned ink=sample(i);
            if(ink==background){live=false;continue;}
            const Ring &r=ribs[i];
            float h=((v-r.slope)*r.invScale+(gold?.014f*len:0))*invHeight;
            float coverage=clamp((last-i)*seal,0,1)*clamp((i-first)*seal,0,1);
            float dr=r.depth*sqrtf(clamp(1.f-h*h,0,1)*coverage);
            int shine=int((gold?45:25)*towards*clamp(1.f-fabsf(h+.36f)*1.7f,0,1));
            int shade=int(towards*(12+34*clamp(h,0,1)+50*clamp(-r.u,0,1)));
            ink=shine>shade?mix565(ink,0xfff6,shine-shade):mix565(ink,0x0005,shade-shine);
            for(int side=0;side<2;side++){
                int to=nearest(r.center+(side?dr:-dr)-.5f);
                int from=live?prev[side]:to;
                prev[side]=to;
                if(live&&(side?to>=from:to<=from))continue;
                // 只填朝向镜头的带，尾到头的顺序负责遮挡。
                int a=live?from+(side?-1:1):to;
                int step=a<=to?1:-1;
                for(int p=a;p!=to+step;p+=step)if(unsigned(p)<unsigned(w))
                    dst[p]=alpha>=255?ink:mix565(dst[p],ink,alpha);
            }
            live=true;
        }
    }
    float vis=clamp((.48f-fabsf(f))*4.f,0,1);
    if(vis>0&&!ray&&k!=16&&k!=17){
        float u=gold?.42f:.325f;
        float center=mid+len*(u*f*cs-trim)*(1+.29f*u*towards);
        uint16_t skin=film[c*w+c+int(.2f*len)];
        nose(k,center,base+u*len*sn-(gold?.022f*len:0),len,f,radius,height,phase,skin,int(alpha*vis));
    }
    return true;
}
} // namespace fishbody
