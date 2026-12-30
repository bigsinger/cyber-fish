#pragma once
// 队列仅记录发射参数。粒子从经过时间重建，掉帧时仍保持与演出时间同步。
struct Burst {
    float born;
    uint8_t x,y,kind,radius;
    uint16_t seed;
    uint8_t fast;
};
// 编排卡沿用原来的 15 位存档。只在选卡时将编号映射成互动演出，
// 子弹仍按原编号绘制，避免压轴中的锦冠再次触发整套压轴。
static int programFor(unsigned kind){
    static constexpr int8_t actions[]={0,1,2,3,4,-1,-1,-1,7,-1,-1,-1,5,6,-1};
    return kind<15?actions[kind]:-1;
}
struct FireStage {
    Burst shells[8];
    unsigned count=0,next=0;
    float start=0,end=0;
    int op=-1;
    void clear(){
        count=next=0;op=-1;start=end=0;
    }
#ifndef WORLDLIVE
    void add(float born,int x,int y,int kind,int size,int tint=-1){
        unsigned seed=rnd(4096);
        if(tint>=0)seed=(seed&~3u)|(tint&3);
        shells[next]={born,uint8_t(x),uint8_t(y),uint8_t(kind),uint8_t(size),uint16_t(seed),uint8_t(tint>=0)};
        next=(next+1)%8;
        if(count<8)++count;
    }
    // 三处入口共用引信、节奏、位置与粒子。手动演出可混搭勾选的弹型。
    unsigned play(int action,float now,unsigned mask,int x,int y){
        static constexpr unsigned duration[]={3100,3800,3300,3750,3850,3650,4350,6100};
        clear();
        op=action;start=now;end=now+duration[op]*.001f;
        unsigned unused=mask;
        auto selected=[&](){
            if(!unused)unused=mask;
            int kind=pick(unused);unused&=~(1u<<kind);
            return kind;
        };
        auto cue=[&](int X,int Y,int kind,int r,float delay,int tint){
            add(now+delay,X,Y,kind,r,tint);
        };
        switch(op){
            case 0:cue(x,y,selected(),64,0,rnd(4));break;
            case 1:
                cue(53,88,selected(),41,0,0);cue(187,88,selected(),41,.4f,1);
                cue(120,68,selected(),57,.81f,3);break;
            case 2:
                for(int i=-2;i<=2;i++)
                    cue(120+i*46,48+abs(i)*29,selected(),i?31:42,0,i+2);
                break;
            case 3:
                cue(120,79,3,57,0,0);cue(36,94,3,23,.42f,0);cue(204,94,3,23,.42f,0);
                break;
            case 4:case 6:break; // 星雨与瀑布由连续粒子流绘制
            case 5:cue(120,78,12,72,0,1);break;
            case 7:
                cue(45,89,6,44,0,1);cue(195,89,6,44,0,1);
                cue(120,64,7,57,.59f,0);
                cue(67,70,10,48,1.53f,0);cue(173,70,10,48,1.82f,1);
                cue(120,59,8,80,2.88f,3);break;
        }
        return duration[op];
    }
    unsigned pattern(unsigned kind,float now,int x,int y){
        int program=programFor(kind);
        if(program>=0)return play(program,now,1u<<kind,x,y);
        if(op>=0)clear();
        add(now,x,y,kind,54);
        end=now+3.61f;
        return 3610;
    }
#endif
};
#if defined(CYBERBOX_S3) || defined(WORLDLIVE) || defined(FIRE_PACKET_TEST)
// FWR1 随 /world 快照同步。保留队列的绘制次序、未来发射时间与原始随机种子。
// 字段逐个复制，填零未用槽位及保留字节，不传输 C++ 结构体的隐式填充。
struct FirePacket {
    uint32_t magic;
    int16_t op;
    uint16_t count;
    float start,end;
    struct Shot {float born;uint8_t x,y,kind,radius;uint16_t seed;uint8_t fast,pad;} shots[8];
    void pack(const FireStage &stage){
        *this={};magic=0x31525746;op=stage.op;count=stage.count;start=stage.start;end=stage.end;
        for(unsigned i=0;i<count;++i){
            const auto &q=stage.shells[i];
            shots[i]={q.born,q.x,q.y,q.kind,q.radius,q.seed,q.fast,0};
        }
    }
    bool unpack(FireStage &stage)const{
        if(magic!=0x31525746||count>8||op< -1||op>7)return false;
        stage.op=op;stage.count=count;stage.start=start;stage.end=end;
        for(unsigned i=0;i<count;++i){
            const auto &q=shots[i];
            if(q.kind>=15||q.fast>1||q.radius>80||q.seed>=4096)return false;
            stage.shells[i]={q.born,q.x,q.y,q.kind,q.radius,q.seed,q.fast};
        }
        return true;
    }
};
static_assert(sizeof(FirePacket)==112,"FWR1 wire format");
#endif
#ifndef WORLDLIVE
static FireStage feature,overlay;
static void resetShow(){
    feature.clear();showAction=-1;showEnd=0;
}
static void autoFire(){
    static int previous=-1;
    unsigned mask=view().mask;
    if(!mask){nextAuto[Fireworks]=t()+1;return;}
    if(previous>=0&&(mask&(mask-1)))mask&=~(1u<<previous);
    previous=pick(mask);
    unsigned ms=feature.pattern(previous,t(),46+rnd(149),52+rnd(55));
    // 普通单弹可以交错，整场演出播完再接下一场。
#ifdef CYBER_NATIVE_PACKS
    nextAuto[Fireworks]=t()+(feature.op>=0?ms*.001f:packages::interval(1.1f));
#else
    nextAuto[Fireworks]=t()+(feature.op>=0?ms*.001f:1.1f);
#endif
#ifdef CYBER_NATIVE_PACKS
    packages::trigger(feature.op<0?0:feature.op,ms);
#endif
}
static void showFire(int op,int x,int y){
    feature.play(op,t(),view().mask,x,y);
    showAction=op;showEnd=feature.end;
    nextAuto[Fireworks]=showEnd+.12f;
}

