// 在 engine 目录以 C++11、-Isrc 编译，运行时不需要硬件或真实等待。
#if defined(_MSC_VER)
#include <intrin.h>
#define __builtin_popcount __popcnt
static int __builtin_ctz(unsigned v){unsigned long i=0;_BitScanForward(&i,v);return int(i);}
#endif
#include "soundplan.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>

using namespace boxSound;
typedef Plan<8> List;

static void rejected(const List &original, unsigned op, unsigned value) {
    List p=original;
    assert(!p.update(op,value,9000));
    assert(p.pack()==original.pack() && p.start==original.start && p.last==original.last);
}

static void settings() {
    List p;
    assert(!p.enabled && !p.timer && !p.linked && !p.shuffle);
    assert(p.minutes==5 && p.volume==25 && p.mask==0xff && p.last==-1);
    assert(p.wait(1)==0 && p.next(300000,1)==-1);
    const uint64_t factory=0xffu | (5ull<<16) | (25ull<<27);
    assert(p.pack()==factory);
    for(unsigned op=Timer;op<=Linked;++op)if(op!=Mask&&op!=Minutes&&op!=Shuffle&&op!=Volume)rejected(p,op,1);
    assert(p.update(Mask,0x81,1)&&p.update(Shuffle,1,1));
    assert(!p.enabled&&!p.timer&&p.update(Mask,255,1)&&p.update(Shuffle,0,1));
    rejected(p,Enable,2);
    // 全局音量独立于当前玩法的语音开关，0 与未指定（默认 25）有区别。
    for(unsigned n=0;n<=100;++n){
        assert(p.update(Volume,n,1)&&p.volume==n&&!p.enabled);
        List restored;
        assert(restored.restore(p.pack(),1)&&restored.volume==n&&!restored.enabled);
    }
    assert(p.update(Enable,1,1));
    assert(p.update(Volume,1,2) && p.volume==1);
    assert(p.update(Volume,100,3) && p.volume==100);
    assert(p.update(Mask,0x81,4) && p.update(Minutes,1440,5));
    assert(p.update(Shuffle,1,6) && p.update(Linked,1,7) && p.update(Timer,1,8));
    const uint64_t saved=0x81u | (1440ull<<16) | (100ull<<27) | (15ull<<34);
    assert(p.pack()==saved && p.next(86400008,0)==0);
    assert(p.pack()==saved); // 保存配置，不保存本次播放时间和曲目位置。
    assert(p.restore(saved,1234) && p.pack()==saved && p.last==-1);
    assert(p.wait(1234)==86400 && p.start==1234);
    assert(p.next(86401234,1)==7);
    const unsigned invalid[][2]={{Enable,2},{Timer,2},{Volume,~0u},{Volume,101},
        {Minutes,1441},{Mask,256},{Mask,~0u},{Shuffle,2},{Linked,2},
        {Play,0},{Stop,0},{99,0}};
    for(const auto &item:invalid)rejected(p,item[0],item[1]);
    const uint64_t corrupt[]={~0ull,factory|(1ull<<38),factory|256,
        (factory&~(2047ull<<16))|(1441ull<<16),
        (factory&~(127ull<<27))|(101ull<<27),
        factory|(1ull<<35),factory|(1ull<<37),saved&~0xffffull};
    for(uint64_t bad:corrupt){
        assert(!p.restore(bad,5678));
        assert(p.pack()==saved && p.last==7 && p.start==86401234);
    }
    assert(p.restore(factory,42) && p.pack()==factory && p.last==-1);
    assert(p.update(Minutes,0,2)&&p.restore(p.pack(),3)&&p.minutes==0);
    Plan<31> extended;
    extended.layers=15;extended.mask=1u<<30;
    assert(extended.restore(extended.pack(),4)&&extended.layers==15&&extended.mask==1u<<30);
    Order<31> order;
    order.reset(extended,1);
    for(int id=30;id<=34;id++)assert(order.step(true)==id);
    assert(order.step(true)==30);
}

static void deadlines(unsigned minutes) {
    List p;
    const uint32_t start=0xffffff00u, span=minutes*60000u, due=start+span;
    assert(due<start); // 首次到期跨过 millis() 的回绕点。
    assert(p.update(Enable,1,start) && p.update(Minutes,minutes,start));
    assert(p.update(Timer,1,start));
    assert(p.wait(start)==minutes*60 && p.wait(start+999)==minutes*60);
    assert(p.wait(start+1000)==minutes*60-1);
    assert(p.update(Timer,1,due-1000) && p.update(Minutes,minutes,due-1000));
    assert(p.wait(due-1)==1 && p.next(due-1,0)==-1);
    assert(p.wait(due)==0 && p.next(due,0)==0);
    assert(p.next(due,0)==-1 && p.wait(due)==minutes*60);
    assert(p.next(due+span+5000,0)==1 && p.next(due+span+5000,0)==-1);
    assert(p.update(Minutes,2,due+span+6000));
    assert(p.wait(due+span+6000)==120);
}

