#pragma once
#include <driver/spi_master.h>

// ST7789 240 × 240。由 displayTask 独占。先由原驱动完成 GPIO6 复位和
// 面板初始化，再交给 SPI2。Arduino 和 IDF 不会同时操作同一个外设。
namespace panel {
constexpr int sck=4,mosi=5,dc=7,cs=15;
constexpr int width=240, rows=4, block=width*rows, depth=2;
static_assert(width%rows==0 && block*2<=4092,"one DMA descriptor per block");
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
    if(r!=orientation){
        constexpr uint8_t modes[]={ST77XX_MADCTL_MX|ST77XX_MADCTL_MY,
            ST77XX_MADCTL_MY|ST77XX_MADCTL_MV,ST77XX_MADCTL_RGB,
            ST77XX_MADCTL_MX|ST77XX_MADCTL_MV};
        if(!command(ST77XX_MADCTL,modes+r,1))return false;
        orientation=r;
    }
    constexpr uint8_t span[]={0,0,0,239},offset[]={0,80,1,63};
    return command(ST77XX_CASET,r==1?offset:span,4)
        && command(ST77XX_RASET,r==0?offset:span,4) && command(ST77XX_RAMWR);
}

inline bool transfer(const uint16_t *pixels){
    int pending=0;
    bool ok=true;
    for(int i=0;i<width/rows;i++){
        int slot=i%depth;
        if(pending==depth){
            spi_transaction_t *done;
            if(spi_device_get_trans_result(device,&done,portMAX_DELAY)!=ESP_OK)return false;
            --pending;
            if(done!=jobs+slot){ok=false;break;}
        }
        // 仅转换已归还的块。帧缓冲保留 RGB565LE，屏幕先收高字节。
        uint16_t *out=data[slot];
        for(int j=0;j<block;j++)out[j]=__builtin_bswap16(pixels[j]);
        pixels+=block;
        if(spi_device_queue_trans(device,jobs+slot,portMAX_DELAY)!=ESP_OK){ok=false;break;}
        ++pending;
    }
    while(pending--){
        spi_transaction_t *done;
        if(spi_device_get_trans_result(device,&done,portMAX_DELAY)!=ESP_OK)return false;
    }
    return ok;
}

inline bool draw(const uint16_t *pixels,int rot,int mhz){
    if(!speed(mhz))return false;
    digitalWrite(cs,LOW);
    bool ok=window(rot)&&transfer(pixels);
    digitalWrite(cs,HIGH);
    return ok;
}
} // namespace panel