#endif
struct FireLight {
    uint16_t color,accent,core;
    bool white,water,mirror;
    int flicker;
    unsigned variant;
    uint16_t shade(uint16_t c)const{return elementink::tint(c,variant);}
    // 所有花型共用水线裁剪与波纹倒影。三角波横移省掉逐粒子正弦。
    void spark(int x,int y,uint16_t c,int alpha,bool hot) const {
        if(alpha<1||y<0||x<0||x>=W||y>=(water?168:H))return;
        c=shade(c);
        if(hot){
            dot(x,y,1,c,alpha*2/3);
            blend(x,y,core,alpha);
        }else blend(x,y,c,alpha);
        if(mirror){
            int h=168+(167-y)*42/100;
            int u=x+abs(((h*5+flicker)&15)-8)-4;
            line(u-1,h,u+2,h,c,alpha*2/5);
        }
    }
    void flash(int x,int y,float age,int size) const {
        float p=1-unit(age*4);
        if(p<=0)return;
        int r=1+int(p*size);
        dot(x,y,r,color,int(60*p));
        line(x-r,y,x+r,y,core,int(210*p));
        line(x,y-r,x,y+r,core,int(210*p));
        spark(x,y,color,255,true);
    }
};

static void launchFire(const Burst &f,const FireLight &light,float age){
    const int pad=light.water?163:233;
    const int origin=bounded((f.x+120)/2+f.seed%39-19,9,230);
    const uint16_t flame=light.white?rgb(215,49,19):rgb(255,178,55);
    // 引信先迸出一簇火花，起飞后余火继续衰减。
    if(age<.46f){
        int a=int(255*unit((.46f-age)*4));
        dot(origin,pad,3,flame,a/2);
        for(int j=0;j<12;j++){
            float q=age*4+j*.37f;q-=int(q);
            int x=origin+(j*7%15-7)*q,y=pad-(6+j%5)*q*(1.6f-q);
            light.spark(x,y,flame,int(a*(1-q)),j%4==0);
        }
        light.spark(origin,pad,flame,a,true);
    }
    if(age<.22f)return;
    // 连续的金色尾迹和逐渐散开的火屑。
    int x=origin,y=pad;
    for(int j=15;j>=0;j--){
        float q=(age-.22f-j*.015f)/.72f;
        if(q<0)continue;
        int X=origin+(f.x-origin)*q;
        int Y=pad+(f.y-pad)*q*(1.7f-.7f*q);
        if(j<15){
            line(x,y,X,Y,j<5?light.core:flame,245-j*15);
            if(f.kind>=9)for(int s=-1;s<=1;s+=2)line(x+s,y,X+s,Y,flame,154-j*10);
        }
        if(j&1)light.spark(X+(j%5-2)*j/7,Y+1,flame,240-j*13,false);
        x=X;y=Y;
    }
    if(f.kind>=9){
        dot(x,y,5,flame,36);
        for(int j=1;j<=17;j++){
            float q=(age-.22f-j*.019f)/.72f;
            if(q<0)break;
            int drift=int((f.seed+j*13)%11)-5;
            int X=origin+(f.x-origin)*q+drift*j/12;
            int Y=pad+(f.y-pad)*q*(1.7f-.7f*q)+j/3;
            light.spark(X,Y,flame,240-j*12,j%5==0);
        }
    }
    dot(x,y,3,flame,82);
    light.spark(x,y,flame,255,true);
}

// 火树银花从塔心逐层分叉，每根弧形枝条末端再喷出银色星屑。
static void silverTree(const Burst &f,const FireLight &light,float age){
    const uint16_t silver=light.white?rgb(32,66,175):rgb(183,222,255);
    const int r=f.radius;
    for(int i=0;i<9;i++){
        const int side=i==8?0:i%2?1:-1;
        const float u=age-.075f*(i/2);
        if(u<=0)continue;
        const int a=int(255*unit((2.18f-u)*1.25f));
        if(!a)continue;
        const int base=f.y-int(r*.15f*(i/2));
        const float dx=r*side*(.82f-.12f*(i/2)),dy=r*(side?.42f:.5f);
        int X=f.x,Y=base;
        if(i%2==0&&i)line(f.x,base,f.x,base+int(r*.15f)+1,silver,a/2);
        for(int j=1;j<=8;j++){
            float p=unit(u*2.4f)*j*.125f;
            int x=f.x+dx*p,y=base-dy*p*(2-p);
            line(X,Y,x,y,silver,a/2);
            light.spark(x,y,(j%3)?silver:light.accent,a,(light.flicker+j+i)%7==0);
            X=x;Y=y;
        }
        if(u<.4f)continue;
        for(int k=0;k<9;k++){
            float q=u-.4f-(k%3)*.08f;
            if(q<=0)continue;
            float vx=r*.084f*(k-4),vy=r*(.23f+.08f*((k*7+i)%5));
            float p=1-squareF(1-unit(q)),fall=r*.84f*q*q;
            int x=X+vx*p,y=Y-vy*p+fall;
            if(light.water&&y>=168)continue;
            int alpha=int(a*unit(1.57f-q));
            line(x,y,x-int(vx*.12f*(1-unit(q))),y+int(vy*.12f*(1-unit(q))-q*5),silver,alpha/2);
            light.spark(x,y,k%3?silver:light.accent,alpha,((k+i+light.flicker)&3)==0);
        }
    }
}

