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
        const bool eligible=species==-1 || (species>=0 && species<5) ||
                            species==15 || species==16 || species==18;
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

void castRules() {
    // 对应 1、两个分界值、最大可接受值和唯一需重抽的值。
    const uint32_t seeds[]={0xf2b58529,0xd66cbce7,0x88004000,0xacd979ce,0x5e6cfce7};
    const uint32_t rolls[]={1,0x7fffffff,0x80000000,0xfffffffe,UINT32_MAX};
    for(int i=0;i<5;i++){
        pond::state=seeds[i];
        assert(pond::random32()==rolls[i]);
        auto expected=i==4?pond::random32():rolls[i];
        pond::state=seeds[i];
        assert(pond::landsThisCast()==(expected<0x80000000u));
        assert(pond::state==expected);
    }
    // 遍历三个屏幕组件的所有排法，检查两种结算均避开常驻信息和留言区。
    widgets::config.mask=7;
    pond::action=pond::FISHING;
    canvas=city;
    unsigned layouts=0;
    for(uint8_t a=0;a<6;a++)for(uint8_t b=0;b<6;b++)for(uint8_t c=0;c<6;c++){
        if(a==b||a==c||b==c)continue;
        auto pos=widgets::config.pos;
        pos[0]=a;pos[1]=b;pos[2]=c;
        int slot=pond::castBadgeSlot();
        assert(slot>=0&&slot<6&&slot!=a&&slot!=b&&slot!=c);
        int x=5+(slot%3)*79,y=slot<3?5:H-27;
        for(int success=0;success<2;success++){
            memset(city,0,sizeof(city));
            pond::fight.land=success;
            pond::fight.resolved=false;pond::castBadge();
            for(auto pixel:city)assert(pixel==0);
            pond::fight.resolved=true;pond::castBadge();
            unsigned accent=0;
            for(int i=0;i<W*H;i++)if(city[i]){
                assert(i/W<29||i/W>210);
                assert(unsigned(i%W-x)<72&&unsigned(i/W-y)<22);
                if(city[i]==(success?widgetart::detail::gold:widgetart::detail::ice))++accent;
            }
            assert(accent>20);
        }
        layouts++;
    }
    widgets::config=widgets::defaults;
    pond::action=pond::CRUISE;
    printf("OK 50/50 roll boundaries, rejection and result badges in %u widget layouts\n",layouts);
}

void fishing() {
    unsigned landed=0,lost=0;
    unsigned successes[2]={},attempts[2]={};
    int longest=0;
    const int kinds[]={0,1,2,3,4,15,16,18};
    for(int species:kinds) {
      unsigned previousCaught=landed,previousEscaped=lost;
      for(unsigned seed=0;seed<300;++seed) {
        // 各鱼种使用不重叠的种子，避免每种鱼重复同一批首竿的判定。
        reset(species,-1,1u+species*300u+seed);
        if(seed%3==0)pond::setScene(pond::valley);
        care::data.tank[0].level=1+seed%10;
        for(unsigned j=1;j<=5;++j) {
            bool automatic=(seed+j)%2;
            pond::autoPlay=automatic;
            if(automatic){
                pond::lastEvent=pond::FEED;pond::nextAction=0;pond::step(dt);
            }else pond::start(pond::FISHING);
            const bool expected=pond::fight.land;
            ++attempts[automatic];
            pond::start(pond::FEED);
            assert(pond::action==pond::FISHING && !pond::feeds);
            int frames=0,feedback=0;
            bool cleared=false;
            while(pond::action && frames<1200) {
                pond::step(dt); ++frames;
                assert(pond::fight.land==expected);
                if(!pond::fight.resolved||!pond::action)continue;
                ++feedback;
                if(pond::surfaceY(pond::hookY)<-10&&
                   (!expected||pond::surfaceY(pond::fight.drawY)<-.55f*pond::group[0].length))cleared=true;
            }
            assert(cleared&&feedback*dt>1.9f);
            assert(pond::action==pond::CRUISE);
            assert(pond::casts==j && pond::caught+pond::escaped==j);
            assert(pond::lastResult==(expected?1:2));
            successes[automatic]+=pond::lastResult==1;
            assert(care::data.count==1 && pond::lastKind==species);
            assert(care::valid(care::data));
            if(frames>longest)longest=frames;
        }
        landed+=pond::caught; lost+=pond::escaped;
      }
      assert(landed>previousCaught && lost>previousEscaped);
      printf("OK species %d, 1500 casts, caught=%u escaped=%u\n",species,landed-previousCaught,lost-previousEscaped);
    }
    assert(landed && lost && landed+lost==12000);
    for(int i=0;i<2;i++){
        assert(attempts[i]==6000 && successes[i]>2820 && successes[i]<3180);
        printf("OK %s casts=%u caught=%u escaped=%u\n",i?"auto":"manual",attempts[i],successes[i],attempts[i]-successes[i]);
    }
    printf("OK 12000 casts, caught=%u escaped=%u longest=%.2fs\n",landed,lost,longest*dt);
}

