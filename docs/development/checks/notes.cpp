// 使用设备端实际的轮播、字形和增删逻辑。虚拟毫秒时钟不依赖主机时区或睡眠。
#include "notes.h"
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

namespace ns=notes;
using Bytes=std::vector<uint8_t>;
static ns::Book memory;
static uint16_t target[W*H];

static void reset(uint32_t now=0) {
    memset(&memory,0,sizeof(memory));
    ns::init(&memory,ns::defaults(),123,now);
    assert(ns::valid(ns::config) && ns::status().playing==-1);
    assert(!ns::status().enabled && ns::status().wait==300);
}

static void step(uint32_t now,bool events=true) {
    ns::tick(now,events);
    ns::draw();
}

static void schedule() {
    static_assert(ns::period==300000,"five real minutes");
    reset();
    step(300000);
    assert(ns::playing==-1 && ns::remaining==300000);
    ns::enable(true);
    step(599999);
    assert(ns::playing==-1 && ns::remaining==1 && ns::status().wait==1);
    step(600000);
    assert(ns::automaticCard && ns::playing==2 && ns::indexNow==0 && ns::status().next==1);
    step(600001,false); // 主开关关掉时，停止自动卡片并冻结剩余时间。
    assert(ns::playing==-1 && ns::remaining==300000);
    step(910000,false);
    step(1209999);
    assert(ns::playing==-1 && ns::remaining==1);
    step(1210000);
    assert(ns::playing==2 && ns::indexNow==1);
    ns::enable(false);
    assert(ns::playing==-1);
    step(1510000);
    assert(ns::status().next==2 && ns::playing==-1);
    assert(ns::play(1,5,1510000,false)); // 关闭自动轮播仍可手动播放
    step(1511000,false);
    assert(ns::playing==1 && ns::status().next==2 && !ns::automaticCard);

    // 手动预览跨过触发点时，先读完预览，随后仍从原本应播的第一条开始。
    reset();ns::enable(true);
    step(299000);
    assert(ns::play(2,6,299000,false));
    uint32_t end=299000+memory.card.durationMs;
    step(300000);
    assert(ns::playing==2 && ns::indexNow==6 && ns::status().next==0 && ns::remaining==0);
    step(end-1);assert(ns::indexNow==6);
    step(end);assert(ns::playing==-1 && ns::status().next==0);
    step(end+1);assert(ns::indexNow==0 && ns::status().next==1 && ns::automaticCard);
    ns::choose(3);
    assert(ns::playing==-1 && ns::remaining==300000 && ns::status().next==0);
    ns::choose(2);
    assert(ns::status().next==1);

    // 分别让计时周期和播放窗口跨过 millis() 的 32 位回绕点。
    for(uint32_t start:{UINT32_MAX-1000u,UINT32_MAX-301000u}) {
        reset(start); ns::enable(true);
        step(start+299999);assert(ns::playing==-1 && ns::remaining==1);
        uint32_t due=start+300000;
        step(due);assert(ns::indexNow==0 && ns::playing==2);
        step(due+memory.card.durationMs-1);assert(ns::playing==2);
        step(due+memory.card.durationMs);assert(ns::playing==-1);
        step(due+300000);assert(ns::indexNow==1);
    }
}

// 记录格式由测试独立组装，不依赖网页生成器。
static Bytes record(const std::string &text,unsigned n) {
    Bytes data(2+text.size()+n*51,0);
    data[0]=uint8_t(n);
    memcpy(data.data()+1,text.data(),text.size());
    for(unsigned i=0;i<n;++i) {
        auto pos=2+text.size()+51*i;
        data[pos]=uint8_t(i%20+1);
        data[pos+1]=0x80;
    }
    return data;
}
static bool validRecord(const Bytes &b){return ns::check(b.data(),b.size());}

static void presets() {
    reset();
    assert(!ns::play(0,0,0,false) && !ns::play(1,8,0,false) && !ns::play(6,0,0,false));
    constexpr auto letters=sizeof(notepresets::alphabet)/sizeof(noteart::Glyph);
    for(unsigned f=1;f<6;++f) {
        ns::choose(f);
        assert(ns::count(f)==8);
        for(unsigned i=0;i<8;++i) {
            const auto &p=notepresets::groups[f-1][i];
            assert(p.count>0 && p.count<=32 && !strcmp(p.text,ns::text(f,i)));
            Bytes data=record(p.text,p.count);
            auto *first=data.data()+2+strlen(p.text);
            for(int j=0;j<p.count;++j) {
                assert(p.glyphs[j]<letters);
                const auto &g=notepresets::alphabet[p.glyphs[j]];
                memcpy(first+51*j,&g,51);
            }
            assert(validRecord(data));
            ns::config.direction=i%5;
            assert(ns::play(f,i,0,false));
            assert(ns::heading>=0 && ns::heading<=3 && (i%5==4||unsigned(ns::heading)==i%5));
            assert(memory.card.category==f && memory.card.direction==ns::heading);
            assert(!memcmp(memory.glyphs,first,p.count*51));
            step(1000);
            assert(ns::playing==int(f) && ns::indexNow==int(i) && ns::status().next==0);
            step(memory.card.durationMs);assert(ns::playing==-1);
        }
    }
    reset();ns::enable(true);
    for(unsigned i=1;i<=9;++i) {
        step(i*300000);
        assert(ns::indexNow==int((i-1)%8) && ns::status().next==i%8);
        step(i*300000+memory.card.durationMs);
    }
}