// 新花型只存发射参数。每帧按同一时钟重建光迹，不为粒子单独分配内存。
struct FireAxis {
    float x,y,c,s;
    FireAxis(float a,float delta):x(cosf(a)),y(sinf(a)),c(cosf(delta)),s(sinf(delta)){}
    void rotate(){float z=x*c-y*s;y=x*s+y*c;x=z;}
};
static uint16_t fireHue(int index,bool white){
    static const uint16_t night[]={
        rgb(255,63,95),rgb(255,144,42),rgb(255,221,72),rgb(145,255,62),
        rgb(36,246,187),rgb(58,212,255),rgb(142,118,255),rgb(255,83,224)};
    static const uint16_t paper[]={
        rgb(210,23,67),rgb(206,71,12),rgb(180,118,7),rgb(53,136,13),
        rgb(0,135,104),rgb(5,102,200),rgb(86,42,200),rgb(180,19,161)};
    return (white?paper:night)[index&7];
}
static float fireSpread(float p){return 1-squareF(1-unit(p));}
// 同一粒子各帧使用固定散布值，火苗随时间明暗变化，落点不抖动。
// 使用 RGB565 小范围叠光和分段彗尾，无需全屏光晕缓冲或逐粒子分配。
struct Bloom {
    const Burst &f;
    const FireLight &light;
    const float r,angle;
    const int cx,cy;
    const uint16_t gold,warm,ice;
    Bloom(const Burst &shell,const FireLight &l):
        f(shell),light(l),r(shell.radius*1.17f),angle((shell.seed%256)*.02454369f),
        cx(shell.x),cy(shell.y),gold(l.shade(l.white?rgb(216,77,9):rgb(255,174,38))),
        warm(l.shade(l.white?rgb(152,32,47):rgb(255,233,150))),ice(l.shade(l.white?rgb(21,42,126):65535)){}
    float noise(int i)const{
        uint32_t h=uint32_t(i)*0x9e3779b9u+f.seed*0x7f4a7c15u;
        h=(h^(h>>16))*0x45d9f3bu;
        return (h>>22)*(1.f/1024);
    }
    uint16_t ink(int i)const{return light.shade(fireHue(i,light.white));}
    int flick(int i)const{
        int t=(light.flicker*(2+(i&3))+i*17)&31;
        return 79+11*abs(16-t);
    }
    // 粒子相遇的区域应更亮。按 RGB565 分通道限幅叠加，纯白底反向减光。
    void glow(int x,int y,uint16_t c,int power,int a)const{
        int size=power==3?7:4;
        if(x<size||y<size||x>=W-size||y>=(light.water?168:H)-size)return;
        uint16_t invert=light.white?0xffff:0;
        c^=invert;
        const int red=c>>11,green=(c>>5)&63,blue=c&31;
        // k <= 2 时连绿色最大分量也不会产生进位。按有效半径裁掉恒为零的边缘。
        static const uint8_t wide[]={6,6,6,5,5,4,2},small[]={3,3,3,2};
        const auto *extent=power==3?wide:small;
        const int radius=extent[0],scale=power==3?1:3;
        for(int j=-radius;j<=radius;j++){
            uint16_t *dst=canvas+(y+j)*W+x;
            const int half=extent[abs(j)],peak=49-scale*j*j;
            for(int i=-half;i<=half;i++){
                int d=peak-scale*i*i,k=d*d*a>>12;
                if(k<3)continue;
                uint16_t base=dst[i]^invert;
                int r=min(31,int(base>>11)+((red*k+128)>>8));
                int g=min(63,int((base>>5)&63)+((green*k+128)>>8));
                int b=min(31,int(base&31)+((blue*k+128)>>8));
                dst[i]=((r<<11)|(g<<5)|b)^invert;
            }
        }
    }
    void star(int x,int y,uint16_t c,int a,int power=1)const{
        if(a<8||unsigned(x)>=W||unsigned(y)>=unsigned(light.water?168:H))return;
        if(power>0){
            if(power>1){
                // 亮芯、两级柔光及衍射尖芒。白底改用深色芯。
                if(power==3){
                    line(x-5,y,x+5,y,c,a/2);
                    line(x,y-5,x,y+5,c,a/2);
                }
                glow(x,y,c,power,a);
                dot(x,y,1,mix565(c,ice,100),a*2/3);
            }
            blend(x-1,y,c,a*2/3);blend(x+1,y,c,a*2/3);
            blend(x,y-1,c,a*2/3);blend(x,y+1,c,a*2/3);
        }
        if(power>=2)light.spark(x,y,mix565(c,ice,110),a,true);
        else blend(x,y,c,a);
    }
    // 扫描一次线段，按距离提升亮度。外侧比光芯暗，尾尖逐渐融入夜空。
    void ray(int x,int y,int X,int Y,uint16_t c,int a,bool wide)const{
        if(a<8)return;
        int dx=X-x,dy=Y-y,n=max(abs(dx),abs(dy));
        if(!n)return;
        int px=x*256+128,py=y*256+128,sx=dx*256/n,sy=dy*256/n;
        int w=(a<<7),step=w/n;
        const bool flat=abs(dx)>=abs(dy);
        const uint16_t core=wide?mix565(c,ice,72):c;
        for(int i=0;i<n;++i,px+=sx,py+=sy,w+=step){
            int xx=px>>8,yy=py>>8,b=w>>8;
            if(light.water&&yy>=168)continue;
            if(wide){
                blend(xx+(!flat),yy+flat,c,b/3);
                blend(xx-(!flat),yy-flat,c,b/3);
            }
            blend(xx,yy,core,b);
        }
    }
    void heart(float t,float size,int n,int tint)const{
        if(t<0||t>=1.55f)return;
        FireAxis v(angle,tau/n);
        float d=size*fireSpread(t*1.76f),y=cy+10*t*t;
        for(int i=0;i<n;i++,v.rotate()){
            float z=.24f+.8f*noise(i+31);
            int a=int(255*unit((.93f+.58f*z-t)*2.2f));if(!a)continue;
            int x=cx+v.x*d*z,Y=y+v.y*d*z;
            uint16_t c=tint<0?(i%3?gold:warm):ink(tint+i%2);
            if(i%2==0)ray(cx+v.x*d*z*.41f,y+v.y*d*z*.41f,x,Y,c,a*3/4,false);
            star(x,Y,c,a*(140+flick(i)/3)/226,i%9?1:2);
        }
    }
    void split(float t)const{
        FireAxis axis(angle,tau/9);
        for(int i=0;i<9;i++,axis.rotate()){
            float outer=noise(i+3),wait=.36f+.36f*outer,q=t-wait;
            float length=r*(.41f+.34f*outer);
            float d=length*fireSpread(t/wait),d0=length*fireSpread((t-.26f)/wait);
            int x=cx+axis.x*d,y=cy+axis.y*d+6*t*t;
            auto c=ink((f.seed+i*3)%8);
            int age=int(255*unit((1.29f+.44f*outer-q)*1.5f));if(!age)continue;
            if(q<.35f)ray(cx,cy,x,y,gold,int(172*unit((.35f-q)*2)),false);
            if(q<0){
                ray(cx+axis.x*d0,cy+axis.y*d0,x,y,c,255,true);
                star(x,y,c,255,3);
                continue;
            }
            int a=int(age*unit(1-q*1.65f));
            star(x,y,warm,a,3);
            FireAxis v(angle+i*1.71f+q*.16f,tau/4);
            float span=r*(.24f+.16f*noise(i))*fireSpread(q*1.42f);
            for(int j=0;j<4;j++,v.rotate()){
                int X=x+v.x*span,Y=y+v.y*span+13*q*q;
                ray(x+v.x*span*unit(q*.54f),y+v.y*span*unit(q*.54f)+5*q*q,X,Y,mix565(c,warm,80),age,true);
                star(X,Y,c,age,j%2?2:3);
                for(int k=0;k<5;k++){
                    int id=i*50+j*7+k;
                    float u=.17f+.86f*noise(id),drift=(noise(2*id+4)-.5f)*q*12;
                    int xx=x+v.x*span*u+drift,yy=y+v.y*span*u+q*q*(22-10*u);
                    star(xx,yy,k%2?gold:warm,age*flick(id)/255,k%3==0);
                }
            }
        }
        heart(t,r*.31f,36,-1);
    }
    void dahlia(float t)const{
        for(int j=0;j<3;++j){
            float q=t-j*.16f;if(q<0)break;
            int n=64-j*16;
            FireAxis v(angle+j*.19f,tau/n);
            float d=fireSpread(q*1.10f),trail=unit((q-.67f)*.8f);
            float fall=10*q*q;
            for(int i=0;i<n;i++,v.rotate()){
                int id=j*79+i;
                float z=noise(id);
                int a=int(255*unit((1.52f+.66f*z-q)*1.54f));if(!a)continue;
                float radius=r*(1-.243f*j)*(.86f+.17f*z);
                int h=i*2048/n+f.seed+j*188;
                uint16_t c=mix565(ink(h>>8),ink((h>>8)+1),h&255);
                float dx=v.x*d*radius,dy=v.y*d*radius;
                int x=cx+dx,y=cy+dy+fall;
                float start=.30f+.13f*z+.55f*trail;
                int u=cx+dx*start,w=cy+dy*start+fall*.42f;
                ray(u,w,x,y,c,a*4/5,!j&&i%2==0);
                star(x,y,c,a,i%3?1:2);
                for(int k=0;k<3;k++){
                    float s=.42f+.57f*noise(id*7+k);
                    star(cx+dx*s+.8f,cy+dy*s+fall*s+noise(id+k)*3,
                         k?c:warm,a*flick(id+k)/255,0);
                }
            }
        }
        heart(t-.24f,r*.34f,42,-1);
        heart(t-.66f,r*.23f,26,-1);
    }
    void spiral(float t)const{
        // 由快到慢旋出三条星尘带。落星沿切线散开，中心单独二次爆闪。
        for(int j=0;j<3;++j){
            float q=t-j*.045f;
            if(q<0)continue;
            FireAxis v(angle+q*1.87f+j*tau/3,-.096f);
            int X=cx,Y=cy;
            for(int i=0;i<55;i++,v.rotate()){
                float p=i/54.f,z=q-.68f*p;if(z<0)break;
                int a=int(255*unit((1.87f-z)*1.18f));if(!a)continue;
                float d=r*(.04f+.99f*p)*fireSpread(z*3.6f);
                float x=cx+v.x*d,y=cy+v.y*d*.87f+6*q*q;
                uint16_t c=mix565(ink(6+(j==1)),ink(j==2?4:5),int(255*p));
                ray(X,Y,x,y,c,a,true);
                star(x,y,c,a,i%5==0?2:1);
                for(int k=0;k<4;k++){
                    int id=i*31+j*7+k;
                    float spread=(k+1)*(1.69f+z*1.5f);
                    int dx=x+(noise(id)-.5f)*spread*2,dy=y+(noise(id+100)-.5f)*spread*2;
                    star(dx,dy+(k+1)*z*z,k==2?ice:c,a*flick(id)/255,id%11==0?2:k<2);
                }
                X=x;Y=y;
            }
            star(X,Y,ink(5),int(255*unit((2.35f-q)*1.87f)),3);
        }
        heart(t,r*.32f,27,5);
        heart(t-.66f,r*.24f,24,-1);
    }
    void orbit(float t)const{
        heart(t-.18f,r*.52f,65,-1);
        heart(t-.65f,r*.31f,32,-1);
        for(int j=0;j<2;++j){
            float q=t-j*.13f;if(q<0)continue;
            int a=int(255*unit((2.38f-q)*1.55f));if(!a)continue;
            float d=r*fireSpread(q*1.48f),tilt=j?.56f:-.56f;
            float cosT=.83f,depth=.33f+.15f*sinf(q*2.3f);
            FireAxis v(angle+(j?-q:q)*2.37f,tau/96);
            int X=0,Y=0;
            for(int i=0;i<96;i++,v.rotate()){
                float vx=cosT*v.x-tilt*v.y*depth,vy=tilt*v.x+cosT*v.y*depth;
                int x=cx+vx*d,y=cy+vy*d+5*q*q;
                int h=i%24;
                auto c=mix565(ink(j?7:5),ink(j?0:6),h*10);
                int a1=int(a*(.7f+.29f*v.y));
                if(i)ray(X,Y,x,y,c,a1,true);
                star(x,y,c,a1,h==0?3:h<5||h%4==0?2:1);
                int id=i+j*96;
                float dust=d*(.77f+.36f*noise(id));
                star(cx+vx*dust,cy+vy*dust+q*q*(4+noise(id+76)*7),h%5?c:warm,a*flick(id)/255,h%4==0);
                if(i%3==0&&q<.75f)ray(cx,cy,x,y,c,int(112*(1-q/.75f)),false);
                X=x;Y=y;
            }
        }
    }
    void palm(float t)const{
        // 棕榈冠从金柱分两次喷薄，枝尾随重力下坠，金粉有各自的落速。
        int base=cy+int(.97f*r);
        if(light.water)base=min(base,165);
        int fuel=int(255*unit((2.26f-t)*.92f));
        if(fuel){
            ray(cx,base,cx,cy, gold,fuel,true);
            for(int i=0;i<34;++i)star(cx+int(noise(i)*5)-2,cy+(base-cy)*i/34,gold,fuel*flick(i)/255,i%5==0?2:1);
        }
        for(int j=0;j<22;++j){
            int id=j*29;
            float dx=(j%11-5)*.2f+.10f*(noise(j)-.5f);
            float q=t-.25f*(j/11)-.11f*noise(id);if(q<0)continue;
            float height=.66f+.34f*noise(id+2)-.34f*fabsf(dx);
            float peak=.60f+.32f*noise(id+3);
            int a=int(255*unit((2.19f+.28f*noise(id+8)-q)*1.4f));if(!a)continue;
            float h=q/peak;
            float length=r*dx*(j<11?1.29f:.93f);
            int X=0,Y=0;
            for(int i=0;i<22;++i){
                float p=i/21.f,u=h*(.06f+.94f*p);
                float d=1.44f*u/(1+.63f*u);
                int x=cx+length*d,y=cy+r*(height*(u*u-1.93f*u)+.10f*u*u);
                int w=int(a*(.54f+.46f*p)*unit(1.45f-h*.38f+p*.6f));
                uint16_t c=i>16?warm:gold;
                if(i)ray(X,Y,x,y,c,w,i>15&&j%2==0);
                if(i%2==0)star(x,y,c,w,i%8==0?2:1);
                float dust=2+8*(1-p)*q;
                float drift=noise(id+i)-.5f;
                star(x+drift*dust,y+q*q*noise(id+i+61)*22,i%3?gold:warm,w*flick(id+i)/255,i%5==0?2:i%2);
                X=x;Y=y;
            }
            star(X,Y,warm,a,j%3?2:3);
        }
        heart(t-.18f,.39f*r,37,-1);
    }
    void cascade(float t)const{
        // 上层蓝绿彗星先张成扇面，再分出漂浮的暖黄色流萤。
        for(int i=0;i<61;++i){
            float k=i/30.f-1,z=noise(i);
            float q=t-.24f*noise(i+61);if(q<0)continue;
            int a=int(255*unit((1.72f+.82f*z-q)*1.75f));if(!a)continue;
            float dx=r*k*(.86f+.32f*z),dy=r*(.46f+.51f*z-.39f*k*k);
            float g=r*(.38f+.24f*noise(3*i));
            auto c=mix565(ink(5),ink(4),int(240*noise(i+31)));
            int X=0,Y=0;
            for(int j=0;j<9;j++){
                float h=max(0.f,q-(8-j)*(.07f+.024f*z));
                float b=fireSpread(h*1.15f);
                int x=cx+dx*b+(noise(i+192)-.5f)*8*h*h,y=cy-dy*b+g*h*h;
                if(j)ray(X,Y,x,y,c,a*(j+1)/9,i%4==0);
                if(j%2==1){
                    int m=i*9+j;
                    int ax=x+(noise(m)-.5f)*12*q,ay=y+(noise(m+12)-.45f)*27*q;
                    int glow=flick(m);
                    star(ax,ay,(i+j)%3?c:warm,a*glow/255,glow>212?2:glow>128);
                }
                X=x;Y=y;
            }
            star(X,Y,i%5?c:warm,a,i%2?1:i%5?2:3);
        }
        heart(t,r*.34f,24,4);
        heart(t-.52f,r*.56f,39,-1);
    }
};
// 用单位向量递推整圈，不为每颗火星调用三角函数。第二级小花沿第一级弹道开花。
static void petals(const Burst &f,const FireLight &light,int cx,int cy,float u,int kind,int radius,int count,float angle){
    if(u<0)return;
    const bool crown=kind==8;
    const Bloom b(f,light);
    const bool hero=f.fast&&radius>=38;
    const bool rich=hero||crown;
    // 持续的内焰照亮主弹。外圈达到最大半径后仍有第二波火星。
    if(rich&&kind!=3&&kind!=7){
        b.heart(u-.12f,radius*.51f,crown?52:32,-1);
        if(crown)b.heart(u-.74f,radius*.69f,49,-1);
    }
    const float speed=crown?.97f:kind==7?2.6f:1.24f;
    float r=radius*(1-squareF(1-unit(u*speed)));
    const float tail=unit((u-(crown?.46f:kind==0?.29f:.14f))/3)*3;
    float r0=radius*(1-squareF(1-unit(tail*speed)));
    float gravity=crown?25:kind==0||kind==4?18:9;
    float fall=gravity*u*u,fall0=gravity*tail*tail;
    float dx=cosf(angle),dy=sinf(angle);
    const float co=cosf(tau/count),si=sinf(tau/count);
    for(int k=0;k<count;k++){
        float vx=dx,vy=dy;
        dx=vx*co-vy*si;dy=vy*co+vx*si;
        float noise=((k*37+f.seed)%71)/70.f;
        if(kind<=1){
            float z=kind==1?.87f+.13f*noise:.39f+.61f*noise;
            vx*=z;vy*=z;
        }else if(kind==2){
            vy=vy*.55f+vx*.29f;
        }else if(kind==3){
            float c=vx,c2=2*c*c-1;
            vx=vy*vy*vy;
            vy=-(13*c-5*c2-2*(4*c*c-3)*c-(2*c2*c2-1))/17;
        }else if(kind==4){
            vx=2.f*k/(count-1)-1;
            vy=(-.74f+.47f*vx*vx)*(.63f+.45f*noise);
        }else if(kind==5){
            float z=.27f+1.6f*fabsf(vx*vy);
            vx*=z;vy*=z;
        }else if(crown){
            vx*=.84f+.27f*noise;vy=vy*(.52f+.35f*noise)-.28f;
        }
        const float life=(kind==7?1.15f:crown?2.32f:1.94f)+noise*.34f;
        int alpha=int(255*unit((life-u)*1.66f));
        if(!alpha)continue;
        int x=cx+vx*r,y=cy+vy*r+fall;
        if(light.water&&y>=168)continue;
        uint16_t ink=(k&3)?light.color:light.accent;
        if(crown&&!light.white)ink=k%4?rgb(255,185,55):rgb(255,242,151);
        int X=cx+vx*r0,Y=cy+vy*r0+fall0;
        if(crown){
            // 锦冠的长金丝在最高点弯折，末端碎金垂落。
            float m=(tail+u)*.5f,mid=radius*(1-squareF(1-unit(m*speed)));
            int mx=cx+vx*mid,my=cy+vy*mid+gravity*m*m;
            b.ray(X,Y,mx,my,ink,alpha*2/3,false);
            b.ray(mx,my,x,y,ink,alpha,true);
            b.star(mx+1,my,b.warm,alpha*b.flick(k)/255,k%3==0);
            for(int j=1;j<5;j++){
                int dx=int(b.noise(k*7+j)*5)-2;
                int sy=Y+(y-Y)*j/5+int(b.noise(j*31+k)*6);
                b.star(X+(x-X)*j/5+dx,sy,j%2?b.warm:ink,alpha*b.flick(k+j)/255,j==3);
            }
        }else{
            // 尾端与花心分开，防止速度降为零时长光迹缩成一个暗点。
            float z=rich?.72f:.83f;
            if(kind==7)z=.64f;
            int x0=cx+vx*r0*z,y0=cy+vy*r0*z+fall0;
            b.ray(x0,y0,x,y,ink,alpha*3/4,hero&&k%3==0);
            if(rich){
                int a=alpha*b.flick(k)/255;
                b.star((x0+x)/2,(y0+y)/2,k%3?ink:b.warm,a,0);
            }
        }
        int power=(k%4==0&&rich)?2:1;
        if(rich&&k%13==0)power=3;
        b.star(x,y,ink,alpha,power);
        if(power<2&&(k+light.flicker/2)%6==0)light.spark(x,y,ink,alpha,true);
    }
}
static void artFire(const Burst &f,const FireLight &light,float age){
    Bloom b(f,light);
    switch(f.kind){
        case 9:b.split(age);break;
        case 10:b.dahlia(age);break;
        case 11:b.spiral(age);break;
        case 12:b.orbit(age);break;
        case 13:b.palm(age);break;
        case 14:b.cascade(age);break;
    }
}

