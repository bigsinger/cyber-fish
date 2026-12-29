// D1 mini / ESP-12F，4 MiB，ST7789 240 × 240。SPI 时钟 GPIO14，数据 GPIO13。
#include <Arduino.h>
#include "persist8266.h"
#include <ESP8266WiFi.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#ifdef CYBER_PORTABLE_BANK
#include "portablebank.h"
#endif
#include "motion.h"
#ifdef CYBER_PORTABLE_BANK
#include "portableevents.h"
#endif
#include "network.h"
#include "control.h"
#include "notemanager.h"
#include "clockservice.h"

static Preferences prefs;
static Adafruit_ST7789 display(5,4,16); // CS、DC、RST
static int rotation=2;
static unsigned panelFps10;
static uint32_t lastFrameAt;
namespace remote { static bool saved; }
#include "tankstore.h"
#include "actions.h"
#include "layoutsave.h"

// 屏幕和同步 HTTP 处理在同一循环中串行执行。HTTP 不持有跨帧的指针。
union Workspace {
    uint16_t pixels[W*frameRows];
    motion::Sample motion;
    char json[1024];
};
static Workspace scratch;
static_assert(frameRows==8&&sizeof(scratch)<=4096,"8266 workspace exceeds 4 KiB");
#include "http8266.h"

static void button(uint32_t now){
    static uint32_t edge,start,lastTap;
    static bool pressed,prior,shown;
    bool down=digitalRead(0)==LOW;
    if(down!=prior){prior=down;edge=now;}
    if(down!=pressed&&now-edge>=20){
        pressed=down;
        if(pressed){pond::showcase=0;start=now;shown=false;}
        else if(now-start>=850){
            lastTap=0;
            if(!shown)changeScene(pond::nextScene(pond::scene));
        }else if(lastTap&&now-lastTap<430){
            lastTap=0;pond::start(pond::FISHING);
        }else lastTap=now;
    }
    if(pressed&&!shown&&now-start>=3000){lan::reveal();shown=true;}
    if(!pressed&&lastTap&&now-lastTap>=350){lastTap=0;pond::start(pond::FEED);}
}

static void panel(float dt){
    static int prior=-1;
    if(rotation!=prior){display.setRotation(rotation);prior=rotation;}
    for(int y=0;y<H;y+=frameRows){
        frameTop=y;
#ifdef CYBER_PORTABLE_BANK
        portableFrame(scratch.pixels,y?0.f:dt);
#else
        pond::frame(scratch.pixels,y?0.f:dt);
#endif
        if(y+frameRows>205&&y<231)lan::overlay();
        display.startWrite();
        display.setAddrWindow(0,y,W,frameRows);
        display.writePixels(scratch.pixels,W*frameRows);
        display.endWrite();
        web::pump();
        yield(); // 让出时间给 SDK 和无线栈，不在绘制过程中处理新的 HTTP 操作。
    }
}
static uint32_t previousUs;
void setup(){
    Serial.begin(115200);
#ifdef CYBER_PORTABLE_BANK
    if(!portableplay::mount()){
        for(;;){Serial.println(F("CBR1: check fixed resources and partition layout"));delay(3000);}
    }
#endif
    pinMode(0,INPUT_PULLUP);
    delay(200);
    SPI.begin();
    display.init(W,H,SPI_MODE0);
    display.setSPISpeed(40000000);
    hasNvs=prefs.begin("lagoon",false);
    if(hasNvs)clockservice::load(prefs);
    notes::begin(prefs,hasNvs,scratch);
    remote::saved=loadTank();
    pond::init(nullptr,esp_random()^micros(),nullptr);
    if(hasNvs){
        uint32_t opt=prefs.getUInt("layout3",0);
        int look=((opt>>5)&7)|((opt>>28)&8),level=(opt>>13)&127;
        if(level>=20&&level<=100&&((opt>>20)&511)<=256){
            if(pond::supportsScene(opt&31))pond::setScene(opt&31);
            if(pond::supportsStyle(look))pond::style=look;
            rotation=(opt>>8)&3;pond::autoPlay=!(opt&1024);pond::mirror=opt&2048;
            lan::locked=opt&4096;pond::brightness=level;ascii::design=(opt>>20)&511;
            ascii::cycle=opt&(1u<<30);
        }
        pond::rotationPlan.restore(prefs.getUInt("periods",0));
    }
    pond::rotationPlan.sceneAt=pond::rotationPlan.styleAt=millis();
    panel(0);lastFrameAt=millis();
    if(!lan::begin())Serial.println(F("AP startup failed"));
    web::begin();previousUs=micros();
}
void loop(){
    lan::tick();
    web::tick();
    const uint32_t stamp=millis();
    button(stamp);
    clockservice::tick(lan::current.ip!=0);
    pond::rotationPlan.tick(stamp);
    notes::tick(stamp,pond::autoPlay);
    notes::persist(prefs,hasNvs);
    persistLayout(stamp);
    uint32_t now=micros();
    float dt=(now-previousUs)*.000001f;previousUs=now;
    panel(dt);lastFrameAt=millis();
    static uint32_t mark,frames,low=UINT32_MAX;
    ++frames;
    uint32_t heap=ESP.getFreeHeap();
    if(heap<low)low=heap;
    if(stamp-mark>=3000){
        panelFps10=(frames*10000u+(stamp-mark)/2)/(stamp-mark);
        Serial.printf_P(PSTR("Lagoon 8266 fps10=%u heap=%u minSample=%u maxblock=%u stack=%u saved=%d\n"),
            panelFps10,heap,low,ESP.getMaxFreeBlockSize(),ESP.getFreeContStack(),int(remote::saved));
        frames=0;mark=stamp;
    }
    yield();
}
