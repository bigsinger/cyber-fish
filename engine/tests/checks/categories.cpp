// 离线检查分类页的原子更新、CBP2 升级、容量边界及坏页保护。
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
static void *ps_malloc(size_t n){return malloc(n);}
namespace packages {
constexpr unsigned page=4096,pages=40,classOwner=37,sharedSignature=0x33504243;
static uint8_t flash[(pages+2)*page];
static bool readDisk(unsigned p,void *out,unsigned n){
    assert(p+n<=sizeof(flash));memcpy(out,flash+p,n);return true;
}
static uint32_t crc32(uint32_t seed,const void *src,unsigned size){
    auto p=static_cast<const uint8_t*>(src);
    uint32_t c=~seed;
    while(size--){
        c^=*p++;
        for(int i=0;i<8;i++)c=(c>>1)^((c&1)?0xedb88320:0);
    }
    return ~c;
}
struct Disk {unsigned magic=0,api=2;uint8_t owner[pages]={};};
struct Mock {
    Disk disk,next;
    bool ready=true,upload=false,failCommit=false;
    int failure=-1;
    unsigned freeBytes(){
        unsigned n=0;for(auto v:disk.owner)if(!v)n+=page;return n;
    }
    bool write(unsigned p,const void *data,unsigned size){
        assert(p>=2&&p<pages+2&&size==page&&!disk.owner[p-2]);
        if(failure==0)return false;
        if(failure>0)--failure;
        memcpy(flash+p*page,data,size);return true;
    }
    bool commit(bool onlyPlugins){
        assert(onlyPlugins&&next.api==3&&next.magic==sharedSignature);
        if(failCommit)return false;
        disk=next;return true;
    }
} mock,*db=&mock;
}
#include "../../src/classstore.h"
static bool save(const std::string& text,unsigned rev){
    classes::PageSet p;
    return p.commit(text.data(),unsigned(text.size()),rev);
}
static void expect(const std::string& text,unsigned rev){
    classes::PageSet p;
    assert(p.read()&&p.rev()==rev);
    if(!rev){assert(!p.buf);return;}
    assert(p.header().size==text.size()&&text==p.data());
}
int main(){
    using namespace packages;
    auto &owner=mock.disk.owner;
    owner[1]=36;owner[4]=2;owner[8]=19;
    const auto start=mock.freeBytes();
    const std::string a=u8"[[[\"你好\"],[0,-1,-1,-1],[[\"n0\",0]]],null,null]";
    const std::string b(page*2+123,'a');
    expect("",0);assert(!save("",0));
    assert(save(a,0));expect(a,1);
    assert(mock.freeBytes()==start-page&&mock.disk.api==3);
    mock.upload=true;assert(!save(b,1));mock.upload=false;
    mock.failure=1;assert(!save(b,1));mock.failure=-1;expect(a,1);
    mock.failCommit=true;assert(!save(b,1));mock.failCommit=false;expect(a,1);
    assert(save(b,1));expect(b,2);
    assert(mock.freeBytes()==start-page*3&&owner[1]==36&&owner[4]==2&&owner[8]==19);
    unsigned p=0;while(owner[p]!=classOwner)++p;
    flash[(p+2)*page+16]^=1;
    {classes::PageSet bad;assert(!bad.read());}
    flash[(p+2)*page+16]^=1;
    assert(!save(std::string(classes::limit+1,'x'),2));
    std::string full(classes::limit,'y');
    assert(save(full,2));expect(full,3);
    assert(save(a,UINT32_MAX));expect(a,1);
    for(auto &v:owner)if(!v)v=3;
    assert(!save(b,1));expect(a,1);
    puts("categories: empty, migration, write failure, CRC, max size, no space OK");
}
