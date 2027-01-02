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
    const bool dog=k>=6,fluff=k==4||k==11||k==13,drop=k==7||k==8||k==11||k==12;
    const Ink edge=k==3||k==10||k==13?0x28324a:0x4a2b2b;
    // 行走时展开侧身，合影、转向和停步时肩胯收拢，脸转向观众。
    const float side=pace*yaw*(1-rest);
    const int span=ir(10*side),bob=ir(2*pace*cosf(stride*2));
    const int cx=-span/3,cy=(k==9?10:4)+bob+ir(12*rest+6*roll);
    const int length=13+span+(k==9?2:0),depth=fluff?13:11;
    const int hx=ir(19*side+2*yaw*sinf(t*1.8f)-12*roll);
    const int hy=-11+bob+ir(19*rest+20*roll+10*nod+sinf(t*2.6f));
    // 尾巴从后腰连续伸出，尾尖滞后。猫尾细长，柴犬、萨摩耶的尾尖回卷。
    const float wag=t*(dog?6.f:2.7f);
    int tx=cx-length+3,ty=cy-4;
    for(int i=1;i<=7;i++){
        int bend=(k==6||k==13)?i-5:0;
        tx+=bend-ir(yaw*(i<4?3:0)+sinf(wag-i*.34f)*(1+joy));
        ty-=ir((dog?2.f:3.f)*(1-rest)-2*rest);
        m.disk(tx,ty,k==11&&i==7?6:dog?4:3,i>5&&k!=5?c.bib:c.fur);
    }
    // 借用草原的前后腿相位和关节画法。先远腿、再身体、最后近腿。
    for(int nearLeg=0;nearLeg<2;nearLeg++){
        for(int fore=-1;fore<=1;fore+=2){
            const float phase=stride+nearLeg*3.14159f+fore*.7854f;
            const int root=cx+fore*(7+span)+(nearLeg?-2:2);
            const int dx=ir(side*7*ActorPath::stride(cosf(phase))+fore*rest*5);
            const int foot=root+dx,ground=30-ir(7*pace*unit(sinf(phase))+roll*(33+fore*4));
            const int knee=root+dx/2-fore*(2+ir(2*pace)),mid=(cy+ground)/2;
            const Ink leg=nearLeg?c.fur:c.patch;
            m.oval(root,cy+3,5,7,leg);
            for(int i=-2;i<=2;i++){
                const Ink shade=i==-2?c.patch:leg;
                m.bar(root+i,cy+4,knee+i,mid,shade);
                m.bar(knee+i,mid,foot+i,ground,shade);
            }
            m.oval(foot+1,ground,4,2,roll>.6f?0xee9d91:c.bib);
        }
        if(nearLeg)break;
        m.oval(cx,cy,length,depth,c.patch);
        m.oval(cx,cy-2,length,depth-1,c.fur);
        m.oval(cx,cy-6,length-3,5,c.lit);
        if(k==0||k==3)for(int j=-1;j<=1;j++)
            m.fan(cx+j*6-2,cx+j*6+2,cy-10,cx+j*6,cx+j*6,cy-2,c.patch);
        if(k==1||k==2||k==8||k==12)m.oval(cx-6,cy-4,6,7,c.patch);
        m.oval(cx+3,cy+6,length-6,4,c.bib);
        m.oval(hx-3,cy-4,9,12,c.fur);
        m.oval(hx+2,cy-2,6,10,c.bib);
    }
    // 脸随步态略微侧转，远眼和远耳按透视收窄。保留各品种的斑纹、耳型和项圈。
    const int shift=ir(6*side);
    Mark face(m.px(hx),m.py(hy),m.s*(24-shift)/24,m.style,m.dir<0);
    face.tilt=m.dir*ir((12+joy*27)*sinf(t*2.25f)+roll*66);
    face.oval(0,13,10,3,k%2?0x189b90:0xb33141);
    face.disk(shift,16,2,amber);
    for(int j=-1;j<=1;j+=2){
        int x=j*12,y=(k==9?-23:-19)+bob;
        if(drop){
            face.oval(x,0,6,12,c.patch);
            face.oval(x+j*3,-2,2,7,c.fur);
        }else{
            face.fan(x-1,x+1,y,x-7,x+6,-3,c.fur);
            face.fan(x,x,y+3,x-4,x+3,-6,0xf19287);
        }
    }
    face.oval(0,0,fluff?18:16,14,c.fur);
    face.oval(0,-4,14,9,c.lit);
    if(k==1||k==2||k==4||k==12)face.oval(-7,-4,8,9,c.patch);
    if(k==2||k==4||k==10)face.oval(8,-5,6,8,k==2?edge:c.patch);
    if(k==0||k==3||k==5)for(int j=-1;j<=1;j++)
        face.fan(j*4-1,j*4+2,-12,j*4,j*4,-6,c.patch);
    if(k==8||k==9||k==10||k==13)face.fan(0,1,-12,-5,6,7,c.bib);
    for(int j=-1;j<=1;j+=2){
        int ex=shift+j*7;
        if(shut||joy>.6f){
            face.bar(ex-3,1,ex,-1,edge);face.bar(ex,-1,ex+3,1,edge);
        }else{
            face.oval(ex,0,j>0?3-shift/4:3,4,c.iris);
            face.disk(ex,0,2,coal);face.pin(ex-1,-1,white);
        }
        if(!dog)face.bar(shift+j*6,7,j*18,9,c.bib);
    }
    const int nose=shift*2;
    if(joy>.3f)face.oval(nose,11,3,4,rose);
    face.oval(nose,7,dog?9:7,5,c.bib);
    face.oval(nose,5,dog?4:2,2,dog?coal:0xa45552);
    face.bar(nose-3,9,nose,8,edge);face.bar(nose,8,nose+3,9,edge);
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
    float vx;
};
static PetWalk petWalk(float now,unsigned seed,int i,int count,int nearWidth){
    // 最先选中的两只错开半程，轮流进场，其余伙伴快慢各异。
    const bool solo=count==1;
    const float rate=solo?.089f:i<2?.060f:.048f+(seed&7)*.0031f;
    float stamp=now*rate+(i<2?.18f+.5f*i:.25f+i*.618034f+((seed>>8)&63)*.002f);
    float lap=floorf(stamp),u=stamp-lap,du=rate;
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
        du=u>wait&&u<1-wait?rate/(1-2*wait):0;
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
    int facing=(first?mx-ax:bx-mx)<0?-1:1;
    float vx=facing*du*(da+db)/(1-halt)*(solo?6*f*(1-f):(1-f)*(1+3*f));
    float turn=left==right?unit(fabsf(u-stop-halt*.5f)*14):1;
    if(solo)turn=unit(f*3.f);
    float walk=first?da*q:da+db*(1-q);
    float step=(seed&63)+walk*(24.f/nearWidth);
    float sniff=speed<1?(1-speed)*unit(sinf(now*5+i)):0;
    return {edgeX+(mx-edgeX)*q,unit(depth),speed,step,turn,sniff,facing,vx};
}
static void petArrange(float now,int op,float age,unsigned mask,float tx,int ty,int target,int bg,float txV){
    mask&=0x3ffffu;
    int n=__builtin_popcount(mask);
    // 书房木地板、庭院石路、阁楼地毯、草地、海滩和营地的地平线各不相同。
    static constexpr int horizon[]={162,155,154,128,151,139,133,133,133};
    const int back=horizon[bounded(bg,0,8)];
    const int width=n==1?129:n==2?107:n<5?88:n<8?74:n<11?64:n<=14?57:49;
    float react=op<0?0:ease(age*.94f)*ease((5.f-age)*.88f);
    const float slope=op<0?0:ActorPath::slope(age,5,.94f,.88f);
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
            ActorPath path{x,route.vx};
            float goal=from.x,z=from.depth,goalV=0;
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
                    goalV=.72f*txV;
                    z=.14f+.77f*from.depth;
                    moving=1;joy=react*unit(sinf(age*4+k));
                    jump=ir((op==2?26:op==3?15:9)*react*unit(sinf(age*7+k)));
                }
                int pad=ir(nearWidth*.4f);
                if(goal<pad||goal>239-pad){goalV=0;goal=goal<pad?pad:239-pad;}
            }
            path.toward(goal,goalV,react,slope);
            x=path.x;face=path.heading(face);depth+=(z-depth)*react;
            if(react>.04f){
                float direction=look-x;
                if(react<.88f)direction=age<2?goal-route.x:route.x-goal;
                face=path.heading(direction<0?-1:1);
                yaw=unit(fabsf(path.vx)<.5f?fabsf(direction)*.08f:fabsf(path.vx)*.06f);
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
    float tx=aimX,txV=0;
    int ty=aimY;
    if(op==2){tx=120+82*sinf(age*2.1f);txV=172.2f*cosf(age*2.1f);ty=82+ir(29*sinf(age*4));}
    if(op==3){
        tx=120-92*cosf(age*1.31f);txV=120.52f*sinf(age*1.31f);
        ty=202-ir((64-7*age)*fabsf(sinf(age*4.6f)));
    }
    if(op==6){tx=120+96*sinf(age*2.9f);txV=278.4f*cosf(age*2.9f);ty=159+ir(57*sinf(age*4.1f));}
    petArrange(now,op,age,mask,tx,ty,target,bg,txV);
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
