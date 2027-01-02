// 信仰之光。坐标对应 worldpack 的十幅画。建筑和造像是静态底图，动态层只画环境。
// 没有跨帧缓存。S3、C3 五个条带和两个浏览器入口在同一时刻得到相同的位置。
static void votive(const Mark &m,float phase,int a,Ink light,bool lotus,bool red){
    m.oval(0,0,16,3,0x361531,a/2);
    if(lotus){
        m.oval(0,-1,15,2,0x3b6462,a);
        m.oval(-5,-2,9,1,0x82b998,a);
        for(int j=-1;j<=1;++j){
            m.oval(j*8,-8,5,6,0xe54f75,a);
            m.oval(j*8,-9,4,4,0xffcbab,a);
        }
        m.oval(0,-9,9,3,amber,a);
    }else{
        m.oval(0,-2,10,3,0x8d4529,a);m.oval(0,-3,10,2,0xfac05a,a);
        m.box(-6,-19,6,-4,red?0xc83124:0xf2c58a,a);
        m.box(-4,-18,-3,-6,cream,a/2);m.box(4,-17,6,-5,0x632441,a/3);
        m.oval(0,-19,6,2,cream,a);
    }
    int y=lotus?-11:-21,dx=ir(2*sinf(7*phase));
    m.glow(0,y-4,22,light,a*4/5+ir(14*sinf(phase*9)));
    m.bar(0,y+2,0,y-2,0x6d3022,a);
    m.fan(dx,dx,y-10+ir(2*sinf(11*phase)),-3,3,y-3,amber,a);
    m.oval(0,y-3,3,5,amber,a);m.oval(0,y-3,2,3,0xfffbcb,a);
    if(lotus){
        for(int j=-1;j<=1;++j){
            m.fan(j*12-3,j*12+3,-10,j*4-3,j*4+3,-3,0xf97191,a);
            m.bar(j*12-2,-10,j*4-2,-4,0xffdfcb,a);
        }
        m.oval(0,-4,5,2,0xffb293,a);
        for(int j=0;j<5;++j){
            int x=ir(3*sinf(phase*3+j)),r=6-j;
            m.bar(x-r,4+3*j,x+r,4+3*j,j&1?light:0xff938e,a*(5-j)/8);
        }
    }
}
static void procession(float t,int bg,Ink c){
    if(bg==2){
        // 远端步道在 (135,87)，人越往前走，步幅、身高和间距越大。
        for(int i=0;i<5;++i){
            float d=cycle(t*.038f+.2f*i),z=d*d;
            int y=ir(93+195*z);
            float spread=i%3-1,span=33*spread-23;
            ActorPath path{135+4*spread+span*z,span};
            shopper(i,ir(path.x),y,ir(60+225*z),0,t*5+i*2,path.left(),-1);
        }
        return;
    }
    if(bg==3||bg==4){
        // 波纹分远中近三层，越接近岸边，可见的断续反光越长。
        for(int i=0;i<51;++i){
            float p=cycle(t*.12f+i*.396f);
            int y=ir(174+p*64),x=(73*i)%233+ir(5*sinf(t*1.7f+i));
            int r=ir((2+7*p)*(1+.53f*sinf(t*3+i)));
            Mark(x,y).bar(-r,0,r,0,i%3?c:white,ir(135*sinf(p*3.14159f)));
        }
        return;
    }
    if(bg==7)return;
    int groups=bg==0?4:bg==5||bg==8?1:2;
    for(int lane=0;lane<groups;lane++){
        int y=bg==0?165+14*lane:bg==8?205:bg==6?210+11*lane:186+19*lane;
        int scale=bg==0?102+34*lane:159+36*lane;
        int count=bg==0?5-lane:lane?1:2;
        for(int i=0;i<count;i++){
            float p=cycle(t*(.029f+lane*.007f)+(.32f*lane+.1f)+float(i)/count);
            ActorPath path{300*(lane%2?1-p:p)-31,lane%2?-1.f:1.f};
            int x=ir(path.x),k=(lane*3+i)%5;
            if(k==1||k==3)shopper(k,x+scale/17,y,scale*3/4,0,t*6.1f+i,path.left(),-1,true);
            shopper(k,x,y,scale,0,t*5.4f+i+lane,path.left(),-1);
            if(bg==9||bg==8||bg==5)Mark(x,y+3).oval(0,0,4,2,c,67);
        }
    }
}
static void faith(float t,int op,float age,unsigned mask,int bg,int style,bool extra,int tx=120,int ty=76){
    if(age<0||age>9)op=-1;
    if(op==7)return;
    bool lake=bg==3||bg==4,temple=bg==5||bg==6,church=bg>=7&&bg<=9;
    Ink light=style==1?0xffa233:style==2?0xb2dcff:bg==4?0x8bf5ff:church?0xffe6b8:0xffd67b;
    Ink tone=style==1?0xff6d32:style==2?0xcc96ff:church?0x9786ff:0xf87085;
    float w=op<0?0:pulse(age,9);
    Mark page(0,0);
    if(extra||op==4){
        // 光源由每幅画决定，彩窗在地面投出双色光斑。
        static constexpr uint8_t origins[][2]={{24,73},{178,30},{136,30},{45,79},{190,28},
            {119,46},{185,42},{120,77},{120,73},{128,132}};
        int x=bg<10?origins[bg][0]:120,y=bg<10?origins[bg][1]:40;
        if(op==4){x=tx;y=ty;}
        int gain=ir(72+19*sinf(t*1.8f)+(op==4?110*w:0));
        page.glow(x,y,ir(25+5*sinf(2*t)),light,gain);
        for(int j=-2;j<=2;++j){
            int a=120+j*55+ir(9*sinf(t*.54f+j));
            Ink tint=church&&(j&1)?tone:light;
            page.fan(x-1,x+1,y,a-19,a+19,239,tint,gain/6);
            if(bg==8||bg==5||bg==9)for(int r=1;r<6;r++){
                int cx=120+(a-120)*(r+2)/7,h=184+2*r+r*r;
                page.oval(cx,h,6+3*r,1+r/3,tint,gain/2);
            }
        }
        if(op==4)for(int i=0;i<24;i++){
            float a=t*.4f+i*.2618f;
            int r=ir(25+71*cycle(age*.35f));
            glint(x+ir(r*cosf(a)),y+ir(r*sinf(a)),3,light,ir(w*222));
        }
    }
    if(mask&2||op==5){
        for(int i=0;i<(op==5?9:3);i++){
            float p=cycle(t*(op==5?.106f:.023f)+.362f*i);
            int x=ir(-57+354*p),y=(bg==1?78:18)+i*9+ir(5*sinf(t*.6f+i));
            int alpha=op==5?ir(w*75):40;
            Mark m(x,y,176+(i%3)*35);
            for(int j=0;j<5;++j)m.oval(-33+17*j,-ir(4*sinf(i+j+t)),24,2+j%3,white,alpha);
            m.bar(-42,6,26,6,light,alpha);
        }
    }
    if(extra&&bg<10)procession(t,bg,light);
    if(mask&4||op==2)for(int i=0;i<(op==2?11:3);i++){
        float p=op==2?(age-.19f*i)*.145f:cycle(t*.057f+.09f*i);
        if(p<0||p>1)continue;
        int x=ir(-24+288*p),y=ir(32+5*i+12*sinf(p*5+i*.8f));
        if(op==2){
            // 从触点升起后向两翼分飞。
            x=ir(tx+(i%2?268-tx:-tx-28)*p+10*sinf(i*2));
            y=ir(y+(ty-y)*(1-p)*(1-p));
        }else if(x>78&&x<160)y-=ir(23*sinf((x-78)*.0383f));
        flight(x,y,op==2?110+i%3*25:97-i*12,t*6.3f+i,false,0,op==2&&!(i%2),white);
    }
    if(mask&8||op==1){
        int count=op==1?8:lake?4:2;
        for(int i=0;i<count;i++){
            int j=i/2,x=i%2?219-26*j:21+26*j,y=232-11*j;
            int size=224-29*j;
            if(lake){
                float p=cycle(t*.031f+i*.383f);
                x=ir(-20+280*p);y=183+6*i+ir(1.5f*sinf(2*t+i));size=150+i*15;
            }
            int alpha=i<(lake?4:2)&&(mask&8)?255:ir(252*ease((age-.3f*i)*2)*ease(9-age));
            if(alpha>0)votive(Mark(x,y,size),t+2.41f*i,alpha,light,lake||temple,bg<=2);
        }
    }
    if(mask&1||op==0){
        for(int i=0;i<(op==0?53:20);i++){
            float p=cycle(t*(.048f+i%7*.006f)+i*.412f);
            int x=ir(12+(i*97)%213+9*sinf(t*.94f+i)),y=ir(244-240*p);
            if(op==0){
                p=cycle(age*.129f+.338f*i);
                x=ir(tx+(i%2?1:-1)*(8+77*sinf(p*2.74f))+7*sinf(i*4+t));
                y=ir(ty*(1-p)+(1-p)*(1-p)*(225-ty));
            }
            if(bg>=3&&bg<9&&abs(120-x)<40&&y<149)continue;
            int a=ir(235*sinf(p*3.14159f)*(.76f+.24f*cosf(i+t*3)));
            Mark(x,y).glow(0,0,(i%5==0?7:3),i%4?light:tone,a);
        }
    }
    if(mask&16||op==3)drift(t,op==3?55:10,bg==6?0xffb129:cream,bg==6?0xcf3323:tone);
    if(mask&32||op==6)for(int i=0;i<(op==6?38:11);++i){
        float f=unit(sinf(t*2+i*.49f));int x=(13+i*83)%234,y=(11+i*31)%203;
        if(abs(x-120)>41||y>136)glint(x,y,ir(f*5)+1,i&1?light:white,ir(f*250));
    }
}
