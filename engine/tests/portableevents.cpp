// 通过 portableevents.py 运行。桌面只代替闪存和 CPU 位操作，直接执行鱼缸的帧循环。
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#ifdef _MSC_VER
#include <intrin.h>
static unsigned __builtin_popcount(unsigned x){return __popcnt(x);}
static unsigned __builtin_ctz(unsigned x){
    unsigned long bit=0;
    assert(_BitScanForward(&bit,x));
    return bit;
}
#endif

using Bytes=std::vector<uint8_t>;
static Bytes file(const std::string &path){
    std::ifstream in(path,std::ios::binary);
    assert(in);
    return Bytes(std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>());
}
namespace portableplay {
static Bytes disk;
static bool readDisk(unsigned pos,void *out,unsigned n){
    assert(pos+n<=disk.size());memcpy(out,disk.data()+pos,n);return true;
}
static bool writeDisk(unsigned pos,const void *data,unsigned n){
    assert(pos+n<=disk.size());memcpy(disk.data()+pos,data,n);return true;
}
static bool erasePage(unsigned page){
    assert(page<80);memset(disk.data()+page*4096,255,4096);return true;
}
}
#include "portableplay.h"
namespace portableplay {static Store store;}
#define CB_FISH_POLICY 1
static float fishEventDelay();
static void runPortableEvent();
#include "swim.h"
#include "portableevents.h"
#include "mapped_art.h"

static notes::Book book;
static std::ofstream output("frames.bin",std::ios::binary);
static unsigned frames;
static void capture(float dt){
    static uint16_t area[W*frameRows+2];
    const float start=pond::seconds;
    unsigned lit=0;
    for(frameTop=0;frameTop<H;frameTop+=frameRows){
        memset(area,0xa5,sizeof(area));
        portableFrame(area+1,frameTop?0.f:dt);
        assert(area[0]==0xa5a5&&area[W*frameRows+1]==0xa5a5);
        for(int i=1;i<=W*frameRows;i++)lit+=area[i]!=0;
        output.write(reinterpret_cast<const char*>(area+1),W*frameRows*2);
    }
    frameTop=0;
    assert(output.good());
    bool ready=portableplay::store.ready();
    assert(ready?lit>100:lit==0);
    assert(fabsf(pond::seconds-start-(ready?dt:0.f))<.0001f);
    ++frames;
}

static void reset(){
    care::init();
    care::data.count=0;
    for(int i=0;i<6;i++)assert(care::add(i,i,""));
    pond::init(nullptr,78621,nullptr);
    pond::autoPlay=true;
    pond::heartsLeft=pond::treasureLeft=0;
    pond::nextSwim=pond::nextPair=pond::nextSurprise=60.f;
    notes::init(&book,notes::defaults(),37,0);
}

static unsigned active(){
    using namespace pond;
    return (action==FEED?1u:0u)|(action==FISHING?2u:0u)|(school.count?4u:0u)|
           (pair.type?8u:0u)|(ascii::shake>0?16u:0u)|(heartsLeft>0?32u:0u)|
           (ascii::whale>=0?64u:0u)|(treasureLeft>0?128u:0u);
}

int main(){
    using namespace portableplay;
    packedArt::mountTestImage();
    reset();
    capture(.125f);
    disk=file("factory.bin");
    disk.resize(0x50000,255);
    assert(store.mount()&&store.meta().autoBits==255);
    capture(.125f);
    assert(pond::nextAction>14.87f&&pond::nextAction<29.f);
    // 逐位启用，每包改变间隔。每帧都重新走条带渲染，检查没有提前或重复触发。
    for(unsigned i=0;i<=8;i++){
        auto zip=file("event"+std::to_string(i)+".zip");
        unsigned mask=i<8?(1u<<i):0u;
        unsigned ms=500+125*i;
        reset();
        assert(store.begin(unsigned(zip.size()))&&store.append(zip.data(),50));
        unsigned old=store.meta().autoMs;
        capture(.125f);
        assert(store.meta().autoMs==old);
        assert(store.append(zip.data()+50,unsigned(zip.size()-50))&&store.finish());
        assert(store.meta().autoBits==mask&&store.meta().autoMs==ms&&!store.meta().spread);
        if(!mask)pond::nextSwim=pond::nextPair=pond::nextSurprise=0;
        for(unsigned k=0;k<ms/125-1;k++){
            capture(.125f);
            assert(active()==0);
            assert(fabsf(pond::nextAction-(ms*.001f-(k+1)*.125f))<.0001f);
        }
        capture(.14f);
        assert(active()==mask);
        capture(.125f);
        assert(active()==mask);
        if(i<2){
            for(unsigned j=0;j<1500&&pond::action!=pond::CRUISE;j++)pond::step(.016f);
            assert(pond::action==pond::CRUISE&&fabsf(pond::nextAction-ms*.001f)<.0001f);
        }
    }
    assert(store.rollback()&&store.meta().autoBits==128);
    reset();
    pond::autoPlay=false;
    for(int i=0;i<16;i++)capture(.125f);
    assert(!active());
    pond::autoPlay=true;
    capture(.125f);
    assert(active()==128);
    printf("portable events OK: %d rows, %u frames, 8 actions + disabled + rollback\n",frameRows,frames);
}
