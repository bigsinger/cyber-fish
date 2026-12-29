// The five procedural themes are independent of the RGB565 background pack.
#include <cassert>
#include <cstdio>
#include <cstring>
#include "swim.h"

int main() {
    static uint16_t front[W*H], back[W*H], sky[W*H], other[W*H];
    static_assert(pond::sceneCount==29, "Update theme coverage after adding scenes");
    care::init();
    pond::init(back,0xC013u,sky);
    pond::autoPlay=false;
    pond::style=4;
    ascii::cycle=true;
    pond::Rotation plan;
    assert(plan.sceneMinutes==60&&plan.styleMinutes==30&&!plan.styles);
    assert(!plan.valid(0)&&!plan.valid(32768)&&plan.valid(32767));
    plan.styles=true;plan.styleAt=plan.sceneAt=0xfffff000u;
    pond::Rotation copy;copy.restore(plan.pack());assert(copy.pack()==plan.pack());
    widgets::select(widgets::Clock,2);
    ascii::timeOfDay=86399.f;
    pond::setScene(19);
    for(int i=0;i<5;i++) {
        assert(pond::scene==19+i);
        pond::frame(front,0);
        assert(ascii::pal==ascii::palettes+i);
        if(i) assert(memcmp(front,other,sizeof(front))!=0);
        memcpy(other,front,sizeof(other));
        uint32_t at=plan.sceneAt;int look=pond::style;
        plan.tick(at+1799999);assert(pond::style==look);
        plan.tick(at+1800000);assert(pond::style!=look);
        plan.tick(at+3599999);assert(pond::scene==19+i);
        plan.tick(at+3600000);
        assert(pond::scene==19+(i+1)%5);
    }
    // Board timekeeping lives in main.cpp. Exercise only the desktop overlay.
    memset(front,0,sizeof(front));
    memset(other,0,sizeof(other));
    canvas=front;
    ascii::timeOfDay=-1;
    widgets::draw(int(ascii::timeOfDay));
    assert(memcmp(front,other,sizeof(front))!=0); // --:-- placeholder
    ascii::timeOfDay=86399;
    widgets::draw(int(ascii::timeOfDay));
    assert(memcmp(front,other,sizeof(front))!=0);
    canvas=other;
    ascii::timeOfDay=0;
    widgets::draw(int(ascii::timeOfDay));
    assert(memcmp(front,other,sizeof(front))!=0);
    ascii::cycle=false;
    plan.styleMinutes=7;plan.sceneMinutes=2;
    int prev=pond::style,scene=pond::scene;
    plan.tick(plan.styleAt+420000u);assert(pond::style!=prev&&pond::scene==scene);
    pond::style=4;
    for(int design=1;design<=256;design++) {
        ascii::design=design;
        pond::frame(front,.04f);
        assert(care::valid(care::data));
    }
    ascii::design=0;
    assert(pond::nap() && ascii::sleep>0);
    assert(pond::fishable(pond::visibleKind(ascii::sleepy)));
    pond::scare();
    assert(ascii::sleep<=0 && ascii::shake>0);
    ascii::whale=0;
    for(int i=0;i<310;i++) pond::frame(front,.04f);
    assert(ascii::whale<0 && ascii::shake<=0);
    pond::feedX=12;
    pond::start(pond::FEED);
    assert(pond::feedX<0 && pond::action==pond::FEED);
    for(auto &d:pond::food) assert(d.x>=14 && d.x<50);
    puts("OK 5 character themes, independent minute intervals + rollover, clock overlay, 256 designs, nap, scare, whale, feed");
}
