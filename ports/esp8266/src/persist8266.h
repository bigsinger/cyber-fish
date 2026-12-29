#pragma once
#define FISH_8266_STORE 1
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#ifndef FISH_STORAGE_HOST
#include <Arduino.h>
#include <flash_hal.h>
#endif

// 仅用于完整 4 MiB 的 4m1m 构建。没有挂载文件系统或启用 OTA。
// 全部调用在单一 loop 中串行完成。SDK 只接收对齐的 RAM 缓冲。
namespace persist8266 {
constexpr uint32_t first=0x320000,notes=0x330000,limit=0x370000,sector=4096;
alignas(4) static uint8_t block[512];
static bool initialized=false,locked=false;
inline bool hardware(){
    return ESP.getFlashChipSize()==0x400000&&ESP.getFlashChipRealSize()==0x400000&&
           FS_PHYS_ADDR==0x300000&&FS_PHYS_SIZE==0xfa000;
}
inline bool range(uint32_t at,size_t size){
    return at>=first&&at<limit&&size&&size<=limit-at&&!(at&3)&&!(size&3);
}
inline bool read(uint32_t at,void *dst,size_t n){
    return initialized&&range(at,n)&&!(uintptr_t(dst)&3)&&ESP.flashRead(at,static_cast<uint32_t*>(dst),n);
}
inline bool write(uint32_t at,const void *src,size_t n){
    return initialized&&!locked&&range(at,n)&&!(uintptr_t(src)&3)&&ESP.flashWrite(at,static_cast<const uint32_t*>(src),n);
}
inline bool erase(uint32_t at){
    return initialized&&!locked&&range(at,sector)&&!(at%sector)&&ESP.flashEraseSector(at/sector);
}
inline uint32_t checksum(uint32_t value,const uint8_t *data,size_t n){
    value=~value;
    while(n--){
        value^=*data++;
        for(unsigned b=0;b<8;b++)value=(value>>1)^(0xedb88320u&-(value&1u));
    }
    return ~value;
}
inline bool blank(const uint8_t *b,size_t n){
    while(n--)if(*b++!=0xff)return false;
    return true;
}

// 每键独立轮换两个扇区，养成记录用四个。小记录先追加，写满后只擦非活动扇区。
// 固定槽长均整除 4096。未分配其他键，旧版键按缺失处理。
struct Layout { const char *name;uint16_t stride;uint8_t start,sectors; };
static const Layout layout[]={
    {"layout3",32,0,2},{"periods",32,2,2},{"widgets1",128,4,2},
    {"home",128,6,2},{"tips2",1024,8,2},{"tipsPlay",64,10,2},{"pets2",2048,12,4}
};
constexpr unsigned count=sizeof(layout)/sizeof(*layout);
struct Entry {uint32_t address,seq,bytes,crc;};
static Entry latest[count];
constexpr uint32_t tag=0x31474643,seal=0x454e4f44;
struct Header { uint32_t format,place,seq,crc,headerCRC,commit; };
static_assert(sizeof(Header)==24&&notes-first==16*sector,"settings layout");
inline uint32_t headerCRC(const Header &h){
    return checksum(0,reinterpret_cast<const uint8_t*>(&h),offsetof(Header,headerCRC));
}
inline int index(bool network,const char *key){
    if(key)for(unsigned i=0;i<count;i++)if((i==3)==network&&!strcmp(key,layout[i].name))return i;
    return -1;
}
inline bool payload(const Entry &e,void *dest,const uint8_t *expect=nullptr){
    uint32_t crc=0;
    for(unsigned i=0;i<e.bytes;i+=sizeof(block)){
        size_t n=e.bytes-i;if(n>sizeof(block))n=sizeof(block);
        if(!read(e.address+sizeof(Header)+i,block,(n+3)&~size_t(3)))return false;
        crc=checksum(crc,block,n);
        if(dest)memcpy(static_cast<uint8_t*>(dest)+i,block,n);
        if(expect&&memcmp(expect+i,block,n))return false;
    }
    return crc==e.crc;
}

// 空槽必须整段为 FF，部分写入只允许含本格式的有效槽头和未完成的提交标志。
// 未知数据、读错或校验失败均禁止写入，仍可读取先前成功提交的副本。
inline bool scan(unsigned key,unsigned part,uint32_t &empty){
    const Layout &keyLayout=layout[key];
    const uint32_t start=first+(keyLayout.start+part)*sector;
    empty=0;
    for(uint32_t at=start;at<start+sector;at+=keyLayout.stride){
        Header h;
        if(!read(at,&h,sizeof(h)))return false;
        bool fresh=blank(reinterpret_cast<const uint8_t*>(&h),sizeof(h));
        const uint32_t bytes=fresh?0:h.place&65535;
        if(!fresh&&(h.format!=tag||(h.place>>16)!=at-first||bytes>keyLayout.stride-sizeof(h)||
           headerCRC(h)!=h.headerCRC||(h.commit&seal)!=seal))return false;
        uint32_t crc=0;
        for(unsigned i=sizeof(h);i<keyLayout.stride;i+=sizeof(block)){
            size_t n=keyLayout.stride-i;if(n>sizeof(block))n=sizeof(block);
            if(!read(at+i,block,n))return false;
            size_t used=bytes+sizeof(h)>i?bytes+sizeof(h)-i:0;
            if(used>n)used=n;
            if(used)crc=checksum(crc,block,used);
            if(!blank(block+used,n-used))return false;
        }
        if(fresh){if(!empty)empty=at;continue;}
        if(h.commit!=seal)continue;
        if(crc!=h.crc)return false;
        auto &e=latest[key];
        if(!e.address||int32_t(h.seq-e.seq)>0)e={at,h.seq,bytes,h.crc};
    }
    return true;
}
inline bool begin(){
    if(initialized)return true;
    if(!hardware())return false;
    initialized=true;locked=false;memset(latest,0,sizeof(latest));
    for(unsigned k=0;k<count;k++)for(unsigned s=0;s<layout[k].sectors;s++){
        uint32_t empty;
        if(!scan(k,s,empty))locked=true;
        yield();
    }
    return true;
}
inline bool writable(){return initialized&&!locked;}
inline bool put(int key,const void *src,size_t n){
    if(!writable()||key<0||unsigned(key)>=count||(!src&&n))return false;
    const auto &spec=layout[key];
    if(n>spec.stride-sizeof(Header))return false;
    const auto *data=static_cast<const uint8_t*>(src);
    auto &e=latest[key];
    uint32_t crc=checksum(0,data,n);
    if(e.bytes==n&&e.crc==crc)return payload(e,nullptr,data);
    unsigned part=e.address?(((e.address-first)/sector-spec.start+1)%spec.sectors):0;
    uint32_t at;
    const uint32_t old=e.address;
    if(!scan(key,part,at)||old!=e.address){locked=true;return false;}
    if(!at){
        const uint32_t start=first+(spec.start+part)*sector;
        if(!erase(start)||!scan(key,part,at)||at!=start){locked=true;return false;}
    }
    Header h={tag,((at-first)<<16)|uint32_t(n),e.seq+1,crc,0,UINT32_MAX};
    h.headerCRC=headerCRC(h);
    if(!write(at,&h,offsetof(Header,commit))){locked=true;return false;}
    for(unsigned i=0;i<n;i+=sizeof(block)){
        size_t bytes=n-i;if(bytes>sizeof(block))bytes=sizeof(block);
        memcpy(block,data+i,bytes);
        size_t padded=(bytes+3)&~size_t(3);
        memset(block+bytes,0xff,padded-bytes);
        if(!write(at+sizeof(h)+i,block,padded)){locked=true;return false;}
    }
    Entry updated={at,h.seq,uint32_t(n),crc};
    Header check;
    if(!read(at,&check,sizeof(check))||memcmp(&h,&check,sizeof(h))||!payload(updated,nullptr,data)){
        locked=true;return false;
    }
    h.commit=seal;
    if(!write(at+offsetof(Header,commit),&h.commit,4)||!read(at,&check,sizeof(check))||memcmp(&h,&check,sizeof(h))){
        locked=true;return false;
    }
    e=updated;
    return true;
}
}

