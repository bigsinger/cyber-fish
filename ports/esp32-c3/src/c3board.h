#pragma once
#include "pixels.h"
#if !defined(CONFIG_IDF_TARGET_ESP32C3) || defined(BOARD_HAS_PSRAM)
#error "C3 profile expects ESP32-C3 without PSRAM"
#endif
static constexpr uint8_t bootButton=9;
namespace panel {
constexpr int sck=4,mosi=5,dc=7,cs=10;
// 一个固定内部缓冲，确保链接器可见真实开销，启动后无需分配大块连续内存。
alignas(4) static uint16_t pixels[W*frameRows];
inline void present(Adafruit_ST7789 &display,int rotation,int mhz,int top){
    static int orientation=-1,speed=-1;
    if(rotation!=orientation){display.setRotation(rotation);orientation=rotation;}
    if(mhz!=speed){display.setSPISpeed(mhz*1000000UL);speed=mhz;}
    display.startWrite();
    display.setAddrWindow(0,top,W,frameRows);
    display.writePixels(pixels,W*frameRows);
    display.endWrite();
}
}
