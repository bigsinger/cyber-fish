// 实际的多玩法渲染头。桌面只提供状态接口，用同一选择和随机种子对照整帧与五条带。
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
#ifdef _MSC_VER
#include <intrin.h>
static int __builtin_popcount(unsigned n){return int(__popcnt(n));}
static int __builtin_ctz(unsigned n){unsigned long i;_BitScanForward(&i,n);return int(i);}
#endif
#include "swim.h"
namespace c3modes {
struct View {uint32_t mask;uint8_t bg,style,extra;};
static uint8_t mode;
static View active;
static View &view(){return active;}
}
#include "c3games.h"

static constexpr int whole=W*H,area=W*frameRows;
static uint16_t guarded[whole+area+whole],expected[area];
static unsigned frames;
static uint32_t capture(){
    using namespace c3games;
    uint32_t hash=0,seed=0;
    float stamp=0;
    ++frames;
    for(int top=0;top<H;top+=frameRows){
#ifndef FISH_FULL_TEST
        frameTop=top;
#endif
        auto *out=guarded+whole;
        memset(guarded,0xa5,sizeof(guarded));
        memset(out,frameRows==H?0x55:0xbb,area*2);
        draw(out,top?0:.159f);
        if(pond::brightness<100)pond::dimFrame(out,pond::brightness);
        if(top==0){seed=pond::state;stamp=now;}
        assert(pond::state==seed&&now==stamp);
        for(int i=0;i<whole;i++)assert(guarded[i]==0xa5a5&&out[area+i]==0xa5a5);
        for(int i=0;i<area;i++)hash=hash*31u+out[i];
#ifdef FISH_FULL_TEST
        assert(fwrite(out,2,area,stdout)==area);
#else
        assert(fread(expected,2,area,stdin)==area);
        if(memcmp(out,expected,area*2)){
            fprintf(stderr,"帧 %u 玩法 %u 背景 %u 画风 %u 条带 %d 不一致\n",frames,mode,view().bg,view().style,top);
            abort();
        }
#endif
    }
    return hash;
}
int main(){
#ifdef _WIN32
    _setmode(_fileno(stdout),_O_BINARY);_setmode(_fileno(stdin),_O_BINARY);
#endif
    using namespace c3games;
    static notes::Book book;
    notes::init(&book,notes::defaults(),37,0);
    pond::state=37843;ascii::timeOfDay=35613;
    widgets::date=1219;widgets::weekday=4;
    int combinations=0;
    const int modes[]={Fireworks,Farm,Grass,Space,Market,
#ifdef CYBERBOX_C3_EXPANDED
        Pets,City,Faith,
#endif
    };
    for(int m:modes){
        mode=m;
        unsigned all=m==Fireworks?32767u:m==Space?0xffffffu:m==Market?4095u:63u;
        int n=m==Space?1:6;
#ifdef CYBERBOX_C3_EXPANDED
        if(m==Pets){all=0x3ffffu;n=9;}
        if(m==City){all=255;n=7;}
        if(m==Faith)n=13;
#endif
        for(int bg=0;bg<n;++bg)for(int s=0;s<3;s++){
            ++combinations;
            view()={all,uint8_t(bg),uint8_t(s),uint8_t(s!=2)};
            widgets::config.mask=s==1?5:0;
            pond::autoPlay=s!=2;pond::brightness=s?72:100;pond::mirror=s==1;
            reset();
            uint32_t before=capture();
            for(unsigned op=0;op<=8;op++){trigger(op,120,120);capture();}
            trigger(8,0,0);capture();trigger(8,239,239);capture();
            view().mask=0;capture();
            view().mask=all;
#ifdef CYBERBOX_C3_EXPANDED
            if(m==City)trigger(2*(bg<4?bg:0),120,76);
            else
#endif
            trigger(3,120,76);
            assert(before!=capture());
        }
        reset();pond::autoPlay=true;
        for(int j=0;j<100;++j)capture();
    }
#ifdef CYBERBOX_C3_EXPANDED
    mode=Pets;
    for(int k=0;k<18;++k){
        view()={1u<<k,6,0,0};
        reset();capture();
        assert(petCount==1&&pets[0].kind==k);
        trigger(8,pets[0].x,pets[0].y);
        assert(action[Pets]==1&&focus==k);
        capture();
        trigger(8,0,0);assert(action[Pets]==8);capture();
        trigger(5,120,120);for(int j=0;j<12;++j)capture();
        trigger(4,120,120);capture();
        trigger(7,120,120);capture();
    }
    mode=City;
    for(int bg=0;bg<4;++bg){
        view()={255,uint8_t(bg),0,1};reset();
        for(int side=0;side<2;++side){
            trigger(8,side*239,120);
            assert(action[City]==2*bg+side);
            for(int j=0;j<40;++j)capture();
        }
    }
#endif
    mode=Space;view().extra=1;
    for(int k=0;k<24;k++){view().mask=1u<<k;capture();assert(data.star==k);}
    trigger(7,120,120);assert(quiz);capture();
    trigger(8,1,1);assert(!quiz);capture();
    mode=Fireworks;
    for(int k=0;k<15;k++){
        view().mask=1u<<k;reset();
        for(int i=0;i<13;i++)capture();
    }
#ifndef FISH_FULL_TEST
    assert(fgetc(stdin)==EOF);
    fprintf(stderr,"C3 新增玩法 %d 组，%u 帧，%u 像素，条带与整帧一致\n",combinations,frames,frames*whole);
#endif
}
