#pragma once
#include <driver/i2s.h>

// 星智 1.54 TFT Wi-Fi 一体机。I²S0 单独留给功放。只在语音任务内操作 I²S1。
namespace voiceMic {
constexpr i2s_port_t port=I2S_NUM_1;
constexpr int samples=320;
constexpr unsigned dmaCount=6,dmaSamples=160;
#ifdef CYBERBOX_PLUGIN_METER
// 32 位单声道 RX，仅计实际申请的数据容量，驱动私有结构和队列不计。
constexpr int dmaBytes=dmaCount*dmaSamples*sizeof(int32_t);
#endif
static bool started;
static int dc;
inline void end(){
    if(!started)return;
    i2s_driver_uninstall(port);
    gpio_reset_pin(GPIO_NUM_4);
    gpio_reset_pin(GPIO_NUM_5);
    gpio_reset_pin(GPIO_NUM_6);
#ifdef CYBERBOX_PLUGIN_METER
    services::meter::ram(0,-dmaBytes);
#endif
    started=false;
}
inline bool begin(){
    if(started)return true;
    i2s_config_t cfg={};
    cfg.mode=i2s_mode_t(I2S_MODE_MASTER|I2S_MODE_RX);
    cfg.sample_rate=16000;
    cfg.bits_per_sample=I2S_BITS_PER_SAMPLE_32BIT;
    cfg.channel_format=I2S_CHANNEL_FMT_ONLY_LEFT;
    cfg.communication_format=I2S_COMM_FORMAT_STAND_I2S;
    cfg.intr_alloc_flags=ESP_INTR_FLAG_LEVEL1;
    cfg.dma_buf_count=dmaCount;
    cfg.dma_buf_len=dmaSamples;
    if(i2s_driver_install(port,&cfg,0,nullptr)!=ESP_OK)return false;
#ifdef CYBERBOX_PLUGIN_METER
    services::meter::ram(0,dmaBytes);
#endif
    started=true;
    i2s_pin_config_t pins={};
    pins.mck_io_num=pins.data_out_num=I2S_PIN_NO_CHANGE;
    pins.bck_io_num=5;pins.ws_io_num=4;pins.data_in_num=6;
    if(i2s_set_pin(port,&pins)!=ESP_OK){end();return false;}
    gpio_set_pull_mode(GPIO_NUM_6,GPIO_PULLDOWN_ONLY);
    dc=0;
    return true;
}
inline bool read(int16_t *pcm,unsigned count=samples,bool echo=false){
    if(!started||!pcm)return false;
    // 通常收音 20 ms，双工回声消除按 16 ms 取样。
    int32_t raw[160];
    while(count){
        const unsigned take=count>160?160:count;
        const size_t bytes=take*sizeof(raw[0]);
        size_t n=0;
        if(i2s_read(port,raw,bytes,&n,pdMS_TO_TICKS(70))!=ESP_OK || n!=bytes)return false;
        count-=take;
        for(unsigned i=0;i<take;++i){
            const int32_t x=raw[i];
            int v=x>>12;
            dc+=(v-dc)>>7;
            // 回放有大幅度近场喇叭声，先保留 18 dB 余量，避免 AEC 之前发生数字削顶。
            v=(v-dc)>>(echo?4:1);
            *pcm++=v>32767?32767:v< -32768?-32768:v;
        }
    }
    return true;
}
}