// 同一组粒子在不同帧保持速度、位置和颜色连续。用种子推导参数，循环不分配内存。
static void specialShow(const FireLight &light,const FireStage &stage,float age){
    const int op=stage.op;
    Burst shell={0,120,77,0,60,763,0};
    const Bloom b(shell,light);
    const int bottom=light.water?165:232;
    auto rose=light.white?rgb(203,10,81):rgb(255,56,130);
    auto blush=light.white?rgb(130,16,111):rgb(255,146,209);
    if(op==4){
        // 五个星群分波斜穿全屏，各自拖出渐变彗尾与偏离弹道的闪烁余粒。
        for(int i=0;i<53;i++){
            float k=age-(i%11)*.232f-.22f*b.noise(i);
            if(i==0)k=age+.19f;
            float u=k*(.84f+.44f*b.noise(i+55));
            if(u<0||u>1.24f)continue;
            float start=i?343*b.noise(i+29):159;
            float len=66+74*b.noise(i+16),height=bottom+21;
            int x=start-len*u,y=height*u-19;
            if(x<-40||x>244)continue;
            int a=int(255*unit((1.16f-u)*6));
            auto c=i%5==0?b.warm:b.ink(4+(i%4));
            float h=.16f+.16f*b.noise(i+19);
            int X=x+len*h,Y=y-height*h;
            b.ray(X,Y,(X+x)/2,(Y+y)/2,c,a/3,false);
            b.ray((X+x)/2,(Y+y)/2,x,y,c,a,true);
            b.star(x,y,c,a,(i%5==0)?3:2);
            for(int j=1;j<=6;j++){
                int xx=x+(X-x)*j/6+int(8*b.noise(i+j))-4;
                b.star(xx,y+(Y-y)*j/6,c,(7-j)*b.flick(7*i+j)/7,0);
            }
        }
    }else if(op==6){
        // 一道由中央向两侧引燃的帘幕。每束冷焰按不同速度落下，在水边溅起火星。
        for(int i=0;i<65;++i){
            float delay=.46f*abs(i-32)/32;
            float k=age-delay;if(k<0)continue;
            float span=1.06f+.31f*b.noise(i);
            int x=8+(i*7)/2;
            int y=26+(i-32)*(i-32)/84;
            int fade=int(255*unit((3.96f-k)*1.32f));if(!fade)continue;
            auto c=i%4?b.gold:b.warm;
            int a=fade*(140+b.flick(i)/3)/225;
            if(i%3==0)b.star(x,y,c,a,2);else b.star(x,y,c,a,1);
            for(int j=0;j<2;j++){
                float u=k/span-(j*.49f+.31f*b.noise(i+50));
                if(u<0)continue;
                u-=int(u);
                float start=max(0.f,u-.32f);
                int X=x+int((b.noise(i+4)-.5f)*u*10);
                int Y=y+(bottom-y)*u*u;
                int trail=y+(bottom-y)*start*start;
                b.ray(x,trail,X,Y,c,a*3/4,i%4==0);
                for(int m=1;m<6;m++){
                    int id=65*j+i*7+m;
                    b.star(X+int(7*b.noise(id))-3,Y-(Y-trail)*m/6,c,a*b.flick(id)/255,m==1);
                }
                b.star(X,Y,b.warm,a,i%4==0?2:1);
                if(u>.86f){
                    float v=(u-.86f)*7;
                    b.star(X+int((i&1?1:-1)*v*8),bottom-int(v*(1-v)*30),b.warm,int(a*v),1);
                }
            }
        }
    }else if(op==3&&age>.49f){
        // 形状按心形参数方程取样。双层脉搏与向外脱落的星星分开计时。
        float q=age-.49f;
        float pulse=.94f+.064f*sinf(q*9.f);
        float d=70*pulse*fireSpread(q*2.6f);
        float fade=unit((3.26f-q)*1.6f);
        for(int j=0;j<2;j++){
            FireAxis v(0,tau/130);
            int px=120,py=75;
            for(int i=0;i<=130;++i,v.rotate()){
                float cp=v.x,c2=2*cp*cp-1;
                float ky=-(13*cp-5*c2-2*(4*cp*cp-3)*cp-(2*c2*c2-1))/17.f;
                float kx=v.y*v.y*v.y;
                float s=d*(j?.76f:1.f);
                int x=120+kx*s,y=77+ky*s;
                auto c=j?blush:rose;
                if(i)b.ray(px,py,x,y,c,int(238*fade),true);
                int a=int(fade*(161+b.flick(i)/3));
                b.star(x,y,c,a,i%13==0?3:i%5==0?2:1);
                if(!j&&i%2==0){
                    float cloud=d+q*(3+11*b.noise(i));
                    b.star(120+kx*cloud,77+ky*cloud+6*q*q,blush,int(fade*b.flick(i)),i%4==0);
                }
                px=x;py=y;
            }
        }
    }else if(op==7&&age>3.38f){
        // 锦冠主弹之后升起第二层金焰，较晚进入的观众仍可看到清晰的中心亮点。
        b.heart(age-3.85f,46,48,-1);
        b.heart(age-4.39f,33,33,-1);
        // 压轴金冠在两侧的低空喷泉之上绽放。
        for(int i=0;i<34;i++){
            float u=age-3.38f-.63f*b.noise(i);
            if(u<0)continue;
            int a=int(255*unit((5.85f-age)*1.5f));u-=int(u);
            float dx=((i%17)-8)*5.f,dy=150+173*b.noise(i);
            int origin=i<17?32:208;
            float p=max(0.f,u-.16f);
            int x=origin+dx*u,y=bottom-dy*u*(1-u);
            b.ray(origin+dx*p,bottom-dy*p*(1-p),x,y,b.gold,a,false);
            b.star(x,y,b.warm,a,i%5==0?2:1);
        }
    }
    // 发射前在目标位置画一圈迅速展开的星芒，触屏立刻有反馈。
    if(age<.56f&&op!=4&&op!=6){
        for(unsigned j=0;j<stage.count;++j){
            const auto &s=stage.shells[j];
            float q=age-(s.born-stage.start);if(!s.radius||q<0||q>.51f)continue;
            int a=int(255*unit((.51f-q)*3));
            auto c=op==3?rose:(op==5?b.ink(5):b.warm);
            FireAxis v(q*1.33f,tau/8);
            for(int i=0;i<8;i++,v.rotate()){
                float d=3+(i%2==0?28:18)*q;
                b.star(s.x+v.x*d,s.y+v.y*d,c,a,i%2==0?1:0);
            }
            b.star(s.x,s.y,c,a,3);
        }
    }
}

