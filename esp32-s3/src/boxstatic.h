#pragma once
static void festival(float time,bool sky){
    // 图包在本次开机期间只读。缓存只含偏移，不持有解码图指针，换玩法可安全释放图片。
#ifdef WORLDLIVE
    static FestivalSpans cache={};
    FestivalSpans *spans=&cache;
#else
    static FestivalSpans *spans=nullptr;
#endif
    const unsigned id=43+data.fest;
    const auto &im=art->images[id];
    auto *src=picture(id);
#ifndef WORLDLIVE
    if(!spans)spans=(FestivalSpans*)ps_calloc(1,sizeof(FestivalSpans));
#endif
    if(!src||!spans||im.w!=W||im.h!=H||!spans->draw(id,src,sky))
        sprite(id,120,120,0,0,0,false,0,sky?125:255);
    for(int i=0;i<16;i++){
        int x=(i*131+int(6*sinf(i+time))+W)%W;
        int y=int(time*(7+i%8)+i*121)%H;
        dot(x,y,i%3==0,data.fest==2?65535:rgb(255,211,90),sky?76:152);
    }
}
// 蛋糕图保留烛焰轮廓。只给点亮的蜡烛叠加暖色晕光，避免反复生成整张图。
static void cakeLights(int k,int x,int y,float time,bool sky){
    const int n=k-firstCake,step=n==1?21:16,top=n==0?46:n==1?46:73;
    for(int j=-n;j<=n;++j){
        const int px=x+j*step,py=y-top+(n==2?7*abs(j)/2:3*abs(j));
        float wave=sinf(time*7+j*4);
        int strength=int((sky?90:135)+52*wave);
        dot(px,py,6+n,rgb(255,154,37),strength/3);
        dot(px,py,2,rgb(255,255,172),strength);
        blend(px,py-4-(wave>.25f),rgb(255,212,76),strength);
    }
}
static void livingProp(int k,int x,int y,float time,float tap);
static void props(float time,bool sky){
    const auto &g=decor();
    float progress=unit((time-flashAt)*1.2f);
    if(progress>=1)lit=-1;
    for(int i=0;i<g.num;i++){
        const auto &p=g.props[i];int k=p.k;
        float u=lit==k?progress:1;
        float sway=sinf(time*2+i);
        int y=k>=21?p.y:p.y-int(10*fabsf(sinf(u*tau)))+int(1.7f*sway);
        if(!k||k>=firstCake)y=propCenter(y,propBounds[k].y);
#ifdef CYBER_NATIVE_PACKS
        if(k>=int(packages::decorFirst)){
            if(!packages::hasDecoration(k))continue;
            auto *src=packages::db->pixels[k-packages::decorFirst];
            for(int py=0;py<64;++py){
                int yy=y+py-32;
                if(unsigned(yy)>=H)continue;
                for(int px=0;px<64;++px){
                    int xx=int(p.x)+px-32;
                    auto color=src[64*py+px];
                    if(unsigned(xx)<W&&color!=0xf81f)canvas[yy*W+xx]=color;
                }
            }
        }else
#endif
        if(k>=9){livingProp(k,p.x,y,time,1-u);}
        else if(k>=firstCake){
            sprite(144+k-firstCake,p.x,y,propWidths[k],0,0,false,0,sky?174:255);
            cakeLights(k,p.x,y,time,sky);
        }else sprite(38+k,p.x,y,propWidths[k],0,0,false,k==0?0:int(3*sway),sky?174:255);
        if(k==0){
            // 以原图的灯串坐标为准，亮点随树一起移动。
            for(int a=0;a<26;a+=2){
                int yy=-44+int(a*3.93f);
                int xx=int((18+(yy+36)*.42f)*sinf(43.f*a));
                dot(p.x+xx,y+yy+7,2,65535,int(135+106*sinf(time*4+a)));
            }
            dot(p.x,y-64,3,rgb(255,255,217),int(162+88*sinf(time*5)));
        }
        if(u<1){
            auto r=propBounds[k];
            sprite(140,bounded(p.x+int(r.x)*2/3,8,231),bounded(y-int(r.y)*2/3-int(15*u),8,231),15);
        }
    }
}
