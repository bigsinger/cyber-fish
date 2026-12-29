#pragma once
// 没有 PSRAM 的硬件使用同一个 CBR1 固定图集和 CBP2 主题库。
// 所有绝对地址只在准备构建时生成。用户存档和网络配置不在这两个区段。
#include "portablelayout.h"
#include "packedart.h"
#ifndef FISH_8266
#include <esp_partition.h>
#endif

namespace portableplay {
#ifndef FISH_8266
static const esp_partition_t *disk;
#endif
inline bool rangeOK(unsigned at,unsigned n){
    return at<=playBytes && n<=playBytes-at;
}
inline bool readDisk(unsigned at,void *dst,unsigned n){
    if(!rangeOK(at,n))return false;
#ifdef FISH_8266
    // SDK 对 flashRead 的源地址有对齐要求，ZIP 条目可以从任何字节开始。
    auto out=static_cast<uint8_t*>(dst);
    alignas(4) uint32_t scratch[32];
    while(n){
        unsigned skip=at&3u;
        unsigned part=sizeof(scratch)-skip;
        if(part>n)part=n;
        if(!ESP.flashRead(playStart+at-skip,scratch,(skip+part+3)&~3u))return false;
        memcpy(out,reinterpret_cast<uint8_t*>(scratch)+skip,part);
        at+=part;out+=part;n-=part;
    }
    return true;
#else
    return disk&&esp_partition_read(disk,at,dst,n)==ESP_OK;
#endif
}
inline bool writeDisk(unsigned at,const void *data,unsigned n){
    if(!rangeOK(at,n))return false;
#ifdef FISH_8266
    return ESP.flashWrite(playStart+at,static_cast<const uint8_t*>(data),n);
#else
    return disk&&esp_partition_write(disk,at,data,n)==ESP_OK;
#endif
}
inline bool erasePage(unsigned page){
    if(page>=playBytes/4096)return false;
#ifdef FISH_8266
    return ESP.flashEraseSector(playStart/4096+page);
#else
    return disk&&esp_partition_erase_range(disk,page*4096,4096)==ESP_OK;
#endif
}
}
#include "portableplay.h"
#include "resource_map.h"
namespace packedArt {const uint8_t *bytes=nullptr;}

namespace portableplay {
static Store store;
static_assert((dataPages+2)*packages::page==playBytes,"CBP2 partition size");
inline bool mount(){
#ifdef FISH_8266
    if(!persist8266::hardware()||artStart+resource_map::capacity>0x100000u||
       !resource_map::attach(reinterpret_cast<const uint8_t*>(0x40200000u+artStart),
                             resource_map::capacity))return false;
#else
    disk=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_ANY,"boxplay");
    const auto *art=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_ANY,
                                              resource_map::partitionName);
    if(!disk||disk->address!=playStart||disk->size!=playBytes||
       !art||art->address!=artStart||!resource_map::mount())return false;
#endif
    if(resource_map::size(resource_map::FISH_ROWS)!=packedArt::baseBytes)return false;
    packedArt::bytes=resource_map::get(resource_map::FISH_ROWS);
    Serial.println(resource_map::layoutTag);
    if(!store.mount())Serial.println(F("CBP2: check aquarium.zip"));
    return true;
}
}
#define CB_FISH_POLICY 1
static float fishEventDelay();
static void runPortableEvent();
