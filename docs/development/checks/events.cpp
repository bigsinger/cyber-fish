// Deterministic simulation only. No serial connection and no rendered media.
#include <cassert>
#include <cstdio>
#include "swim.h"

namespace {
uint16_t back[W*H], city[W*H];
constexpr float dt=0.01667f;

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
    for(int species=-2;species<14;++species) {
        reset(species,-1,500+species);
        if(!care::data.count) {
            pond::start(pond::FEED);
            assert(pond::action==pond::CRUISE && !pond::encounter());
        }
        const bool eligible=species==-1 || (species>=0 && species<5);
        assert(pond::canCast()==eligible);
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
    puts("OK 16 tank configurations, 5000 steps each");
}

void pairs() {
    // A pair can exhibit more than one behavior. Sweep seeds and species.
    unsigned coverage[6]={};
    for(int a=0;a<14;++a) for(int b=a;b<14;++b) {
        reset(a,b,4001+a*14+b);
        assert(pond::encounter() && !pond::encounter());
        assert(pond::pair.type>=1 && pond::pair.type<=5);
        ++coverage[pond::pair.type];
        for(int tick=0;tick<300;++tick) pond::step(dt);
        assert(!pond::pair.type);
        assert(care::valid(care::data));
    }
    printf("OK 105 pairs, greeting/cleaning/orbit/touch/pass");
    for(int k=1;k<=5;++k) { assert(coverage[k]); printf(" %u",coverage[k]); }
    puts("");
}

void fishing() {
    unsigned landed=0,lost=0;
    int longest=0;
    for(int species=0;species<5;++species) for(unsigned seed=0;seed<300;++seed) {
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
    assert(landed && lost && landed+lost==7500);
    printf("OK 7500 casts, caught=%u escaped=%u longest=%.2fs\n",landed,lost,longest*dt);
}
}

int main() {
    occupancy();
    pairs();
    fishing();
}
