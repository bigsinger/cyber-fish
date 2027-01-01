#pragma once
#include <driver/gpio.h>
#ifdef ESP_PLATFORM
#include <esp_timer.h>
#endif
#include <driver/i2s.h>
#include <freertos/task.h>

namespace speakerDriver {
using Reader=int(*)(const uint8_t*,uint32_t);
namespace detail {
constexpr i2s_port_t port=I2S_NUM_0;
constexpr gpio_num_t bclk=GPIO_NUM_15,ws=GPIO_NUM_16,dout=GPIO_NUM_7;
// 16 kHz 单声道输入，32 kHz 双声道输出。每块仍为 8 ms，六块 DMA 共 12 KiB。
constexpr unsigned frames=128,outFrames=2*frames,buffers=6;
constexpr unsigned warmup=14,attack=512;
static int32_t samples[2*outFrames];
// 只记录本次最大的送块间隔。主线程可在播放后读取，辅助判断是否出现供数停顿。
#ifdef ESP_PLATFORM
static uint32_t lastWrite;
static volatile uint32_t maxInterval;
#endif

inline int rounded(int v,unsigned shift){
    int half=1<<(shift-1);
    return v<0?-((-v+half)>>shift):(v+half)>>shift;
}
// 缩小音量后保留 8 个额外小数位。I²S 的 32 位槽左对齐传输有符号的 24 位数据。
inline int32_t slot(int value){
    if(value>8388607)value=8388607;
    if(value< -8388608)value=-8388608;
    return int32_t(value)*256;
}

// 43 点线性相位半带 FIR，截止 8 kHz，Kaiser 窗 β=6.5。
// 奇相直接取中心样本，偶相取 11 对对称样本。系数以 Q14 归一化，
// 两相直流增益均为 1，绝对值和 35840，使用 64 位累加避免溢出。
struct Interpolator {
    static constexpr unsigned delay=21; // 输出采样点，约 0.66 ms
    int32_t history[32]={};
    unsigned cursor=0;
    void push(int sample,int32_t *out){
        static constexpr int16_t coef[]={10359,-3270,1757,-1060,653,-394,226,-119,56,-21,5};
        history[cursor]=sample;
        const unsigned center=cursor-delay/2;
        int64_t sum=0;
        for(unsigned k=0;k<11;++k)
            sum+=int64_t(coef[k])*(history[(center+k)&31]+history[(center-1-k)&31]);
        int half=sum<0?-int((-sum+8192)>>14):int((sum+8192)>>14);
        out[0]=out[1]=slot(half);
        out[2]=out[3]=slot(history[center&31]);
        cursor=(cursor+1)&31;
    }
};

// 主循环只发布最后一次请求。素材位于只读闪存，生命周期覆盖整个播放过程。
struct Request {
    const uint8_t *data;
    uint32_t bytes,version;
    uint8_t volume;
    Reader read;
    uint32_t duration,nativeRate;
};
static portMUX_TYPE mux=portMUX_INITIALIZER_UNLOCKED;
static Request current={};
static const uint8_t *reading=nullptr;
static bool error=false,enabled=false;
static TaskHandle_t task=nullptr;
#ifdef CYBERBOX_VOICE
// 网络编解码与普通音效互斥，二者共用一份大栈。语音本身由独立的采音任务送至功放。
using NetworkJob=void (*)(void*);
static NetworkJob network=nullptr;
// 队列取出后 job 仍可能正在运行。卸载语音插件前必须等它退出 XIP 代码。
static bool inNetwork=false;
static void *argument=nullptr;
#endif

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

inline bool writeBlock(const int32_t *block){
#ifdef ESP_PLATFORM
    uint32_t now=uint32_t(esp_timer_get_time());
    if(lastWrite&&now-lastWrite>maxInterval)maxInterval=now-lastWrite;
    lastWrite=now;
#endif
    size_t written=0;
    const size_t bytes=sizeof(samples);
    return i2s_write(port,block,bytes,&written,pdMS_TO_TICKS(80))==ESP_OK && written==bytes;
}

static bool stream(const Request &clip){
    // 只由一个工作任务使用，块缓冲不挤占任务栈。每条音频重置滤波历史。
    Interpolator filter;
    for(auto &s:samples)s=0;
    if(!writeBlock(samples))return false;
    // 预热期间也能静音。第一块使用当前音量，不能沿用 120 ms 前的请求。
    int gain=int(snapshot().volume)*32768/100;
    unsigned pad=frames;
    for(uint32_t pos=0;pos<clip.duration;){
        Request latest=snapshot();
        bool cancel=latest.version!=clip.version;
        if(cancel && !pos)break;
        int target=cancel?0:int(latest.volume)*32768/100;
        pad=0;
        for(unsigned i=0;i<frames;++i){
            int pcm=0;
            if(pos<clip.duration){
                int g=gain+rounded((target-gain)*int(i+1),7);
                // 每次闹钟循环也在接缝两侧各淡化 8 ms，最后一轮可能被时长截断。
                uint32_t at=pos%clip.bytes;
                uint32_t edge=clip.bytes-1-at;
                if(at<edge)edge=at;
                if(clip.duration-1-pos<edge)edge=clip.duration-1-pos;
                // 首次开声留 32 ms 渐入，后续循环只处理短接缝，避免切掉每一拍。
                if(pos<attack&&(pos+3)/4<=edge)g=rounded(g*int(pos),9);
                else if(edge<frames)g=rounded(g*int(edge),7);
                int s=clip.read?clip.read(clip.data,at):decode(clip.data[at]);
                pcm=rounded(s*g,7);
                ++pos;
            }else ++pad;
            filter.push(pcm,samples+4*i);
        }
        if(!writeBlock(samples))return false;
        gain=target;
        if(cancel)break;
    }
    // 42 个输出采样点的尾巴需要 21 个补零输入。末块不足时继续送完尾音。
    if(pad<Interpolator::delay){
        for(unsigned i=0;i<frames;++i)filter.push(0,samples+4*i);
        if(!writeBlock(samples))return false;
    }
    // 等最后一块穿过 DMA 环后再停时钟。
    for(auto &s:samples)s=0;
    for(unsigned i=0;i<buffers;++i)if(!writeBlock(samples))return false;
    return true;
}

// MP3 直接使用音频帧的采样率，解码后单声道样本复制到两个槽。保留淡入、
// 闹钟循环接缝、实时调音量和停止渐弱，避免先降到 16 kHz 再插值。
static bool streamNative(const Request &clip){
    const unsigned edgeSamples=clip.nativeRate*8/1000;
    const unsigned attackSamples=4*edgeSamples;
    // 预热期间也能静音。第一块使用当前音量，不能沿用 120 ms 前的请求。
    int gain=int(snapshot().volume)*32768/100;
    uint32_t at=0;
    for(uint32_t pos=0;pos<clip.duration;){
        // 直播只把位置零当作解码器初始化。提前滑动计数，跨过 2^32 个样本也不淡出或重置。
        if(clip.duration==UINT32_MAX&&pos>=0x80000000u)pos=at=attackSamples;
        const Request latest=snapshot();
        const bool cancel=latest.version!=clip.version;
        if(cancel&&!pos)break;
        int target=cancel?0:int(latest.volume)*32768/100;
        for(unsigned i=0;i<outFrames;++i){
            int v=0;
            if(pos<clip.duration){
                const int s=clip.read(clip.data,at);
                if(s>32767||s< -32768)return false;
                int g=gain+rounded((target-gain)*int(i+1),8);
                const unsigned rise=pos<attackSamples?(pos+3)/4:at;
                unsigned edge=clip.bytes-1-at;
                if(rise<edge)edge=rise;
                if(clip.duration-1-pos<edge)edge=clip.duration-1-pos;
                if(edge<edgeSamples)g=g*int(edge)/int(edgeSamples);
                v=slot(rounded(s*g,7));
                if(++at==clip.bytes)at=0;
                ++pos;
            }
            samples[2*i]=samples[2*i+1]=v;
        }
        if(!writeBlock(samples))return false;
        gain=target;
        if(cancel)break;
    }
    for(auto &s:samples)s=0;
    for(unsigned i=0;i<buffers;++i)if(!writeBlock(samples))return false;
    return true;
}

#ifdef CYBERBOX_VOICE
// 对话与本地音乐共用一个功放。由各自任务申请 I²S 0，在同一任务释放。
// 闹钟改变版本号即可中止流播放，驱动释放后先让闹钟拿到通道。
using Pull=int (*)(int16_t *,unsigned);
static SemaphoreHandle_t line;
// 回声消除取实际送入 DMA 的波形，包含音量过渡与插值滤波。
using Reference=void (*)(const int32_t *,unsigned,unsigned);
static bool live(const Request &clip,Pull pull,const volatile uint8_t *volume,Reference reference,unsigned depth){
    Interpolator filter;
    int16_t pcm[frames];
    int gain=0;
    int32_t last=0;
    bool primed=false;
    uint32_t lastData=millis();
    // 对话的中断由 pull 处理。切换主题时静音素材开关可能变化，不应截断回答。
    for(;;){
        int n=pull(pcm,frames);
        if(n<0)break;
        if(n)lastData=millis();
        else if(millis()-lastData>5500)return false;
        const int target=n?int(*volume)*32768/100:0;
        for(unsigned i=0;i<frames;++i){
            int g=gain+rounded((target-gain)*int(i+1),7);
            if(i<unsigned(n))last=pcm[i];
            filter.push(rounded(last*g,7),samples+4*i);
        }
        if(!writeBlock(samples))return false;
        if(reference)reference(samples,frames,depth);
        if(n)primed=true;
        gain=target;
    }
    if(primed){
        for(unsigned i=0;i<frames;i++)filter.push(rounded(last*rounded(gain*int(frames-1-i),7),7),samples+4*i);
        if(!writeBlock(samples))return false;
    }
    for(auto &s:samples)s=0;
    for(unsigned i=0;i<8;++i)
        if(!writeBlock(samples))return false;
    return true;
}
#endif
static bool output(const Request &clip
#ifdef CYBERBOX_VOICE
                   ,Pull pull=nullptr,const volatile uint8_t *volume=nullptr,Reference reference=nullptr
#endif
                   ){
    i2s_config_t cfg={};
    cfg.mode=i2s_mode_t(I2S_MODE_MASTER|I2S_MODE_TX);
    cfg.sample_rate=clip.nativeRate?clip.nativeRate:32000;
    cfg.bits_per_sample=I2S_BITS_PER_SAMPLE_32BIT;
    cfg.channel_format=I2S_CHANNEL_FMT_RIGHT_LEFT;
    cfg.communication_format=I2S_COMM_FORMAT_STAND_I2S;
    cfg.intr_alloc_flags=ESP_INTR_FLAG_LEVEL1;
    cfg.dma_buf_count=buffers;
#ifdef CYBERBOX_VOICE
    // 使用独立的 64 ms 语音队列。内存紧张时保留与既有音效相同的深度。
    const bool broadcast=!pull&&clip.nativeRate&&clip.duration==UINT32_MAX;
    if(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)>49152){
        if(pull)cfg.dma_buf_count=8;
        if(broadcast)cfg.dma_buf_count=clip.nativeRate>=44100&&
            heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)>73728?16:12;
    }
#endif
    cfg.dma_buf_len=outFrames;
    cfg.tx_desc_auto_clear=true;
    if(i2s_driver_install(port,&cfg,0,nullptr)!=ESP_OK)return false;
    i2s_pin_config_t pins={};
    pins.mck_io_num=pins.data_in_num=I2S_PIN_NO_CHANGE;
    pins.bck_io_num=bclk;
    pins.ws_io_num=ws;
    pins.data_out_num=dout;
    bool ok=i2s_zero_dma_buffer(port)==ESP_OK && i2s_set_pin(port,&pins)==ESP_OK;
#ifdef ESP_PLATFORM
    lastWrite=0;maxInterval=0;
#endif
    // 每次打开时先让时钟和功放在数字零上稳定。和 stream 的首块合计 120 ms。
    // 等待期间也响应停止和换曲，静音预热不占歌曲采样或闹钟循环的一部分。
    for(auto &v:samples)v=0;
    const unsigned blocks=clip.nativeRate?(clip.nativeRate*120/1000+outFrames-1)/outFrames:warmup;
    auto currentClip=[&](){
#ifdef CYBERBOX_VOICE
        if(pull)return true;
#endif
        return snapshot().version==clip.version;
    };
    for(unsigned i=0;ok&&i<blocks&&currentClip();++i)ok=writeBlock(samples);
    if(ok&&currentClip()){
#ifdef CYBERBOX_VOICE
        if(pull)ok=live(clip,pull,volume,reference,cfg.dma_buf_count);
        else
#endif
        ok=clip.nativeRate?streamNative(clip):stream(clip);
    }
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
        portENTER_CRITICAL(&mux);
#ifdef CYBERBOX_VOICE
        NetworkJob job=network;
        void *arg=argument;
        if(job){
            network=nullptr;argument=nullptr;inNetwork=true;
            portEXIT_CRITICAL(&mux);
            // 上传时保证麦克风采集优先。进入下行回放后由语音任务提升解码优先级。
            vTaskPrioritySet(nullptr,tskIDLE_PRIORITY+2);
            job(arg);
            vTaskPrioritySet(nullptr,tskIDLE_PRIORITY+8);
            // 即使通知被合并，网络结束后也必须检查有无待响的闹钟。
            portENTER_CRITICAL(&mux);
            inNetwork=false;
        }
#endif
        Request clip=current;
        reading=clip.data;
        portEXIT_CRITICAL(&mux);
        if(!clip.data)continue;
#ifdef CYBERBOX_VOICE
        if(line)xSemaphoreTake(line,portMAX_DELAY);
        // 直播每帧解码 1152 样本。面板队列仅约 5 ms，不能等一次完整的解码。
        // 与面板同优先级轮转，避免首页加载抢占解码。语音和本地音效仍用原优先级。
        const bool broadcast=clip.nativeRate&&clip.duration==UINT32_MAX;
        const UBaseType_t priority=uxTaskPriorityGet(nullptr);
        if(broadcast)vTaskPrioritySet(nullptr,tskIDLE_PRIORITY+6);
        bool ok=snapshot().version!=clip.version||output(clip);
        if(broadcast)vTaskPrioritySet(nullptr,priority);
        if(line)xSemaphoreGive(line);
#else
        bool ok=output(clip);
#endif
        portENTER_CRITICAL(&mux);
        reading=nullptr;
        if(current.version==clip.version){
            current.data=nullptr;
            error=!ok;
        }
        portEXIT_CRITICAL(&mux);
    }
}
} // namespace detail

