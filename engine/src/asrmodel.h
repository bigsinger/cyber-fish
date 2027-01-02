#pragma once
// 资源分区独立于 ASR 插槽。ZIP 首段为 16 字节对齐的 STORE 模型。
// HTTP 任务串行管理。仅在识别插件完全退出后替换映射。
#include <esp_partition.h>
#include <mbedtls/sha256.h>
namespace asrModel {
constexpr unsigned address=0x1e0000,capacity=0x220000,packageBytes=2207455,offset=48,bytes=2203659;
static_assert(packageBytes<=capacity&&offset+bytes<packageBytes,"ASR ZIP");
static const uint8_t fingerprint[]={0x35,0xf5,0x62,0x1c,0x4d,0x1e,0x3b,0x9e,0xcc,0x67,0x4b,0x8d,0xb3,0x19,0x84,0x66,0xcb,0x76,0x8e,0xdf,0xcf,0x52,0xf2,0xf5,0xe5,0x8d,0x75,0xf6,0x0b,0x8c,0x26,0xbc};
static const esp_partition_t *area;
static const uint8_t *image=nullptr;
static spi_flash_mmap_handle_t map;
static bool valid(const uint8_t *p){
    uint8_t digest[32];
    return p&&p[0]=='P'&&p[1]=='K'&&!mbedtls_sha256_ret(p,packageBytes,digest,0)&&
        !memcmp(digest,fingerprint,sizeof digest);
}
static void unmap(){
    if(image){spi_flash_munmap(map);image=nullptr;}
}
static bool mount(){
    if(image)return true;
    area=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,(esp_partition_subtype_t)0x44,"mnmodel");
    if(!area||area->address!=address||area->size!=capacity||area->encrypted){area=nullptr;return false;}
    uint32_t tag=0;
    if(esp_partition_read(area,0,&tag,4)!=ESP_OK||tag!=0x04034b50u)return false;
    const void *ptr=nullptr;
    if(esp_partition_mmap(area,0,packageBytes,SPI_FLASH_MMAP_DATA,&ptr,&map)!=ESP_OK)return false;
    image=(const uint8_t*)ptr;
    if(!valid(image))unmap();
    return image!=nullptr;
}
static bool available(){return image!=nullptr;}
static const uint8_t *data(){return image?image+offset:nullptr;}
static unsigned size(){return image?bytes:0;}
// 先验证完整 ZIP，最后提交文件头。中断时下次挂载会拒绝不完整的权重。
static bool replace(const uint8_t *blob){
    if(!area||(blob&&!valid(blob)))return false;
    if(blob&&available())return true;
    uint8_t *page=(uint8_t*)heap_caps_malloc(4096,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    if(!page)return false;
    unmap();
    bool ok=esp_partition_erase_range(area,0,4096)==ESP_OK;
    for(unsigned at=4096;ok&&at<capacity;at+=4096){
        ok=esp_partition_erase_range(area,at,4096)==ESP_OK;
        if(ok&&blob&&at<packageBytes){
            const unsigned n=packageBytes-at<4096?packageBytes-at:4096;
            memcpy(page,blob+at,n);
            ok=esp_partition_write(area,at,page,n)==ESP_OK;
        }
        if(!(at%16384))vTaskDelay(1);
    }
    if(ok&&blob){
        memcpy(page,blob,4096);
        ok=esp_partition_write(area,0,page,4096)==ESP_OK&&mount();
    }
    free(page);
    return ok;
}
}