static void playlist() {
    List p;
    assert(p.update(Enable,1,0) && p.update(Minutes,1,0));
    assert(p.update(Mask,0x92,0) && p.update(Timer,1,0));
    uint32_t now=0;
    const int expected[]={1,4,7,1};
    for(int id:expected)assert(p.next(now+=60000,~0u)==id);
    assert(p.update(Mask,0x81,now) && p.next(now+=60000,0)==7);
    assert(p.update(Mask,0,now) && !p.timer && !p.mask);
    rejected(p,Timer,1);
    assert(p.next(now+=60000,0)==-1 && p.wait(now)==0);
    assert(p.restore(p.pack(),now) && p.enabled && !p.mask && !p.timer);
    assert(p.update(Mask,0x41,now) && !p.timer);
    assert(p.update(Timer,1,now) && p.next(now+=60000,0)==0);
    assert(p.update(Timer,0,now) && p.next(now+=60000,0)==-1);
    assert(p.update(Timer,1,now) && p.next(now+=60000,0)==0);
    assert(p.update(Linked,1,now) && p.update(Enable,0,now));
    assert(!p.enabled && !p.timer && !p.linked && p.last==-1);
    assert(p.update(Enable,1,now) && p.mask==0x41 && p.minutes==1);
    assert(!p.timer && !p.linked && p.next(now+=60000,0)==-1);
}

static void shuffle() {
    // 覆盖每种非空组合和上一条已被取消勾选的情形。每个候选项都应可达。
    for(unsigned mask=1;mask<64;mask++)for(int last=-1;last<6;last++){
        Plan<6> p;
        assert(p.update(Enable,1,0) && p.update(Timer,1,0));
        if(last>=0){
            assert(p.update(Mask,1u<<last,0));
            assert(p.next(300000,0)==last);
        }
        assert(p.update(Mask,mask,p.start) && p.update(Shuffle,1,p.start));
        unsigned possible=mask,seen=0;
        if(last>=0 && (mask&(mask-1)))possible&=~(1u<<last);
        for(unsigned seed=0;seed<6;seed++){
            Plan<6> trial=p;
            const int id=trial.next(p.start+300000,seed);
            assert(id>=0 && id<6);
            seen|=1u<<id;
        }
        assert(seen==possible);
    }
    Plan<1> one;
    assert(one.update(Enable,1,0) && one.update(Shuffle,1,0) && one.update(Timer,1,0));
    assert(one.next(300000,1)==0 && one.next(600000,2)==0);
    Plan<16> full;
    assert(full.mask==65535 && full.update(Enable,1,0));
    assert(full.update(Timer,1,0) && full.update(Mask,0x8000,0));
    assert(full.restore(full.pack(),0) && full.next(300000,0)==15);
}

// 连播与定时独立。覆盖空列表、上下首跨轮回退、随机整轮不重复和最高上传位。
static void player(){
    Plan<31> p;
    Order<31> order;
    for(unsigned mode=0;mode<2;mode++){
        for(unsigned mask=0;mask<128;mask++){
            p.mask=mask|((mask&1)?(1u<<30):0u);p.shuffle=mode;
            order.reset(p,mask*1457u);
            if(!mask){assert(order.step(false)==-1&&order.step(true)==-1);continue;}
            unsigned size=__builtin_popcount(p.mask);
            int history[80],used=0,last=-1;
            for(unsigned round=0;round<8;round++){
                unsigned left=p.mask;
                for(unsigned n=0;n<size;n++){
                    int k=order.step(true);
                    assert(k>=0&&k<31&&(left&(1u<<k)));
                    assert(size==1||last!=k);
                    if(!mode)assert(k==__builtin_ctz(left));
                    left&=~(1u<<k);
                    history[used++]=last=k;
                }
                assert(!left);
            }
            while(--used)assert(order.step(false)==history[used-1]);
            order.reset(p,13,history[0]);
            assert(order.step(true)>=0&&order.step(false)==history[0]);
        }
    }
}
int main() {
    player();
    settings();
    deadlines(1);
    deadlines(1440);
    playlist();
    shuffle();
    puts("PASS sound plan: settings, rejection, wraparound, timers, masks, shuffle and shutdown");
}
