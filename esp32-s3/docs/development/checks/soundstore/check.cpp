// 在 esp32-s3 目录用 C++11 编译，包含目录为 docs/development/checks/soundstore/mock 和 src。
// 不访问硬件，不依赖 ESP-IDF。每次 boot() 只清空固件的 RAM，保留模拟分区。
#ifdef NDEBUG
#undef NDEBUG
#endif
#define CYBERBOX_S3 1
#include "notes.h"
#include <stdio.h>
namespace boxgame {
struct Archive { unsigned size; };
static Archive archive;
static const Archive *art;
}
#include "soundstore.h"

namespace f=boxFiles;
namespace sim=flashMock;
static uint8_t body[64+f::maxBytes];
constexpr unsigned capacity=f::page*f::pages;
static void fresh(){
    sim::reset();
    boxgame::archive.size=614746;
    boxgame::art=&boxgame::archive;
}
static bool boot(){
    f::part=nullptr;f::region=nullptr;f::ready=f::empty=false;
    memset(f::used,0,sizeof(f::used));
    f::present=f::slot=f::progress=0;
    f::draft={};f::upload=nullptr;
    return f::mount();
}
static void locked(){
    unsigned before=sim::writes+sim::erases;
    assert(!boot()&&!f::ready&&!f::available());
    assert(!f::begin(body,f::minBytes)&&!f::removeFile(0));
    assert(before==sim::writes+sim::erases);
}
static void make(unsigned n,unsigned seed=13){
    assert(n<=f::maxBytes);
    memset(body,0,64);
    strcpy(reinterpret_cast<char*>(body),"小盒子音效");
    for(unsigned i=0;i<n;i++)body[i+64]=uint8_t(i*7+seed+i/251);
}
static void verify(unsigned id,unsigned n){
    assert(f::present&(1u<<id));
    const auto& e=f::entry(id);
    assert(e.bytes==n&&!memcmp(e.name,body,64)&&e.crc==f::crc(body+64,n));
    for(unsigned i=0;i<n;++i)assert(f::block(e.list[i/f::page])[i%f::page]==body[i+64]);
}
static void save(unsigned id,unsigned n,unsigned seed=13,bool mp3=false){
    make(n,seed);
    unsigned before=f::available(),prior=f::present;
    assert(f::begin(body,n,mp3)&&f::slot==id);
    assert(!f::begin(body,n)); // 不覆盖正在上传的文件。
    for(unsigned i=0;i<f::blocks(n);++i){
        unsigned writes=sim::writes;
        assert(f::step()==0&&sim::writes==writes+1);
        assert(f::present==prior&&f::available()==before);
    }
    assert(f::step()==1);
    f::upload=nullptr; // 由主循环清空请求。
    verify(id,n);
    assert(f::isMp3(f::entry(id))==mp3);
    assert(f::available()+f::page*f::blocks(n)==before);
}
static void boundaries(){
    make(f::minBytes);
    fresh();sim::missing=true;locked();
    fresh();sim::part.address-=f::page;locked();
    fresh();sim::part.size-=f::page;locked();
    fresh();sim::part.encrypted=true;locked();
    fresh();sim::part.flash_chip=nullptr;locked();
    fresh();boxgame::art=nullptr;locked();
    fresh();boxgame::archive.size=f::offset+1;locked();
    fresh();sim::failMap=true;locked();
    fresh();sim::flash[sim::size-1]=0;locked();
    fresh();sim::flash[sim::start]=1;locked();
    fresh();assert(boot()&&f::empty&&f::available()==capacity);
    assert(!f::begin(body,f::minBytes-1)&&!f::begin(body,f::maxBytes+1));
    assert(!f::begin(body,f::minMp3Bytes-1,true)&&!f::begin(body,f::maxBytes+1,true));
    assert(!f::begin(nullptr,f::minMp3Bytes,true));
    memset(body,0,64);assert(!f::begin(body,f::minBytes));
    body[0]=32;assert(!f::begin(body,f::minBytes));
    body[0]=0xff;assert(!f::begin(body,f::minBytes));
    body[0]='a';body[63]=1;assert(!f::begin(body,f::minBytes));
    memset(body,'a',63);body[63]=0;assert(!f::begin(body,f::minBytes));
    assert(!sim::writes&&!sim::erases);
}
static void mp3(){
    fresh();assert(boot());
    save(0,f::page);
    save(1,f::page+1,44);
    // 由旧版的结构和常量独立构造目录，比对签名、保留位和原校验范围。
    struct Legacy {
        uint32_t magic,bytes,crc;
        char name[64];
        uint16_t list[469],pad;
        uint32_t check;
    } legacy={};
    legacy.magic=0x31445541;legacy.bytes=f::page+1;legacy.crc=f::crc(body+64,legacy.bytes);
    memcpy(legacy.name,body,64);legacy.list[0]=1;legacy.list[1]=2;
    legacy.check=f::crc(&legacy,offsetof(Legacy,check));
    assert(!memcmp(&legacy,&f::entry(1),sizeof(legacy)));
    assert(!strcmp(reinterpret_cast<const char*>(f::region),"CyberBox sound library v1"));
    assert(f::removeFile(0)&&boot());
    constexpr unsigned n=2*f::page+7;
    make(n,97);
    assert(f::begin(body,n,true)&&!f::step()&&!f::step()&&!f::step());
    assert(boot()&&f::present==2&&f::available()==capacity-2*f::page); // 数据写完、目录提交前断电。
    make(f::page+1,44);verify(1,f::page+1);
    save(0,n,97,true);
    assert(boot()&&f::present==3&&f::available()==capacity-5*f::page);
    auto snapshot=f::entry(0);
    assert(f::isMp3(snapshot)&&snapshot.magic!=legacy.magic&&!f::isMp3(f::entry(1)));
    assert(snapshot.list[0]==0&&snapshot.list[1]==3&&snapshot.list[2]==4);
    uint8_t buf[n+1]={};
    buf[n]=0x5b;
    assert(f::read(snapshot,0,buf,~0u)==n&&!memcmp(buf,body+64,n)&&buf[n]==0x5b);
    assert(f::read(snapshot,f::page-3,buf,4)==4&&!memcmp(buf,body+64+f::page-3,4));
    assert(f::read(snapshot,n-1,buf,~0u)==1&&buf[0]==body[64+n-1]);
    assert(!f::read(snapshot,n,buf,4)&&!f::read(snapshot,~0u,buf,4));
    assert(!f::read(snapshot,0,buf,0)&&!f::read(snapshot,0,nullptr,4));
    snapshot.list[1]=f::pages;buf[1]=0x43;
    assert(f::read(snapshot,f::page-1,buf,4)==1&&buf[0]==body[64+f::page-1]&&buf[1]==0x43);
    assert(!f::read(snapshot,f::page,buf,4));
    snapshot.bytes=~0u;assert(!f::read(snapshot,f::maxBytes+f::page,buf,4));
    assert(f::removeFile(0)&&boot()&&f::present==2&&f::available()==capacity-2*f::page);
    make(f::page+1,44);
    assert(f::read(f::entry(1),0,buf,sizeof(buf))==f::page+1&&!memcmp(buf,body+64,f::page+1));
    save(0,f::minMp3Bytes,86,true);
    assert(boot()&&f::isMp3(f::entry(0)));
    auto &e=*reinterpret_cast<f::Entry*>(sim::flash+sim::start+f::page);
    const auto good=e;
    e.format=0;e.check=f::crc(&e,offsetof(f::Entry,check));locked();
    assert(!f::read(good,0,buf,4));
    e=good;e.bytes=f::minMp3Bytes-1;e.crc=f::crc(body+64,e.bytes);
    e.check=f::crc(&e,offsetof(f::Entry,check));locked();
}
static void pages(){
    fresh();assert(boot());
    save(0,2*f::page);
    save(1,f::page+1,44);
    assert(boot()&&!f::empty&&f::present==3&&f::available()==capacity-4*f::page);
    verify(1,f::page+1);
    assert(!f::removeFile(f::slots)&&!f::removeFile(2));
    assert(f::removeFile(0)&&!f::removeFile(0)&&f::available()==capacity-2*f::page);
    assert(boot()&&f::present==2);
    save(0,2*f::page+7,97);
    assert(f::entry(0).list[0]==0&&f::entry(0).list[1]==1&&f::entry(0).list[2]==4);
    assert(boot()&&f::available()==capacity-5*f::page);
    verify(0,2*f::page+7);
    make(f::page+1,44);verify(1,f::page+1);
    assert(f::removeFile(1)&&f::removeFile(0)&&boot()&&!f::present&&f::available()==capacity);
    for(unsigned i=0;i<sim::start;++i)assert(sim::flash[i]==0x4e);
}
static void full(){
    fresh();assert(boot());
    save(0,f::maxBytes);
    const unsigned rest=f::available();
    assert(rest>0&&rest<=f::maxBytes&&!f::begin(body,rest+1));
    save(1,rest);
    assert(boot()&&!f::available()&&!f::begin(body,f::minBytes));
    assert(f::removeFile(1)&&f::available()==rest);
    fresh();assert(boot());
    for(unsigned i=0;i<f::slots;i++)save(i,f::minBytes,i);
    assert(boot()&&f::available()>0&&!f::begin(body,f::minBytes));
    assert(f::removeFile(8));save(8,f::minBytes+1);
    assert(boot()&&f::present==(1u<<f::slots)-1);
}
static void faults(){
    fresh();assert(boot());
    make(2*f::page);
    assert(f::begin(body,2*f::page)&&f::step()==0);
    assert(boot()&&!f::present&&f::available()==capacity); // 仅写入数据页时断电。
    assert(f::begin(body,2*f::page));
    sim::wrongWrite=true;
    assert(f::step()==-1);
    sim::wrongWrite=false;
    assert(boot()&&!f::present&&f::available()==capacity);
    assert(f::begin(body,2*f::page)&&!f::step()&&!f::step());
    sim::failWrite=true;
    assert(f::step()==-1); // 目录写入失败。
    sim::failWrite=false;
    assert(boot()&&!f::present&&f::available()==capacity);
    save(0,2*f::page);
    sim::failErase=true;
    assert(!f::removeFile(0)&&f::present==1&&f::available()==capacity-2*f::page);
    sim::failErase=false;
    assert(boot());verify(0,2*f::page);
}
static void corrupt(){
    fresh();assert(boot());
    save(0,2*f::page);
    save(1,2*f::page);
    auto &e=*reinterpret_cast<f::Entry*>(sim::flash+sim::start+2*f::page);
    const auto good=e;
    e.check^=1;locked();
    for(int i=0;i<6;++i){
        e=good;
        if(i==0)e.magic^=1;
        if(i==1)e.bytes=f::maxBytes+1;
        if(i==2)e.list[1]=f::pages;
        if(i==3)e.list[0]=e.list[1];
        if(i==4)e.list[0]=0;
        if(i==5)e.name[0]=0;
        e.check=f::crc(&e,offsetof(f::Entry,check));
        locked();
    }
    e=good;
    sim::flash[sim::start+f::page*(f::first+e.list[1])+35]^=1;
    locked();
}
int main(){
    boundaries();pages();mp3();full();faults();corrupt();
    puts("OK soundstore legacy, MP3, fragmented reads, reload, capacity, slots, corruption, ownership, I/O faults");
}
