// 仅依赖桌面 C++ 和固件本身，不读取系统时区、网络或设备存档。
#include "widgets.h"
#include <array>
#include <cassert>
#include <cstdio>

using namespace widgets;
static_assert(W==240 && H==240,"update widget layout checks");
constexpr int guard=2*W;
using Frame=std::array<uint16_t,W*H+2*guard>;
static Frame buffer,blank,missing;

static void checkSettings() {
    assert(valid(defaults) && config.mask==0 && reading.code==-1);
    draw(-1);
    assert(buffer==blank);
    auto bad=defaults;
    bad.version=2; assert(!valid(bad));
    bad=defaults; bad.mask=8; assert(!valid(bad));
    bad=defaults; bad.pos[Clock]=6; assert(!valid(bad));
    bad=defaults; bad.lat=-9001; assert(!valid(bad));
    bad=defaults; bad.lon=18001; assert(!valid(bad));
    bad=defaults; bad.offset=-721; assert(!valid(bad));
    bad=defaults; bad.offset=841; assert(!valid(bad));
    bad=defaults; bad.place[32]='x'; assert(!valid(bad));
    bad=defaults; bad.place[0]=char(0x80); assert(!valid(bad));
    bad=defaults; bad.lat=9000; bad.lon=-18000; bad.offset=840;
    assert(valid(bad));
    assert(!widgets::select(Count,0) && !widgets::select(Clock,8));
    assert(!memcmp(&config,&defaults,sizeof(config)));

    // 关闭的组件不占位置。穷举所有存档和每次可选操作。
    for(int mask=0;mask<8;++mask)for(int n=0;n<216;++n) {
        auto s=defaults;
        s.mask=mask;
        s.pos[0]=n%6; s.pos[1]=n/6%6; s.pos[2]=n/36;
        bool collision=false;
        for(int i=0;i<Count;++i)for(int j=0;j<i;++j)
            if((mask>>i&1)&&(mask>>j&1)&&s.pos[i]==s.pos[j])collision=true;
        assert(valid(s)==!collision);
        if(collision)continue;
        for(int k=0;k<Count;++k)for(int pos=0;pos<=7;++pos) {
            config=s;
            assert(widgets::select(k,pos) && valid(config));
            assert(config.mask==(pos==6?(mask&~(1<<k)):(mask|(1<<k))));
            if(pos<6)assert(config.pos[k]==pos);
            if(pos==6)assert(!memcmp(s.pos,config.pos,sizeof(s.pos)));
            for(int i=0;i<Count;++i)if(i!=k) {
                if(!on(i)||pos!=s.pos[i])assert(config.pos[i]==s.pos[i]);
                else if(mask&(1<<k))assert(config.pos[i]==s.pos[k]);
            }
        }
    }
    config=defaults;
    assert(widgets::select(Calendar,5) && widgets::select(Calendar,6));
    assert(widgets::select(Calendar,7) && config.pos[Calendar]==5);
    assert(widgets::select(Calendar,6) && widgets::select(Weather,5));
    assert(widgets::select(Calendar,7) && config.pos[Calendar]!=5 && config.pos[Weather]==5);
    config=defaults;
}

static void checkTime() {
    assert(localSeconds(0)==-1 && date==-1 && weekday==-1);
    auto check=[](time_t utc,int seconds,int mmdd,int day) {
        assert(localSeconds(utc)==seconds && date==mmdd && weekday==day);
    };
    assert(config.offset==480);
    check(1797688052,21*3600+47*60+32,1219,6); // 周六晚
    check(1709135999,86399,228,3);             // 2024 年闰日两侧
    check(1709136000,0,229,4);
    check(1709222400,0,301,5);
    check(1735660799,86399,1231,2);            // 2024 年最后一秒
    check(1735660800,0,101,3);
    config.offset=-210;
    check(1735689600,20*3600+30*60,1231,2);   // 西半球半小时时区，回到前一年
    config.offset=0;
    check(1740787199,86399,228,5);             // 2025 年平年
    check(1740787200,0,301,6);
    check(0,-1,-1,-1);                        // 失去校时后不得保留旧日期
    config=defaults;
}

// 在高对比色背景上检查格外像素和屏幕前后的保护区。
static void cell(int kind,int pos,int value,int info) {
    config=defaults;
    assert(widgets::select(kind,pos));
    if(kind==Weather){reading.temp=value; reading.code=info;}
    if(kind==Calendar){date=value; weekday=info;}
    buffer=blank;
    draw(value);
    int left=5+79*(pos%3),top=pos<3?5:213;
    int changed=0;
    for(int i=0;i<int(buffer.size());++i)if(buffer[i]!=blank[i]) {
        int p=i-guard;
        assert(p>=0 && p<W*H);
        int x=p%W,y=p/W;
        assert(x>=left && x<left+72 && y>=top && y<top+22);
        ++changed;
    }
    assert(changed>1000);
}

static void checkDrawing() {
    for(int pos=0;pos<6;++pos) {
        cell(Clock,pos,-1,0); missing=buffer;
        cell(Clock,pos,0,0); assert(missing!=buffer);
        cell(Clock,pos,86399,0);
        cell(Calendar,pos,-1,-1); missing=buffer;
        for(int day=0;day<7;++day) {
            cell(Calendar,pos,1219,day);
            assert(missing!=buffer);
        }
        cell(Weather,pos,0,-1); missing=buffer;
        cell(Weather,pos,23,-1); assert(missing==buffer);
        cell(Weather,pos,-1,0); assert(missing!=buffer); // 实际气温零下 1 度
        for(int code=0;code<=99;++code) {
            cell(Weather,pos,code%2?-99:99,code);
            assert(missing!=buffer);
        }
    }
    // 三个组件同时开启，合成结果应等于各自单独绘制的区域。
    missing=blank;
    for(int k=0;k<Count;++k) {
        cell(k,defaults.pos[k],k==Clock?86399:k==Weather?-12:229,k==Weather?71:4);
        for(int i=0;i<W*H;++i)if(canvas[i]!=blank[i+guard]) {
            assert(missing[i+guard]==blank[i+guard]);
            missing[i+guard]=canvas[i];
        }
    }
    config=defaults;
    config.mask=7;
    buffer=blank;
    draw(86399);
    assert(buffer==missing);

    buffer=blank;
    widgetart::draw(Count,0,0,0);
    widgetart::draw(Weather,-1,20,0);
    widgetart::draw(Clock,6,0,0);
    assert(buffer==blank);
}

int main() {
    blank.fill(0xf81f);
    buffer=blank;
    canvas=buffer.data()+guard;
    checkSettings();
    checkTime();
    checkDrawing();
    puts("OK widget settings, swaps, calendar, missing data and six 72x22 cells");
}
