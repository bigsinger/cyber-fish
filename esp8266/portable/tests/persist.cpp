// 只在电脑运行。本文件内的 ESP 为内存模型，没有 SDK、串口或网络调用。
#define FISH_STORAGE_HOST 1
#define FISH_C3 1
#define FISH_8266 1
#include <cassert>
#include <cstdlib>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

using Bytes=std::vector<uint8_t>;
static uint32_t FS_PHYS_ADDR=0x300000,FS_PHYS_SIZE=0xfa000;
static uint32_t millis(){return 0;}
static void yield(){}
struct Nor {
    static constexpr unsigned start=0x320000,end=0x370000;
    Bytes data=Bytes(end-start,255);
    uint32_t advertised=0x400000,physical=0x400000;
    int writes=0,erases=0,cut=-1;
    size_t prefix=0;
    uint32_t getFlashChipSize(){return advertised;}
    uint32_t getFlashChipRealSize(){return physical;}
    uint32_t random(){return 1234;}
    uint8_t *range(unsigned at,size_t n){
        assert(at>=start&&at<end&&n&&n<=end-at&&!((at|n)&3));
        return data.data()+at-start;
    }
    bool flashRead(unsigned at,uint32_t *out,size_t n){
        assert(!(uintptr_t(out)&3));memcpy(out,range(at,n),n);return true;
    }
    bool flashWrite(unsigned at,const uint32_t *src,size_t n){
        assert(!(uintptr_t(src)&3));
        ++writes;
        auto *dst=range(at,n);
        bool fail=--cut==0;
        if(fail&&n>prefix)n=prefix;
        auto *p=reinterpret_cast<const uint8_t*>(src);
        for(size_t i=0;i<n;i++){
            assert((dst[i]&p[i])==p[i]);
            dst[i]&=p[i];
        }
        return !fail;
    }
    bool flashEraseSector(unsigned s){
        ++writes;++erases;
        bool fail=--cut==0;
        memset(range(s*4096,4096),255,fail&&prefix<4096?prefix:4096);
        return !fail;
    }
} ESP;

#include "persist8266.h"
#include "care.h"
#include "notes.h"
namespace remote {
enum Op { NOTE_AUTO,NOTE_MASK,NOTE_DIR,NOTE_PLAY,NOTE_STOP,NOTE_REMOVE,NOTE_SHUFFLE,NOTE_MINUTES,
          NOTE_STEP,NOTE_RUN,NOTE_TEXT };
enum Reply { ACCEPT,BUSY,INVALID,FULL,NO_SAVE,NOTE_STALE,NOTE_EMPTY,NOTE_READONLY };
struct Request {Op op;uint32_t a,b,c;uint8_t *body;};
}
#include "notemanager.h"