// 兼容共享养成和留言代码用到的最小接口。拒绝写入未分配键。
using esp_err_t=int;
using nvs_handle_t=int;
constexpr int ESP_OK=0,ESP_ERR_NVS_NOT_FOUND=-2,NVS_READONLY=1;
inline uint32_t esp_random(){return ESP.random();}
inline int nvs_open(const char *name,int,nvs_handle_t *h){
    if(!persist8266::initialized||!name||!h||strcmp(name,"lagoon"))return -1;
    *h=1;return ESP_OK;
}
inline void nvs_close(nvs_handle_t){}
inline int nvs_get_blob(nvs_handle_t h,const char *key,void *dst,size_t *size){
    using namespace persist8266;
    if(h!=1||!size)return -1;
    int k=index(false,key);
    if(k<0||!latest[k].bytes)return ESP_ERR_NVS_NOT_FOUND;
    const auto &e=latest[k];
    if(dst&&*size<e.bytes)return -1;
    *size=e.bytes;
    return !dst||payload(e,dst)?ESP_OK:-1;
}
class Preferences {
    bool active=false,network=false,readOnly=false;
    int keyId(const char *key) const {return active?persist8266::index(network,key):-1;}
public:
    bool begin(const char *name,bool ro=false){
        network=name&&!strcmp(name,"lagoonNet");
        readOnly=ro;
        active=name&&(network||!strcmp(name,"lagoon"))&&persist8266::begin();
        return active;
    }
    size_t getBytesLength(const char *key) const {
        int k=keyId(key);
        return k<0?0:persist8266::latest[k].bytes;
    }
    bool isKey(const char *key) const {return getBytesLength(key)>0;}
    bool matches(const char *key,const void *src,size_t size) const {
        const int k=keyId(key);
        if(k<0||!src||!size||persist8266::latest[k].bytes!=size)return false;
        return persist8266::payload(persist8266::latest[k],nullptr,static_cast<const uint8_t*>(src));
    }
    size_t getBytes(const char *key,void *dst,size_t size) const {
        int k=keyId(key);
        if(k<0||!dst)return 0;
        const auto &e=persist8266::latest[k];
        return e.bytes<=size&&persist8266::payload(e,dst)?e.bytes:0;
    }
    size_t putBytes(const char *key,const void *src,size_t size){
        return !readOnly&&src&&size&&persist8266::put(keyId(key),src,size)?size:0;
    }
    bool remove(const char *key){return !readOnly&&persist8266::put(keyId(key),nullptr,0);}
    uint32_t getUInt(const char *key,uint32_t fallback=0) const {
        uint32_t value;return getBytes(key,&value,4)==4?value:fallback;
    }
    uint8_t getUChar(const char *key,uint8_t fallback=0) const {
        uint8_t value;return getBytes(key,&value,1)==1?value:fallback;
    }
    size_t putUInt(const char *key,uint32_t value){return putBytes(key,&value,4);}
};
