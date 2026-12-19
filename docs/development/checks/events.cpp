// Deterministic simulation only. No serial connection and no rendered media.
#include <cassert>
#include <cstdio>
#include "swim.h"

namespace {
uint16_t back[W*H], city[W*H];
constexpr float dt=0.01667f;
constexpr int speciesCount=20;
static_assert(care::speciesCount==speciesCount,"update event coverage");

void reset(int first, int second, unsigned seed) {
    care::init();
    if(first!=-1) {
        care::data.count=0;
        if(first>=0) assert(care::add(first,0,""));
        if(second>=0) assert(care::add(second,0,""));
    }
    pond::init(back,seed,city);
    pond::autoPlay=false;
}

void occupancy() {
    // Empty tank, initial community, and each species on its own.
    for(int species=-2;species<speciesCount;++species) {
        reset(species,-1,500+species);
        if(!care::data.count) {
            pond::start(pond::FEED);
            assert(pond::action==pond::CRUISE && !pond::encounter());
        }
        const bool eligible=species==-1 || (species>=0 && species<5) || species==18;
        if(species>=0) assert(pond::fishable(species)==eligible);
        assert(pond::canCast()==eligible);
        assert(pond::nap()==eligible);
        if(eligible) {
            assert(ascii::sleep>0 && (unsigned)ascii::sleepy<(unsigned)care::data.count);
            assert(pond::fishable(pond::visibleKind(ascii::sleepy)));
            reset(species,-1,500+species);
        }
        if(!eligible) {
            pond::start(pond::FISHING);
            assert(pond::action==pond::CRUISE && !pond::casts);
        }
        pond::autoPlay=true;
        for(int tick=0;tick<5000;++tick) {
            pond::step(dt);
            assert(!pond::action || pond::actionTime<=15);
        }
        assert(!!pond::casts==eligible);
        assert(!!pond::feeds==(care::data.count!=0));
        assert(care::valid(care::data));
    }
    puts("OK 22 tank configurations, nap eligibility, 5000 steps each");
}

void pairs() {
    // A pair can exhibit more than one behavior. Sweep seeds and species.
    unsigned coverage[6]={};
    for(int a=0;a<speciesCount;++a) for(int b=a;b<speciesCount;++b) {
        reset(a,b,4001+a*speciesCount+b);
        assert(pond::encounter() && !pond::encounter());
        assert(pond::pair.type>=1 && pond::pair.type<=5);
        ++coverage[pond::pair.type];
        for(int tick=0;tick<300;++tick) pond::step(dt);
        assert(!pond::pair.type);
        assert(care::valid(care::data));
    }
    printf("OK 210 pairs, greeting/cleaning/orbit/touch/pass");
    for(int k=1;k<=5;++k) { assert(coverage[k]); printf(" %u",coverage[k]); }
    puts("");
}

void fishing() {
    unsigned landed=0,lost=0;
    int longest=0;
    const int kinds[]={0,1,2,3,4,18};
    for(int species:kinds) {
      unsigned previousCaught=landed,previousEscaped=lost;
      for(unsigned seed=0;seed<300;++seed) {
        reset(species,-1,seed);
        care::data.tank[0].level=1+seed%10;
        for(unsigned j=1;j<=5;++j) {
            pond::start(pond::FISHING);
            pond::start(pond::FEED);
            assert(pond::action==pond::FISHING && !pond::feeds);
            int frames=0;
            while(pond::action && frames<1200) { pond::step(dt); ++frames; }
            assert(pond::action==pond::CRUISE);
            assert(pond::casts==j && pond::caught+pond::escaped==j);
            assert(care::data.count==1 && pond::lastKind==species);
            assert(care::valid(care::data));
            if(frames>longest)longest=frames;
        }
        landed+=pond::caught; lost+=pond::escaped;
      }
      assert(landed>previousCaught && lost>previousEscaped);
      if(species==18)
          printf("OK 1500 clownfish casts, caught=%u escaped=%u\n",landed-previousCaught,lost-previousEscaped);
    }
    assert(landed && lost && landed+lost==9000);
    printf("OK 9000 casts, caught=%u escaped=%u longest=%.2fs\n",landed,lost,longest*dt);
}

// Among the six newcomers the clownfish is the only eligible swimmer.
// Rotate its slot to test filtering independently of the selection order.
void mixed() {
    for(int offset=0;offset<6;++offset) {
        care::init();
        care::data.count=0;
        for(int i=0;i<6;++i) assert(care::add(14+(i+offset)%6,i,""));
        pond::init(back,912+offset,city);
        pond::autoPlay=false;
        assert(pond::nap() && (unsigned)ascii::sleepy<6);
        assert(pond::visibleKind(ascii::sleepy)==18);
        pond::start(pond::FISHING);
        assert(pond::action==pond::FISHING && ascii::sleep<=0);
        for(int i=0;i<1200 && pond::action;++i) {
            pond::step(dt);
            if(pond::biting>=0) assert(pond::biting<6 && pond::visibleKind(pond::biting)==18);
        }
        assert(pond::action==pond::CRUISE && pond::lastKind==18);
        assert(pond::caught+pond::escaped==1 && care::valid(care::data));
    }
    puts("OK 6 mixed newcomer tanks, only the clownfish naps or bites");
}
}

int main() {
    occupancy();
    pairs();
    fishing();
    mixed();
}
