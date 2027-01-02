#pragma once
// 单个电台播放任务独占实例。begin/end 成对调用，停止播放时交还模型和 PCM 暂存。
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "include/esp_aac_dec.h"

#if defined(ESP_PLATFORM) && defined(__XTENSA__)
#include <esp_heap_caps.h>
#include <atomic>
namespace radioaac {
static std::atomic<unsigned> decoderBytes{0};
}
// librecaac.a 内部只有三处堆入口，均已改名。只改变本解码器，不接管其他模块的堆。
extern "C" __attribute__((used)) inline void *radioaac_malloc(size_t n) {
    void *p = heap_caps_aligned_alloc(16, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (p) radioaac::decoderBytes.fetch_add(heap_caps_get_allocated_size(p));
    return p;
}
extern "C" __attribute__((used)) inline void *radioaac_calloc(size_t n, size_t bytes) {
    if (!bytes || !n || n > SIZE_MAX / bytes) return nullptr;
    void *p = radioaac_malloc(n * bytes);
    if (p) memset(p, 0, n * bytes);
    return p;
}
extern "C" __attribute__((used)) inline void radioaac_free(void *p) {
    if (!p) return;
    radioaac::decoderBytes.fetch_sub(heap_caps_get_allocated_size(p));
    heap_caps_free(p);
}
#else
// 桌面验证仅链接测试替身，不需要乐鑫运行库。
static inline void *radioaac_malloc(size_t n) { return malloc(n); }
static inline void radioaac_free(void *p) { free(p); }
#endif

namespace radioaac {
// 只取一个 ADTS raw_data_block 的 AAC-LC，每声道 1024 个采样。
// 在解码前验证完整帧边界，避免将多帧、截断帧或多声道数据交给定长缓冲。
inline unsigned sampleRate(const uint8_t *s) {
    static constexpr unsigned hz[] = {0,0,0,48000,44100,32000,24000,22050,16000,12000,11025,8000};
    const unsigned i = (s[2] >> 2) & 15;
    return i < sizeof(hz) / sizeof(*hz) ? hz[i] : 0;
}
// 检查头部即可判定帧长。允许帧跨任意网络包和 TS 分片，调用者负责等齐。
inline unsigned inspect(const uint8_t *s, unsigned available, unsigned &rate) {
    if (!s || available < 7 || s[0] != 0xff || (s[1] & 0xf6) != 0xf0 ||
        (s[2] >> 6) != 1 || (s[6] & 3)) return 0;
    const unsigned bytes = ((s[3] & 3u) << 11) | (unsigned(s[4]) << 3) | (s[5] >> 5);
    const unsigned channels = ((s[2] & 1u) << 2) | (s[3] >> 6);
    const unsigned hz = sampleRate(s);
    if (!hz || channels < 1 || channels > 2 || bytes <= ((s[1] & 1) ? 7u : 9u)) return 0;
    rate = hz;
    return bytes;
}

struct Decoder {
    static constexpr unsigned samples = 1024;
    static constexpr unsigned scratchBytes = samples * 2 * sizeof(int16_t);
    void *handle = nullptr;
    int16_t *pcm = nullptr;

    static unsigned heapBytes() {
#if defined(ESP_PLATFORM) && defined(__XTENSA__)
        return decoderBytes.load();
#else
        return 0;
#endif
    }
    void end() {
        if (handle) esp_aac_dec_close(handle);
        handle = nullptr;
        radioaac_free(pcm);
        pcm = nullptr;
    }
    bool begin() {
        if (handle) return true;
        pcm = static_cast<int16_t *>(radioaac_malloc(scratchBytes));
        if (!pcm) return false;
        // ADTS 头提供格式。关闭 AAC-Plus 扩频，保持每声道单帧最多 1024 点。
        esp_aac_dec_cfg_t cfg = {48000, 1, 16, false, false};
        void *h = nullptr;
        if (esp_aac_dec_open(&cfg, sizeof(cfg), &h) != ESP_AUDIO_ERR_OK || !h) {
            end();
            return false;
        }
        handle = h;
        return true;
    }
    int decode(const uint8_t *frame, unsigned bytes, int16_t *mono, unsigned capacity, unsigned &rate) {
        unsigned hz = 0;
        if (!handle || !mono || capacity < samples || !bytes ||
            inspect(frame, bytes, hz) != bytes) return -1;

        esp_audio_dec_in_raw_t in = {};
        in.buffer = const_cast<uint8_t *>(frame);
        in.len = bytes;
        esp_audio_dec_out_frame_t out = {};
        out.buffer = reinterpret_cast<uint8_t *>(pcm);
        out.len = scratchBytes;
        esp_audio_dec_info_t info = {};
        const auto result = esp_aac_dec_decode(handle, &in, &out, &info);
        if (result != ESP_AUDIO_ERR_OK || in.consumed != bytes) return -1;
        if (!out.decoded_size) return 0;
        if (info.sample_rate != hz || info.bits_per_sample != 16 ||
            (info.channel != 1 && info.channel != 2) ||
            out.decoded_size != samples * info.channel * sizeof(*pcm)) return -1;
        if (info.channel == 1) memcpy(mono, pcm, samples * sizeof(*pcm));
        else for (unsigned i = 0; i < samples; ++i)
            mono[i] = int16_t((int32_t(pcm[2*i]) + pcm[2*i + 1]) / 2);
        rate = hz;
        return samples;
    }
};
}
