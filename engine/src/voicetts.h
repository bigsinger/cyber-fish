#pragma once
#include <stddef.h>
#include <stdint.h>

#ifdef CYBERBOX_LOCAL_TTS
#include <string.h>
#include <esp_heap_caps.h>
#include <soc/soc_memory_types.h>
extern "C" {
#include <esp_tts_voice_xiaole.h>
extern const unsigned char cyberbox_xiaole[];
}
#endif

// 仅从同一个语音任务调用。输出 16 kHz 单声道 PCM16，容量和返回值均为样本数。
namespace voicetts {
#ifdef CYBERBOX_LOCAL_TTS
static esp_tts_voice_t *voice = nullptr;
static esp_tts_handle_t stream = nullptr;
static const short *frame = nullptr;
static size_t remaining = 0;
static bool eof = true;

inline void end() {
    if (stream) esp_tts_destroy(stream);
    if (voice) esp_tts_voice_set_free(voice);
    stream = nullptr;
    voice = nullptr;
    frame = nullptr;
    remaining = 0;
    eof = true;
}

inline bool begin(const char *text) {
    end();
    if (!text || !*text || strnlen(text, 241) > 240) return false;
    // 预编译语音库的指针表必须保留全部链接重定位。遇到旧库或错误布局时停止播报。
    const auto &table = esp_tts_voice_xiaole;
    if (table.syll_num != 1714 || !esp_ptr_in_drom(table.sylls)) return false;
    for (int i = 0; i < table.syll_num; ++i)
        if (!esp_ptr_in_drom(table.sylls[i])) return false;
    // 官方解析器只支持中文。跳过超出字库的四字节字符，保留中文、数字与标点。
    char line[241];
    size_t n = 0;
    for (const char *p = text; *p;) {
        const uint8_t c = uint8_t(*p);
        if (c < 0x80) { line[n++] = *p++; continue; }
        const int bytes = c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4;
        if (c < 0xc2 || c > 0xf4) return false;
        for (int i=1; i<bytes; ++i) if ((p[i] & 0xc0) != 0x80) return false;
        if (bytes == 3) { memcpy(line+n,p,3); n+=3; }
        p += bytes;
    }
    if (!n) return false;
    line[n] = 0;
    if (heap_caps_get_free_size(MALLOC_CAP_8BIT) < 128*1024 ||
        heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) < 32*1024) return false;
    voice = esp_tts_voice_set_init(&esp_tts_voice_xiaole, const_cast<unsigned char *>(cyberbox_xiaole));
    if (voice) stream = esp_tts_create(voice);
    if (!stream || !esp_tts_parse_chinese(stream, line)) { end(); return false; }
    eof = false;
    return true;
}

inline size_t read(int16_t *dst, size_t capacity) {
    if (!dst || !stream || eof) return 0;
    size_t used = 0;
    while (used < capacity) {
        if (!remaining) {
            int count = 0;
            frame = esp_tts_stream_play(stream, &count, 3);
            if (!frame || count <= 0) { eof = true; break; }
            remaining = size_t(count);
        }
        const size_t n = capacity-used < remaining ? capacity-used : remaining;
        memcpy(dst + used, frame, n * sizeof(int16_t));
        frame += n;
        remaining -= n;
        used += n;
    }
    return used;
}
#else
inline bool begin(const char *) { return false; }
inline size_t read(int16_t *, size_t) { return 0; }
inline void end() {}
#endif
} // namespace voicetts