// 九个位置轮流放三条可钓鱼，验证交换顺序后仍能按身份定位。
void mixed() {
    const int mixedKinds[]={14,15,16,17,18,19,5,8,11};
    for(int offset=0;offset<care::tankLimit;++offset) {
        care::init();
        care::data.count=0;
        for(int i=0;i<care::tankLimit;++i) assert(care::add(mixedKinds[(i+offset)%care::tankLimit],i,""));
        pond::init(back,912+offset,city);
        pond::autoPlay=false;
        assert(pond::nap() && (unsigned)ascii::sleepy<care::tankLimit);
        assert(pond::fishable(pond::visibleKind(ascii::sleepy)));
        pond::start(pond::FISHING);
        assert(pond::action==pond::FISHING && ascii::sleep<=0);
        for(int i=0;i<1200 && pond::action;++i) {
            pond::step(dt);
            if(pond::biting>=0) assert(pond::biting<care::tankLimit && pond::fishable(pond::visibleKind(pond::biting)));
        }
        assert(pond::action==pond::CRUISE && pond::fishable(pond::lastKind));
        assert(pond::caught+pond::escaped==1 && care::valid(care::data));
        const auto old=care::data.tank[8];
        const auto oldBody=pond::group[8];
        assert(care::store(care::data.tank[0].id));
        pond::syncPets();
        assert(pond::group[7].id==old.id && pond::group[8].id==0);
        assert(pond::group[7].x==oldBody.x && pond::group[7].y==oldBody.y);
        assert(care::retrieve(care::data.box[0].id));
        pond::syncPets();
        assert(pond::group[8].id==care::data.tank[8].id);
    }
    puts("OK 9 full tanks, naps and bites filter eligible species, ID-based positions preserved");
}

// 手动和自动抛竿共享逻辑。记录移动过程，检查不会换目标、卡在边缘或重复结算。
uint32_t cast(bool automatic) {
    unsigned before=pond::casts;
    pond::autoPlay=automatic;
    if(automatic) {
        pond::nextAction=0;
        pond::lastEvent=pond::FEED;
        pond::step(dt);
    }else pond::start(pond::FISHING);
    assert(pond::action==pond::FISHING && pond::casts==before+1);
    uint32_t selected=0;
    for(int i=0;i<900 && pond::action;++i) {
        pond::step(dt);
        if(pond::biting<0)continue;
        const auto& fish=care::data.tank[pond::biting];
        assert(pond::fishable(fish.species));
        if(!selected)selected=fish.id;
        assert(fish.id==selected);
    }
    assert(pond::action==pond::CRUISE && selected && selected==pond::lastBiterId);
    assert(pond::caught+pond::escaped==before+1);
    assert(care::slot(selected)>=0 && pond::visibleKind(care::slot(selected))==pond::lastKind);
    assert(care::valid(care::data));
    return selected;
}

void randomTargets(){
    // 七只混养时只有魔鬼鱼和小丑鱼可钓。不论上一竿钓起还是脱钩，都换一条。
    reset(-2,-1,654321);
    const int kinds[]={18,17,5,12,15,7,10};
    for(int k:kinds)assert(care::add(k,0,""));
    pond::syncPets();
    uint32_t previous=0;
    unsigned clown=0,ray=0;
    for(int i=0;i<200;++i){
        uint32_t id=cast(i%2!=0);
        assert(id!=previous);
        previous=id;
        if(pond::lastKind==18)++clown;
        if(pond::lastKind==15)++ray;
        // 刚咬钩的鱼出入库一次，槽位改变后仍要避开它。
        assert(care::store(id) && care::retrieve(id));
        pond::syncPets();
    }
    assert(clown==100 && ray==100 && pond::caught && pond::escaped);
    printf("OK 200 mixed manual/auto casts, clownfish=%u ray=%u caught=%u escaped=%u\n",
           clown,ray,pond::caught,pond::escaped);
    // 同种鱼也是独立个体，剩一只时可以继续钓，仓库里的不能参与。
    reset(18,18,1831);
    auto a=cast(false),b=cast(false);
    assert(a!=b && care::store(a));
    pond::syncPets();
    assert(cast(false)==b);
    assert(care::store(b));
    pond::syncPets();
    assert(pond::pickFish()==-1 && !pond::canCast());
    // 8 种鱼中有两条同种，小丑鱼不会因重复而共享一票。
    reset(-2,-1,901);
    const int full[]={18,1,2,3,4,15,16,18,0};
    for(int k:full)assert(care::add(k,0,""));
    pond::syncPets();
    int samples[care::tankLimit]={};
    for(int i=0;i<90000;++i){
        int slot=pond::pickFish();
        assert(slot>=0 && slot<care::tankLimit);
        samples[slot]++;
    }
    for(int n:samples)assert(n>9400 && n<10600);
    // 实际下钩验证不偏向离钩最近的个体，满级鲨鱼在两侧也可正常咬钩。
    unsigned seen[care::tankLimit]={};
    for(auto& p:care::data.tank)p.level=care::maxLevel;
    previous=0;
    for(int i=0;i<450;++i){
        uint32_t id=cast(i%2==0);
        assert(id!=previous);
        previous=id;
        ++seen[care::slot(id)];
    }
    printf("OK 450 full-tank casts, bites per ID:");
    for(unsigned count:seen){assert(count>20 && count<80);printf(" %u",count);}
    puts("");
}
}

int main() {
    occupancy();
    pairs();
    castRules();
    fishing();
    mixed();
    randomTargets();
}
