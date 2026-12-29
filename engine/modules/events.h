#pragma once
// 模块负责命中、自动选择和动作结果。时钟、动作进度、全局音效和存档由宿主管理。
static int touch(int x,int y){
    auto &g=view();s->x=x;s->y=y;s->target=-1;
    switch(m){
        case Fireworks:s->x=bounded(x,10,230);s->y=bounded(y,15,g.bg<3?137:223);return 0;
        case Farm:{
            if(y<115){s->x=120;s->y=76;return 6;}
            int j=bounded((x-26)/46,0,3)+4*bounded((y-122)/32,0,2);
            auto &p=s->plots[j];s->target=j;return !p.crop?0:p.age>=100?3:1;
        }
        case Pets:s->target=worldink::petHit(x,y);return s->target<0?8:1;
        case Grass:case Market:case Faith:return x*4/240+(y>120?4:0);
        case City:return (g.bg<4?2*g.bg:0)+(x>119);
        case Space:
            widgets::config.pos=s->positions;
            if(s->quiz){s->x=120;s->y=76;return 7;}
            if(skyHit(x,y)){s->x=120;s->y=76;return 6;}
            shoot(x,y,x>120?-1:1,0);api->trigger(4,0);break;
    }
    return -1;
}
static void act(int op,int target){
    if(m==Fireworks){
        auto ms=api->burst(op,s->x,s->y,-1);
        s->next=t()+ms*.001f+.12f;
        api->trigger(op,ms);
    }else api->trigger(op==8?1:op,0);
    if(m==Farm)farmOp(op,target);
    if(m==Pets&&op==1)s->pats+=target<0?__builtin_popcount(view().mask):1;
    if(m==Space){
        if((op<=2||op>=6)&&!skySet(current).count())return;
        if(op<=1)skySelect(skySet(current).step(s->star,op!=0));
        if(op==2)skyNext();
        if(op==3)meteorRain(21);
        if(op==4)shoot(126,95,rnd(2)?1:-1,0,true);
        if(op==5){shoot(105,73,-1,0);shoot(149,110,-1,.19f);}
        if(op==7){
            if(s->quiz){s->quiz=false;s->glowUntil=t()+8;s->starAt=t()+12;}
            else{skyNext();s->quiz=true;}
        }
    }
}
static int automatic(){
    auto mask=view().mask,pool=s->automatic;
    if(m==Fireworks){
        static int previous=-1;
        if(!mask){s->next=t()+1;return -1;}
        if(previous>=0&&(mask&(mask-1)))mask&=~(1u<<previous);
        previous=pick(mask);
        unsigned ms=api->burst(-1,46+rnd(149),52+rnd(55),previous);
        s->next=t()+(s->op>=0?ms*.001f:s->delay);
        api->trigger(s->op<0?0:s->op,ms);
        return -1;
    }
    if(m==Farm&&pool)return s->hasPlan?pick(pool):4+rnd(4);
    if(m==Pets&&mask&&pool)return s->hasPlan?pick(pool):2+rnd(5);
    if(m==City){
        int k=view().bg<4?view().bg*2:0;
        if((mask&(3u<<k))&&(pool&(3u<<k))){
            unsigned op=s->op<0?k+(k==0?1:0):s->op^1;
            return (pool&(1u<<op))?op:pick(pool&(3u<<k));
        }
    }else if(m==Market||m==Grass||m==Faith){
        unsigned possible=pool&ambient(m,mask);
        if(possible)return pick(possible);
    }
    s->next=t()+6;
    return -1;
}
static bool available(int op){
    if(m==Space&&op<3)return skyMultiple();
    if(m!=Farm||op>=4)return true;
    for(auto &p:s->plots){
        if(!op&&!p.crop)return true;
        if((op==1||op==2)&&p.crop&&p.age<100)return true;
        if(op==3&&p.crop&&p.age==100)return true;
    }
    return false;
}
