#pragma once
#include "widgets.h"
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
    using namespace widgetart::detail;
    const int x=5+(pos%3)*79,y=pos<3?5:H-27,n=percent();
    widgetart::detail::panel(x,y);
    uint16_t color=n<0?rgb(154,174,196):n<=15?rgb(255,100,96):n<=30?gold:rgb(92,240,168);
    // 电池轮廓、正极和随百分比变化的填充。
    for(int j=0;j<12;++j){
        bar(x+5,y+5+j,17,color);
        if(j>0&&j<11)bar(x+6,y+5+j,15,rgb(8,32,46));
        if(j>=2&&j<=9&&n>0)bar(x+7,y+5+j,(13*n+99)/100,color);
        if(j>=3&&j<=8)bar(x+22,y+5+j,2,color);
    }
    if(charging()){
        static constexpr int8_t bolt[]={2,1,0,-1,-2,-3,-3,-2,1,0,-1,-2};
        for(int i=0;i<12;++i)bar(x+13+bolt[i],y+5+i,i==6?7:3,gold);
    }
    int u=x+(n==100?27:n<0||n>=10?32:37);
    if(n==100){digit(u,y+4,1);u+=10;}
    if(n<0||n>=10){digit(u,y+4,n<0?10:n/10%10);u+=10;}
    digit(u,y+4,n<0?10:n%10);u+=10;
    for(int j=0;j<13;++j)bar(u+8-j*8/12,y+4+j,2,ice);
    circle(u+1,y+6,1,ice);
    circle(u+8,y+14,1,ice);
}
} // namespace boxPower
