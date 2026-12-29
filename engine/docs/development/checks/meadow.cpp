// 原有的场景编号 24 和 28 仅供迁移。星露谷画风可在所有在用背景中继续使用。
#include <cassert>
#include <cstdio>
#include <cstring>
#include "swim.h"

namespace {
static_assert(pond::sceneCount==29 && pond::valley==24 && pond::styleCount==9,
              "update scene and style coverage");
uint16_t front[W*H+2], back[W*H], neon[W*H], previousFrame[W*H];
void frame(float dt) {
    front[0]=0xdeaf;
    front[W*H+1]=0xbeef;
    pond::frame(front+1,dt);
    assert(front[0]==0xdeaf && front[W*H+1]==0xbeef);
    assert(care::valid(care::data));
}

void gallery() {
    care::init();
    care::data.count=0;
    pond::init(back,314159u,neon);
    pond::autoPlay=false;
    pond::style=5;
    unsigned n=pond::activeSceneCount();
    assert(n==27);
    bool seen[pond::sceneCount]={};
    for(unsigned i=0;i<n;++i){
        int id=pond::sceneIdAt(i);
        assert(0<=id && id<pond::sceneCount && !pond::retiredScene(id) && !seen[id]);
        seen[id]=true;
        assert(pond::scenePosition(id)==i && pond::nextScene(id)==pond::sceneIdAt((i+1)%n));
    }
    for(int id=24;id<=28;id+=4){
        pond::setScene(23);
        frame(0);
        assert(pond::classic());
        pond::setScene(id);
        assert(!pond::classic() && !pond::inValley());
        pond::setScene(-1);
        pond::setScene(29);
        assert(pond::scene==25 && pond::style==5);
    }
    pond::cycleTheme();
    assert(pond::scene==19);
    pond::setScene(12);
    const int pixels[]={3,26,27,4};
    for(int id:pixels){
        pond::cycleTheme();
        assert(pond::scene==id && pond::style==5);
    }
    for(int id=25;id<=27;++id){
        pond::setScene(id);
        for(int i=0;i<10;++i) frame(.1f);
        const auto &im=habitat::plates[id-25];
        for(int j=0;j<W*H;++j)assert(back[j]==im.rgb[im.ink[j]]);
        memcpy(previousFrame,front+1,sizeof(previousFrame));
        ascii::timeOfDay=id==25?72000:28800;
        for(int i=0;i<25;++i) frame(.04f);
        assert(memcmp(previousFrame,front+1,sizeof(previousFrame)));
        ascii::timeOfDay=-1;
    }
    pond::extrasReady=false;
    pond::setScene(28);
    assert(pond::scene==3 && pond::activeSceneCount()==24);
    for(unsigned i=0;i<24;++i)assert(pond::sceneIdAt(i)<24 && pond::scenePosition(pond::sceneIdAt(i))==i);
    pond::extrasReady=true;
    puts("OK 27 active scenes, old IDs, transitions, pixel cycle and missing assets");
}

void residents() {
    care::init();
    care::data.count=0;
    for(int k=14;k<20;++k) assert(care::add(k,k%10,""));
    pond::init(back,8128u,neon);
    pond::autoPlay=false;
    pond::setScene(25);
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
    gallery();
    residents();
    exhibit();
}
