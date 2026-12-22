#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#ifdef FISH_C3
#include "c3board.h"
#else
#include "panel.h"
static constexpr uint8_t bootButton=0;
#endif
#include <Preferences.h>
#include <nvs.h>
#include "swim.h"
#include <esp_flash.h>
#include <esp_rom_crc.h>

static Adafruit_ST7789 tft(&SPI,panel::cs,panel::dc,6);
static Preferences prefs;
#ifndef FISH_C3
static QueueHandle_t availableFrames, finishedFrames;
#endif
static uint32_t lastUs, lastReport, lastCount, drawn;
static uint32_t renderTotal, renderHigh;
static uint16_t *internalFrame;
static uint32_t internalTotal,internalCount,spiHigh,gapHigh,lateFrames;
static volatile uint32_t sent=0;
static volatile uint32_t panelFps10=0;
static volatile bool panelDma=false;
static volatile int requestedMHz=40, rotation=2;
#include "remote.h"
#include "weather.h"
#include "notemanager.h"
static bool hasNvs=false;
static uint32_t saveAt,careSaveAt;
static bool dirty;
static void changed(){dirty=true;saveAt=millis()+2300;}
static constexpr char saveKey[]="pets2";
static care::Save previous;
static bool tankWritable=false;
static bool saveTank(){
    careSaveAt=millis()+300000;
    if(!tankWritable || !care::valid(care::data))return false;
    if(!memcmp(&care::data,&previous,sizeof(previous)))return true;
    if(prefs.putBytes(saveKey,&care::data,sizeof(previous))!=sizeof(previous))return false;
    previous=care::data;return true;
}
// Only a missing V2 key permits migration. A damaged or newer record must not
// be overwritten by the starter tank on the next periodic save.
static bool loadTank(){
    care::init();
    careSaveAt=millis()+300000;
    nvs_handle_t handle;
    if(!hasNvs || nvs_open("lagoon",NVS_READONLY,&handle)!=ESP_OK)return false;
    size_t bytes=sizeof(previous);
    esp_err_t result=nvs_get_blob(handle,saveKey,&previous,&bytes);
    if(result!=ESP_ERR_NVS_NOT_FOUND){
        nvs_close(handle);
        if(result!=ESP_OK || bytes!=sizeof(previous) || !care::valid(previous))return false;
        care::data=previous;
        tankWritable=true;
        return true;
    }
    care::SaveV1 legacy;
    bytes=sizeof(legacy);
    result=nvs_get_blob(handle,"pets",&legacy,&bytes);
    nvs_close(handle);
    if(result==ESP_ERR_NVS_NOT_FOUND){
        tankWritable=true;
        return true;
    }
    if(result!=ESP_OK || bytes!=sizeof(legacy) || !care::migrate(legacy,care::data))return false;
    tankWritable=true;
    return saveTank(); // Keep pets intact for rollback. Subsequent saves use pets2.
}
#ifndef FISH_C3
// 新包直接映射闪存。兼容 CFZ1 和早期裸图，旧包仍按原方案一次性展开。
static void loadArt(){
    constexpr uint32_t base=0x800000;
    struct Header {char magic[4];uint32_t bytes,raw,crc;} h;
    if(esp_flash_read(esp_flash_default_chip,&h,base,sizeof(h))!=ESP_OK)return;
    if(!memcmp(h.magic,"CFZ2",4)){
        if(!sceneStorage::mount(base,h.bytes,webdata::artCrc))Serial.println("CFZ2 index invalid");
        return;
    }
    bool compressed=!memcmp(h.magic,"CFZ1",4);
    if(compressed&&(!h.bytes||h.bytes>themes::byteCount-sizeof(h)||
        h.raw!=themes::byteCount||h.crc!=webdata::artCrc))return;
    size_t size=compressed?h.bytes:themes::byteCount;
    auto *data=(uint8_t*)ps_malloc(size);
    if(!data)return;
    // 首帧尚未开始绘制，借用内部 RAM 分段读闪存，避免占用绘图栈。
    alignas(4) uint8_t fallback[512];
    auto *chunk=internalFrame?reinterpret_cast<uint8_t*>(internalFrame):fallback;
    const size_t chunkBytes=internalFrame?4096:sizeof(fallback);
    for(size_t i=0;i<size;i+=chunkBytes){
        size_t n=min(chunkBytes,size-i);
        if(esp_flash_read(esp_flash_default_chip,chunk,base+(compressed?sizeof(h):0)+i,n)!=ESP_OK){
            free(data);return;
        }
        memcpy(data+i,chunk,n);
    }
    if(compressed){
        auto *raw=sceneStorage::decode(data,size,themes::byteCount,true);
        free(data);data=raw;
        if(!data)return;
    }
    if(esp_rom_crc32_le(0,data,themes::byteCount)!=webdata::artCrc){free(data);return;}
    themes::enhancePhotos(reinterpret_cast<uint16_t*>(data),[]{delay(1);});
    themes::assets=(const uint16_t*)data;
}

