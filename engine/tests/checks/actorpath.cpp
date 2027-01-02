// 直接调用固件与网页共用的轨迹函数。以位置差独立校对朝向，不从朝向推导预期值。
#include <cassert>
#include <cstdio>
#if defined(_MSC_VER) && !defined(__clang__)
static int countBits(unsigned bits){
    int n=0;
    for(;bits;bits&=bits-1)++n;
    return n;
}
#define __builtin_popcount countBits
#endif
#include "../../tools/worldview.cpp"

namespace {
using namespace boxgame;
using namespace boxgame::worldink;
unsigned walkers=0,pets=0,chases=0,grazers=0;

void checkMarket(){
    // 六类游客，左右两条队列，驻足、追摊、散场及增派人流。
    for(int op=-1;op<8;++op)for(int r=0;r<=(op==6);++r)for(int i=0;i<6;++i){
        auto at=[=](float age){
            return marketWalk(104.2f+age,op,age,i,r,6,i,((i+r)&1)!=0,pulse(age,7));
        };
        for(int tick=1;tick<280;++tick){
            float t=tick/40.f;
            auto path=at(t);
            float dx=at(t+.008f).x-at(t-.008f).x;
            // 恰好停住时，跨越入场终点的采样仍含此前的位移。
            if(path.x<0||path.x>239||fabsf(dx)<.04f||path.vx==0)continue;
            assert(fabsf(dx)<20 && path.left()==(dx<0));
            ++walkers;
        }
    }
    assert(walkers>4000);
}

void checkPets(){
    for(int n=1;n<=18;++n)for(int i=0;i<n;++i){
        auto at=[=](float t){return petWalk(t,petSeed(733u+i*0x1ef3du),i,n,n==1?129:64);};
        for(int tick=1;tick<1200;++tick){
            float t=tick/40.f;
            auto p=at(t);
            float dx=at(t+.012f).x-at(t-.012f).x;
            if(p.x<0||p.x>239||fabsf(dx)<.07f)continue;
            assert(dx*p.facing>0 && dx*p.vx>0);
            ++pets;
        }
    }
    // 逗玩、抛球、追光三种移动目标。检查交互混合结束后速度反向的路段。
    const int actions[]={2,3,6};
    for(int op:actions)for(int k=0;k<18;++k){
        auto pose=[=](float age){
            petScene(39.f+age,op,age,1u<<k,0,1,false,90,180);
            return petLayouts[0];
        };
        for(int tick=1;tick<200;tick+=3){
            float t=tick/40.f;
            int x0=pose(t-.021f).x,x1=pose(t+.021f).x;
            auto p=pose(t);
            if(abs(x1-x0)<2)continue;
            assert((x1-x0)*p.facing>0);
            ++chases;
        }
    }
    assert(pets>50000 && chases>1400);
}

void checkPasture(){
    // 逐只校对地面动物的实际像素。一个槽位也必须在折返后重新朝前。
    static uint8_t pixels[sizeof(frame)];
    const int kinds[]={0,1,2,5};
    for(int id:kinds)for(int tick=0;tick<180;++tick){
        float t=tick*.2f,theta=t*.43f+id*4.3f;
        float dx=sinf(theta+.001f)-sinf(theta-.001f);
        if(fabsf(dx)<.00002f)continue;
        memset(frame,0,sizeof(frame));
        pasture(t,-1,12,1u<<id,0,false,120,180);
        memcpy(pixels,frame,sizeof(frame));
        memset(frame,0,sizeof(frame));
        float wave=unit((sinf(t*.91f+id*3.8f)-.15f)*1.75f);
        float speed=(1-wave)*unit(fabsf(5.16f*cosf(theta))/5.16f);
        grazer(id,ir(120+12*sinf(theta)),198,id==1?443*82/100:443,t*3.3f+1.83f*id,
               wave,dx<0,0,false,speed);
        assert(memcmp(pixels,frame,sizeof(frame))==0);
        ++grazers;
    }
    assert(grazers>700);
}

void checkKinematics(){
    ActorPath left{100,-30},right{20,30},idle{50,0};
    assert(left.glide(.1f,false)==100 && left.glide(.1f,true)==97);
    assert(right.glide(.1f,true)==20 && right.glide(.1f,false)==23);
    assert(idle.heading(-1)==-1 && idle.heading()==1);
    // 脚离地从后向前，着地后相对躯干向后划。
    assert(ActorPath::stride(cosf(.5f))<ActorPath::stride(cosf(1.5f)));
    assert(ActorPath::stride(cosf(3.7f))>ActorPath::stride(cosf(4.7f)));
}
}
int main(){
    checkMarket();
    checkPets();
    checkPasture();
    checkKinematics();
    printf("PASS heading: market %u, pets %u, chase %u, pasture %u\n",walkers,pets,chases,grazers);
}
