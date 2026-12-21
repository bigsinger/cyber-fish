// The valley is compiled into the program and is not a 19th RGB565 pack entry.
#include <cassert>
#include <cstdio>
#include <cstring>
#include "swim.h"

namespace {
static_assert(pond::sceneCount==28 && pond::valley==24 && pond::styleCount==9,
              "update scene and style coverage");
uint16_t front[W*H+2], back[W*H], neon[W*H], previousFrame[W*H];
void frame(float dt) {
    front[0]=0xdeaf;
    front[W*H+1]=0xbeef;
    pond::frame(front+1,dt);
    assert(front[0]==0xdeaf && front[W*H+1]==0xbeef);
    assert(care::valid(care::data));
}

void valley() {
    care::init();
    care::data.count=0;
    pond::init(back,314159u,neon);
    pond::autoPlay=false;
    pond::style=5;
    pond::setScene(23);
    frame(0);
    assert(pond::classic());
    pond::setScene(24);
    assert(!pond::classic() && pond::inValley());
    assert(pond::surfaceY(0)>0 && pond::surfaceY(218)<H);
    pond::setScene(-1);
    pond::setScene(28);
    assert(pond::scene==24 && pond::style==5);
    for(int i=0;i<10;++i) frame(.1f);
    assert(pond::background(24)==meadow::backdrop);
    assert(!memcmp(back,meadow::backdrop,sizeof(back)));
    assert(memcmp(back,neon,sizeof(back))!=0);
    memcpy(previousFrame,front+1,sizeof(previousFrame));
    bool changed=false;
    for(int i=0;i<60;++i) {
        frame(1.f/24);
        if(memcmp(previousFrame,front+1,sizeof(previousFrame))) changed=true;
    }
    assert(changed); // Even with an empty tank the environment animates.
    pond::setScene(3);
    for(int i=0;i<10;++i) frame(.1f);
    assert(!pond::classic() && !pond::inValley() && pond::surfaceY(120)==120);
    assert(!memcmp(back,neon,sizeof(back)));
    pond::setScene(12);
    pond::cycleTheme();
    assert(pond::scene==4);
    pond::setScene(24);
    for(int id=25;id<=27;++id){
        pond::cycleTheme();
        assert(pond::scene==id && pond::style==5);
        for(int i=0;i<10;++i) frame(.1f);
        const auto &im=habitat::plates[id-25];
        for(int j=0;j<W*H;++j)assert(back[j]==im.rgb[im.ink[j]]);
        memcpy(previousFrame,front+1,sizeof(previousFrame));
        ascii::timeOfDay=id==25?72000:28800;
        for(int i=0;i<25;++i) frame(.04f);
        assert(memcmp(previousFrame,front+1,sizeof(previousFrame)));
        ascii::timeOfDay=-1;
    }
    pond::cycleTheme();
    assert(pond::scene==24);
    puts("OK valley scene 24, animated backdrop, transitions, pixel theme cycle");
}

void residents() {
    care::init();
    care::data.count=0;
    for(int k=14;k<20;++k) assert(care::add(k,k%10,""));
    pond::init(back,8128u,neon);
    pond::autoPlay=false;
    pond::setScene(24);
    for(int style=0;style<pond::styleCount;++style) {
        pond::style=style;
        for(int i=0;i<24;++i) frame(1.f/24);
        for(int i=0;i<6;++i) {
            const auto& f=pond::group[i];
            assert(f.kind==14+i && f.id==care::data.tank[i].id);
            assert(f.x>=0 && f.x<W && pond::surfaceY(f.y)>=0 && pond::surfaceY(f.y)<H);
        }
    }
    pond::visit();
    pond::start(pond::FEED);
    for(int i=0;i<320;++i) frame(1.f/24);
    assert(pond::feeds==1 && pond::action==pond::CRUISE);
    pond::start(pond::FISHING);
    for(int i=0;i<480 && pond::action;++i) frame(1.f/24);
    assert(pond::action==pond::CRUISE && (pond::lastKind==15||pond::lastKind==16||pond::lastKind==18));
    assert(pond::caught+pond::escaped==1);
    puts("OK six newcomers in all nine styles, visitors, feeding and random eligible catch");
}

void exhibit() {
    care::init();
    while(care::data.count<care::tankLimit) assert(care::add(14,0,"新伙伴"));
    for(int i=0;i<care::boxLimit;++i) assert(care::admit(care::data.tank[0].id,i,i%10,"保留"));
    assert(care::data.count==9 && care::data.stored==20);
    pond::init(back,1729u,neon);
    pond::style=1;
    pond::setScene(3);
    pond::start(pond::FEED);
    frame(.1f);
    const auto saved=care::data;
    const float seconds=pond::seconds, actionTime=pond::actionTime;
    pond::showcase=pond::demoDuration;
    assert(pond::showcase==30.f);
    // Exact binary fractions keep the final step on the 30-second boundary.
    for(int i=0;i<960;++i) {
        frame(1.f/32);
        assert(!memcmp(&saved,&care::data,sizeof(saved)));
        assert(pond::scene==3 && pond::style==1 && pond::action==pond::FEED);
        assert(pond::seconds==seconds && pond::actionTime==actionTime);
        if(!i) memcpy(previousFrame,front+1,sizeof(previousFrame));
    }
    assert(!pond::showcase && memcmp(previousFrame,front+1,sizeof(previousFrame))!=0);
    frame(1.f/32);
    assert(pond::seconds>seconds && pond::actionTime>actionTime);
    puts("OK 30 s read-only exhibit, full tank and storage, pending feed resumes");
}
}

int main() {
    valley();
    residents();
    exhibit();
}
