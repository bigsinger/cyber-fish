#pragma once
// SCX1 低面数凸体。模型和面色来自主题，三轴相位、角速度及材质由 Lua 控制。
// 定点透视与扫描线填充由面板和网页共用，无动态内存和逐像素脚本调用。
namespace projection {
struct Point {int x,y,z;};
inline int limit(int x,int a,int b){return x<a?a:x>b?b:x;}
inline int wave(int turn){
    static const int lut[]={0,101,201,301,401,501,601,700,799,897,995,1092,1189,1285,1380,1474,1567,1660,1751,1842,1931,2019,2106,2191,2276,2359,2440,2520,2598,2675,2751,2824,2896,2967,3035,3102,3166,3229,3290,3349,3406,3461,3513,3564,3612,3659,3703,3745,3784,3822,3857,3889,3920,3948,3973,3996,4017,4036,4052,4065,4076,4085,4091,4095,4096};
    unsigned a=unsigned(turn)&65535u;
    int t=int(a&16383);if(a&16384)t=16384-t;
    int i=t>>8,y=lut[i];
    if(i<64)y+=((lut[i+1]-y)*(t&255)+128)/256;
    return a&32768?-y:y;
}
inline void rotate(int &a,int &b,int s,int c){
    int x=(a*c-b*s)/4096;b=(a*s+b*c)/4096;a=x;
}
inline void pixel(uint16_t *out,int x,int y,uint16_t ink,int alpha){
    if(unsigned(x)<240&&unsigned(y)<240){
        auto &p=out[240*y+x];p=fx::blend565(p,ink,alpha);
    }
}
inline void edge(uint16_t *out,Point a,Point b,uint16_t ink,int alpha){
    int dx=b.x-a.x,dy=b.y-a.y;
    int len=dx<0?-dx:dx,ny=dy<0?-dy:dy;
    bool vertical=ny>len;
    if(vertical)len=ny;
    if(!len)return;
    int x=a.x*256,y=a.y*256;
    dx=dx*256/len;dy=dy*256/len;
    for(int i=0;i<=len;i++,x+=dx,y+=dy){
        const int l=x>>8,h=y>>8,tail=(vertical?x:y)&255;
        pixel(out,l,h,ink,alpha*(255-tail)/255);
        pixel(out,l+vertical,h+!vertical,ink,alpha*tail/255);
    }
}
inline void fill(uint16_t *out,const Point *v,int count,uint16_t color,int alpha,int light){
    int lo=239,hi=0;
    for(int i=0;i<count;i++){
        if(v[i].y<lo)lo=v[i].y;
        if(v[i].y>hi)hi=v[i].y;
    }
    int span=hi-lo;if(!span||!alpha)return;
    for(int y=lo>0?lo:0;y<hi&&y<240;y++){
        int left=240,right=-1;
        for(int i=0,j=count-1;i<count;j=i++){
            const Point &a=v[j],&b=v[i];
            if((a.y<=y)==(b.y<=y))continue;
            int x=a.x+(y-a.y)*(b.x-a.x)/(b.y-a.y);
            if(x<left)left=x;
            if(x>right)right=x;
        }
        int level=limit(190+light-(y-lo)*103/span,65,255);
        uint16_t c=fx::blend565(0x0824,color,level);
        if(y-lo<3)c=fx::blend565(c,65535,66);
        auto *row=out+240*y;
        if(left<0)left=0;
        if(right>239)right=239;
        if(alpha==255)for(int x=left;x<=right;x++)row[x]=c;
        else for(int x=left;x<=right;x++)row[x]=fx::blend565(row[x],c,alpha);
    }
}
template<class T> inline void draw(const uint8_t *p,const T *v,uint32_t ms,
                                   uint16_t *out,unsigned mask,unsigned style){
    using packages::u16;
    if(p[7]!=255&&!(mask&(1u<<p[7])))return;
    const unsigned variant=elementink::get(p[7]);
    const int n=p[5],faces=p[6],zoom=limit(v[9],35,160);
    const uint8_t *xyz=p+10,*f=xyz+n*3,*colors=f+4*faces+2*style*(faces+1);
    int s[3],c[3];
    for(int i=0;i<3;i++){
        // 每秒转动 (rate-128)/256 圈，每 256 秒恰好回到原相位。
        const int step=(int(v[6+i])-128)*int(ms%256000u);
        int a=int(v[3+i])*256+step/1000*256+step%1000*256/1000;
        s[i]=wave(a);c[i]=wave(a+16384);
    }
    Point vertices[16];
    for(int i=0;i<n;i++,xyz+=3){
        int x=(int(xyz[0])-64)*zoom,y=(int(xyz[1])-64)*zoom,z=(int(xyz[2])-64)*zoom;
        rotate(y,z,s[0],c[0]);rotate(z,x,s[1],c[1]);rotate(x,y,s[2],c[2]);
        const int d=36000-z;
        vertices[i]={p[8]+x*360/d,p[9]+y*360/d,z};
    }
    const int flags=v[11],alpha=v[10];
    // 面按顺时针正面定义。透明材质先画背面轮廓，凸体无需深度缓存。
    for(int pass=alpha==255?1:0;pass<2;++pass){
        for(int i=0;i<faces;i++){
            const int k=f[4*i+3]==255?3:4;
            Point a[4];int x=0,y=0,z=0,area=0;
            for(int j=0;j<k;j++){
                a[j]=vertices[f[4*i+j]];x+=a[j].x;y+=a[j].y;z+=a[j].z;
            }
            for(int j=0,h=k-1;j<k;h=j++)area+=a[h].x*a[j].y-a[j].x*a[h].y;
            if(!area||((area>0)!=bool(pass)))continue;
            x/=k;y/=k;z/=k;
            const uint16_t color=elementink::tint(u16(colors+2*i),variant);
            const uint16_t ink=elementink::tint(u16(colors+2*faces),variant);
            int shift=flags>>3;
            for(int j=0;j<k&&shift;j++){
                a[j].x+=(x-p[8])*shift/45;a[j].y+=(y-p[9])*shift/45;
            }
            if(pass)fill(out,a,k,color,alpha,limit(z/82,0,65));
            for(int j=0,h=k-1;j<k;h=j++){
                edge(out,a[h],a[j],ink,pass?240:85);
                if(pass&&(flags&1)){
                    for(int t=1;t<=2;t++){
                        int r=t==1?9:6;
                        Point b={x+(a[h].x-x)*r/10,y+(a[h].y-y)*r/10,0};
                        Point d={x+(a[j].x-x)*r/10,y+(a[j].y-y)*r/10,0};
                        edge(out,b,d,ink,t==1?136:70);
                    }
                }
                if(pass&&(flags&2)){
                    int u=int((ms+unsigned(j)*350)%1400);
                    int lx=a[h].x+u*(a[j].x-a[h].x)/1400;
                    int ly=a[h].y+u*(a[j].y-a[h].y)/1400;
                    for(int q=-2;q<=2;q++){pixel(out,lx+q,ly,65535,180);pixel(out,lx,ly+q,65535,180);}
                }
                if(pass&&(flags&4))for(int r=-1;r<2;r++)for(int q=-1;q<2;q++)
                    pixel(out,a[j].x+r,a[j].y+q,ink,255);
            }
        }
    }
}
} // namespace projection
