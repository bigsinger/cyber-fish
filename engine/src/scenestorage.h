#pragma once
#include <stdint.h>
#if defined(ARDUINO_ARCH_ESP32)
#include <sdkconfig.h>
#endif

namespace habitat {
struct Plate { uint16_t rgb[256]; uint8_t ink[240*240]; };
}

#if defined(CONFIG_IDF_TARGET_ESP32S3)
#include <esp_heap_caps.h>
#include <esp_rom_crc.h>
#include "packedart.h"
#include <esp32s3/rom/miniz.h>

#include <esp_spi_flash.h>

namespace sceneStorage {
// 每个任务独占解码状态和输出。超过 11 KiB 的临时状态只在解码时申请。
inline bool inflateInto(const uint8_t *packed,size_t bytes,uint8_t *dest,size_t length,bool zlib) {
    auto *decoder=static_cast<tinfl_decompressor*>(heap_caps_malloc(sizeof(tinfl_decompressor),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(!decoder)return false;
    tinfl_init(decoder);
    size_t in=bytes,out=length;
    const auto status=tinfl_decompress(decoder,packed,&in,dest,dest,&out,
        (zlib?TINFL_FLAG_PARSE_ZLIB_HEADER:0)|TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
    heap_caps_free(decoder);
    return status==TINFL_STATUS_DONE&&in==bytes&&out==length;
}
inline uint8_t *decode(const uint8_t *packed,size_t bytes,size_t length,bool zlib){
    auto *dest=static_cast<uint8_t*>(heap_caps_malloc(length,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(dest&&!inflateInto(packed,bytes,dest,length,zlib)){heap_caps_free(dest);return nullptr;}
    return dest;
}
inline bool sprites(){
    // 固定 10 字节 gzip 头，尾部小端 CRC32 和原始长度。网页复用整段压缩流。
    using namespace packedArt;
    constexpr size_t n=sizeof(gzip);
    uint32_t footer[2];
    memcpy(footer,gzip+n-8,8);
    if(footer[1]!=rawSize)return false;
    auto *bank=decode(gzip+10,n-18,rawSize,false);
    if(!bank)return false;
    if(esp_rom_crc32_le(0,bank,rawSize)!=footer[0]){heap_caps_free(bank);return false;}
    bind(bank);
    return true;
}
constexpr unsigned pixels=240*240;
// 专用于构建脚本生成的固定 PNG 布局。只读内嵌的调色板和单条 IDAT 流。
// 先将 240 行 [过滤字节,240 个索引] 原地压紧，再从末尾展开为 RGB565。
inline bool expand(const uint8_t *pal,const uint8_t *stream,size_t bytes,uint16_t *target){
    auto *out=reinterpret_cast<uint8_t*>(target);
    if(!inflateInto(stream,bytes,out,241*240,true))return false;
    uint16_t palette[256];
    for(unsigned i=0;i<256;i++,pal+=3)
        palette[i]=(uint16_t(pal[0]&248)<<8)|((pal[1]&252)<<3)|(pal[2]>>3);
    for(int row=0;row<240;row++){
        auto *line=out+241*row;
        if(*line!=0)return false;
        memmove(out+row*240,line+1,240);
    }
    for(int i=pixels-1;i>=0;--i)target[i]=palette[out[i]];
    return true;
}

struct Entry {uint32_t flags,crc;};
struct Archive {char magic[4];uint32_t bytes,rawCrc,bodyCrc;Entry index[18];};
static_assert(sizeof(Archive)==160,"CFZ2 layout");
static const Archive *book;
static spi_flash_mmap_handle_t mapping;
inline bool mount(uint32_t base,uint32_t bytes,uint32_t crc){
    if(bytes<sizeof(Archive)-16 || bytes>18*pixels*2-16)return false;
    const void *address=nullptr;
    if(spi_flash_mmap(base,16+bytes,SPI_FLASH_MMAP_DATA,&address,&mapping)!=ESP_OK)return false;
    // 整段映射在运行期间保持只读。先检验目录、压缩流和期望的美术版本。
    const auto *p=static_cast<const Archive*>(address);
    uint32_t remain=bytes-(sizeof(Archive)-16);
    for(const Entry &e:p->index){
        uint32_t len=e.flags&0x7fffffff;
        if(!len||len>remain){spi_flash_munmap(mapping);return false;}
        remain-=len;
    }
    if(remain||p->rawCrc!=crc||esp_rom_crc32_le(0,static_cast<const uint8_t*>(address)+16,bytes)!=p->bodyCrc){
        spi_flash_munmap(mapping);return false;
    }
    book=p;
    return true;
}
inline bool read(unsigned n,uint16_t *out){
    if(!book||n>=18)return false;
    auto *src=reinterpret_cast<const uint8_t*>(book+1);
    for(unsigned i=0;i<n;i++)src+=book->index[i].flags&0x7fffffff;
    const Entry &e=book->index[n];
    auto *image=reinterpret_cast<uint8_t*>(out);
    if(!inflateInto(src,e.flags&0x7fffffff,image,pixels*2,true))return false;
    if(e.flags>>31)for(unsigned i=1;i<pixels;i++)out[i]+=out[i-1];
    return esp_rom_crc32_le(0,image,pixels*2)==e.crc;
}
}
#else
namespace sceneStorage { inline bool begin(){return true;} }
#endif
