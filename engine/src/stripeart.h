#pragma once
#include "pixels.h"
#include "petpose.h"
#include "packedart.h"
#include "rows.h"

namespace stripeart {
// 仅读取当前行，绘制任务、网络任务的条带状态不能相互覆盖。
struct Reader {
    fsr::Stripe stripe;
#if defined(FISH_8266) && !FISH_EXTRA
    uint8_t line[W/2*3];
#else
    uint8_t line[W*3];
#endif
    int load(bool extra,int id,int color,int row){
        const unsigned offset=extra?packedArt::baseBytes:0;
        return stripe.row(packedArt::bytes+offset,extra?packedArt::extraBytes:packedArt::baseBytes,
                          id,color,row,line,sizeof(line));
    }
    bool rows(int scene,int y,int n,uint16_t *out){
        if(!out||y<0||y>=H||n<1||n>H-y)return false;
        const bool extra=scene>=24;
        const int index=scene-(extra?24:4);
        if(extra?(!FISH_EXTRA||index>=4):unsigned(index)>=9)return false;
        for(int j=0;j<n;j++,out+=W){
            if(!extra&&j&&((y+j)&1)){memcpy(out,out-W,W*2);continue;}
            if(load(extra,index,0,extra?y+j:(y+j)/2)!=(extra?W:W/2))return false;
            if(extra){
                for(int x=0;x<W;x++)out[x]=fsr::u16(line+3*x);
            }else{
                for(int x=0;x<W/2;x++)out[2*x]=out[2*x+1]=fsr::u16(line+3*x);
            }
        }
        return true;
    }
};
// 底图与宠物在同一任务中依次绘制。顺序读完背景后可复用条带内存。
static Reader render;
inline bool paint(int id,uint16_t *out){return render.rows(id,frameTop,frameRows,out);}

// 逐行缩放。保留摆尾、转身、俯仰和原图透明度，避免逐像素随机读取压缩块。
inline void pet(int k,int color,float x,float y,float length,float facing,float pitch,
                float phase,int alpha,float bite){
    if(unsigned(k)>=20||unsigned(color)>=10||length<1||alpha<=0)return;
    const bool extra=k>=14;
    if(extra&&!FISH_EXTRA)return;
    const bool fixed=k==6||k==8||k==9||k==10||k==11;
    if(fixed){pitch=0;facing=1;}
    else if(k>=5&&!extra)pitch*=.45f;
    const auto pose=extra?petatlas::Pose{}:petatlas::selectPose(k,phase,bite);
    const petatlas::Scale m=extra?petatlas::Scale{76,44,112}:petatlas::pixelMetrics[k];
    const float pulse=(k==8?.16f:k==11?.10f:0)*pose.pulse;
    const float stretch=length/m.span,sy=stretch*(1+pulse);
    const float sx=stretch*sqrtf(.16f+.84f*facing*facing)*(1-.48f*pulse);
    const int dir=facing<0?-1:1, width=extra?128:32,height=extra?80:19;
    const int dx=int(x+.5f),dy=int(y+.5f);
    const int left=int(m.cx*sx+.5f),up=int(m.cy*sy+.5f);
    const int span=int(width*sx+.5f),rows=int(height*sy+.5f);
    if(span<1||rows<1||span>1024||rows>1024)return;
    const int tilt=int(pitch*1024),bend=extra?int(sinf(phase)*sy*9*1024):0;
    const int pad=(((tilt<0?-tilt:tilt)*span+(bend<0?-bend:bend))>>10)+2;
    int last=-1;
    int start=frameTop+up-dy-pad,end=frameTop+frameRows+up-dy+pad;
    if(start<0||frameRows==H)start=0;
    if(end>rows||frameRows==H)end=rows;
    for(int j=start;j<end;j++){
        const int v=((2*j+1)*height)/(rows*2);
        if(v!=last){
            if(render.load(extra,extra?k-10:9+pose.pixel,extra?0:color,v)!=width)return;
            last=v;
        }
        const int step=(width<<16)/span;
        for(int i=0,u=step/2;i<span;i++,u+=step){
            const int tx=u>>16;
            const auto *c=render.line+tx*3;
            if(!c[2])continue;
            int amount=(i-left)*tilt;
            if(extra&&tx<76)amount+=bend*(76-tx)*(76-tx)/(76*76);
            blend(dx+dir*(i-left),dy+j-up+(amount>>10),fsr::u16(c),
                  c[2]==255?alpha:(alpha*c[2]+127)/255);
        }
    }
}
}

namespace pond {
constexpr int speciesCountC3=FISH_EXTRA?20:14;
inline bool supportsScene(int id){
    return (id>=4&&id<=12)||(id>=19&&id<(FISH_EXTRA?28:24));
}
inline bool supportsStyle(int id){
    return id==2||id==4||id==5||(FISH_EXTRA&&id>=6&&id<=8);
}
inline int nextScene(int id){
    do{id=(id+1)%28;}while(!supportsScene(id));
    return id;
}
inline bool readRows(int id,int y,int n,uint16_t *out){
#if defined(FISH_8266)
    // 8266 上 HTTP 和绘图由同一循环串行调度，不在行内响应请求。
    return stripeart::render.rows(id,y,n,out);
#else
    static stripeart::Reader http;
    return http.rows(id,y,n,out);
#endif
}
}
