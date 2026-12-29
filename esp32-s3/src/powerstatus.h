#pragma once
#include "widgets.h"
#include "batteryart.h"
#if defined(CONFIG_IDF_TARGET_ESP32S3)
#include <driver/adc.h>
#include <driver/gpio.h>
#include <esp_adc_cal.h>
#include <soc/adc_channel.h>
#endif

// 仅用于匹配星智 1.54 TFT Wi-Fi 的扬声器版。只读 ADC 和充电检测，不操作供电保持脚。
namespace boxPower {
static bool enabled=false;
namespace detail {
// 原板 power_manager.h 使用 ADC2 的 12 位原始值，1970 到 2430 每 92 格为 20%。
// 电量是负载下的估计值。明显超出单节电池采样范围时不把异常当作空电或满电。
inline int estimate(int raw){
    if(raw<1600||raw>2650)return -1;
    if(raw<=1970)return 0;
    if(raw>=2430)return 100;
    return ((raw-1970)*100+230)/460;
}

struct Meter {
    int samples[5]={},used=0,hits=0,attempts=0;
    int value=-1,level=-1,mv=-1;
    uint32_t next=0;
    bool connected=false,active=false;
    bool due(uint32_t now)const{return !active||int32_t(now-next)>=0;}
    void add(uint32_t now,int v,bool plugged){
        active=true;
        ++attempts;
        if(estimate(v)>=0){
            int i=used++;
            while(i>0&&samples[i-1]>v){samples[i]=samples[i-1];--i;}
            samples[i]=v;
            if(plugged)++hits;
        }
        // 每帧至多采一次。Wi-Fi 抢占 ADC2 后分散重试，无需关闭无线网络。
        next=now+55;
        if(used<5&&attempts<12)return;
        if(used==5&&samples[3]-samples[1]<=60){
            const int median=samples[2];
            value=value<0?median:(value*2+median+1)/3;
            int updated=estimate(value);
            if(level<0||updated==0||updated==100||updated>level+1||updated<level-1)level=updated;
            connected=hits>=4;
            next=now+5000;
        }else{
            value=level=mv=-1;
            connected=false;
            next=now+1000;
        }
        hits=used=attempts=0;
    }
};
static Meter meter;
} // namespace detail

inline int percent(){return enabled?detail::meter.level:-1;}
inline int raw(){return enabled?detail::meter.value:-1;}
// 这是 ADC 输入端电压。分压比未经实测，不据此倒推电芯电压。
inline int millivolts(){return enabled?detail::meter.mv:-1;}
inline bool charging(){return enabled&&detail::meter.connected&&percent()>=0&&percent()<100;}

inline void tick(uint32_t now){
    auto &m=detail::meter;
    if(!enabled){
        if(m.active)m=detail::Meter{};
        return;
    }
    if(!m.due(now))return;
#if defined(CONFIG_IDF_TARGET_ESP32S3)
    static_assert(ADC2_CHANNEL_6_GPIO_NUM==17,"Unexpected battery ADC pin");
    static bool setup=false,calibrated=false;
    static esp_adc_cal_characteristics_t cal={};
    if(!setup){
        gpio_config_t pin={};
        pin.pin_bit_mask=1ULL<<GPIO_NUM_38;
        pin.mode=GPIO_MODE_INPUT;
        if(gpio_config(&pin)!=ESP_OK||adc2_config_channel_atten(ADC2_CHANNEL_6,ADC_ATTEN_DB_12)!=ESP_OK){
            m.active=true;m.next=now+5000;return;
        }
        calibrated=esp_adc_cal_characterize(ADC_UNIT_2,ADC_ATTEN_DB_12,ADC_WIDTH_BIT_12,0,&cal)==ESP_ADC_CAL_VAL_EFUSE_TP_FIT;
        setup=true;
    }
    int v=-1;
    if(adc2_get_raw(ADC2_CHANNEL_6,ADC_WIDTH_BIT_12,&v)!=ESP_OK)v=-1;
    m.add(now,v,gpio_get_level(GPIO_NUM_38)==1);
    if(!m.attempts&&m.value>=0&&calibrated)m.mv=esp_adc_cal_raw_to_voltage(m.value,&cal);
#endif
}

// 跟随三个已有组件的位置变化，优先用右上角。屏幕旋转和分光镜校正在这之后统一处理。
inline int position(){
    unsigned used=0;
    for(int i=0;i<widgets::Count;i++)if(widgets::on(i))used|=1u<<widgets::config.pos[i];
    static constexpr uint8_t order[]={2,0,1,5,3,4};
    for(auto p:order)if(!(used&(1u<<p)))return p;
    return -1;
}

inline void draw(){
    if(!enabled)return;
    const int pos=position();
    if(pos<0)return;
    batteryart::draw(pos,percent(),charging());
}
} // namespace boxPower
