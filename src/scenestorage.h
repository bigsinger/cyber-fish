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

inline bool unpack(const uint8_t *packed,size_t bytes) {
    if(meadow::backdrop)return true;
    auto *images=static_cast<Images*>(heap_caps_malloc(sizeof(Images),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(!images)return false;

    // ROM 的 mem_to_mem 包装会在栈上放置约 11 KB 解压状态，超过默认 loop 任务栈。
    auto *decoder=static_cast<tinfl_decompressor*>(heap_caps_malloc(sizeof(tinfl_decompressor),MALLOC_CAP_8BIT));
    if(!decoder){heap_caps_free(images);return false;}
    tinfl_init(decoder);
    size_t in=bytes,out=sizeof(Images);
    auto *dest=reinterpret_cast<uint8_t*>(images);
    const auto status=tinfl_decompress(decoder,packed,&in,dest,dest,&out,
        TINFL_FLAG_PARSE_ZLIB_HEADER|TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
    heap_caps_free(decoder);
    // ROM 解析 zlib 封装并校验 Adler-32。校验和长度均通过后才发布底图指针。
    if(status!=TINFL_STATUS_DONE||in!=bytes||out!=sizeof(Images)){
        heap_caps_free(images);
        return false;
    }
    meadow::backdrop=images->backdrop;
    habitat::plates=images->plates;
    return true;
}
}
#else
namespace sceneStorage { inline bool begin(){return true;} }
#endif
