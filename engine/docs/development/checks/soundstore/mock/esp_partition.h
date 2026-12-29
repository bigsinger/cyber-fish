#pragma once
// 只在单文件测试中使用。对整个 boxart 建模，禁止访问图集、目录以外的地址或越界写。
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <assert.h>

enum { ESP_OK=0, ESP_PARTITION_TYPE_DATA=1, SPI_FLASH_MMAP_DATA=2 };
using spi_flash_mmap_handle_t=unsigned;
using esp_partition_subtype_t=unsigned;
struct esp_partition_t {unsigned address,size; bool encrypted; const void *flash_chip;};
static const int chip=1;
static const void *esp_flash_default_chip=&chip;

namespace flashMock {
constexpr unsigned base=0xb00000,size=0x500000,start=0x200000,sector=4096;
alignas(4) static uint8_t flash[size];
static esp_partition_t part;
static bool missing,failMap,failErase,failWrite,wrongWrite;
static unsigned writes,erases;
inline void reset(){
    missing=failMap=failErase=failWrite=wrongWrite=false;
    writes=erases=0;
    part={base,size,false,esp_flash_default_chip};
    memset(flash,0x4e,start);
    memset(flash+start,255,size-start);
}
inline void check(const esp_partition_t *p,size_t at,size_t length){
    assert(p==&part&&at>=start&&at<size&&length&&length<=size-at);
}
}

inline const esp_partition_t *esp_partition_find_first(unsigned type,unsigned subtype,const char *name){
    assert(type==ESP_PARTITION_TYPE_DATA&&subtype==0x42&&!strcmp(name,"boxart"));
    return flashMock::missing?nullptr:&flashMock::part;
}

inline int esp_partition_mmap(const esp_partition_t *p,size_t at,size_t length,int type,
                              const void **ptr,spi_flash_mmap_handle_t *handle){
    using namespace flashMock;
    check(p,at,length);
    assert(at==start&&at+length==size&&type==SPI_FLASH_MMAP_DATA);
    if(failMap)return -1;
    *ptr=flash+at;
    *handle=1;
    return ESP_OK;
}

inline int esp_partition_erase_range(const esp_partition_t *p,size_t at,size_t length){
    using namespace flashMock;
    check(p,at,length);
    assert(!(at%sector)&&length==sector);
    ++erases;
    if(failErase)return -1;
    memset(flash+at,255,length);
    return ESP_OK;
}

inline int esp_partition_write(const esp_partition_t *p,size_t at,const void *src,size_t length){
    using namespace flashMock;
    check(p,at,length);
    assert(!(at%sector)&&length<=sector);
    ++writes;
    if(failWrite)return -1;
    for(size_t i=0;i<length;++i)assert(flash[at+i]==255);
    memcpy(flash+at,src,length);
    if(wrongWrite)flash[at]^=1; // 驱动返回成功，回读仍须报告错误。
    return ESP_OK;
}

// 对齐 ESP ROM 的 CRC32 增量接口。用于校验目录与数据完整性。
inline uint32_t esp_rom_crc32_le(uint32_t prior,const uint8_t *data,uint32_t n){
    uint32_t v=~prior;
    while(n--){
        v^=*data++;
        for(int i=0;i<8;++i)v=(v>>1)^((v&1)?0xedb88320u:0u);
    }
    return ~v;
}