struct Packet {
    uint16_t *pixels;
    uint32_t spiUs,gapUs;
};

// Only this task touches the display after startup. The renderer has exclusive
// ownership of an available buffer until it publishes the finished frame.
static void displayTask(void *) {
    panelDma=panel::begin();
    // 填满一小块后立即等待 DMA。短暂优先于同核的 HTTP 工作线程，
    // 避免预览编码占满时间片时 SPI 断流，不抢占网络协议栈。
    if(panelDma)vTaskPrioritySet(nullptr,tskIDLE_PRIORITY+6);
    int speed=10,rot=2;
    uint32_t previousDone=0;
    Packet msg;
    for(;;) {
        xQueueReceive(finishedFrames,&msg,portMAX_DELAY);
        const int r=rotation,mhz=requestedMHz;
        uint32_t start=micros();
        if(panelDma && !panel::draw(msg.pixels,r,mhz)){
            if(!panel::end()){delay(2500);ESP.restart();}
            panelDma=false;
            vTaskPrioritySet(nullptr,tskIDLE_PRIORITY+2);
            rot=speed=-1;
        }
        if(!panelDma){
            if(mhz!=speed) {speed=mhz;tft.setSPISpeed(speed*1000000UL);}
            if(r!=rot) {rot=r;tft.setRotation(rot);}
            tft.startWrite();
            tft.setAddrWindow(0,0,240,240);
            tft.writePixels(msg.pixels,57600);
            tft.endWrite();
        }
        // 随缓冲区归还实际用时。两个核无需为统计加锁，且不漏掉慢帧。
        uint32_t done=micros();
        msg.spiUs=done-start;
        msg.gapUs=previousDone?done-previousDone:0;
        previousDone=done;
        ++sent;
        xQueueSend(availableFrames,&msg,portMAX_DELAY);
        // DMA 在等待传输完成时已让出 CPU，轮询驱动仍需主动让出。
        if(!panelDma)vTaskDelay(1);
    }
}
#endif
static void note(const char *s) {
    if(Serial)Serial.printf("pond %s\n",s);
}
static void changeScene(int id) {
    pond::setScene(id);pond::rotationPlan.sceneAt=millis();changed();
}
static void handleRemote() {
    if(!remote::online)return;
    remote::Request q;
    if(xQueueReceive(remote::requests,&q,0)!=pdTRUE)return;
    remote::Reply reply=remote::ACCEPT;
    bool edit=false,ok=true;
    auto &d=care::data;
    if(q.op<remote::NOTE_AUTO && q.op!=remote::SETTIME && q.op!=remote::DEMO)pond::showcase=0;
    switch(q.op){
        case remote::NOTE_AUTO:case remote::NOTE_MASK:case remote::NOTE_DIR:case remote::NOTE_PLAY:
        case remote::NOTE_STOP:case remote::NOTE_REMOVE:case remote::NOTE_TEXT:case remote::NOTE_RUN:
        case remote::NOTE_SHUFFLE:case remote::NOTE_MINUTES:case remote::NOTE_STEP:
            reply=notes::handle(q);free(q.body);
            if(notes::dirty){
                notes::persist(prefs,hasNvs);
                if(!notes::settingsOK&&reply==remote::ACCEPT)reply=remote::NO_SAVE;
            }
            break;
        case remote::DEMO:pond::showcase=q.a?pond::demoDuration:0;break;
        case remote::ADMIT:
            if(pond::action!=pond::CRUISE){reply=remote::BUSY;break;}
            if(d.stored>=care::boxLimit){reply=remote::FULL;break;}
            edit=ok=care::admit(q.c,q.a,q.b,q.name);
            break;
        case remote::FEED:case remote::CAST:case remote::TAP:
            if(pond::action!=pond::CRUISE)reply=remote::BUSY;
            else if(!d.count)reply=remote::EMPTY;
            else if(q.op==remote::CAST&&!pond::canCast())reply=remote::NEED_FISH;
            else {
                if(q.op==remote::TAP)pond::feedX=pond::mirror?239-q.a:q.a;
                pond::start(q.op==remote::CAST?pond::FISHING:pond::FEED);
            }
            break;
        case remote::CLASSIC:
            changeScene(19);pond::style=4;ascii::design=0;pond::rotationPlan.styleAt=millis();
            break;
        case remote::HEARTS:pond::heartsLeft=pond::durationFx;break;
        case remote::TREASURE:pond::treasureLeft=pond::durationFx;break;
        case remote::WHALE:ascii::whale=0;break;
        case remote::SCARE:
            if(pond::action!=pond::CRUISE)reply=remote::BUSY;
            else if(!d.count)reply=remote::EMPTY;
            else pond::scare();
            break;
        case remote::NAP:
            if(!pond::nap())reply=pond::canCast()?remote::BUSY:remote::NEED_FISH;
            break;
        case remote::DESIGN:
            ascii::design=q.a;pond::style=4;pond::rotationPlan.styleAt=millis();
            changed();break;
        case remote::CLOCK:widgets::select(widgets::Clock,q.a?7:6);changed();break;
        case remote::WIDGET:
            if(!widgets::select(q.a,q.b)){reply=remote::INVALID;break;}
            if(q.a==widgets::Weather&&q.b>=6)weather::reset();
            changed();break;
        case remote::PLACE:
            if(!widgets::on(widgets::Weather)){reply=remote::INVALID;break;}
            weather::place(int(q.a)-9000,int(q.b)-18000,q.name);changed();break;
        case remote::FORGET_PLACE:weather::place(0,0,"");changed();break;
        case remote::SETTIME:{
            const int offset=int(q.b)-720;
            const bool different=offset!=widgets::config.offset;
            if(!weather::clock(q.a,offset)){reply=remote::INVALID;break;}
            if(different)changed();
            break;
        }
        case remote::CYCLE:ascii::cycle=q.a;pond::rotationPlan.sceneAt=millis();changed();break;
        case remote::STYLE_CYCLE:pond::rotationPlan.styles=q.a;pond::rotationPlan.styleAt=millis();changed();break;
        case remote::SCENE_MIN:pond::rotationPlan.sceneMinutes=q.a;pond::rotationPlan.sceneAt=millis();changed();break;
        case remote::STYLE_MIN:pond::rotationPlan.styleMinutes=q.a;pond::rotationPlan.styleAt=millis();changed();break;
        case remote::SYNC:
            ascii::timeOfDay=q.a;
            break;
        case remote::VISIT:
            if(pond::school.count)reply=remote::VISITING;
            else pond::visit();
            break;
        case remote::MEET:
            if(!pond::encounter())reply=d.count<2?remote::NEED_PAIR:remote::BUSY;
            break;
        case remote::SCENE:changeScene(q.a);break;
        case remote::STYLE:pond::style=q.a;pond::rotationPlan.styleAt=millis();changed();break;
        case remote::AUTO:pond::autoPlay=q.a;changed();break;
        case remote::AIR:d.aerator=q.a;changed();break;
        case remote::ROTATE:rotation=(q.a+2)%4;changed();break;
        case remote::MIRROR:pond::mirror=q.a;changed();break;
        case remote::BRIGHT:pond::brightness=q.a;changed();break;
        case remote::LOCK:
            lan::locked=q.a;lan::reveal();changed();break;
        case remote::NAME:ok=care::rename(q.a,q.name);if(ok)changed();break;
        case remote::REACT:
            ok=care::react(q.a);
            if(ok){auto &f=pond::group[care::slot(q.a)];f.reaction=.96f;f.boost=.62f;changed();}
            break;
        case remote::ADD:case remote::TAKE:case remote::STORE:case remote::RELEASE:
            if(pond::action!=pond::CRUISE){reply=remote::BUSY;break;}
            if(((q.op==remote::ADD||q.op==remote::TAKE)&&d.count>=care::tankLimit)||
                (q.op==remote::STORE&&d.stored>=care::boxLimit)){reply=remote::FULL;break;}
            ok=q.op==remote::ADD?care::add(q.a,q.b,q.name):q.op==remote::TAKE?care::retrieve(q.a):
               q.op==remote::STORE?care::store(q.a):care::release(q.a);
            edit=ok;break;
    }
    if(!ok)reply=remote::INVALID;
    if(edit){pond::syncPets();changed();}
    remote::respond(q.id,reply);
}
static bool snapshot;
static void input(){
    static uint32_t pressMs, pendingAt, stableSince;
    static bool pressed=false, last=false, pending=false, held=false, shown=false;
    uint32_t now=millis();
    bool key=digitalRead(bootButton)==LOW;
    if(key!=last){last=key;stableSince=now;}
    if(key!=pressed && now-stableSince>=20) {
        pressed=key;
        if(pressed) {pond::showcase=0;pressMs=now;held=shown=false;}
        else if(held){
#ifdef FISH_C3
            if(!shown)changeScene(pond::nextScene(pond::scene));
#else
            if(!shown)changeScene((pond::scene+1)%pond::sceneCount);
#endif
        }
        else {
            if(pending && now-pendingAt<430) {
                pond::start(pond::FISHING);pending=false;
            } else {pendingAt=now;pending=true;}
        }
    }
    if(pressed && !held && now-pressMs>=850){
        pending=false;held=true;
    }
    if(pressed && held && !shown && now-pressMs>=3000){shown=true;lan::reveal();}
    if(pending && !pressed && now-pendingAt>=350) {
        pending=false; pond::start(pond::FEED);
    }
    for(int j=0;j<24 && Serial.available();j++){
        int c=Serial.read();
        switch(c) {
        case 'a':pond::start(pond::FEED); break;
        case 'h':pond::start(pond::FISHING);break;
        case 'v':pond::visit();break;
#ifdef FISH_C3
        case '1':case '2':case '3':case '4':changeScene(c-'1'+4);break;
        case 'e':
            do{pond::style=(pond::style+1)%pond::styleCount;}while(!pond::supportsStyle(pond::style));
            pond::rotationPlan.styleAt=millis();changed();break;
#else
        case '1':case '2':case '3':case '4':changeScene(c-'1');break;
        case 'e':pond::style=(pond::style+1)%pond::styleCount;pond::rotationPlan.styleAt=millis();changed();break;
#endif
        case 'r':rotation=(rotation+1)%4;changed();break;
        case 's':requestedMHz=10;break;
        case 'm':requestedMHz=20;break;
        case 'f':requestedMHz=40;break;
        case 'p':snapshot=true;break;
        case 'w':{
            remote::status();
            const uint32_t ram[]={MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT};
            for(uint32_t caps:ram){
                Serial.printf("%s total=%u free=%u min=%u largest=%u\n",
                    caps&MALLOC_CAP_SPIRAM?"PSRAM":"SRAM",
                    (unsigned)heap_caps_get_total_size(caps),(unsigned)heap_caps_get_free_size(caps),
                    (unsigned)heap_caps_get_minimum_free_size(caps),(unsigned)heap_caps_get_largest_free_block(caps));
            }
            break;
        }
        case 't':lan::reveal();break;
        case '?':note("a=feed h=cast v=visitors 1/2/3/4=scene e=style r=rotate s/m/f=10/20/40MHz w=network t=show-addr");break;
        }
    }
    if(dirty && int32_t(now-saveAt)>=0){
        // Keep the old three style bits and use the spare top bit for styles 8..15.
        uint32_t opt=pond::scene|((pond::style&7)<<5)|(uint32_t(pond::style&8)<<28)|(rotation<<8)|(!pond::autoPlay<<10)|
           (pond::mirror<<11)|(lan::locked<<12)|(pond::brightness<<13)|(ascii::design<<20)|
           (ascii::cycle<<30);
        bool settings=hasNvs && (prefs.getUInt("layout3",0)==opt || prefs.putUInt("layout3",opt)==sizeof(opt));
        uint32_t plan=pond::rotationPlan.pack();
        settings=settings&&(prefs.getUInt("periods",0)==plan||prefs.putUInt("periods",plan)==sizeof(plan));
        bool components=hasNvs&&weather::save(prefs);
        remote::saved=saveTank()&&settings&&components;dirty=false;
    }else if(!dirty && int32_t(now-careSaveAt)>=0)remote::saved=saveTank();
}