// 在启动时优先留出连续内存，避免载入鱼缸模块后找不到大块任务栈。
inline bool reserveWorker(){
    using namespace detail;
#ifdef CYBERBOX_VOICE
    constexpr unsigned stackBytes=30720;
#else
    constexpr unsigned stackBytes=28672;
#endif
    // 同核网页预览与面板 DMA 的优先级分别为 5、6。音频每送完一块就阻塞等待 DMA，
    // 短暂优先补足音频，避免预览编码连续占用 CPU 超过 48 ms 时扬声器断流。
    if(!task && xTaskCreatePinnedToCore(worker,"speaker",stackBytes,nullptr,tskIDLE_PRIORITY+8,&task,0)!=pdPASS){
        task=nullptr;
        error=true;
        return false;
    }
    return true;
}
#ifdef CYBERBOX_VOICE
inline bool networkStopped(){
    using namespace detail;
    portENTER_CRITICAL(&mux);
    const bool stopped=!network&&!inNetwork;
    portEXIT_CRITICAL(&mux);
    return stopped;
}
inline bool queueNetwork(detail::NetworkJob job,void *arg){
    using namespace detail;
    if(!task||!job)return false;
    portENTER_CRITICAL(&mux);
    const bool accepted=!network;
    if(accepted){network=job;argument=arg;}
    portEXIT_CRITICAL(&mux);
    if(accepted)xTaskNotifyGive(task);
    return accepted;
}
#endif
inline bool enable(){
    using namespace detail;
    if(enabled)return true;
    if(!reserveWorker())return false;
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
// stop 只撤销请求。真正擦除离散页前，还要等上一次读取及末块淡出结束。
inline bool releasedFile(const uint8_t *file){
    using namespace detail;
    for(unsigned attempt=0;attempt<90;++attempt){
        portENTER_CRITICAL(&mux);
        bool free=reading!=file&&current.data!=file;
        portEXIT_CRITICAL(&mux);
        if(free)return true;
#ifdef ESP_PLATFORM
        vTaskDelay(pdMS_TO_TICKS(5));
#endif
    }
    return false;
}
inline void disable(){
    detail::enabled=false;
    stop();
}
inline bool play(const uint8_t *data,uint32_t bytes,uint8_t volume,Reader read=nullptr,uint32_t duration=0,uint32_t nativeRate=0){
    using namespace detail;
    if(!enabled||!data||!bytes||volume>100||(nativeRate&&(!read||nativeRate<8000||nativeRate>48000)))return false;
    portENTER_CRITICAL(&mux);
    current={data,bytes,current.version+1,volume,read,duration?duration:bytes,nativeRate};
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
#ifdef CYBERBOX_VOICE
inline bool liveOutput(detail::Pull pull,const volatile uint8_t *volume,detail::Reference reference=nullptr){
    using namespace detail;
    if(!line||xSemaphoreTake(line,pdMS_TO_TICKS(350))!=pdTRUE)return false;
    Request s={};s.version=snapshot().version;
    // 与预置音效任务相同。仅在取样和送入 DMA 时短暂高于屏幕和 HTTP。
    const auto priority=uxTaskPriorityGet(nullptr);
    vTaskPrioritySet(nullptr,tskIDLE_PRIORITY+8);
    bool ok=!playing()&&output(s,pull,volume,reference);
    vTaskPrioritySet(nullptr,priority);
    xSemaphoreGive(line);
    return ok;
}
#endif
} // namespace speakerDriver
