#pragma once
#if defined(CYBERBOX_S3) && !defined(WORLDLIVE)
#include "boxspans.h"
#endif
// 静态底图直接整帧拷贝。角色采用定点采样，点阵风、粉彩风共用动作图。
static void sprite(unsigned id,int cx,int cy,int w=0,int h=0,int style=0,bool flip=false,int turn=0,int alpha=255,int reveal=100){
    auto *src=picture(id);if(!src)return;
    const auto &im=art->images[id];
    // 农作物的幼苗与成熟图共享作物编号。点缀、田地和互动素材不染色。
    const unsigned ink=id>=18&&id<24?elementink::get(id-18):
                       id>=128&&id<134?elementink::get(id-128):0;
    if(w<=0)w=im.w;
    if(h<=0)h=(w*im.h+im.w/2)/im.w;
    if(h<1||w<1||alpha<=0)return;
    const int a=style==1&&id<50?2:1;
    const int xs=im.w*65536/w,ys=im.h*65536/h;
    const int stride=a*xs,step=a*ys;
    const int left=cx-w/2,top=cy-h/2;
#if defined(CYBERBOX_S3) && !defined(WORLDLIVE)
    if(!turn&&!flip&&!style&&reveal==100&&w==im.w&&h==im.h&&
       !ink&&DecorRuns::paint(id,src,left,top,w,h,alpha))return;
#endif
    // 普通缩放点缀直接写不透明像素，保留旋转、镜像和半透明的通用路径。
    if(!turn&&!flip&&!style&&alpha==255&&reveal==100){
        int x0=max(0,-left),x1=min(w,W-left);
        if(x0>=x1)return;
        for(int y=max(0,-top);y<min(h,H-top);++y){
            const uint16_t *row=src+((ys/2+y*ys)>>16)*im.w;
            uint16_t *dst=canvas+(top+y)*W+(left+x0);
            for(int x=x0,xf=xs/2+x0*xs;x<x1;++x,xf+=xs,++dst){
                auto c=row[xf>>16];if(c!=0xf81f)*dst=elementink::tint(c,ink);
            }
        }
        return;
    }
    const float si=turn?sinf(turn*.01745329f):0,co=turn?cosf(turn*.01745329f):1;
    const int spin=int(si*65536),cosine=int(co*65536);
    for(int y=0,yf=ys/2;y<h;y+=a,yf+=step){
        if(y*100>=h*reveal)break;
        if(!turn&&(top+y>=H||top+y+a<=0))continue;
        const uint16_t *row=src+(yf>>16)*im.w;
        int px=cx*65536-(w/2)*cosine-(y-h/2)*spin;
        int py=cy*65536-(w/2)*spin+(y-h/2)*cosine;
        for(int x=0,xf=xs/2;x<w;x+=a,xf+=stride,px+=a*cosine,py+=a*spin){
            auto c=row[flip?im.w-1-(xf>>16):(xf>>16)];
            if(c==0xf81f)continue;
            c=elementink::tint(c,ink);
            if(style==2&&id<50)c=mix565(c,rgb(255,214,232),64);
            if(style>0&&id>=50&&id<98){
                int v=max(int(c&31),int(c>>11));
                c=style==1?rgb(v*8,v*6,v*3):rgb(v*3,v*8,v*7);
            }
            const int X=turn?px>>16:left+x,Y=turn?py>>16:top+y;
            blend(X,Y,c,alpha);
            if(a==2){blend(X+1,Y,c,alpha);blend(X,Y+1,c,alpha);blend(X+1,Y+1,c,alpha);}
        }
    }
}
