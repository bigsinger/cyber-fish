#pragma once
// 内存模拟单向写入的 NOR 闪存。直接编译固件的扫描、读写和提交代码。
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#define NOTESTORE_TEST
#define DRAM_ATTR
constexpr int ESP_OK=0, ESP_PARTITION_TYPE_ANY=255, ESP_PARTITION_SUBTYPE_ANY=255;
static int chip;
static int *esp_flash_default_chip=&chip;
constexpr int ESP_PARTITION_TYPE_DATA=1;
struct Partition {
    uint32_t address,size;
    int *flash_chip=esp_flash_default_chip;
    int type=ESP_PARTITION_TYPE_DATA,subtype=0;
    const char *label="other";
    bool encrypted=false;
};
using esp_partition_t=Partition;
static std::vector<Partition> partitions={{0x10000,0x1f0000},{0x200000,0x600000}};
static size_t esp_partition_find(int,int,const char*){return partitions.empty()?0:1;}
static const Partition *esp_partition_get(size_t it){return &partitions.at(it-1);}
static void esp_partition_iterator_release(size_t it){assert(it&&it<=partitions.size());}
static size_t esp_partition_next(size_t it){return it<partitions.size()?it+1:0;}

constexpr uint32_t start=0xa00000,span=0x40000;
static uint32_t capacity=0x1000000;
static std::vector<uint8_t> flash(span,0xff);
static int esp_flash_get_size(int*,uint32_t *n){*n=capacity;return capacity?ESP_OK:-1;}
static uint8_t *region(uint32_t addr,uint32_t n){
    assert(addr>=start && addr<start+span && n<=start+span-addr);
    return flash.data()+(addr-start);
}
static uint32_t esp_rom_crc32_le(uint32_t v,const uint8_t *src,uint32_t n){
    v=~v;
    while(n--){
        v^=*src++;
        for(unsigned i=0;i<8;i++)v=(v>>1)^((v&1)?0xedb88320u:0u);
    }
    return ~v;
}
static int mutations,readFault=-1,stop=-1;
static uint32_t prefix;
static const uint8_t *internal;
static int esp_flash_read(int*,void *dest,uint32_t addr,uint32_t n){
    assert(dest==internal && n<=512);
    if(--readFault==0)return -1;
    memcpy(dest,region(addr,n),n);
    return ESP_OK;
}
// 第 stop 次操作只完成前 prefix 字节即掉电，可模拟写完但尚未收到确认。
static int esp_flash_write(int*,const void *src,uint32_t addr,uint32_t n){
    assert(src==internal && n<=512 && !(n&3) && !(addr&3));
    ++mutations;
    auto *bytes=region(addr,n);
    bool fail=--stop==0;
    if(fail && prefix<n)n=prefix;
    for(uint32_t i=0;i<n;i++){
        assert((bytes[i]&internal[i])==internal[i]);
        bytes[i]&=internal[i];
    }
    return fail?-1:ESP_OK;
}
static int esp_flash_erase_region(int*,uint32_t addr,uint32_t n){
    assert(!(addr%4096) && n==4096);
    ++mutations;
    auto *bytes=region(addr,n);
    bool fail=--stop==0;
    memset(bytes,0xff,fail && prefix<n?prefix:n);
    return fail?-1:ESP_OK;
}
#include "notestore.h"
