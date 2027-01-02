#pragma once
#include <stdint.h>
/* 独立的 ESP32-S3 C 接口。指针仅在本次同步调用有效，不可跨次保存。
 * 仅音频服务工作线程可调用，UTF-8 文本和缓冲均由调用者持有。 */
#define CB_TTS_TAG 0x31535454u
#define CB_TTS_BUILD "CBX-TTS1-XTENSA-S3-PCM16-ABI001"
typedef struct {
    uint32_t abi;
    int (*checkpoint)(void);
    float (*exp32)(float);
    float (*log32)(float);
    float (*sin32)(float);
    float (*sqrt32)(float);
} TtsHost;
typedef int (*TtsSpeak)(const TtsHost *, const char *, void *scratch, uint32_t bytes,
                       int16_t *pcm, uint32_t capacity);
typedef struct {
    uint32_t magic, rate, scratchBytes, maxSamples;
    TtsSpeak render;
    char name[40];
} TtsProvider;