static Preferences prefs,net;
static uint64_t workspace[512];
static void boot(){
    free(notes::book);notes::book=nullptr;
    persist8266::initialized=false;
    ESP.cut=-1;
    assert(prefs.begin("lagoon")&&net.begin("lagoonNet"));
    notes::begin(prefs,true,workspace);
    assert(notes::book);
}
static void guard(){
    ESP.physical=0x200000;assert(!prefs.begin("lagoon"));ESP.physical=0x400000;
    ESP.advertised=0x100000;assert(!prefs.begin("lagoon"));ESP.advertised=0x400000;
    FS_PHYS_ADDR=0x200000;assert(!prefs.begin("lagoon"));FS_PHYS_ADDR=0x300000;
    for(unsigned p:{0u,8191u,65535u,65536u,unsigned(ESP.data.size()-1)}){
        ESP.data[p]=5;
        auto before=ESP.data;boot();
        assert(!notes::writable);
        if(p<65536)assert(!prefs.putUInt("layout3",45));
        assert(!notestore::write(0,ESP.data.data(),100));
        assert(ESP.data==before&&ESP.writes==0);
        ESP.data[p]=255;
    }
    boot();assert(notes::writable&&ESP.writes==0);
}
static void settings(){
    assert(!prefs.getBytesLength("home")&&!prefs.isKey("pets2"));
    uint8_t profile[98]={1,2,3},out[98]={};
    assert(net.putBytes("home",profile,sizeof(profile))==sizeof(profile));
    assert(!prefs.getBytesLength("home")&&net.isKey("home"));
    assert(!net.getBytes("home",out,97));
    assert(net.getBytes("home",out,98)==98&&!memcmp(profile,out,98));
    assert(prefs.putUInt("periods",123456u)==4);
    assert(prefs.putBytes("widgets1",profile,46)==46);
    assert(!prefs.putBytes("other",profile,1)&&!net.putBytes("layout3",profile,4));
    boot();
    assert(net.getBytesLength("home")==98&&prefs.getUInt("periods")==123456u);
    assert(net.remove("home"));boot();assert(!net.isKey("home"));
    assert(!prefs.putBytes("widgets1",profile,105));
    for(unsigned i=1;i<=513;i++)assert(prefs.putUInt("layout3",i)==4);
    assert(ESP.erases>0);boot();
    int count=ESP.writes;
    assert(prefs.getUInt("layout3")==513&&prefs.putUInt("layout3",513)==4&&ESP.writes==count);
    nvs_handle_t h;
    assert(nvs_open("lagoon",NVS_READONLY,&h)==ESP_OK);
    care::Save save={};size_t size=sizeof(save);
    assert(nvs_get_blob(h,"pets2",&save,&size)==ESP_ERR_NVS_NOT_FOUND);
    for(unsigned i=1;i<=8;i++){
        save.nextId=i;
        assert(!prefs.matches("pets2",&save,sizeof(save)));
        assert(prefs.putBytes("pets2",&save,sizeof(save))==sizeof(save));
        assert(prefs.matches("pets2",&save,sizeof(save)));
        assert(!prefs.matches("pets2",&save,sizeof(save)-1));
        save.box[19].name[3]='x';
        assert(!prefs.matches("pets2",&save,sizeof(save)));
        save.box[19].name[3]=0;
    }
    // 写满四个养成扇区后，枚举擦除、写头、正文和最后提交点的突然掉电。
    auto before=ESP.data;
    save.nextId=9;
    int writes=ESP.writes;
    assert(prefs.putBytes("pets2",&save,sizeof(save))==sizeof(save));
    int steps=ESP.writes-writes;assert(steps>=7);
    for(int cut=1;cut<=steps;cut++)for(unsigned prefix:{0u,1u,3u,16u,256u,4096u}){
        ESP.data=before;boot();
        ESP.cut=cut;ESP.prefix=prefix;
        assert(!prefs.putBytes("pets2",&save,sizeof(save)));
        boot();
        care::Save read={};size=sizeof(read);
        assert(nvs_get_blob(h,"pets2",&read,&size)==ESP_OK&&size==sizeof(read));
        assert(read.nextId==8||read.nextId==9);
        assert(prefs.getUInt("layout3")==513);
    }
    ESP.data=before;boot();
}
static Bytes record(const std::string &s,unsigned count){
    Bytes b(s.size()+2+count*51);
    b[0]=uint8_t(count);memcpy(b.data()+1,s.c_str(),s.size()+1);
    for(unsigned i=0;i<count;i++){
        auto *g=b.data()+s.size()+2+i*51;
        g[0]=uint8_t(i%20+1);g[1]=128;
    }
    assert(notes::check(b.data(),b.size()));return b;
}
static remote::Reply replace(unsigned f,unsigned keep,const Bytes &b){
    Bytes body(5,0);
    body.push_back(1);body.push_back(f?'B':'A');
    for(unsigned i=0;i<keep;i++){body.push_back(uint8_t(i));body.push_back(128);}
    body.push_back(uint8_t(b.size()));body.push_back(uint8_t(b.size()>>8));
    body.insert(body.end(),b.begin(),b.end());
    return notes::handle({remote::NOTE_TEXT,f,notes::revision,unsigned(body.size()-5),body.data()});
}
static void library(){
    auto a=record("abc",3),b=record("测",1);
    assert(replace(0,0,a)==remote::ACCEPT);
    assert(replace(0,0,b)==remote::ACCEPT);
    auto before=ESP.data;
    int writes=ESP.writes;
    assert(replace(0,0,a)==remote::ACCEPT);
    int steps=ESP.writes-writes;assert(steps>=7);
    for(int cut=1;cut<=steps;cut++)for(unsigned prefix:{0u,2u,4u,128u,4096u}){
        ESP.data=before;boot();
        assert(notes::writable&&notes::count(0)==1);
        ESP.cut=cut;ESP.prefix=prefix;
        assert(replace(0,0,a)==remote::NO_SAVE);boot();
        assert(notes::count(0)==1);
        std::string text=notes::text(0,0);assert(text=="测"||text=="abc");
        assert(notes::play(0,0,0,false));
    }
    ESP.data=before;boot();
    // 原行使用引用，每次仅附一条新正文，测试 32 个自定义槽与最大点阵。
    std::string full;for(int i=0;i<64;i++)full+="🐟";
    auto large=record(full,64);assert(large.size()==3522);
    for(unsigned i=0;i<32;i++)assert(replace(0,i,large)==remote::ACCEPT);
    assert(replace(1,0,a)==remote::FULL);
    boot();assert(notes::count(0)==32&&notes::writable);
    for(unsigned i=0;i<32;i++){
        assert(std::string(notes::text(0,i))==full);
        assert(notes::play(0,i,0,false));
        assert(!memcmp(notes::book->glyphs,large.data()+2+full.size(),64*51));
    }
    assert(notes::handle({remote::NOTE_MASK,1,notes::revision,0,nullptr})==remote::ACCEPT);
    notes::persist(prefs,true);boot();assert(notes::config.mask==1);
}
int main(){
    guard();settings();library();
    printf("PASS ESP8266 settings, power loss, guard ranges, 32 x 64-glyph notes, %zu B book + %zu B edit on host\n",
           sizeof(notes::Book),sizeof(notes::Edit));
    free(notes::book);
}
