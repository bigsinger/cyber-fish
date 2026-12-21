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

namespace meadow { static const uint16_t *backdrop=nullptr; }
namespace habitat { static const Plate *plates=nullptr; }

namespace sceneStorage {
// 打包顺序与 web/pack.py 一致，ESP32-S3 原生使用小端 RGB565。
struct Images {
    uint16_t backdrop[240*240];
    habitat::Plate plates[3];
};
static_assert(sizeof(Images)==289536,"Unexpected scene data layout");

// 共享 ROM 解码器。解码状态超过 11 KiB，放在堆上以免耗尽 loop 栈。
inline uint8_t *decode(const uint8_t *packed,size_t bytes,size_t length,bool zlib) {
    auto *dest=static_cast<uint8_t*>(heap_caps_malloc(length,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(!dest)return nullptr;
    auto *decoder=static_cast<tinfl_decompressor*>(heap_caps_malloc(sizeof(tinfl_decompressor),MALLOC_CAP_8BIT));
    if(!decoder){heap_caps_free(dest);return nullptr;}
    tinfl_init(decoder);
    size_t in=bytes,out=length;
    const auto status=tinfl_decompress(decoder,packed,&in,dest,dest,&out,
        (zlib?TINFL_FLAG_PARSE_ZLIB_HEADER:0)|TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
    heap_caps_free(decoder);
    if(status!=TINFL_STATUS_DONE||in!=bytes||out!=length){
        heap_caps_free(dest);
        return nullptr;
    }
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
inline bool unpack(const uint8_t *packed,size_t bytes) {
    if(meadow::backdrop)return true;
    auto *images=reinterpret_cast<Images*>(decode(packed,bytes,sizeof(Images),true));
    if(!images)return false;
    meadow::backdrop=images->backdrop;
    habitat::plates=images->plates;
    return true;
}
}
#else
namespace sceneStorage { inline bool begin(){return true;} }
#endif