void setup() {
    Serial.begin(115200);
    pinMode(bootButton,INPUT_PULLUP);
    delay(450);
    SPI.begin(panel::sck,-1,panel::mosi,panel::cs);
    tft.init(240,240,SPI_MODE0);
    tft.setSPISpeed(10000000);
    tft.setRotation(2);
#ifdef FISH_C3
    internalFrame=panel::pixels;
#else
    // 在零散的 NVS、素材解码和网络分配前，优先保留一块连续内部帧。
    constexpr int bytes=W*H*2;
    internalFrame=(uint16_t*)heap_caps_malloc(bytes,MALLOC_CAP_8BIT|MALLOC_CAP_INTERNAL);
#endif
    hasNvs=prefs.begin("lagoon",false);
    uint8_t view=hasNvs?prefs.getUChar("view",8):8;
    rotation=(view>>2)&3;
    pond::autoPlay=(view&16)==0;
    int scene=view&3;
    pond::style=(view&32)?1:0;
    uint32_t opt=hasNvs?prefs.getUInt("layout2",0):0;
    if((opt&31)<pond::sceneCount&&(opt>>12)>=20&&(opt>>12)<=100){
        scene=opt&31;pond::style=(opt>>5)&3;rotation=(opt>>7)&3;
        pond::autoPlay=!(opt&512);pond::mirror=(opt&1024)!=0;lan::locked=(opt&2048)!=0;
        pond::brightness=opt>>12;
    }
    // On first use of layout3 keep earlier orientation, PIN, pets and network.
    uint32_t next=hasNvs?prefs.getUInt("layout3",0):0;
    int savedStyle=((next>>5)&7)|((next>>28)&8);
    int level=(next>>13)&127;
    if((next&31)<pond::sceneCount && savedStyle<pond::styleCount && ((next>>20)&511)<=256 && level>=20 && level<=100){
        scene=next&31;pond::style=savedStyle;rotation=(next>>8)&3;
        pond::autoPlay=!(next&1024);pond::mirror=next&2048;lan::locked=next&4096;
        pond::brightness=level;ascii::design=(next>>20)&511;
        ascii::cycle=next&(1u<<30);
    }else{
#ifdef FISH_C3
        scene=4;pond::style=2;changed();
#else
        scene=19;pond::style=4;changed();
#endif
    }
    if(hasNvs)weather::load(prefs);
    notes::begin(prefs,hasNvs);
    remote::saved=loadTank();
    if(!remote::saved)note("pet storage unavailable");
#ifdef FISH_C3
    if(!pond::supportsScene(scene))scene=4;
    const int look=pond::supportsStyle(pond::style)?pond::style:2;
    pond::init(nullptr,esp_random()^micros(),nullptr);
    pond::style=look;
#else
    if(!sceneStorage::sprites()){note("sprite decode failed");delay(2500);ESP.restart();}
#if __has_include("petdata.h")
    if(!petatlas::prepare())note("compact pet atlas");
#endif
    loadArt();
    availableFrames=xQueueCreate(2,sizeof(Packet));
    finishedFrames=xQueueCreate(2,sizeof(Packet));
    auto background=(uint16_t*)ps_malloc(bytes);
    auto city=(uint16_t*)ps_malloc(bytes);
    if(!background || !city || !availableFrames || !finishedFrames){note("memory error");delay(2500);ESP.restart();}
    for(int i=0;i<2;++i) {
        Packet frame={i?nullptr:internalFrame,0,0};
        if(!frame.pixels)frame.pixels=(uint16_t*)ps_malloc(bytes);
        if(!frame.pixels){note("frame memory error");delay(2500);ESP.restart();}
        xQueueSend(availableFrames,&frame,0);
    }
    pond::init(background,esp_random()^micros(),city);
#endif
    pond::setScene(scene);
    if(hasNvs)pond::rotationPlan.restore(prefs.getUInt("periods",0));
    pond::rotationPlan.sceneAt=pond::rotationPlan.styleAt=millis();
    pond::fade=1;
    if(!remote::begin())note("Hotspot startup failed");
#ifndef FISH_C3
    if(xTaskCreatePinnedToCore(displayTask,"panel",4096,nullptr,2,nullptr,0)!=pdPASS){
        note("display task error");delay(2500);ESP.restart();
    }
#endif
    lastUs=micros();lastReport=millis();
}
void loop() {
#ifdef FISH_C3
    uint16_t *pixels=internalFrame;
#else
    Packet frame;
    if(xQueueReceive(availableFrames,&frame,pdMS_TO_TICKS(400))!=pdTRUE){note("panel timeout");return;}
    uint16_t *pixels=frame.pixels;
    if(frame.spiUs>spiHigh)spiHigh=frame.spiUs;
    if(frame.gapUs>gapHigh)gapHigh=frame.gapUs;
    if(frame.gapUs>40000)++lateFrames;
#endif
    input();
    lan::tick();
    handleRemote();
    uint32_t now=micros();
    float elapsed=(now-lastUs)*.000001f; lastUs=now;
    weather::tick(lan::current.ip!=0,panelDma);
    if(ascii::timeOfDay>=0&&time(nullptr)<1577836800){
        ascii::timeOfDay=fmod(ascii::timeOfDay+elapsed,86400.);
    }
    pond::rotationPlan.tick(millis());
    notes::tick(millis(),pond::autoPlay);
    notes::persist(prefs,hasNvs);
#ifdef FISH_C3
    static_assert(frameRows==remote::captureRows,"HTTP and panel must use the same rows");
    uint32_t spiTime=0;
    bool dump=snapshot;snapshot=false;
    if(dump)Serial.println("RGB565LE 240 240");
    for(int top=0;top<H;top+=frameRows){
        frameTop=top;
        // 动画时间及物理只推进一次。截屏先于配网访问码叠加。
        pond::frame(pixels,top?0.f:elapsed);
        remote::capture(pixels,top);
        if(dump&&Serial.write((uint8_t*)pixels,frameRows*W*2)!=frameRows*W*2)dump=false;
        if(top+frameRows==H)lan::overlay();
        uint32_t spiStart=micros();
        panel::present(tft,rotation,requestedMHz,top);
        spiTime+=micros()-spiStart;
    }
    if(dump)Serial.println();
    remote::publish();
    uint32_t usec=micros()-now-spiTime;
    if(spiTime>spiHigh)spiHigh=spiTime;
    ++sent;
#else
    pond::frame(pixels,elapsed);
    remote::capture(pixels);
    lan::overlay();
    remote::publish();
    uint32_t usec=micros()-now;
#endif
    renderTotal+=usec; if(usec>renderHigh)renderHigh=usec;
    if(pixels==internalFrame){internalTotal+=usec;++internalCount;}
    ++drawn;
#ifndef FISH_C3
    if(snapshot){
        snapshot=false;
        Serial.println("RGB565LE 240 240");
        for(int i=0;i<240;i++)if(Serial.write((uint8_t*)(pixels+240*i),480)!=480)break;
        Serial.println();
    }
    xQueueSend(finishedFrames,&frame,portMAX_DELAY);
#endif
    uint32_t span=millis()-lastReport;
    if(span>=2600) {
        uint32_t n=sent;
        panelFps10=((n-lastCount)*10000u+span/2)/span;
#ifdef FISH_C3
        if(Serial)Serial.printf("Lagoon C3 | fps=%.1f render=%u/%uus SPImax=%u heap=%u min=%u maxblock=%u stack=%u online=%d\n",
            panelFps10*.1f,renderTotal/drawn,renderHigh,spiHigh,ESP.getFreeHeap(),ESP.getMinFreeHeap(),
            ESP.getMaxAllocHeap(),uxTaskGetStackHighWaterMark(nullptr),int(remote::online));
#else
        if(Serial)Serial.printf("Lagoon S3 | fps=%.1f frame=%u render=%u/%uus SPI=%u us %dMHz heap=%u dma=%d "
            "scene=%d event=%d visits=%u feed=%u bites=%u cast=%u caught=%u escaped=%u last=%d kind=%d auto=%d style=%d clients=%d "
            "ramUs=%u psUs=%u spiMax=%u gapMax=%u over40=%u\n",
            (n-lastCount)*1000.f/span,n,renderTotal/drawn,renderHigh,frame.spiUs,(int)requestedMHz,ESP.getFreeHeap(),(int)panelDma,
            pond::scene+1,(int)pond::action,pond::visits,pond::feeds,pond::meals,pond::casts,
            pond::caught,pond::escaped,pond::lastResult,pond::lastKind,(int)pond::autoPlay,pond::style,WiFi.softAPgetStationNum(),
            internalCount?internalTotal/internalCount:0,drawn>internalCount?(renderTotal-internalTotal)/(drawn-internalCount):0,
            spiHigh,gapHigh,lateFrames);
#endif
        internalTotal=internalCount=spiHigh=gapHigh=lateFrames=0;
        renderHigh=renderTotal=drawn=0; lastCount=n;lastReport=millis();
    }
    delay(1);
}