static void records() {
    assert(!ns::check(nullptr,0));
    auto single=record("A",1);
    assert(single.size()==54 && validRecord(single));
    assert(validRecord(record("A 鱼🌙",4)));
    assert(!validRecord(record(" \xE3\x80\x80",2)));
    assert(!validRecord(record("AB",1)));
    assert(!validRecord(record("A\nB",3)));
    assert(!validRecord(record("\xED\xA0\x80",1))); // UTF-16 代理区
    assert(!validRecord(record("\xC0\x80",1)));     // 超长编码
    assert(!validRecord(record("\xF4\x90\x80\x80",1)));
    assert(!validRecord(record("\xE9\xB1",1)));     // 截断的汉字
    auto bad=single;bad[2]='x';assert(!validRecord(bad));
    bad=single;bad[3]=0;assert(!validRecord(bad));
    bad=single;bad[3]=21;assert(!validRecord(bad));
    bad=single;bad[4]=0;assert(!validRecord(bad));
    bad=single;bad[4]=0x40;assert(!validRecord(bad)); // 唯一的点在宽度 1 之外
    bad=single;bad[3]=19;bad.back()|=1;
    assert(!validRecord(bad)); // 正常笔画之外，末行第 20 列还有一个越界点
    bad[3]=20;assert(validRecord(bad));
    assert(!validRecord(record(std::string(65,'A'),65)));
    std::string full;
    for(int i=0;i<64;i++)full+="🌙";
    auto maxRecord=record(full,64);
    assert(maxRecord.size()==3522 && validRecord(maxRecord));
    assert(!ns::check(maxRecord.data(),maxRecord.size()-1));
    maxRecord.push_back(0);assert(!validRecord(maxRecord));
}

static void custom() {
    auto bad=ns::defaults();bad.order[1]=0;assert(!ns::valid(bad));
    bad=ns::defaults();bad.direction=5;assert(!ns::valid(bad));
    bad=ns::defaults();bad.next[1]=8;assert(!ns::valid(bad));
    reset();ns::choose(0);ns::enable(true);
    step(300000);
    assert(ns::playing==-1 && ns::remaining==300000);
    for(unsigned i=0;i<32;++i) {
        std::string s="鱼"+std::to_string(i);
        auto b=record(s,unsigned(s.size()-2));
        assert(validRecord(b));
        ns::update(ns::capacity,b.data(),b.size());
        assert(ns::text(0,i)==s && ns::valid(ns::config));
    }
    assert(ns::status().count==32);
    step(600000);
    assert(ns::playing==0 && ns::indexNow==0 && ns::status().next==1);
    const auto rev=ns::status().revision;
    ns::move(0,31);
    assert(ns::playing==-1 && ns::status().revision!=rev && ns::status().next==0);
    assert(!strcmp(ns::text(0,0),"鱼1") && !strcmp(ns::text(0,31),"鱼0"));
    ns::move(31,1);
    assert(!strcmp(ns::text(0,1),"鱼0") && !strcmp(ns::text(0,2),"鱼2"));
    auto replacement=record("晚安",2);
    ns::update(1,replacement.data(),replacement.size());
    assert(ns::play(0,1,600000,false));
    assert(!memcmp(memory.glyphs,replacement.data()+8,2*51));
    ns::config.next[0]=2;
    ns::update(0,nullptr,0);
    assert(ns::playing==-1 && ns::status().count==31 && ns::status().next==1);
    assert(!strcmp(ns::text(0,0),"晚安") && !strcmp(ns::text(0,1),"鱼2"));
    const auto persisted=ns::config;
    ns::init(&memory,persisted,999,0);ns::reconcile();
    assert(ns::size==31 && ns::status().next==1 && !strcmp(ns::text(0,0),"晚安"));
    while(ns::size)ns::update(0,nullptr,0);
    assert(ns::valid(ns::config) && ns::remaining==300000 && ns::status().next==0);
}

int main() {
    canvas=target;
    schedule();presets();records();custom();
    puts("OK 300000 ms, manual and automatic playback, wraparound, 40 presets and 32 custom records");
}
