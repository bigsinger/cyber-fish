// 仅读写主机内存。C++11，包含目录为 esp32-s3/src。
#include "powerstatus.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>

static void calibration(){
    using namespace boxPower::detail;
    for(int i=0;i<=5;++i)assert(estimate(1970+i*92)==20*i);
    for(int i=1600;i<2650;++i)assert(estimate(i)<=estimate(i+1));
    assert(estimate(0)<0&&estimate(-1)<0&&estimate(4095)<0);
    Meter m;
    assert(m.due(0xfffffff0u));
    m.add(0xfffffff0u,2200,true);
    assert(!m.due(0u)&&m.due(39u));
    int samples[]={0,4095,1600,2198,2600,2202};
    for(int i:samples)m.add(45,i,true);
    assert(m.value==2200&&m.level==50&&m.connected);
    for(int i=0;i<12;i++)m.add(6000+i,-1,true);
    assert(m.value<0&&m.level<0&&!m.connected);
    for(int i=0;i<5;i++)m.add(9000+i,1800+i*150,false);
    assert(m.level<0);
    for(int i=0;i<5;i++)m.add(10000+i,2062,false);
    assert(m.level==20&&!m.connected);
}

int main(){
    calibration();
    static uint16_t image[W*H+2]={};
    canvas=image+1;
    boxPower::draw();
    assert(!boxPower::enabled&&boxPower::percent()==-1&&boxPower::millivolts()==-1);
    for(auto c:image)assert(!c);
    boxPower::enabled=true;
    for(int mask=0;mask<8;mask++)for(int p=0;p<216;p++){
        widgets::config.mask=mask;
        for(int i=0,n=p;i<3;i++,n/=6)widgets::config.pos[i]=n%6;
        if(!widgets::valid(widgets::config))continue;
        int pos=boxPower::position();
        assert(pos>=0&&pos<6);
        for(int i=0;i<3;i++)if(widgets::on(i))assert(pos!=widgets::config.pos[i]);
    }
    widgets::config=widgets::defaults;
    assert(boxPower::position()==2);
    for(int n=-1;n<=100;n++){
        memset(image,0,sizeof(image));
        boxPower::detail::meter.level=n;
        boxPower::detail::meter.connected=true;
        boxPower::draw();
        assert(!image[0]&&!image[W*H+1]);
        int count=0;
        for(int i=0;i<W*H;++i)if(canvas[i]){
            assert(i%W>=163&&i%W<235&&i/W>=5&&i/W<27);
            ++count;
        }
        assert(count>=1450);
    }
    boxPower::detail::meter.active=true;
    boxPower::enabled=false;
    boxPower::tick(500);
    boxPower::enabled=true;
    assert(boxPower::percent()<0&&!boxPower::charging());
    puts("OK battery curve, missing samples, rollover, icon, free slots");
}
