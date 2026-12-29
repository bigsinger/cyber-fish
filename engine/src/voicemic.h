#pragma once
#include <driver/i2s.h>

// 星智 1.54 TFT Wi-Fi 一体机。I²S0 单独留给功放。只在语音任务内操作 I²S1。
namespace voiceMic {
constexpr i2s_port_t port=I2S_NUM_1;
constexpr int samples=320;
static bool started;
static int dc;
inline void end(){
    if(!started)return;
    i2s_driver_uninstall(port);
    gpio_reset_pin(GPIO_NUM_4);
    gpio_reset_pin(GPIO_NUM_5);
    gpio_reset_pin(GPIO_NUM_6);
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
    cfg.dma_buf_count=6;
    cfg.dma_buf_len=160;
    if(i2s_driver_install(port,&cfg,0,nullptr)!=ESP_OK)return false;
    started=true;
    i2s_pin_config_t pins={};
    pins.mck_io_num=pins.data_out_num=I2S_PIN_NO_CHANGE;
    pins.bck_io_num=5;pins.ws_io_num=4;pins.data_in_num=6;
    if(i2s_set_pin(port,&pins)!=ESP_OK){end();return false;}
    gpio_set_pull_mode(GPIO_NUM_6,GPIO_PULLDOWN_ONLY);
    dc=0;
    return true;
}
inline bool read(int16_t *pcm){
    if(!started||!pcm)return false;
    // 两半块，合计 20 ms。抑制直流偏移，保留语音动态范围。
    int32_t raw[160];
    for(int j=0;j<2;j++){
        size_t n=0;
        if(i2s_read(port,raw,sizeof raw,&n,pdMS_TO_TICKS(70))!=ESP_OK || n!=sizeof raw)return false;
        for(auto x:raw){
            int v=x>>12;
            dc+=(v-dc)>>7;
            v=(v-dc)>>1;
            *pcm++=v>32767?32767:v< -32768?-32768:v;
        }
    }
    return true;
}
}
