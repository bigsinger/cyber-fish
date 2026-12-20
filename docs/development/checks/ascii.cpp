// The five procedural themes are independent of the RGB565 background pack.
#include <cassert>
#include <cstdio>
#include <cstring>
#include "swim.h"

int main() {
    static uint16_t front[W*H], back[W*H], sky[W*H], other[W*H];
    static_assert(pond::sceneCount==28, "Update theme coverage after adding scenes");
    care::init();
    pond::init(back,0xC013u,sky);
    pond::autoPlay=false;
    pond::style=4;
    ascii::cycle=true;
    widgets::select(widgets::Clock,2);
    ascii::timeOfDay=86399.f;
    pond::setScene(19);
    for(int i=0;i<5;i++) {
        assert(pond::scene==19+i);
        pond::frame(front,0);
        assert(ascii::pal==ascii::palettes+i);
        if(i) assert(memcmp(front,other,sizeof(front))!=0);
        memcpy(other,front,sizeof(other));
        for(int j=0;j<449;j++) pond::step(.1f);
        assert(pond::scene==19+i);
        pond::step(.1f);
        pond::step(.1f);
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
    puts("OK 5 character themes, 45 s cycle, clock overlay, 256 designs, nap, scare, whale, feed");
}
