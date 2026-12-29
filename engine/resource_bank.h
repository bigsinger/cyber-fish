#pragma once
// resource_map.h 由资源链接器生成。读取固定大小的目录，不在堆上展开图片或音频。
#include <stdint.h>
#include <string.h>
#if !defined(CYBER_BANK_TEST) && !defined(FISH_8266)
#include <esp_partition.h>
#include <esp_rom_crc.h>
#endif

namespace resource_map {
struct Header {
    uint32_t magic,version,layout,count,active,bytes,crc,headerCrc;
};
struct Entry {uint32_t offset,length;};
static_assert(sizeof(Header)==32 && sizeof(Entry)==8,"CBR1 ABI");
static const uint8_t *bank;
// 目录字段按整字对齐，图片结尾不一定对齐。8266 通过 PROGMEM 读入小块后校验。
#ifdef FISH_8266
inline uint32_t bankCRC(uint32_t seed,const uint8_t *p,unsigned n){
    if(uintptr_t(p)<0x40200000u)return packages::crc32(seed,p,n);
    alignas(4) uint8_t b[128];
    while(n){
        unsigned k=n>sizeof(b)?sizeof(b):n;
        memcpy_P(b,p,k);
        seed=packages::crc32(seed,b,k);p+=k;n-=k;
        optimistic_yield(1500);
    }
    return seed;
}
#else
inline uint32_t bankCRC(uint32_t seed,const uint8_t *p,unsigned n){
    return esp_rom_crc32_le(seed,p,n);
}
#endif
inline bool headerOK(const Header &h,unsigned available){
    return h.magic==0x31524243u&&h.version==1&&h.layout==layoutId&&h.count==fileCount&&
        h.active&&!(h.active&~allowedModes)&&((h.active&requiredModes)==requiredModes)&&
        h.bytes<=available&&h.bytes>=sizeof(Header)+fileCount*sizeof(Entry)&&
        bankCRC(0,reinterpret_cast<const uint8_t*>(&h),28)==h.headerCrc;
}
inline bool attach(const uint8_t *p,unsigned n){
    bank=nullptr;
    if(!p||n<sizeof(Header)||(uintptr_t(p)&15))return false;
    Header h;memcpy(&h,p,sizeof h);
    if(!headerOK(h,n))return false;
    // 目录和编译时的槽位、尺寸、归属必须一致。读取前逐项核对边界与内容，
    // 避免在版本不匹配时把位图、音频或索引误解释为另一个对象。
    if(bankCRC(0,p+sizeof h,h.bytes-sizeof h)!=h.crc)return false;
    unsigned cursor=sizeof h+fileCount*sizeof(Entry);
    for(unsigned i=0;i<fileCount;++i){
        const auto &item=expected[i];
        Entry e;memcpy(&e,p+sizeof h+i*sizeof e,sizeof e);
        if(item.group&&!(item.group&h.active)){
            if(e.offset||e.length)return false;
            continue;
        }
        cursor=(cursor+15)&~15u;
        if(e.offset!=cursor||e.length!=item.bytes||cursor>h.bytes||e.length>h.bytes-cursor||
           bankCRC(0,p+cursor,e.length)!=item.crc)return false;
        cursor+=e.length;
    }
    if(cursor!=h.bytes)return false;
    bank=p;return true;
}
inline uint16_t modes(){
    if(!bank)return 0;
    Header h;memcpy(&h,bank,sizeof(h));return uint16_t(h.active);
}
inline uint32_t usedBytes(){
    if(!bank)return 0;
    Header h;memcpy(&h,bank,sizeof(h));return h.bytes;
}
inline Entry entry(unsigned i){
    Entry e={};
    if(bank&&i<fileCount)memcpy(&e,bank+sizeof(Header)+i*sizeof(Entry),sizeof e);
    return e;
}
inline const uint8_t *get(unsigned i){
    auto e=entry(i);
    return e.length?bank+e.offset:nullptr;
}
inline unsigned size(unsigned i){return entry(i).length;}
#if !defined(CYBER_BANK_TEST) && !defined(FISH_8266)
inline bool mount(){
    if(bank)return true;
    const auto *p=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_ANY,partitionName);
    Header h;
    if(!p||p->size!=capacity||p->address%65536||
       esp_partition_read(p,0,&h,sizeof h)!=ESP_OK||!headerOK(h,p->size))return false;
    static spi_flash_mmap_handle_t handle;
    const void *raw=nullptr;
    if(esp_partition_mmap(p,0,h.bytes,SPI_FLASH_MMAP_DATA,&raw,&handle)!=ESP_OK)return false;
    if(attach(static_cast<const uint8_t*>(raw),h.bytes))return true;
    spi_flash_munmap(handle);return false;
}
#endif
} // namespace resource_map
