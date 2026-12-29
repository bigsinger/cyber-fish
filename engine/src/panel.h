#pragma once
#include <driver/spi_master.h>
#include "paneltone.h"
#include "frameprep.h"

// ST7789 240 × 240。初始化交给 Adafruit，随后由 displayTask 独占 SPI2。
namespace panel {
#ifdef CYBERBOX_XIAOZHI_154
constexpr uint8_t defaultPrism=2;
static uint8_t prism=defaultPrism;
static bool reflect=false;
constexpr int sck=9,mosi=10,dc=8,cs=14,rst=18,backlight=13;
// Arduino-ESP32 2.0.17 在 S3 上将 MISO=-1 解析为 GPIO13。
// SPI.begin / SPI.end 都会把它改成输入，需要在总线交接完成后再开背光。
inline void enableBacklight(bool on=true){
    pinMode(backlight,OUTPUT);
    digitalWrite(backlight,on?HIGH:LOW);
}
#else
constexpr uint8_t prism=0;
constexpr bool reflect=false;
constexpr int sck=4,mosi=5,dc=7,cs=15,rst=6;
inline void enableBacklight(bool=true){} // 外接屏的 BL 固定接 3V3。
#endif
// 首块先发 4 行，后续每块 20 行，40 MHz 时连续传输 1.92 ms。
// 三块轮转，尾块按剩余行数发送。比四块 16 行少占 1920 字节片内 DMA 堆。
constexpr int width=240, rows=20, firstRows=4, block=width*rows, depth=3;
static_assert(firstRows>0 && firstRows<=rows && width%2==0,"aligned strips");
static spi_transaction_t jobs[depth];
static uint16_t *data[depth];
static spi_device_handle_t device;
static int clockMHz,orientation=2;

inline void releaseBuffers(){
    for(auto &p:data){free(p);p=nullptr;}
}

inline bool begin(){
#ifdef ADAGFX_ESP32_DMA
    // 部分板型的 Adafruit 库已申请 SPI2，继续使用库自己的驱动。
    return false;
#else
    for(int i=0;i<depth;i++){
        data[i]=(uint16_t*)heap_caps_malloc(block*2,MALLOC_CAP_INTERNAL|MALLOC_CAP_DMA);
        if(!data[i]){releaseBuffers();return false;}
        jobs[i].length=block*16;
        jobs[i].tx_buffer=data[i];
    }
    spi_bus_config_t bus={};
    bus.mosi_io_num=mosi;bus.sclk_io_num=sck;
    bus.miso_io_num=bus.quadwp_io_num=bus.quadhd_io_num=-1;
    bus.data4_io_num=bus.data5_io_num=bus.data6_io_num=bus.data7_io_num=-1;
    bus.max_transfer_sz=block*2;
    SPI.end();
    if(spi_bus_initialize(SPI2_HOST,&bus,SPI_DMA_CH_AUTO)==ESP_OK)return true;
    SPI.begin(sck,-1,mosi,cs);
    releaseBuffers();
    return false;
#endif
}

inline bool end(){
    // 未确认 DMA 完全停止之前，不能回收传输区或把 SPI 交回 Arduino。
    if(device && spi_bus_remove_device(device)!=ESP_OK)return false;
    if(spi_bus_free(SPI2_HOST)!=ESP_OK)return false;
    device=nullptr;clockMHz=0;
    releaseBuffers();
    SPI.begin(sck,-1,mosi,cs);
    return true;
}

// 只在帧间切换。诊断串口的 10 / 20 / 40 MHz 设置对像素传输同样有效。
inline bool speed(int mhz){
    if(clockMHz==mhz)return true;
    if(device){
        if(spi_bus_remove_device(device)!=ESP_OK)return false;
        device=nullptr;
    }
    spi_device_interface_config_t cfg={};
    cfg.mode=0;cfg.clock_speed_hz=mhz*1000000;
    cfg.flags=SPI_DEVICE_HALFDUPLEX|SPI_DEVICE_NO_DUMMY;
    cfg.spics_io_num=-1; // CS 从设置窗口到发完整帧一直有效。
    cfg.queue_size=depth;
    if(spi_bus_add_device(SPI2_HOST,&cfg,&device)!=ESP_OK)return false;
    clockMHz=mhz;
    return true;
}

// 短指令仅在队列排空后发送，避免指令和像素交叉。
inline bool command(uint8_t cmd,const uint8_t *args=nullptr,unsigned n=0){
    spi_transaction_t t={};
    t.flags=SPI_TRANS_USE_TXDATA;
    t.length=8;t.tx_data[0]=cmd;
    digitalWrite(dc,LOW);
    esp_err_t result=spi_device_polling_transmit(device,&t);
    digitalWrite(dc,HIGH);
    if(result!=ESP_OK)return false;
    if(!n)return true;
    memcpy(t.tx_data,args,n);t.length=n*8;
    return spi_device_polling_transmit(device,&t)==ESP_OK;
}

inline bool window(int r){
    // 240 方屏占控制器 240 × 320 显存中的一部分。方向及偏移与
    // Adafruit_ST7789::setRotation(0..3) 对齐，默认方向 2 无偏移。
    // 独占 SPI2 期间，ST7789 记住上次设定的全屏范围。RAMWR 从窗口起点重写。
    static bool configured=false;
    if(configured&&r==orientation)return command(ST77XX_RAMWR);
    if(r!=orientation){
        constexpr uint8_t modes[]={ST77XX_MADCTL_MX|ST77XX_MADCTL_MY,
            ST77XX_MADCTL_MY|ST77XX_MADCTL_MV,ST77XX_MADCTL_RGB,
            ST77XX_MADCTL_MX|ST77XX_MADCTL_MV};
        if(!command(ST77XX_MADCTL,modes+r,1))return false;
        orientation=r;
    }
    constexpr uint8_t span[]={0,0,0,239},offset[]={0,80,1,63};
    configured=command(ST77XX_CASET,r==1?offset:span,4)
        && command(ST77XX_RASET,r==0?offset:span,4);
    return configured&&command(ST77XX_RAMWR);
}

// 帧和传输块均由 ESP 堆按字对齐。一次读两个相邻像素，分别交换高低
// 字节，避免逐个半字访问外部 RAM。memcpy 保留 uint16_t 数组的别名规则。
inline void pack(uint16_t *out,const uint16_t *pixels,int n){
#if defined(__GNUC__)
    pixels=(const uint16_t*)__builtin_assume_aligned(pixels,4);
    out=(uint16_t*)__builtin_assume_aligned(out,4);
#endif
    for(int i=0;i<n;i+=2){
        uint32_t pair;
        memcpy(&pair,pixels+i,sizeof(pair));
        pair=((pair&0x00ff00ffu)<<8)|((pair>>8)&0x00ff00ffu);
        memcpy(out+i,&pair,sizeof(pair));
    }
}

// 每次只读一次外部 RAM 中的一对像素。镜像时逆序写入片内行，不在 PSRAM 两端来回取数。
// 亮度补偿和字节序都已确定，可把同一对红绿分量折叠进 4 KiB 的表。
// 每个像素只需两次片内读，结果与 Tone::color 逐位相同。
struct OutputTone : Tone {
    uint16_t rg[2048];
    void update(int brightness,uint8_t level){
        prepare(brightness,true,level);
        for(int i=0;i<2048;++i)rg[i]=red[i>>6]|green[i&63];
    }
    uint16_t pixel(unsigned value)const{return rg[value>>5]|blue[value&31];}
};
template<bool flip>
#if defined(__GNUC__) && defined(__XTENSA__)
__attribute__((optimize("O3")))
#endif
inline void adjusted(uint16_t *out,const uint16_t *pixels,int lines,const OutputTone &tone){
#if defined(__GNUC__)
    pixels=(const uint16_t*)__builtin_assume_aligned(pixels,4);
    out=(uint16_t*)__builtin_assume_aligned(out,4);
#endif
    for(int y=0;y<lines;++y,out+=width,pixels+=width){
        for(int x=0;x<width;x+=2){
            uint32_t pair;
            memcpy(&pair,pixels+x,sizeof(pair));
            const uint32_t a=tone.pixel(uint16_t(pair)),b=tone.pixel(pair>>16);
            pair=flip?(a<<16)|b:(b<<16)|a;
            memcpy(out+(flip?width-2-x:x),&pair,sizeof(pair));
        }
    }
}

static bool IRAM_ATTR __attribute__((optimize("O3"))) transfer(uint16_t *pixels,int brightness,uint8_t level,bool flip,const frameprep::Plate &next){
    static OutputTone tone;
    static int lastBrightness=-1,lastLevel=-1;
    const bool adjust=brightness<100||level||flip;
    if(adjust&&(lastBrightness!=brightness||lastLevel!=level)){
        tone.update(brightness,level);
        lastBrightness=brightness;lastLevel=level;
    }
    int pending=0;
    bool ok=true;
    for(int i=0,top=0;top<width;++i){
        int slot=i%depth;
        if(pending==depth){
            spi_transaction_t *done;
            if(spi_device_get_trans_result(device,&done,portMAX_DELAY)!=ESP_OK)return false;
            --pending;
            if(done!=jobs+slot){ok=false;break;}
        }
        // 仅转换已归还的块。帧缓冲保留 RGB565LE，屏幕先收高字节。
        const int lines=!top?firstRows:width-top<rows?width-top:rows;
        const int n=lines*width;
        if(flip)adjusted<true>(data[slot],pixels,lines,tone);
        else if(adjust)adjusted<false>(data[slot],pixels,lines,tone);
        else pack(data[slot],pixels,n);
        pixels+=n;top+=lines;
        jobs[slot].length=n*16;
        if(spi_device_queue_trans(device,jobs+slot,portMAX_DELAY)!=ESP_OK){ok=false;break;}
        ++pending;
        // DMA 已独占片内转换块，读取过的外部帧行可立即预填下次的底图。
        next.restore(pixels-n, (top-lines)*width,n);
    }
    while(pending--){
        spi_transaction_t *done;
        if(spi_device_get_trans_result(device,&done,portMAX_DELAY)!=ESP_OK)return false;
    }
    return ok;
}

inline bool draw(uint16_t *pixels,int rot,int mhz,int brightness,uint8_t level,bool flip,const frameprep::Plate &next){
    if(!speed(mhz)||spi_device_acquire_bus(device,portMAX_DELAY)!=ESP_OK)return false;
    digitalWrite(cs,LOW);
    bool ok=window(rot)&&transfer(pixels,brightness,level,flip,next);
    digitalWrite(cs,HIGH);
    spi_device_release_bus(device);
    return ok;
}
} // namespace panel