static void renderFire(const Burst *queue,int count,float now,bool white,bool water,bool reflection,int style,bool themed){
    const uint16_t palette[3][4]={
        {rgb(255,164,45),rgb(255,235,153),rgb(242,69,32),rgb(255,215,83)},
        {rgb(254,76,159),rgb(84,242,255),rgb(166,106,255),rgb(255,208,45)},
        {rgb(94,144,255),rgb(129,249,255),65535,rgb(134,172,255)}};
    const uint16_t bright[]={rgb(222,53,20),rgb(23,75,234),rgb(144,25,195),rgb(0,147,113)};
    const auto *colors=white?bright:palette[style];
    for(int i=0;i<count;i++){
        const auto &f=queue[i];
        float u=now-f.born;
        if(!f.radius||u<0||u>3.61f)continue;
        uint16_t c=colors[f.seed%4];
        FireLight light{c,colors[(f.seed+1)%4],white?c:uint16_t(65535),white,water,reflection,int(u*24),themed?elementink::get(f.kind):0};
        const float ignition=f.fast?.51f:.94f;
        if(u<ignition){launchFire(f,light,f.fast?(.21f+u*(.73f/.51f)):u);continue;}
        u-=ignition;
        if(u>2.67f)continue;
        if(f.fast&&f.kind==3){
            light.color=white?rgb(206,7,67):rgb(255,66,115);
            light.accent=white?rgb(145,20,104):rgb(255,169,220);
        }
        light.flash(f.x,f.y,u,7);
        if(f.fast&&f.kind==6){
            Bloom b(f,light);
            b.heart(u-.19f,.52f*f.radius,32,5);
        }
        if(f.kind>=9){artFire(f,light,u);continue;}
        if(f.kind==6){silverTree(f,light,u);continue;}
        float angle=f.seed*.17f;
        if(f.kind==7){
            if(f.fast){Bloom b(f,light);b.heart(u-.86f,f.radius*.6f,38,-1);}
            petals(f,light,f.x,f.y,u,7,f.radius/2,28,angle);
            for(int j=0;j<5;j++){
                float age=u-.41f-j*.063f;
                if(age<0||age>1.5f)continue;
                float a=angle+tau*j/5;
                int x=f.x+.61f*f.radius*cosf(a),y=f.y+.61f*f.radius*sinf(a);
                if(light.water&&y>=164)continue;
                light.color=colors[(f.seed+j+1)%4];
                light.flash(x,y,age,4);
                petals(f,light,x,y,age,7,f.radius*2/5,14,a);
            }
        }else petals(f,light,f.x,f.y,u,f.kind,f.radius,f.kind==0?70:52,angle);
    }
}
static void drawStage(const FireStage &stage,float now,bool white,bool water,bool mirror,int style,bool themed=false){
    renderFire(stage.shells,stage.count,now,white,water,mirror,style,themed);
    if(stage.op<0||now<stage.start||now>=stage.end)return;
    float age=now-stage.start;
    // 专场编排的主色跟随卡片。全局烟花共用绘图函数，始终保持素材原色。
    constexpr unsigned card[]={0,1,2,3,4,12,13,8};
    FireLight light{rgb(252,185,65),rgb(20,198,255),white?rgb(112,38,97):uint16_t(65535),
                    white,water,mirror,int(age*24),themed&&unsigned(stage.op)<8?elementink::get(card[stage.op]):0};
    specialShow(light,stage,age);
}
#ifndef WORLDLIVE
static void fireworks(){
    const auto &g=view();
    drawStage(feature,t(),g.bg==4,g.bg<3,g.extra&&g.bg<3,g.style,true);
}

// 跨玩法烟花不占烟花专场的队列，也不借用鱼缸、农场或星海的计时。
static float globalTime;
static void clearGlobalFire(){overlay.clear();globalTime=0;}
static unsigned globalFire(unsigned kind,int x,int y){
    if(kind>=15)return 0;
    return overlay.pattern(kind,globalTime,bounded(x,0,W-1),bounded(y,0,H-1));
}
static void drawGlobalFire(float elapsed){
    if(overlay.end<=0)return;
    globalTime+=pond::limit(elapsed,0,.16f);
    if(globalTime>=overlay.end){
        clearGlobalFire();
        return;
    }
    bool water=data.mode==Fireworks&&view().bg<3;
    drawStage(overlay,globalTime,data.mode!=Fish&&view().bg==4,water,water&&view().extra,data.game[Fireworks].style);
}
#endif
