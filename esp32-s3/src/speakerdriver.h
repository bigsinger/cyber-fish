#pragma once
#include <driver/gpio.h>
#include <driver/i2s.h>
#include <freertos/task.h>

namespace speakerDriver {
using Reader=int(*)(const uint8_t*,uint32_t);
namespace detail {
constexpr i2s_port_t port=I2S_NUM_0;
constexpr gpio_num_t bclk=GPIO_NUM_15,ws=GPIO_NUM_16,dout=GPIO_NUM_7;
constexpr unsigned frames=128,buffers=4; // 每块 8 ms，双声道 DMA 总计 2 KiB。

// 主循环只发布最后一次请求。素材位于只读闪存，生命周期覆盖整个播放过程。
struct Request {
    const uint8_t *data;
    uint32_t bytes,version;
    uint8_t volume;
    Reader read;
    uint32_t duration;
};
static portMUX_TYPE mux=portMUX_INITIALIZER_UNLOCKED;
static Request current={};
static bool error=false,enabled=false;
static TaskHandle_t task=nullptr;

inline Request snapshot(){
    portENTER_CRITICAL(&mux);
    Request r=current;
    portEXIT_CRITICAL(&mux);
    return r;
}

inline int decode(uint8_t code){
    // G.711 μ-law 还原有符号 16 位 PCM。
    unsigned u=code^255u;
    int amplitude=(((u&15u)*8+132)<<((u>>4)&7))-132;
    return u&128?-amplitude:amplitude;
}

inline bool writeBlock(const uint32_t *samples){
    size_t written=0;
    const size_t bytes=frames*sizeof(uint32_t);
    return i2s_write(port,samples,bytes,&written,pdMS_TO_TICKS(80))==ESP_OK && written==bytes;
}

static bool stream(const Request &clip){
    uint32_t samples[frames]={};
    if(!writeBlock(samples))return false; // 功放先收到一块静音。
    int gain=0;
    for(uint32_t pos=0;pos<clip.duration;){
        Request latest=snapshot();
        bool cancel=latest.version!=clip.version;
        if(cancel && !pos)break;
        int target=cancel?0:int(latest.volume)*32768/100;
        // 增益在一块内平滑过渡，停止、切换曲目和自然结尾均淡出。
        for(unsigned i=0;i<frames;++i){
            int pcm=0;
            if(pos<clip.duration){
                int g=gain+((target-gain)*int(i+1))/int(frames);
                uint32_t remaining=clip.duration-pos;
                if(remaining<=frames)g=g*int(remaining-1)/int(frames);
                uint32_t at=pos++%clip.bytes;
                int s=clip.read?clip.read(clip.data,at):decode(clip.data[at]);
                pcm=s*g/32768;
            }
            samples[i]=uint32_t(uint16_t(pcm))*0x10001u;
        }
        if(!writeBlock(samples))return false;
        gain=target;
        if(cancel)break;
    }
    // 等最后一块穿过 DMA 环后再停时钟，避免切掉尾音。
    for(auto &s:samples)s=0;
    for(unsigned i=0;i<buffers;++i)if(!writeBlock(samples))return false;
    return true;
}

static bool output(const Request &clip){
    i2s_config_t cfg={};
    cfg.mode=i2s_mode_t(I2S_MODE_MASTER|I2S_MODE_TX);
    cfg.sample_rate=16000;
    cfg.bits_per_sample=I2S_BITS_PER_SAMPLE_16BIT;
    cfg.channel_format=I2S_CHANNEL_FMT_RIGHT_LEFT;
    cfg.communication_format=I2S_COMM_FORMAT_STAND_I2S;
    cfg.intr_alloc_flags=ESP_INTR_FLAG_LEVEL1;
    cfg.dma_buf_count=buffers;
    cfg.dma_buf_len=frames;
    cfg.tx_desc_auto_clear=true;
    if(i2s_driver_install(port,&cfg,0,nullptr)!=ESP_OK)return false;
    i2s_pin_config_t pins={};
    pins.mck_io_num=pins.data_in_num=I2S_PIN_NO_CHANGE;
    pins.bck_io_num=bclk;
    pins.ws_io_num=ws;
    pins.data_out_num=dout;
    bool ok=i2s_zero_dma_buffer(port)==ESP_OK && i2s_set_pin(port,&pins)==ESP_OK && stream(clip);
    // 安装、中断释放和撤销引脚都在同一任务。空闲时停止时钟、释放 DMA。
    if(i2s_driver_uninstall(port)!=ESP_OK)ok=false;
    gpio_config_t idle={};
    idle.pin_bit_mask=(1ULL<<bclk)|(1ULL<<ws)|(1ULL<<dout);
    idle.mode=GPIO_MODE_DISABLE;
    idle.pull_down_en=GPIO_PULLDOWN_ENABLE;
    return gpio_config(&idle)==ESP_OK && ok;
}

static void worker(void *){
    for(;;){
        ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        Request clip=snapshot();
        if(!clip.data)continue;
        bool ok=output(clip);
        portENTER_CRITICAL(&mux);
        if(current.version==clip.version){
            current.data=nullptr;
            error=!ok;
        }
        portEXIT_CRITICAL(&mux);
    }
}
} // namespace detail

// 下列入口由渲染线程调用。任务只在首次启用时分配，I²S 仅实际播放期间占用。
inline bool enable(){
    using namespace detail;
    if(enabled)return true;
    if(!task && xTaskCreatePinnedToCore(worker,"speaker",4096,nullptr,tskIDLE_PRIORITY+4,&task,0)!=pdPASS){
        task=nullptr;
        error=true;
        return false;
    }
    error=false;
    enabled=true;
    return true;
}
inline void stop(){
    using namespace detail;
    portENTER_CRITICAL(&mux);
    ++current.version;
    current.data=nullptr;
    error=false;
    portEXIT_CRITICAL(&mux);
}
inline void disable(){
    detail::enabled=false;
    stop();
}
inline bool play(const uint8_t *data,uint32_t bytes,uint8_t volume,Reader read=nullptr,uint32_t duration=0){
    using namespace detail;
    if(!enabled||!data||!bytes||volume>100)return false;
    portENTER_CRITICAL(&mux);
    current={data,bytes,current.version+1,volume,read,duration?duration:bytes};
    error=false;
    portEXIT_CRITICAL(&mux);
    xTaskNotifyGive(task);
    return true;
}
inline void setVolume(uint8_t volume){
    using namespace detail;
    portENTER_CRITICAL(&mux);
    current.volume=volume>100?100:volume;
    portEXIT_CRITICAL(&mux);
}
inline bool playing(){return detail::snapshot().data!=nullptr;}
inline bool failed(){
    using namespace detail;
    portENTER_CRITICAL(&mux);
    bool value=error;
    portEXIT_CRITICAL(&mux);
    return value;
}
} // namespace speakerDriver
