#pragma once
// 在 worldink 内引入。体型、花色和步态共享一套骨架，落脚点在局部坐标 y=32。
// 仅保留上一帧位置用于点按和分段输出，背景和动作切换不分配图像缓存。
struct PetCoat { Ink fur,lit,patch,bib,iris; };
static constexpr PetCoat petCoats[]={
    {0xef9438,0xffb94b,0xbb501c,0xffedc8,0x52c89e}, // 橘猫
    {0xf9f0df,white,0x31344b,white,0xa5cd57},
    {0xf8dec4,0xfff1d5,0xdf7627,white,0x96ca83},
    {0x687ca5,0x9bacca,0x465776,0xbdcce2,amber},
    {0xe7cab2,0xffecd1,0x785454,white,sky},
    {0x353452,0x48496b,0x222039,0x62618a,0xfdd346},
    {0xdd6c20,0xfaa039,0xa03b18,0xffedc8,0xbe702d}, // 柴犬
    {0xe59735,0xffbd4e,0xc06d23,0xffe19c,0xb5602c},
    {0x2f3346,0x464863,0x202239,0xfff8eb,0xb97845},
    {0xde7826,0xf6a237,0xc7581e,0xffefe3,0x9d4b27},
    {0x5a668b,0x8298b6,0x353857,white,0x78e6ff},
    {0xbb673b,0xda8450,0x883c2e,0xffc88a,0x9a5738},
    {0xffede3,white,0x242439,white,0xaf5829},
    {0xe4e4e8,white,0xc4cad8,white,0x744135}
};
static void kittenOrPup(const Mark &m,int k,float t,float stride,float pace,float rest,
                        float nod,float roll,float joy,float yaw,bool shut){
    const auto &c=petCoats[k];
    const bool dog=k>=6,fluff=k==11||k==13||k==4,drop=k==7||k==8||k==11||k==12;
    const Ink rim=k==3||k==10||k==13?0x354054:0x452638;
    const float drive=pace*yaw,swingX=cosf(stride),swingY=sinf(stride);
    const int side=ir(drive*10),bounce=ir(2*pace*fabsf(swingX));
    const int cx=-2-side/3,cy=8-bounce+ir(8*rest+4*roll)+(k==9?4:0);
    const int hx=side+ir(yaw*(3*sinf(t*1.82f)+7*rest-17*roll));
    const int hy=-10-bounce+ir(21*rest+21*roll+6*nod+1.3f*sinf(t*2.6f));
    const int reach=16+side/2+(k==9?3:0)+ir(3*rest);
    // 尾根跟着重心，末端滞后。柴犬和萨摩耶保留卷尾，贵宾有绒球。
    const float wag=t*(dog?6.1f:2.9f);
    const float start=sinf(wag),tip=sinf(wag-1.92f);
    int8_t tailX[10],tailY[10],radius[10];
    for(int i=0;i<=9;i++){
        float d=i/9.f;
        int x=cx-reach+4-i*2+ir((k==6||k==13?1.22f:.15f)*i*unit((i-5)*.25f)*1.5f);
        x=ir(yaw*x+(1-yaw)*cx);
        int y=cy-ir(yaw*(i*(1.6f+(.73f+joy*.4f)*(start+(tip-start)*d))*(1-rest)+i*i*.09f));
        int r=k==11&&i>7?7:dog?5:4;
        tailX[i]=x;tailY[i]=y;radius[i]=r;
        m.disk(x,y,r+1,rim);
    }
    for(int i=0;i<=9;i++)
        m.disk(tailX[i],tailY[i],radius[i],i>6&&k!=5?c.bib:k==0&&i%3==1?c.patch:c.fur);
    if(yaw>.35f)m.disk(tailX[9]-1,tailY[9]-1,2,k==5?c.lit:white,155);
    // 对角两腿交替。落地时脚掌贴地，离地才弯曲。
    for(int layer=0;layer<2;layer++){
        for(int j=-1;j<=1;j+=2){
            int sign=layer?j:-j;
            const float swing=swingY*sign;
            const int root=cx+j*(9+side/3)+(layer?-3:3);
            int x=root+ir(-drive*swingX*sign*7+j*rest*5+roll*3);
            int y=29-ir(pace*unit(swing)*8+roll*(34+4*sign*sinf(t*9)));
            int top=cy+4;
            const Ink coat=layer?c.fur:c.patch;
            if(y<top){int z=top;top=y;y=z;}
            int left=x<root?x:root,right=x>root?x:root;
            m.fan(root-5,root+5,top,x-5,x+5,y,rim);
            m.fan(root-4,root+4,top,x-4,x+4,y,coat);
            if(layer&&k!=5)m.bar(left-2,top,right-2,y,c.lit);
            int py=roll>.5f?top:y;
            m.oval(x+1,py,6,4,rim);m.oval(x+1,py-1,5,4,c.bib);
            if(roll>.45f)m.oval(x+1,py-1,3,2,0xff9e98);
            else m.bar(x,py,x,py+2,c.patch,140);
        }
        if(layer)break;
        m.oval(cx,cy,reach+1,15,rim);m.oval(cx,cy-1,reach,14,c.fur);
        m.oval(cx,cy-4,reach-2,9,c.lit);
        if(k==1||k==2||k==12){
            m.oval(cx-reach/2,cy-4,7,8,c.patch);
            m.disk(cx+5,cy+5,4,k==2?0x3a2936:c.patch);
            if(k==12)m.disk(cx-reach+4,cy+3,3,c.patch);
        }
        if(k==0||k==3)for(int l=0;l<3;l++)
            m.fan(cx-reach+5+l*5,cx-reach+8+l*5,cy-9,cx-reach+7+l*5,cx-reach+7+l*5,cy,c.patch);
        m.oval(cx+4,cy+6-ir(6*roll),11+side/2,8,c.bib);
        if(fluff)for(int j=-1;j<=1;j+=2)m.disk(cx+j*(reach-2),cy+5,5,c.fur);
    }
    int collar=hy+17-ir(rest*6+roll*6);
    m.oval(hx,collar,12,4,rim);
    m.oval(hx,collar,11,3,k%2?0x20bfaf:0xde3852);
    m.disk(hx+side/2,collar+3,3,0xb25021);m.disk(hx+side/2,collar+2,2,0xffce4c);
    m.pin(hx+side/2-1,collar+1,white);
    Mark face(m.px(hx),m.py(hy),m.s,m.style,m.dir<0);
    face.tilt=m.dir*ir((15+joy*39)*sinf(t*2.25f)+roll*63);
    for(int j=-1;j<=1;j+=2){
        const int a=j*14,x=j*(k==9?22:19),y=-23-ir(1.6f*sinf(t*3+j)+pace*2)+(k==9?-4:0);
        Ink ear=k==1||k==4||k==12||(k==2&&j==1)?(k==2?0x34304a:c.patch):c.fur;
        if(drop){
            int ex=x+j*(2+bounce);
            face.oval(ex,0,8,15,rim);face.oval(ex,0,7,14,c.patch);
            face.oval(ex+j*3,-2,2,8,c.lit,114);
            if(k==11)for(int z=0;z<3;z++)face.disk(ex+j*3,-5+z*7,5,c.patch);
        }else{
            face.fan(x-2,x+2,y,a-8,a+8,-4,rim);
            face.fan(x-1,x+1,y+2,a-7,a+7,-5,ear);
            face.fan(x-j*2,x-j*2,y+5,a-4,a+4,-7,0xfa9694);
        }
    }
    face.oval(0,0,22,18,rim);face.oval(0,0,21,17,c.fur);
    face.oval(0,-3,20,14,c.lit);
    if(fluff)for(int j=-1;j<=1;j+=2){
        face.oval(17*j,4,6,8,c.lit);
        face.disk(12*j,-11,7,c.lit);face.disk(5*j,-15,6,c.lit);
    }
    if(k==1||k==2||k==4||k==12){
        face.oval(-10,-6,10,11,c.patch);
        if(k!=12)face.oval(11,-6,9,10,k==2?0x383048:c.patch);
        else {face.disk(13,-10,4,c.patch);face.disk(15,3,3,c.patch);}
    }
    if(k==0||k==3||k==5)for(int j=-1;j<=1;j++)
        face.fan(j*6-2,j*6+2,-15,j*5,j*5,-7+j*j*-2,c.patch);
    if(k==4||k==8||k==9||k==10)face.fan(-2,2,-15,-7,7,8,c.bib);
    int gaze=side/3;
    if(k==6||k==9||k==10||k==13)for(int j=-1;j<=1;j+=2){
        face.oval(j*10,7,10,7,c.bib);
        face.oval(j*9,-7,4,2,c.bib);
    }
    if(dog)face.oval(gaze,8,12,8,c.bib);
    for(int j=-1;j<=1;j+=2){
        int ex=gaze+9*j;
        int ey=ir(6*roll)-1;
        if(shut||joy>.6f){
            face.bar(ex-4,ey+1,ex,ey-1,coal);face.bar(ex,ey-1,ex+4,ey+1,coal);
            face.bar(ex-3,ey+1,ex+3,ey+1,coal);
        }else{
            face.oval(ex,ey,5,6,0x382539);face.disk(ex,ey,4,c.iris);
            face.oval(ex,ey-1,3,4,coal);face.disk(ex-1,ey-2,1,white);face.pin(ex+2,ey+1,white);
        }
        face.oval(ex+j*5,6,4,2,0xf7888d,175);
        if(!dog)for(int z=0;z<2;z++)face.bar(j*13,7+z*2,j*25,5+z*7,k==5?cream:rim,210);
    }
    int mouth=8-ir(12*roll);
    if(joy>.45f||(!shut&&dog&&sinf(t*.8f)>.1f)){
        face.oval(gaze,mouth+3,5,4,0x56212a);
        face.oval(gaze,mouth+5,3,3,0xfc677c);
    }
    for(int j=-1;j<=1;j+=2){
        face.oval(gaze+j*4,mouth,5,4,c.bib);
        face.bar(gaze,mouth,gaze+j*3,mouth+2,rim);
        face.bar(gaze+j*3,mouth+2,gaze+j*5,mouth+1,rim);
    }
    face.oval(gaze,mouth-2,dog?4:3,2,dog?coal:0x8c3843);
    face.bar(gaze-1,mouth-3,gaze+1,mouth-3,dog?0x9aa5b2:0xffaba6);
}

