#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <Preferences.h>
#include "swim.h"

static Adafruit_ST7789 tft(&SPI,15,7,6);
static Preferences prefs;
static QueueHandle_t availableFrames, finishedFrames;
static uint32_t lastUs, lastReport, lastCount, drawn;
static uint32_t renderTotal, renderHigh;
static volatile uint32_t sent=0, displayUs=0;
static volatile int requestedMHz=40, rotation=2;
static bool hasNvs=false;
static int queuedScene=-1;
static uint32_t saveAt;

struct Packet {
    uint16_t *pixels;
};

// Only this task touches the display after startup. The renderer has exclusive
// ownership of an available buffer until it publishes the finished frame.
static void displayTask(void *) {
    int speed=10,rot=2;
    Packet msg;
    for(;;) {
        xQueueReceive(finishedFrames,&msg,portMAX_DELAY);
        if(rotation!=rot) {rot=rotation; tft.setRotation(rot);}
        if(requestedMHz!=speed) {speed=requestedMHz;tft.setSPISpeed(speed*1000000UL);}
        uint32_t start=micros();
        tft.startWrite();
        tft.setAddrWindow(0,0,240,240);
        tft.writePixels(msg.pixels,57600);
        tft.endWrite();
        displayUs=micros()-start; ++sent;
        xQueueSend(availableFrames,&msg.pixels,portMAX_DELAY);
        vTaskDelay(1);
    }
}
static void note(const char *s) {
    if(Serial)Serial.printf("pond %s\n",s);
}
static void changeScene(int id) {
    pond::setScene(id); queuedScene=id;saveAt=millis()+2300;
}
static bool snapshot;
static void input(){
    static uint32_t pressMs, pendingAt, stableSince;
    static bool pressed=false, last=false, pending=false, held=false;
    uint32_t now=millis();
    bool key=digitalRead(0)==LOW;
    if(key!=last){last=key;stableSince=now;}
    if(key!=pressed && now-stableSince>=20) {
        pressed=key;
        if(pressed) {pressMs=now;held=false;}
        else if(!held) {
            if(pending && now-pendingAt<430) {
                pond::start(pond::FISHING);pending=false;
            } else {pendingAt=now;pending=true;}
        }
    }
    if(pressed && !held && now-pressMs>=850){
        pending=false;held=true;changeScene((pond::scene+1)%3);
    }
    if(pending && !pressed && now-pendingAt>=350) {
        pending=false; pond::start(pond::FEED);
    }
    for(int j=0;j<24 && Serial.available();j++){
        int c=Serial.read();
        switch(c) {
        case 'a':pond::start(pond::FEED); break;
        case 'h':pond::start(pond::FISHING);break;
        case 'v':pond::visit();break;
        case '1':case '2':case '3':changeScene(c-'1');break;
        case 'r':rotation=(rotation+1)%4;queuedScene=pond::scene;saveAt=now+2300;break;
        case 's':requestedMHz=10;break;
        case 'm':requestedMHz=20;break;
        case 'f':requestedMHz=40;break;
        case 'p':snapshot=true;break;
        case '?':note("a=feed h=cast v=visitors 1/2/3=scene r=rotate s/m/f=10/20/40MHz");break;
        }
    }
    if(queuedScene>=0 && (int32_t)(now-saveAt)>0 && hasNvs){
        uint8_t opt=queuedScene+rotation*4;
        if(prefs.getUChar("view",8)!=opt)prefs.putUChar("view",opt);
        queuedScene=-1;
    }
}

void setup() {
    Serial.begin(115200);
    pinMode(0,INPUT_PULLUP);
    delay(450);
    SPI.begin(4,-1,5,15);
    tft.init(240,240,SPI_MODE0);
    tft.setSPISpeed(10000000);
    tft.setRotation(2);
    hasNvs=prefs.begin("lagoon",false);
    uint8_t view=hasNvs?prefs.getUChar("view",8):8;
    rotation=(view>>2)&3;
    constexpr int bytes=W*H*2;
    availableFrames=xQueueCreate(2,sizeof(uint16_t*));
    finishedFrames=xQueueCreate(2,sizeof(Packet));
    auto background=(uint16_t*)ps_malloc(bytes);
    if(!background || !availableFrames || !finishedFrames){note("memory error");delay(2500);ESP.restart();}
    for(int i=0;i<2;++i) {
        auto frame=(uint16_t*)heap_caps_malloc(bytes,MALLOC_CAP_8BIT|MALLOC_CAP_INTERNAL);
        if(!frame)frame=(uint16_t*)ps_malloc(bytes);
        if(!frame){note("frame memory error");delay(2500);ESP.restart();}
        xQueueSend(availableFrames,&frame,0);
    }
    pond::init(background,esp_random()^micros());
    if((view&3)<3) pond::setScene(view&3);
    pond::fade=1;
    if(xTaskCreatePinnedToCore(displayTask,"panel",4096,nullptr,2,nullptr,0)!=pdPASS){
        note("display task error");delay(2500);ESP.restart();
    }
    lastUs=micros();lastReport=millis();
}
void loop() {
    uint16_t *pixels=nullptr;
    if(xQueueReceive(availableFrames,&pixels,pdMS_TO_TICKS(400))!=pdTRUE){note("panel timeout");return;}
    input();
    uint32_t now=micros();
    float elapsed=(now-lastUs)*.000001f; lastUs=now;
    pond::frame(pixels,elapsed);
    uint32_t usec=micros()-now;
    renderTotal+=usec; if(usec>renderHigh)renderHigh=usec;
    ++drawn;
    if(snapshot){
        snapshot=false;
        Serial.println("RGB565LE 240 240");
        for(int i=0;i<240;i++)if(Serial.write((uint8_t*)(pixels+240*i),480)!=480)break;
        Serial.println();
    }
    Packet frame={pixels};
    xQueueSend(finishedFrames,&frame,portMAX_DELAY);
    uint32_t span=millis()-lastReport;
    if(span>=2600) {
        uint32_t n=sent;
        if(Serial)Serial.printf("Lagoon S3 | fps=%.1f frame=%u render=%u/%uus SPI=%u us %dMHz heap=%u "
            "scene=%d event=%d visits=%u feed=%u bites=%u cast=%u\n",
            (n-lastCount)*1000.f/span,n,renderTotal/drawn,renderHigh,displayUs,(int)requestedMHz,ESP.getFreeHeap(),
            pond::scene+1,(int)pond::action,pond::visits,pond::feeds,pond::meals,pond::casts);
        renderHigh=renderTotal=drawn=0; lastCount=n;lastReport=millis();
    }
    delay(1);
}
