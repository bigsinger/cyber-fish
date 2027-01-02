#pragma once
// 仅在桌面测试编译单元引入此文件。正常模式用静音模拟一帧，不链接 S3 的二进制库。
#if defined(__XTENSA__)
#error "The mock is for host tests only."
#endif
#include "radioaac.h"
namespace radioaac_mock {
enum Mode { Silent, Channels, FailOpen, FailDecode, Oversize, ShortRead, OtherRate, Warmup, TooManyChannels };
static Mode mode = Silent;
static int count = 0;
}
extern "C" inline esp_audio_err_t esp_aac_dec_open(void *cfg, uint32_t size, void **h) {
    using namespace radioaac_mock;
    if (!h || !cfg || size != sizeof(esp_aac_dec_cfg_t)) return ESP_AUDIO_ERR_INVALID_PARAMETER;
    const esp_aac_dec_cfg_t &options = *static_cast<esp_aac_dec_cfg_t *>(cfg);
    if (options.no_adts_header || options.aac_plus_enable) return ESP_AUDIO_ERR_INVALID_PARAMETER;
    if (mode == FailOpen) return ESP_AUDIO_ERR_MEM_LACK;
    *h = &count;
    ++count;
    return ESP_AUDIO_ERR_OK;
}
extern "C" inline esp_audio_err_t esp_aac_dec_decode(void *h, esp_audio_dec_in_raw_t *in,
        esp_audio_dec_out_frame_t *out, esp_audio_dec_info_t *info) {
    using namespace radioaac_mock;
    if (h != &count || count <= 0 || !in || !out || !info || in->len < 8 ||
        out->len < 4096 || !out->buffer || !in->buffer) return ESP_AUDIO_ERR_INVALID_PARAMETER;
    if (mode == FailDecode) return ESP_AUDIO_ERR_FAIL;
    in->consumed = in->len - (mode == ShortRead);
    info->sample_rate = radioaac::sampleRate(in->buffer) + (mode == OtherRate);
    info->channel = mode == TooManyChannels ? 3 : (in->buffer[3] >> 6);
    info->bits_per_sample = 16;
    out->decoded_size = (mode == Warmup) ? 0 : 2048 * info->channel + (mode == Oversize);
    memset(out->buffer, 0, out->len);
    if (mode == Channels) {
        int16_t *v = reinterpret_cast<int16_t *>(out->buffer);
        v[0] = -32768; v[1] = -32768;
        v[2] = 32767; v[3] = 32767;
        v[4] = 12000; v[5] = -2000;
    }
    return ESP_AUDIO_ERR_OK;
}
extern "C" inline esp_audio_err_t esp_aac_dec_close(void *h) {
    if (h != &radioaac_mock::count || radioaac_mock::count <= 0) return ESP_AUDIO_ERR_INVALID_PARAMETER;
    --radioaac_mock::count;
    return ESP_AUDIO_ERR_OK;
}