struct PetPose {
    int16_t x,y,w,ground;
    int8_t kind,facing;
    float step,pace,rest,nod,roll,joy,yaw;
};
static PetPose petLayouts[18];
static int petActors;
static int petHit(int x,int y){
    for(int i=petActors-1;i>=0;--i){
        const auto &p=petLayouts[i];
        int dx=x-p.x,dy=y-p.y;
        int r=p.w*2/5;
        if(abs(dx)>r||abs(dy)>r)continue;
        // 从前向后按身体轮廓判断，允许从前景两侧的空隙点到后面的伙伴。
        if(4*dx*dx+3*dy*dy<=4*r*r)return p.kind;
    }
    return -1;
}
static void petModel(int k,int x,int y,int w,int style,bool flip,float now,
                     float step,float pace,float rest,float nod,float roll,float joy,float yaw=1.f){
    Mark m(x,y,ir(w*3.2f),style==2?3:style,flip);
    const float t=now+k*1.47f;
    bool shut=rest>.72f||cycle(t*.257f)<.034f;
    if(k<14){kittenOrPup(m,k,t,step,pace,rest,nod,roll,joy,yaw,shut);return;}
    m.tilt=m.dir*ir(14*sinf(t*3)+roll*104-31*pace);
    m.y+=m.len(ir(2*sinf(t*3)+4*nod));
    if(k==14)parrot(m,t,shut,pace);
    if(k==15)bunny(m,t,shut);
    if(k==16)snake(m,t,shut);
    if(k==17)hamster(m,t,shut);
}
static void pet(int k,int x,int y,int w,int h,int style,bool flip,int turn,float now){
    if(unsigned(k)>=18)return;
    petModel(k,x,y,w,style,flip,now,0,0,h*10<w*8,0,turn/360.f,0);
}
static void petBreeze(float now,int bg){
    // 室内窗前的琉璃风铃，室外访花的蝴蝶。纯色背景两者皆可见。
    if(bg==0||bg==2||bg>=6){
        Mark bell(203,28);
        int x=ir(5*sinf(now*2));
        bell.bar(0,-28,x,-9,cream);bell.bar(x,-9,x*2,18,cream);
        bell.oval(x,0,11,11,0x3d7c94,170);bell.oval(x,-2,9,9,0x8cebe1,181);
        bell.oval(x,8,10,3,0x20608b);bell.oval(x,7,10,2,teal);
        bell.oval(x-4,-4,2,4,white);bell.disk(x,11,3,amber);
        bell.fan(x*2-3,x*2+4,16,x*3-3,x*3+4,34,0xef695f);
        bell.bar(x*2,19,x*3,30,cream);
    }
    if(bg!=0&&bg!=2){
        for(int j=0;j<2;j++){
            float p=now*(.71f+.13f*j)+j*4;
            Mark b(120+ir(94*sinf(p)),65+ir(29*cosf(p*1.47f)+8*sinf(now*2)));
            b.tilt=ir(85*cosf(p));
            int r=ir(2+4*fabsf(sinf(now*10+j)));
            for(int s=-1;s<=1;s+=2){
                b.oval(s*r,-2,r,6,0x3a2340);b.oval(s*r,-3,r-1,4,j?0xffca4d:sky);
                b.disk(s*r,4,r/2+1,j?0xff7b3c:0x448bfa);
                b.pin(s*r,-5,white);
            }
            b.box(-1,-4,0,4,coal);
        }
    }
}
// 每只伙伴有自己的进出时刻、拐点和停留时长。只用游戏时钟推导轨迹，
// 跳帧、重新打开网页或 C3 分条绘制都不消耗随机数，也不需要积累步数。
static unsigned petSeed(unsigned n){
    n^=n>>16;n*=0x7feb352du;n^=n>>15;n*=0x846ca68bu;
    return n^(n>>16);
}
struct PetWalk {
    float x,depth,speed,step,yaw,nod;
    int facing;
};
static PetWalk petWalk(float now,unsigned seed,int i,int count,int nearWidth){
    // 最先选中的两只错开半程，轮流进场，其余伙伴快慢各异。
    const bool solo=count==1;
    const float rate=solo?.089f:i<2?.060f:.048f+(seed&7)*.0031f;
    float stamp=now*rate+(i<2?.18f+.5f*i:.25f+i*.618034f+((seed>>8)&63)*.002f);
    float lap=floorf(stamp),u=stamp-lap;
    unsigned visit=unsigned(int(lap)),key=petSeed(seed+visit*0x9e3779b9u);
    // 相邻两程共用屏外端点，换向时先走出画面。伙伴多时有的在外面多逗留片刻。
    unsigned a=petSeed(seed+visit),b=petSeed(seed+visit+1);
    int left=(visit&1)^((petSeed(seed+(visit>>1))>>27)&1);
    int right=(visit&1)?int((petSeed(seed+((visit+1)>>1))>>27)&1):1-left;
    if(i<2){int hand=(petSeed(seed)>>27)&1;left^=hand;right^=hand;}
    float margin=nearWidth*.61f+3;
    float ax=left?240+margin:-margin,bx=right?240+margin:-margin;
    float az=.035f+(a&255)*.00362f,bz=.035f+(b&255)*.00362f;
    float mx=60.f+((key>>8)&127)*.95f;
    if(left==right)mx=left?47+(key&63):193-(key&63);
    float mz=az>.5f?.05f+(key&127)*.0029f:.58f+(key&127)*.0029f;
    if(solo){
        // 单养时沿边缘回头，镜头里始终留着这位伙伴。
        left=visit&1;right=1-left;
        float border=nearWidth*.395f;
        ax=left?240-border:border;bx=240-ax;
        mx=95+(key&63)*.8f;
    }else if(i>=2){
        float wait=(count>9?.21f:count>5?.10f:.035f)*(.25f+((key>>24)&255)*.00294f);
        u=unit((u-wait)/(1.f-2*wait));
    }
    // 沿曲线走近或走远，到地面上的兴趣点时减速、嗅探，再继续走或折返。
    float da=fabsf(mx-ax),db=fabsf(bx-mx);
    float halt=.045f+((key>>16)&31)*.0034f;
    float stop=(1-halt)*da/(da+db);
    bool first=u<stop+halt*.5f;
    float f=first?unit(u/stop):unit((1-u)/(1-stop-halt));
    float q=f+f*f*(1-f),speed=unit((1-f)*(1+3*f));
    if(solo){q=f*f*(3-2*f);speed=4*f*(1-f);}
    float edgeX=first?ax:bx,edgeZ=first?az:bz;
    float depth=edgeZ+(mz-edgeZ)*q+q*(1-q)*(((key>>21)&7)-3.5f)*.092f;
    int facing=first?(left?-1:1):(right?1:-1);
    float turn=left==right?unit(fabsf(u-stop-halt*.5f)*14):1;
    if(solo)turn=unit(f*3.f);
    float walk=first?da*q:da+db*(1-q);
    float step=(seed&63)+walk*(24.f/nearWidth);
    float sniff=speed<1?(1-speed)*unit(sinf(now*5+i)):0;
    return {edgeX+(mx-edgeX)*q,unit(depth),speed,step,turn,sniff,facing};
}
static void petArrange(float now,int op,float age,unsigned mask,int tx,int ty,int target,int bg){
    mask&=0x3ffffu;
    int n=__builtin_popcount(mask);
    // 书房木地板、庭院石路、阁楼地毯、草地、海滩和营地的地平线各不相同。
    static constexpr int horizon[]={162,155,154,128,151,139,133,133,133};
    const int back=horizon[bounded(bg,0,8)];
    const int width=n==1?129:n==2?107:n<5?88:n<8?74:n<11?64:n<=14?57:49;
    float react=op<0?0:ease(age*.94f)*ease((5.f-age)*.88f);
    int16_t trackX[18],trackY[18];
    petActors=0;
    for(int k=0;k<18;++k)if(mask&(1u<<k)){
        const int i=petActors++;
        unsigned seed=petSeed(0x51cb12a7u+(k+1)*0x1ef3du+(bg+1)*733u);
        int nearWidth=width;
        if(k==14||k==15)nearWidth=width*4/5;
        if(k==16||k==17)nearWidth=width*3/4;
        if(k==7||k==10||k==13)nearWidth+=width/15;
        PetWalk route=petWalk(now,seed,i,n,nearWidth);
        float x=route.x,depth=route.depth,step=route.step;
        float pace=route.speed,yaw=route.yaw,rest=0,nod=route.nod,roll=0,joy=0;
        int face=route.facing,jump=0;
        const bool petting=op==1&&(target<0||target==k);
        float size=nearWidth*(.51f+.49f*depth);
        if(op>=0&&(op!=1||petting)){
            // 以事件发生时的位置为起点。单独抚摸时其余伙伴照常散步。
            PetWalk from=(op==0||op==7)?route:petWalk(now-age,seed,i,n,nearWidth);
            float goal=from.x,z=from.depth;
            float group=n==1?0:2.f*(i+.5f)/n-1;
            float look=120;
            float moving=0;
            if(op==0){
                // 沿着食盆两侧围拢。
                float side=i&1?1.f:-1.f;
                float range=n==1?0:28+(i/2)*10;
                goal=120+side*range;
                z=n<=2?.76f:.87f-(i%3)*.24f;
                nod=react*unit(sinf(age*9-k));joy=nod;
            }else if(petting){
                goal=bounded(ir(goal),35,205);
                joy=react;nod=.65f*react*sinf(age*6);
                jump=ir(9*react*unit(sinf(age*6)));
            }else if(op==4||op==5){
                int pad=ir(nearWidth*.36f);
                goal=bounded(ir(goal),pad,239-pad);
                if(op==4)rest=react;
                else{
                    roll=react*(.5f-.5f*cosf(age*3.15f-.2f*i));
                    goal+=roll*size*.12f;joy=roll;
                }
            }else if(op==7){
                // 合影才面向镜头聚拢，大合影前后错位，给每只伙伴留出脸的位置。
                int rows=n<=3?1:n<=8?2:3;
                int cols=(n+rows-1)/rows,row=i/cols,col=i%cols,across=bounded(n-row*cols,1,cols);
                float offset=(col+.5f)*2/across-1;
                goal=120+offset*110;
                z=rows==1?.78f-.23f*fabsf(offset):(.9f*row/(rows-1))+.04f;
                if(rows>1&&row!=rows-1&&across==cols)goal+=7;
                nearWidth+=ir((bounded(224/cols,30,nearWidth)-nearWidth)*react);
                joy=react;
            }else{
                // 逗玩、抛球与追光按距离分散追逐，召集时围到落点，避免全部压在一点。
                look=tx;
                goal=tx+group*(n<=3?62:98);
                if(op==8){
                    float level=unit((ty+size*.34f-back)/(231-back));
                    z=n==1?level:unit(.65f*level+.35f*from.depth+(i%3-1)*.14f);
                    float spread=n<3?55:87;
                    if(n>1)goal=bounded(tx,68,172)+group*spread;
                }else{
                    goal=.72f*goal+.28f*120;
                    z=.14f+.77f*from.depth;
                    moving=1;joy=react*unit(sinf(age*4+k));
                    jump=ir((op==2?26:op==3?15:9)*react*unit(sinf(age*7+k)));
                }
                int pad=ir(nearWidth*.4f);
                goal=bounded(ir(goal),pad,239-pad);
            }
            x+=(goal-x)*react;depth+=(z-depth)*react;
            if(react>.04f){
                float direction=look-x;
                if(react<.88f)direction=age<2?goal-route.x:route.x-goal;
                face=direction<0?-1:1;
                yaw=unit(fabsf(direction)*.08f);
                moving=unit(moving+fabsf(goal-route.x)*.04f*4*react*(1-react));
                pace+=(moving-pace)*react;
                step=now*9.8f+i;
            }
            size=nearWidth*(.51f+.49f*depth);
        }
        // 在同一小片地面相遇时稍微让开。位移随相距变近而连续变化，
        // 不用上一帧的速度，错过几帧也不会发生碰撞反馈抖动。
        trackX[i]=ir(x);trackY[i]=ir(back+depth*(231-back));
        if(i&&op!=7&&x>-10&&x<250){
            float dx=0,dz=0;
            for(int j=0;j<i;++j){
                float gap=x-trackX[j];
                if(fabsf(gap)>54)continue;
                float height=back+depth*(231-back)-trackY[j];
                if(fabsf(height)>36)continue;
                float weight=(1-fabsf(gap)/54)*(1-fabsf(height)/36);
                dx+=gap*weight*.51f;
                dz+=height*weight*.014f;
            }
            float edge=unit((x+10)/30)*unit((250-x)/30);
            x+=edge*(unit(.5f+dx/24)*24-12);
            depth=unit(depth+edge*(unit(.5f+dz*4)*.25f-.125f));
            size=nearWidth*(.51f+.49f*depth);
        }
        if(k==14){
            float fly=pace*(1-rest);
            jump+=ir((40+12*sinf(now*3))*fly);
        }else if(k==15||k==17)jump+=ir((k==15?10:4)*pace*unit(sinf(step)));
        int ground=ir(back+depth*(231-back)),w=ir(size);
        int y=ground-w*2/5-jump;
        int at=i;
        while(at>0&&petLayouts[at-1].ground>ground){
            petLayouts[at]=petLayouts[at-1];--at;
        }
        petLayouts[at]={int16_t(ir(x)),int16_t(y),int16_t(w),int16_t(ground),int8_t(k),int8_t(face),
                        step,pace,rest,nod,roll,joy,yaw};
    }
}
static void petScene(float now,int op,float age,unsigned mask,int bg,int style,bool extra,
                     int aimX,int aimY,int target=-1){
    if(age<0||age>=5)op=-1;
    if(extra)petBreeze(now,bg);
    int tx=aimX,ty=aimY;
    if(op==2){tx=120+ir(82*sinf(age*2.1f));ty=82+ir(29*sinf(age*4));}
    if(op==3){
        tx=120-ir(92*cosf(age*1.31f));
        ty=202-ir((64-7*age)*fabsf(sinf(age*4.6f)));
    }
    if(op==6){tx=120+ir(96*sinf(age*2.9f));ty=159+ir(57*sinf(age*4.1f));}
#ifdef CYBERBOX_C3
    if(!frameTop)
#endif
    petArrange(now,op,age,mask,tx,ty,target,bg);
    // 先绘制贴地阴影，再按落脚点由远到近绘制；影子不会盖到后方伙伴的脸上。
    for(int i=0;i<petActors;++i){
        const auto &p=petLayouts[i];
        if(p.x+p.w/2<0||p.x-p.w/2>=W)continue;
        Mark ground(p.x,p.ground,ir(p.w*3.2f));
        ground.oval(0,0,31,5,0x241736,50);
        int lift=p.ground-p.y-p.w*2/5;
        if(lift<24)ground.oval(0,-1,22,3,0x20172c,72-lift*3);
    }
    for(int i=0;i<petActors;++i){
        const auto &p=petLayouts[i];
        int x=p.x,y=p.y,w=p.w;
        int edge=w*3/5+3;
        if(x+edge<0||x-edge>=W)continue;
#ifdef CYBERBOX_C3
        if(y+w<frameTop||y-w-36>=frameTop+frameRows)continue;
#endif
        petModel(p.kind,x,y,w,style,p.facing<0,now,p.step,p.pace,p.rest,p.nod,p.roll,p.joy,p.yaw);
        if(op==5){
            for(int j=0;j<3;j++){
                float rad=j*2.0944f+age*4;
                glint(x+ir(w*.42f*cosf(rad)),y-w/5+ir(w*.13f*sinf(rad)),3,0xffff9c,238);
            }
        }
        if(op==4){
            for(int q=0;q<2;q++){
                Mark z(x+(q*9+12)*p.facing,y-w/3-q*10-ir(3*sinf(now*2+q)));
                z.bar(0,0,6,0,white);z.bar(6,0,0,6,white);z.bar(0,6,6,6,white);
            }
        }
        if(op==1&&(target<0||target==p.kind)){
            float lift=cycle(age*1.27f+i*.13f);
            Mark h(x+ir(7*sinf(age*5)),y-w*2/5-ir(24*lift),ir(256*(1-lift*.6f)));
            h.disk(-3,0,4,rose);h.disk(3,0,4,rose);h.fan(-7,7,1,0,0,8,rose);h.disk(-4,-2,1,white);
        }
    }
    Mark toy(tx,ty);
    if(op==0){
        Mark dish(120,214);
        dish.oval(0,8,25,4,coal,105);
        dish.fan(-20,20,-4,-16,16,9,0x7d2636);dish.fan(-19,19,-4,-15,15,7,rose);
        dish.oval(0,-4,20,6,cream);dish.oval(0,-4,17,4,0x722f27);
        for(int j=0;j<13;++j){
            int yy=-5-j%4-ir(42*unit(1-age*2+j*.13f));
            dish.disk(j*13%29-14,yy,3,j%2?0xd67435:0xffad49);
        }
        dish.disk(0,4,2,white);
    }else if(op==2){
        toy.bar(0,-10,193-tx,-ty,cream);
        toy.tilt=ir(63*sinf(age*9));
        for(int j=-1;j<=1;j++){
            int xx=j*7;toy.oval(xx,0,4,11,j<0?sky:j?amber:rose);
            toy.bar(xx,7,xx,-6,cream);toy.bar(xx,-6,0,-11,cream);
        }
        toy.disk(0,-11,4,amber);
    }else if(op==3){
        toy.oval(0,214-ty,13,3,coal,90);
        toy.disk(0,0,12,0xa1333b);toy.disk(0,-1,11,0xfd5d45);
        toy.tilt=ir(103*sinf(age*9));toy.oval(0,0,10,3,cream);toy.disk(-4,-6,2,white);
    }else if(op==6){
        toy.glow(0,0,16,0xff1211,255);toy.disk(0,0,4,rose);toy.disk(0,0,2,white);
    }else if(op==7){
        if(age>.95f&&age<1.25f)Mark(0,0).box(0,0,239,239,white,ir((1.25f-age)*700));
        for(int j=0;j<4;j++){
            Mark corner(j%2?226:13,j/2?226:13);
            corner.bar(0,0,j%2?-17:17,0,white);corner.bar(0,0,0,j/2?-17:17,white);
        }
    }
}
