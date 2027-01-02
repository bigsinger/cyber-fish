#pragma once
#include <stddef.h>
#include <atomic>
#include <stdint.h>

#if defined(CYBERBOX_WAKENET)
#include <esp_heap_caps.h>
#include <string.h>
#include <esp_wn_iface.h>

// 固定使用 ESP-SR 1.9.5 的单声道 WakeNet9，避免引入其他代的推理器和文件系统。
extern "C" const esp_wn_iface_t esp_sr_wakenet9_quantized;
#endif

namespace voicewake {
static std::atomic<unsigned> defaultScore{0},playScore{0};
#if defined(CYBERBOX_WAKENET)
// 只能由采音任务串行调用。关闭唤醒后不常驻模型、工作缓冲或后台任务。
static model_iface_data_t *model = nullptr;
#ifdef CYBERBOX_PLUGIN_METER
static int weightBytes=0;
#endif
static int16_t *samples = nullptr;
static size_t chunk = 0, filled = 0;

inline bool available() {
    return heap_caps_get_total_size(MALLOC_CAP_SPIRAM) != 0;
}

inline size_t sampleBytes() {return (chunk * sizeof(int16_t) + 15) & ~size_t(15);}

inline void end() {
    if (model) esp_sr_wakenet9_quantized.destroy(model);
#ifdef CYBERBOX_PLUGIN_METER
    if(weightBytes){services::meter::psram(0,-weightBytes);weightBytes=0;}
#endif
    if (samples) {
        memset(samples, 0, chunk * sizeof(int16_t));
        heap_caps_free(samples);
#ifdef CYBERBOX_PLUGIN_METER
        services::meter::psram(0,-int(sampleBytes()));
#endif
    }
    samples = nullptr;
    model = nullptr;
    filled = chunk = 0;
}

inline bool begin(bool playback=false) {
    if (model) return true;
    // 避免在 OTA、包切换或内存紧张时触发预编译库内部的分配断言。
    if (heap_caps_get_free_size(MALLOC_CAP_SPIRAM) < 512 * 1024 ||
        heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) < 64 * 1024 ||
        heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) < 24 * 1024) return false;
    const auto &net = esp_sr_wakenet9_quantized;
    // 回放时近端声音会被喇叭遮盖，只在此阶段用高灵敏度模式。
#ifdef CYBERBOX_PLUGIN_METER
    const auto before=heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
#endif
    model = net.create("wn9_nihaoxiaozhi_tts", playback?DET_MODE_95:DET_MODE_90);
    if (!model) return false;
#ifdef CYBERBOX_PLUGIN_METER
    const auto after=heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    if(after<before){weightBytes=int(before-after);services::meter::psram(0,weightBytes);}
#endif
    // 两个单麦模式可能加载同一阈值。只调整回放实例，读取模型的实际结果。
    // 对不提供阈值接口或自带更灵敏参数的模型沿用原设置。
    if (playback && net.get_det_threshold && net.set_det_threshold) {
        const float base=net.get_det_threshold(model,1);
        if(base>=0.5f&&base<1.0f){
            defaultScore.store(unsigned(base*1000+0.5f));
            if(base>0.58f)net.set_det_threshold(model,base>0.64f?base-0.06f:0.58f,1);
            const float tuned=net.get_det_threshold(model,1);
            if(tuned>=0.5f&&tuned<=1.0f)playScore.store(unsigned(tuned*1000+0.5f));
        }
    }
    const int n = net.get_samp_chunksize(model);
    if (n < 1 || n > 2048 || net.get_samp_rate(model) != 16000 || net.get_channel_num(model) != 1) {
        end();
        return false;
    }
    chunk = static_cast<size_t>(n);
    const size_t bytes = sampleBytes();
    samples = static_cast<int16_t *>(heap_caps_aligned_alloc(16, bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!samples) {
        end();
        return false;
    }
#ifdef CYBERBOX_PLUGIN_METER
    services::meter::psram(0,int(bytes));
#endif
    return true;
}

// 接受任意长度的 16 kHz 单声道 PCM16，按模型实际要求拼帧，不能每次补零。
inline bool feed(const int16_t *pcm, size_t count) {
    if (!model || !pcm) return false;
    while (count) {
        const size_t take = count < chunk - filled ? count : chunk - filled;
        memcpy(samples + filled, pcm, take * sizeof(int16_t));
        filled += take;
        count -= take;
        pcm += take;
        if (filled == chunk) {
            filled = 0;
            if (esp_sr_wakenet9_quantized.detect(model, samples) == WAKENET_DETECTED) {
                // 推理结束后由调用者释放实例。该量化模型的 clean 不适合这个单通道实例。
                return true;
            }
        }
    }
    return false;
}
#else
inline bool available() { return false; }
inline bool begin(bool=false) { return false; }
inline bool feed(const int16_t *, size_t) { return false; }
inline void end() {}
#endif
} // namespace voicewake
