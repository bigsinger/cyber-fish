// 同一份源码构建一次完整帧、一份 48 行或 8 行条带。参考值经二进制流传给条带测试。
#include "swim.h"
#include <cassert>
#include <cstdlib>
#include <initializer_list>
#include <cstdio>
#include <cstring>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace {
using namespace pond;
constexpr int full=W*H, area=W*frameRows;
#ifdef FISH_FULL_TEST
static_assert(frameRows==H,"reference must use a full frame");
#elif defined(FISH_8266)
static_assert(frameRows==8 && H%frameRows==0,"expected thirty equal strips");
static_assert(sizeof(c3art::Reader)<=(FISH_EXTRA?2672u:364u),"unexpected RAM cost");
#else
static_assert(frameRows==48 && H%frameRows==0,"expected five equal strips");
#endif
static uint16_t guarded[full+area+full], reference[area];
static notes::Book book;
static int frames, comparisons, failures, differing, combinations;

void capture(const char *label,float elapsed=.043f) {
    assert(care::data.count==9);
    uint16_t *buf=guarded+full;
    float after=0;
    uint32_t seed=0;
    ++frames;
    for(int top=0;top<H;top+=frameRows){
#ifndef FISH_FULL_TEST
        frameTop=top;
#endif
        // 前后各留一帧保护区，能定位忘记减去起始行的直接像素写入。
        memset(guarded,0xa5,sizeof guarded);
        memset(buf,frameRows==H?0x33:0xbb,area*sizeof(*buf));
        frame(buf,top?0.f:elapsed);
        if(!top){after=seconds;seed=state;}
        assert(seconds==after && state==seed);
        for(int i=0;i<full;++i){
            if(guarded[i]!=0xa5a5||buf[area+i]!=0xa5a5){
                fprintf(stderr,"越界 %s scene=%d style=%d top=%d offset=%d\n",label,scene,style,top,i);
                abort();
            }
        }
#ifdef FISH_FULL_TEST
        assert(fwrite(buf,sizeof(*buf),area,stdout)==area);
#else
        assert(fread(reference,sizeof(*buf),area,stdin)==area);
        comparisons+=area;
        if(!memcmp(reference,buf,sizeof reference))continue;
        int first=-1,n=0;
        for(int px=0;px<area;++px)if(reference[px]!=buf[px]){
            if(first<0)first=px;
            ++n;
        }
        differing+=n;
        if(++failures<=16)
            fprintf(stderr,"帧 %d %s scene=%d style=%d mirror=%d brightness=%d top=%d "
                           "差异 %d，首处 (%d,%d) 整帧=%04x 条带=%04x\n",
                    frames,label,scene,style,int(mirror),brightness,top,n,
                    first%W,top+first/W,reference[first],buf[first]);
#endif
    }
#ifndef FISH_FULL_TEST
    frameTop=0;
#endif
}

void reset(int bg,int look,int index){
    care::init();
    care::data.count=0;
    for(int i=0;i<9;++i)assert(care::add((index+i)%speciesCountC3,(index+i)%10,""));
    init(nullptr,3547+index,nullptr);
    autoPlay=false;mirror=false;brightness=100;
    heartsLeft=treasureLeft=0;
    ascii::timeOfDay=10*3600+8*60+23;
    widgets::config=widgets::defaults;
    widgets::reading.temp=-6;
    widgets::reading.code=2;
    widgets::date=1220;widgets::weekday=2;
    notes::init(&book,notes::defaults(),37,0);
    setScene(bg);style=look;
    assert(scene==bg && supportsScene(bg) && supportsStyle(style));
    // 多只宠物覆盖第 48、96、144、192 行，混合左右朝向、俯仰及触摸反馈。
    for(int i=0;i<9;i++){
        auto &f=group[i];
        f.x=28.f+i%3*88.f;
        f.y=48.f*(i%4+1)+(i/4-1)*3.f;
        f.phase=2.2f*i+.7f;
        f.yaw=i%2?pi:.13f;
        f.pitch=.17f*(i%3-1);
        f.reaction=i==2?.6f:0;
    }
}

void matrix(){
    for(int bg=0;bg<sceneCount;bg++)if(supportsScene(bg)){
        for(int look=0;look<styleCount;look++)if(supportsStyle(look)){
            reset(bg,look,combinations++);
            seconds=1.2f*bg+.57f*look;
            for(int i=0;i<4;++i){
                mirror=(i&1)!=0;
                brightness=i<2?100:39;
                care::data.aerator=i>=2;
                if(i!=0){
                    for(int k=0;k<3;++k)assert(widgets::select(k,(i+look+bg+k)%6));
                    assert(widgets::valid(widgets::config));
                }
                capture("场景画风");
            }
        }
    }
    assert(combinations==(FISH_EXTRA?108:42));
}

void interactions(int bg,int look){
    reset(bg,look,0);
    start(FEED);assert(action==FEED);
    for(int i=0;i<90;++i)step(.016f);
    capture("喂食");
    reset(bg,look,0);
    visit();assert(school.count);
    school.x=124;school.y=96;school.near=false;capture("过路鱼后景");
    school.near=true;capture("过路鱼前景");
    assert(encounter());pair.age=2.25f;capture("相遇");
    scare();capture("惊鱼");
    ascii::whale=5.1f;
    heartsLeft=3.7f;treasureLeft=2.4f;
    capture("鲸鱼、爱心和寻宝");
    showcase=24;capture("试映");
    float paused=seconds;
    showcase=.03125f;capture("试映最后一帧",.03125f);
    assert(!showcase&&seconds==paused);
    capture("试映恢复",.03125f);
    assert(seconds>paused);
    reset(bg,look,0);
    for(int d=0;d<4;d++){
        notes::config.direction=d;
        assert(notes::play(1,d,0,false));
        for(unsigned ms: {240u,920u,book.card.durationMs-210u}){
            notes::tick(ms,false);
            assert(notes::playing>=0);
            capture("温馨提示");
        }
        notes::stop();
    }
    for(int land=0;land<=1;++land){
        reset(bg,look,0);
        start(FISHING);assert(action==FISHING);
        // 此处只覆盖两种画面，随机概率由 events.cpp 另测。
        fight.land=land!=0;
        capture("抛钩");
        bool hookedFrame=false,outcome=false;
        for(int tick=0;tick<1000 && action==FISHING;tick++){
            step(.016f);
            if(!hookedFrame && hooked()){
                hookedFrame=true;
                capture("挣扎");
            }
            if(!outcome && fight.resolved){
                outcome=true;
                capture(land?"钓起":"脱钩");
                capture("水花",.15f);
            }
        }
        assert(hookedFrame && outcome && action==CRUISE && caught==unsigned(land) && escaped==unsigned(!land));
    }
}
}

int main(){
#ifdef _WIN32
    _setmode(_fileno(stdout),_O_BINARY);
    _setmode(_fileno(stdin),_O_BINARY);
#endif
    matrix();
    interactions(4,2);
    interactions(20,4);
#if FISH_EXTRA
    interactions(24,5);
    interactions(27,2);
#endif
#ifndef FISH_FULL_TEST
    assert(getchar()==EOF && comparisons==frames*full);
    fprintf(stderr,"%s %d 个场景画风组合，%d 帧，%d 像素，不一致 %d\n",
            FISH_EXTRA?"扩展":"基础",combinations,frames,comparisons,differing);
    if(failures)return 1;
#endif
    return 0;
}
