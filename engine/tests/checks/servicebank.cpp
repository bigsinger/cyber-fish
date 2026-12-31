// 主机测试适配。校验由 Python 的发行公钥和 hashlib 完成，固件侧仍走完整 ZIP 与扇区事务。
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <vector>
#define SERVICEBANK_TEST
#ifdef _WIN32
#define PUBLIC extern "C" __declspec(dllexport)
#else
#define PUBLIC extern "C" __attribute__((visibility("default")))
#endif

namespace servicebank { namespace io {
using Check=unsigned(*)(unsigned,const void *,unsigned,const void *,unsigned);
static Check check=nullptr;
static uint8_t *flash=nullptr;
static int failAfter=-1;
static int writes=0;
inline bool read(uint32_t at,void *p,unsigned n){
    if(at>=0x1000000||n>0x1000000-at)return false;
    memcpy(p,flash+at,n);
    return true;
}
inline bool replace(uint32_t at,const void *p,unsigned n){
    if((at&4095)||n>4096||!((at>=0x630000&&at<0x800000)||(at>=0xA40000&&at<0xAF2000)))abort();
    ++writes;
    memset(flash+at,0xff,4096);
    if(failAfter==0){
        if(n)memcpy(flash+at,p,n/2);
        return false;
    }
    if(failAfter>0)--failAfter;
    if(n)memcpy(flash+at,p,n);
    return true;
}
inline bool available(){ return flash!=nullptr; }
inline uint8_t *allocate(){ return static_cast<uint8_t *>(malloc(4096)); }
inline void release(uint8_t *p){ free(p); }
inline uint32_t crc(uint32_t seed,const void *p,unsigned n){ return check(0,p,n,nullptr,seed); }
inline bool verify(const void *p,unsigned n,const uint8_t *sig,unsigned length){ return check(1,p,n,sig,length)==1; }
struct Hash {
    std::vector<uint8_t> blob;
    bool begin(){ blob.clear();return true; }
    bool add(const uint8_t *p,unsigned n){ blob.insert(blob.end(),p,p+n);return true; }
    bool finish(uint8_t *out){ return check(2,blob.data(),(unsigned)blob.size(),out,32)==1; }
};
}}

#include "../../src/servicebank.h"
static servicebank::Bank bank;
static servicebank::Upload stream;
PUBLIC int start(uint8_t *memory,servicebank::io::Check check,const uint8_t *build){
    stream.abort();
    servicebank::io::flash=memory;
    servicebank::io::check=check;
    servicebank::io::failAfter=-1;
    servicebank::io::writes=0;
    bank=servicebank::Bank{};
    return bank.mount(build);
}
PUBLIC int reads(unsigned id){
    return int(bank.installed(id)) | (int(bank.autostart(id))<<1) | (int(bank.pending(id))<<2);
}
PUBLIC int countWrites(){ return servicebank::io::writes; }
PUBLIC void failAfter(int n){ servicebank::io::failAfter=n; }
PUBLIC int upload(unsigned id,const uint8_t *p,unsigned length,unsigned declared){
    if(!stream.begin(bank,id,declared))return false;
    for(unsigned off=0;off<length;){
        unsigned n=off%1500+1;
        if(n>length-off)n=length-off;
        if(!stream.feed(p+off,n))return false;
        off+=n;
    }
    return stream.finish();
}
PUBLIC int applySlot(unsigned id){ return bank.apply(id); }
PUBLIC int detachSlot(unsigned id){ return bank.detach(id); }
PUBLIC int removeSlot(unsigned id,int defer){ return bank.remove(id,!!defer); }
PUBLIC int setAuto(unsigned id,int enable){ return bank.setAuto(id,!!enable); }
