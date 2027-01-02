// 仅仿真运动，经过两端边界，检查大鱼转向、巡游和互动响应。
#include "swim.h"
#include <cassert>
#include <cstdio>

static uint16_t base[W*H],night[W*H];
static void cruise(int level,unsigned seed){
    using namespace pond;
    care::init();
    care::data.count=0;
    assert(care::add(23,0,""));
    care::data.tank[0].level=level;
    init(base,seed,night);
    autoPlay=false;
    const auto &f=group[0];
    constexpr float dt=1.f/60;
    constexpr int steps=120*60;
    float distance=0,drift=0;
    int turns=0,beginTurn=-1;
    for(int j=0;j<steps;j++){
        float yaw=f.yaw,x=f.x;
        step(dt);
        // 转身允许收住横移，不能在头尚朝右时向左游，反向同理。
        assert((f.x-x)*(f.yaw>pi*.5f?-1.f:1.f)>=0.f);
        assert(fabsf(f.vx)<8.7f&&fabsf(f.vy)<=5.01f);
        assert(fabsf(f.yaw-yaw)<=1.79f*dt&&fabsf(f.pitch)<=.141f);
        assert(f.x>.60f*f.length&&W-f.x>.60f*f.length);
        distance+=fabsf(f.vx)*dt;drift+=fabsf(f.vy)*dt;
        if(f.yaw!=0&&f.yaw!=pi){
            if(beginTurn<0)beginTurn=j;
            assert(f.turningLeft?f.yaw>yaw:f.yaw<yaw);
        }else if(beginTurn>=0){
            float duration=(j-beginTurn)*dt;
            assert(duration>2.f&&duration<2.4f);
            assert(f.yaw==0?f.x<100:f.x>140);
            ++turns;
            beginTurn=-1;
        }
    }
    assert(turns>=4&&turns<=9);
    assert(distance>120*3.7f&&distance<120*7.5f&&drift<120*2.f);
    printf("OK level %d, seed %u, mean |vx| %.2f, |vy| %.2f, turns %d\n",
        level,seed,distance/120,drift/120,turns);
    // 巡游限速不应导致投喂无响应。
    pond::start(FEED);
    bool accelerated=false;
    for(int j=0;j<750&&action!=CRUISE;j++){
        step(dt);
        if(fabsf(f.vx)>9||fabsf(f.vy)>9)accelerated=true;
    }
    assert(accelerated&&action==CRUISE&&meals);
}

int main(){
    for(unsigned seed=237;seed<242;++seed){
        cruise(1,seed);
        cruise(10,seed);
    }
}
