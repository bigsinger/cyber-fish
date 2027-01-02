#include <Arduino.h>
#if defined(CYBERBOX_SPEAKER) && defined(CYBERBOX_VOICE) && defined(CONFIG_IDF_TARGET_ESP32S3)
// IDF 4.4.7 在初始化 PSRAM 前设置缓存。多次流式读取权重，采用 S3 支持的 64 B 数据行。
// 原样保留容量、路数和内存布局。只在启动时配置，运行时不切换，DMA 仍使用片内块。
extern "C" void __real_rom_config_data_cache_mode(uint32_t,uint8_t,uint8_t);
extern "C" void IRAM_ATTR __wrap_rom_config_data_cache_mode(uint32_t size,uint8_t ways,uint8_t line){
    __real_rom_config_data_cache_mode(size,ways,(size==32768&&ways==8&&line==32)?64:line);
}
#endif
#ifdef CYBER_S3_BANK
#include "resource_map.h"
#endif
#ifdef CYBERBOX_S3
#include <memory>
#endif
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#ifdef FISH_C3
#include "c3board.h"
static constexpr uint8_t screenReset=6;
#else
#include "panel.h"
static constexpr uint8_t screenReset=panel::rst;
static constexpr uint8_t bootButton=0;
#endif
#include <Preferences.h>
#include <nvs.h>
#ifdef CYBERBOX_S3
#define CB_FISH_POLICY 1
static float fishEventDelay();
#endif
#ifdef CYBER_PORTABLE_BANK
#include "portablebank.h"
#endif
#include "swim.h"
#ifdef CYBER_PORTABLE_BANK
#include "portableevents.h"
#endif
#ifdef CYBER_FISH_ABI
#include "fishhost.h"
#endif
#include <esp_flash.h>
#include <esp_rom_crc.h>

static Adafruit_ST7789 tft(&SPI,panel::cs,panel::dc,screenReset);
static Preferences prefs;
static bool hasNvs=false;
#ifndef FISH_C3
static QueueHandle_t availableFrames, finishedFrames;
#endif
static uint32_t lastUs, lastReport, lastCount, drawn;
static uint32_t renderTotal, renderHigh;
static uint16_t *internalFrame;
static uint32_t internalTotal,internalCount,spiHigh,gapHigh,lateFrames;
static volatile uint32_t sent=0;
static volatile uint32_t panelFps10=0;
#ifdef CYBERBOX_S3
static volatile uint32_t renderUs,spiUs,gapUs;
static uint32_t spiTotal,gapTotal,measured;
// 按实屏完成时间分桶，1 ms 一个桶。溢出桶为 >= 250 ms，不在帧内分配内存。
struct FrameStats {
    uint16_t counts[251]={};
    uint32_t late=0;
    volatile uint32_t p95=0,p99=0,worstUs=0,samples=0,over40=0;
    void observe(uint32_t us){
        unsigned bucket=(us+999)/1000;
        ++counts[bucket>250?250:bucket];
        if(us>40000)++late;
        if(us>high)high=us;
    }
    void publish(unsigned count){
        unsigned sum=0,a=0,b=0;
        for(unsigned i=0;i<251;++i){
            sum+=counts[i];counts[i]=0;
            if(!a&&sum*100>=count*95)a=i;
            if(!b&&sum*100>=count*99)b=i;
        }
        p95=a;p99=b;worstUs=count?high:0;samples=count;over40=count?late:0;
        late=high=0;
    }
    uint32_t high=0;
};
static FrameStats performance;
static bool panelPaused();
#endif
static volatile bool panelDma=false;
static volatile int requestedMHz=40, rotation=2;
#ifdef CYBERBOX_S3
static void changed();
#ifdef CYBERBOX_VOICE
#include "speechbridge.h"
#endif
#include "boxgame.h"
static float fishEventDelay(){
    const auto *p=packages::policy();
    return p&&p->mode==boxgame::Fish?p->autoMs*.001f+pond::range(0,p->spread):pond::range(15,29);
}
#ifdef CYBERBOX_SPEAKER
#include "speaker.h"
#endif
#endif
#ifdef CYBERBOX_VOICE
#include "services.h"
#include <mbedtls/platform.h>
#include "asrmodel.h"
namespace addons {static esp_err_t http(httpd_req_t*);}
namespace stationLink {static unsigned names(char (*)[34],unsigned);static int command(const char *,char *,unsigned);}
#include "voicebox.h"
#endif
#include "remote.h"
#ifdef CYBERBOX_VOICE
#include "radio/radio.h"
// 两个可热卸载的插件不直接跳转。预览和实际转写通过同一个宿主入口访问已启动的电台。
namespace stationLink {
// 先持有电台服务的退出栅栏，避免在 ASR 刷新台名时卸载其代码。
static __attribute__((noinline,noclone)) unsigned names(char (*out)[34],unsigned count){
    if(!services::radio()||!out||!count)return 0;
    services::tasks[1].fetch_add(1);
    const unsigned n=services::radio()?boxRadio::asrNames(out,count):0;
    services::tasks[1].fetch_sub(1);
    return n;
}
static __attribute__((noinline,noclone)) int command(const char *text,char *preview,unsigned size){
    if(!strstr(text,"电台")&&!strstr(text,"广播")&&!strstr(text,"電臺")&&
       !strstr(text,"電台")&&!strstr(text,"廣播"))return -1;
    if(services::radio())return boxRadio::voiceTune(text,preview,size);
    if(!preview)return -1;
    snprintf(preview,size,"请先安装并启动网络电台插件。");
    return 0;
}
}
#include "calendarstream.h"
#include "calendar/calendar.h"
#include "ttshost.h"
#include "servicehost.h"
#include "addonhost.h"
#endif
#include "clockservice.h"
#include "notemanager.h"
#include "tankstore.h"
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
    uint8_t brightness,prism;
    bool reflect;
    frameprep::Plate plate;
    uint32_t queued;
};

// Only this task touches the display after startup. The renderer has exclusive
// ownership of an available buffer until it publishes the finished frame.
static void displayTask(void *) {
    panelDma=panel::begin();
    // SPI 接管可能改写 BL 的引脚模式，先保持熄灭，正常帧传完再点亮。
    panel::enableBacklight(false);
    // 填满一小块后立即等待 DMA。短暂优先于同核的 HTTP 工作线程，
    // 避免预览编码占满时间片时 SPI 断流，不抢占网络协议栈。
    if(panelDma)vTaskPrioritySet(nullptr,tskIDLE_PRIORITY+6);
#ifdef CYBERBOX_XIAOZHI_154
    bool lit=false;
#endif
    int speed=10,rot=2;
    uint32_t previousDone=0;
    Packet msg;
    for(;;) {
        xQueueReceive(finishedFrames,&msg,portMAX_DELAY);
        const int r=rotation,mhz=requestedMHz;
        uint32_t start=micros();
        msg.queued=start-msg.queued;
#ifdef CYBERBOX_XIAOZHI_154
        // 仅一体机能控制 BL。先灭背光再发黑帧，退出时待正常首帧到达后再亮起。
        if(lit&&!msg.brightness){digitalWrite(panel::backlight,LOW);lit=false;}
#endif
        if(panelDma && !panel::draw(msg.pixels,r,mhz,msg.brightness,msg.prism,msg.reflect,msg.plate)){
            if(!panel::end()){delay(2500);ESP.restart();}
            panelDma=false;
#ifdef CYBERBOX_XIAOZHI_154
            panel::enableBacklight(lit);
#endif
            vTaskPrioritySet(nullptr,tskIDLE_PRIORITY+2);
            rot=speed=-1;
        }
        msg.plate.finish(panelDma);
        // 若传输在中途失败，已恢复的行不能当作原帧重发。归还后由普通 SPI 显示下一完整帧。
        if(!panelDma&&msg.plate.requested&&msg.brightness){
            msg.gapUs=msg.spiUs=0;
            xQueueSend(availableFrames,&msg,portMAX_DELAY);
            continue;
        }
        if(!panelDma){
            if(msg.brightness<100||msg.prism||msg.reflect){
                panel::Tone tone;
                tone.prepare(msg.brightness,false,msg.prism);
                if(msg.reflect)tone.reflected<W>(msg.pixels,msg.pixels,H);
                else tone.copy(msg.pixels,msg.pixels,W*H);
            }
            if(mhz!=speed) {speed=mhz;tft.setSPISpeed(speed*1000000UL);}
            if(r!=rot) {rot=r;tft.setRotation(rot);}
            tft.startWrite();
            tft.setAddrWindow(0,0,240,240);
            tft.writePixels(msg.pixels,57600);
            tft.endWrite();
        }
        // 随缓冲区归还实际用时。两个核无需为统计加锁，且不漏掉慢帧。
#ifdef CYBERBOX_XIAOZHI_154
        if(!lit&&msg.brightness){panel::enableBacklight();lit=true;}
#endif
        uint32_t done=micros();
        msg.spiUs=done-start;
        msg.gapUs=previousDone?done-previousDone:0;
        previousDone=msg.brightness?done:0;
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
#include "layoutsave.h"
#ifdef CYBERBOX_S3
#include "packevents.h"
#include "defaults.h"
#endif
#include "actions.h"
#ifdef CYBERBOX_S3
#include "boxkeys.h"
#ifdef CYBERBOX_VOICE
// 所有变更与网页、按键共用主循环校验和保存逻辑。软关机只改变运行态。
bool boxVoice::applyVoice(const voiceintent::Action &a){
    remote::Request q={};
    switch(a.kind){
    case voiceintent::Theme:
        return packages::has(a.value)&&boxgame::activate(a.value);
    case voiceintent::Effect:{
        const unsigned mode=boxgame::data.mode;
        return unsigned(a.value)<boxKeys::slots&&boxKeys::available(mode,a.value)&&boxKeys::perform(mode,a.value);
    }
    case voiceintent::Volume:
        q.op=remote::SOUND_CMD;q.a=boxSound::Volume;
        q.b=a.value==101?lastVolume:a.value;
        if(applyControl(q)!=remote::ACCEPT)return false;
        gain=boxSound::plan.volume;
        return true;
    case voiceintent::Brightness:
        q.op=remote::BRIGHT;q.a=a.value;
        if(applyControl(q)!=remote::ACCEPT)return false;
        if(!a.value)interrupt();
        return true;
    case voiceintent::Off:
        powerOff.store(true);
        interrupt();
        if(boxSound::silentAlarm())boxSound::stopAudio(); // 关机还要停止并行的歌单。
        boxSound::stop();
        return true;
    default:return false;
    }
}
#endif
#endif
#if defined(CYBERBOX_S3)
static uint32_t quietReveal;
static void updateQuiet(){
    quiet::tick(quiet::localMinute(time(nullptr),widgets::config.offset));
#ifdef CYBERBOX_VOICE
    if(boxVoice::powerOff.load())quiet::state.mute=quiet::state.blockAlarm=true;
#endif
}
#endif
#ifdef CYBERBOX_S3
// 以实际输出为准。长按临时显示地址期间仍要刷新，10% 背光模式也正常播放。
static bool panelPaused(){
#ifdef CYBERBOX_VOICE
    if(boxVoice::powerOff.load())return true;
#endif
    if(quietReveal&&(quiet::display()==quiet::Normal||int32_t(millis()-quietReveal)>=0))quietReveal=0;
    return quiet::display()==quiet::Off&&!quietReveal;
}
static bool isInteraction(const remote::Request &q){
    using namespace remote;
    switch(q.op){
        case FEED:case CAST:case VISIT:case MEET:case REACT:case WHALE:case SCARE:
        case NAP:case HEARTS:case TREASURE:case TAP:case NOTE_PLAY:case NOTE_STEP:return true;
        case NOTE_RUN:case DEMO:return q.a;
        case BOX_CMD:return q.a==6||q.a==7||q.a==14;
        default:return false;
    }
}
// 只平移场景的起始时刻，不能平移闹钟、网络、存档等真实时钟。
// 在每次处理新命令之前平移，黑屏中手动改轮换间隔，也不会引入负时间。
static void holdScene(uint32_t dt){
    pond::rotationPlan.sceneAt+=dt;
    pond::rotationPlan.styleAt+=dt;
    boxgame::lastBurst+=dt;
    packages::cue.start+=dt;
    notes::last+=dt;
    if(notes::playing>=0)notes::started+=dt;
}
#endif
static void handleRemote() {
    if(!remote::online)return;
#ifdef CYBERBOX_S3
    static uint32_t packTicket=0;
    auto *db=packages::db;
    if(db&&db->upload){
        int result=db->step();
        if(result){
            free(db->upload);db->upload=nullptr;
            if(result>0)boxgame::packageChanged(db->target,true);
            remote::respond(packTicket,result>0?remote::ACCEPT:remote::NO_SAVE);
        }
        return;
    }
#endif
#ifdef CYBERBOX_SPEAKER
    static uint32_t ticket;
    static uint8_t ownerSlot=packages::none;
    if(boxFiles::upload){
        int state=boxSound::uploadStep();
        if(state){
            free(boxFiles::upload);boxFiles::upload=nullptr;
            if(state>0&&ownerSlot!=packages::none){
                // 上传的数秒内可能发生自动换景，仍绑定点击时选定的玩法。
                const unsigned bit=1u<<(boxSound::Custom+boxFiles::slot);
                packages::ownerLinks(ownerSlot,true,packages::owned(ownerSlot,true)|bit);
                if(ownerSlot==packages::selected)boxSound::command(boxSound::Mask,boxSound::plan.mask|bit);
                else packages::settings->play[ownerSlot].sounds|=bit;
                packages::dirty();
                if(!hasNvs||!boxgame::savePackages(prefs,millis(),true))state=-1;
            }
            ownerSlot=packages::none;
            remote::respond(ticket,state>0?remote::ACCEPT:remote::NO_SAVE);
        }
        return;
    }
#endif
    remote::Request q;
    if(xQueueReceive(remote::requests,&q,0)!=pdTRUE)return;
#ifdef CYBERBOX_VOICE
    if(services::voice()&&q.op!=remote::SETTIME)boxVoice::touched();
#endif
#ifdef CYBERBOX_S3
    if(q.op==remote::PACK_UPLOAD){
        if(q.b==256){
            bool ok=db&&db->importPicture(q.body,q.a,q.c);
            free(q.body);remote::respond(q.id,ok?remote::ACCEPT:remote::INVALID);return;
        }
        if(db&&db->begin(q.body,q.a,q.b,q.c)){packTicket=q.id;return;}
        free(q.body);remote::respond(q.id,remote::INVALID);return;
    }
#endif
#ifdef CYBERBOX_SPEAKER
    if(q.op==remote::SOUND_UPLOAD){
        if(q.privateEdit&&(!packages::record||!packages::has(packages::selected)||
           q.scope!=packages::selected+1||q.revision!=packages::db->disk.serial)){
            free(q.body);remote::respond(q.id,remote::INVALID);return;
        }
        if(boxFiles::begin(q.body,q.a,q.b!=0)){
            ticket=q.id;ownerSlot=q.privateEdit?packages::selected:packages::none;return;
        }
        free(q.body);remote::respond(q.id,remote::INVALID);return;
    }
#endif
#ifdef CYBERBOX_S3
    const bool blocked=panelPaused()&&isInteraction(q);
    remote::Reply reply=blocked?remote::BUSY:applyControl(q);
#else
    remote::Reply reply=applyControl(q);
#endif
#if defined(CYBERBOX_S3)
    if(q.op==remote::QUIET_CMD||q.op==remote::SETTIME)updateQuiet();
#endif
#ifdef CYBERBOX_S3
    // 让本次操作的应答直接带上点缀和声效状态，避免短互动在两次轮询间结束。
    if(reply==remote::ACCEPT&&!panelPaused())packages::dispatch();
#endif
    free(q.body);
    remote::respond(q.id,reply);
}
static bool snapshot;
static void input(){
#if defined(CYBERBOX_S3)
    static boxKeys::Cycle interactions;
#endif
    static uint32_t pressMs, pendingAt, stableSince;
    static bool pressed=false, last=false, pending=false, held=false, shown=false;
    static bool setupHold=false,blackTap=false;
    uint32_t now=millis();
#ifdef CYBERBOX_SPEAKER
    // 同系列一体机另有两路可选音量键。仅检测按下沿，绝不驱动电源保持脚。
    static bool swallowed=false;
#ifdef CYBERBOX_VOICE
    static bool talking=false;
#endif
    struct Aux {bool last,down;uint32_t at;};
    static Aux aux[2]={};
    for(unsigned i=0;i<2;i++){
        auto &a=aux[i];
        bool level=digitalRead(39+i)==LOW;
        if(a.last!=level){a.last=level;a.at=now;}
        if(level!=a.down&&now-a.at>=25){
            a.down=level;
            if(level&&boxSound::press(39+i))pending=false;
        }
    }
#endif
    bool key=digitalRead(bootButton)==LOW;
    if(key!=last){last=key;stableSince=now;}
    if(key!=pressed && now-stableSince>=20) {
        pressed=key;setupHold=false;
#ifdef CYBERBOX_SPEAKER
#ifdef CYBERBOX_VOICE
        if(!pressed&&talking){boxVoice::stop.store(true);talking=false;swallowed=true;}
        if(pressed&&speechBridge::busy()){
            if(boxSound::isRinging())boxSound::stop();
            speechBridge::cancel();swallowed=true;
        }else if(pressed&&boxSound::silentAlarm())swallowed=boxSound::press(bootButton);
        else if(pressed){
            swallowed=(services::voice()&&boxVoice::keyDown())||boxSound::press(bootButton);
            if(services::radio()&&boxRadio::busy()){boxRadio::stop();swallowed=true;}
        }
#else
        if(pressed)swallowed=boxSound::press(bootButton);
#endif
        if(swallowed){
            // 消音手势全程消费，抬手不会再触发投喂、切景或显示地址。
            pending=false;held=false;shown=true;pressMs=now;
            if(!pressed)swallowed=false;
        }else
#endif
        if(pressed) {
#ifdef CYBERBOX_S3
            if(!panelPaused())
#endif
            pond::showcase=0;
            pressMs=now;held=shown=false;
            setupHold=pending||(blackTap&&now-pendingAt<350);blackTap=false;
        }
#ifdef CYBERBOX_S3
        // 黑屏时保留配网手势的首击，但不能排入互动队列。
        else if(panelPaused()){pending=false;blackTap=!held;pendingAt=now;}
#endif
        else if(held){
#if defined(CYBERBOX_S3)
            if(!shown&&boxgame::data.mode){
                if(boxgame::data.mode==boxgame::Space)boxgame::command(6,1,0);
                else boxgame::command(1,boxgame::nextBackground(),0);
            }else
#endif
            if(!shown)changeScene(pond::nextScene(pond::scene));
        }
        else {
            if(pending && now-pendingAt<430) {
#if defined(CYBERBOX_S3)
                interactions.twice();
#else
                pond::start(pond::FISHING);
#endif
                pending=false;
            } else {pendingAt=now;pending=true;}
        }
    }
    if(pressed && !held && now-pressMs>=850){
#ifdef CYBERBOX_VOICE
        // 直接长按对话，先单击再长按保留换景和显示地址的原手势。
        if(!swallowed&&!setupHold&&services::voice()&&boxVoice::configured.load()&&boxVoice::request(boxVoice::Talk)){
            talking=true;shown=true;
        }
#endif
        pending=false;held=true;
    }
    if(pressed && held && !shown && now-pressMs>=3000){
        shown=true;lan::reveal();
#if defined(CYBERBOX_S3)
        if(quiet::display()!=quiet::Normal)quietReveal=now+(lan::locked?24000:12000);
#endif
    }
    // 单击后再次按住，3 秒显示地址，6 秒开启临时直连。单次长按仍留给语音。
    if(pressed&&held&&setupHold&&now-pressMs>=6000){
        setupHold=false;lan::openSetup(now);
#if defined(CYBERBOX_S3)
        if(quiet::display()!=quiet::Normal)quietReveal=now+(lan::locked?24000:12000);
#endif
    }
    if(pending && !pressed && now-pendingAt>=350) {
        pending=false;
#ifdef CYBERBOX_S3
        if(!panelPaused())
#endif
#if defined(CYBERBOX_S3)
        interactions.single();
#else
        pond::start(pond::FEED);
#endif
    }
    for(int j=0;j<24 && Serial.available();j++){
        int c=Serial.read();
#ifdef CYBERBOX_S3
        if(panelPaused()&&(c=='a'||c=='h'||c=='v'))continue;
#endif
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
#ifdef CYBERBOX_XIAOZHI_154
            Serial.printf("XiaoZhi 1.54 ST7789 BL%d=%d\n",panel::backlight,digitalRead(panel::backlight));
#endif
            remote::status();
#ifdef CYBERBOX_S3
            Serial.printf("CyberBox assets=%d mode=%d cache=%u groups=%u presets=%u notesOK=%d entries=%u dirty=%d\n",
                 int(boxgame::art!=nullptr),boxgame::data.mode,unsigned(boxgame::cached),
                 notes::book?unsigned(notes::book->library.folders):0,unsigned(notes::tracks-notes::capacity),int(notes::writable),
                 notes::book?unsigned(notes::book->library.offset[notes::book->library.folders]):0,int(boxgame::dirty));
#endif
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
#ifdef CYBERBOX_S3
    const bool checkpoint=(dirty&&int32_t(now-saveAt)>=0)||
                          (boxgame::dirty&&int32_t(now-boxgame::saveAfter)>=0);
    const bool savedProfiles=!hasNvs||boxgame::savePackages(prefs,now,checkpoint);
#endif
    persistLayout(now);
#ifdef CYBERBOX_S3
    if(!boxgame::persist(prefs,now)||!savedProfiles)remote::saved=false;
#endif
}

#ifdef CYBER_S3_BANK
#include "resource_bindings.h"
#endif

void setup() {
    Serial.begin(115200);
#ifdef CYBERBOX_VOICE
    services::mount();
    asrModel::mount();
#endif
#ifdef CYBER_PORTABLE_BANK
    if(!portableplay::mount()){
        for(;;){Serial.println(F("CBR1: check fixed resources and partition layout"));delay(3000);}
    }
#endif
#ifdef CYBER_S3_BANK
    // 未挂载时不能访问已剥离的表。此时不打开 NVS、不初始化外设，不覆盖用户数据。
    if(!resource_map::mount()||!resource_bindings::attach()){
        for(;;){Serial.println("CBR1: install matching resources.bin at 0x400000");delay(3000);}
    }
    Serial.println(resource_map::layoutTag);
#endif
    pinMode(bootButton,INPUT_PULLUP);
    delay(450);
    SPI.begin(panel::sck,-1,panel::mosi,panel::cs);
    tft.init(240,240,SPI_MODE0);
    tft.setSPISpeed(10000000);
    tft.setRotation(2);
#ifdef FISH_C3
    internalFrame=panel::pixels;
#else
    constexpr int bytes=W*H*2;
#ifndef CYBERBOX_S3
    // 旧版双缓冲优先保留一块连续内部帧。
    internalFrame=(uint16_t*)heap_caps_malloc(bytes,MALLOC_CAP_8BIT|MALLOC_CAP_INTERNAL);
#endif
#endif
    hasNvs=prefs.begin("lagoon",false);
#ifdef CYBERBOX_XIAOZHI_154
    if(hasNvs){
        uint8_t saved=prefs.getUChar("prism",panel::defaultPrism);
        if(saved<=3)panel::prism=saved;
        panel::reflect=prefs.getBool("reflect",false);
    }
#endif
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
#if defined(CYBERBOX_S3)
    constexpr int minLevel=1;
#else
    constexpr int minLevel=20;
#endif
    if((next&31)<pond::sceneCount && savedStyle<pond::styleCount && ((next>>20)&511)<=256 && level>=minLevel && level<=100){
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
    if(hasNvs)clockservice::load(prefs);
#if defined(CYBERBOX_S3)
    if(hasNvs){quiet::load(prefs);quiet::loadDisplay(prefs);}
#endif
#ifdef CYBERBOX_S3
    boxgame::begin(prefs,hasNvs);
#ifdef CYBERBOX_SPEAKER
#ifdef CYBERBOX_VOICE
    // 让频繁变化的网络缓冲优先使用外部 RAM，保留连续的片内栈和 DMA 空间。
    if(psramFound())heap_caps_malloc_extmem_enable(512);
    // 全局一次性设置，优先把 TLS 记录缓存放到 PSRAM，给 Wi-Fi 和 I²S 的 DMA 留空间。
    mbedtls_platform_set_calloc_free([](size_t count,size_t size)->void*{
        if(size&&count>SIZE_MAX/size)return nullptr;
        if(count*size>=64){
            // 电台握手高频读写的小块工作区优先使用片内内存。给系统和 DMA
            // 留足空间，分配失败回退 PSRAM。其余连接和大块记录缓存策略不变。
            if(count*size<=256&&boxRadio::handshakeTask.load()==xTaskGetCurrentTaskHandle()&&
               heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)>32768){
                auto *local=heap_caps_calloc(count,size,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
                if(local)return local;
            }
            auto *p=heap_caps_calloc(count,size,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
            if(p)return p;
        }
        return heap_caps_calloc(count,size,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    },heap_caps_free);
    speakerDriver::reserveWorker();
#endif
    boxSound::restore(prefs,hasNvs);
    pinMode(39,INPUT_PULLUP);pinMode(40,INPUT_PULLUP);
#endif
    notes::setMode(boxgame::data.mode);
#endif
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
    int buffers=2;
#ifdef CYBERBOX_S3
    // 留出足够的 PSRAM 给图集、上传和解码，余量允许时多准备一帧。
    if(ESP.getFreePsram()>4*1024*1024)buffers=3;
#endif
    availableFrames=xQueueCreate(buffers,sizeof(Packet));
    finishedFrames=xQueueCreate(buffers,sizeof(Packet));
    auto background=(uint16_t*)ps_malloc(bytes);
    auto city=(uint16_t*)ps_malloc(bytes);
    if(!background || !city || !availableFrames || !finishedFrames){note("memory error");delay(2500);ESP.restart();}
#ifdef CYBERBOX_S3
    // 等待送屏的帧也只使用外部 RAM。遇到复杂互动时屏幕仍可发送前一张完整帧。
    // 一次分配并按缓存行对齐。送屏时只有片内的分行传输块交给 DMA。
#ifdef CYBERBOX_VOICE
    constexpr size_t line=64;
#else
    constexpr size_t line=CONFIG_ESP32S3_DATA_CACHE_LINE_SIZE;
#endif
    static_assert(bytes%line==0,"unaligned frame size");
    size_t space=buffers*bytes+line-1;
    void *frames=ps_malloc(space);
    if(!frames&&buffers>2){
        buffers=2;space=buffers*bytes+line-1;
        frames=ps_malloc(space);
    }
    if(frames)std::align(line,buffers*bytes,frames,space);
    // 没有足够的连续外部 RAM 时，退回原来的分配方式。
    else internalFrame=(uint16_t*)heap_caps_malloc(bytes,MALLOC_CAP_8BIT|MALLOC_CAP_INTERNAL);
#endif
    for(int i=0;i<buffers;++i) {
        Packet frame={i?nullptr:internalFrame,0,0,100,0,false};
#ifdef CYBERBOX_S3
        if(frames)frame.pixels=static_cast<uint16_t*>(frames)+i*W*H;
#endif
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
#ifdef CYBERBOX_S3
#ifdef CYBER_SCENE_LUA
    // 脚本只查询最新完整统计窗口。渲染任务在 Lua 事件执行期间等待，不跨事件保留指针。
    scene3::systemSampler=[](scene3::SystemInfo &o){
        o.fps=o.presentFps=panelFps10*.1f;
        o.spiMs=spiUs*.001f;o.renderMs=renderUs*.001f;
        o.spiHz=unsigned(requestedMHz)*1000000u;
        o.freeDramKB=heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)/1024;
        o.freePsramKB=heap_caps_get_free_size(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT)/1024;
        o.brightness=pond::brightness;o.brightnessSupported=true;
        o.clockValid=ascii::timeOfDay>=0;
        const auto *item=packages::meta();
        if(item)o.appId=item->id;
    };
#endif
    boxgame::mountPackages(prefs,hasNvs);
    boxgame::resume(millis());
    if(boxgame::art)boxgame::beginEffects();
#endif
#ifdef CYBERBOX_VOICE
    services::begin();
    addons::begin();
#endif
    if(!remote::begin())note("Network startup failed");
#ifndef FISH_C3
    if(xTaskCreatePinnedToCore(displayTask,"panel",4096,nullptr,2,nullptr,0)!=pdPASS){
        note("display task error");delay(2500);ESP.restart();
    }
#endif
    lastUs=micros();lastReport=millis();
}
void loop() {
#ifdef CYBER_PORTABLE_BANK
    remote::portablePoll();
#endif
#ifdef FISH_C3
    uint16_t *pixels=internalFrame;
#else
    Packet frame;
    static uint32_t queuedUs,received;
#ifdef CYBERBOX_S3
    static uint32_t yielded;
    static bool blankSent=false;
    static uint32_t holdSince;
    if(blankSent){
        const uint32_t now=millis();
        holdScene(now-holdSince);holdSince=now;
    }else
#endif
    {
#ifdef CYBERBOX_S3
        const auto waited=micros();
#endif
        if(xQueueReceive(availableFrames,&frame,pdMS_TO_TICKS(400))!=pdTRUE){note("panel timeout");return;}
#ifdef CYBERBOX_S3
        if(micros()-waited>=1000)yielded=millis();
#endif
        if(frame.gapUs&&frame.brightness){queuedUs+=frame.queued;++received;}
        if(frame.spiUs>spiHigh)spiHigh=frame.spiUs;
        if(frame.gapUs>gapHigh)gapHigh=frame.gapUs;
        if(frame.gapUs>40000)++lateFrames;
#ifdef CYBERBOX_S3
        if(frame.gapUs&&frame.brightness){spiTotal+=frame.spiUs;gapTotal+=frame.gapUs;performance.observe(frame.gapUs);++measured;}
#endif
    }
#endif
#if defined(CYBERBOX_S3)
    updateQuiet();
#endif
    input();
    lan::tick();
    handleRemote();
    uint32_t now=micros();
    float elapsed=(now-lastUs)*.000001f; lastUs=now;
    clockservice::tick(lan::current.ip!=0);
    if(ascii::timeOfDay>=0&&time(nullptr)<1577836800){
        ascii::timeOfDay=fmod(ascii::timeOfDay+elapsed,86400.);
    }
#ifdef CYBERBOX_S3
    bool paused=panelPaused();
    if(!paused){
#ifdef CYBERBOX_VOICE
        boxgame::tick(millis(),services::voice()&&(boxVoice::active()||boxVoice::standby.load()));
#else
        boxgame::tick(millis());
#endif
        packages::dispatch();
    }
#ifdef CYBERBOX_SPEAKER
    boxPower::tick(millis());
    boxSound::tick(millis());
#ifdef CYBERBOX_VOICE
    services::poll();
    speechBridge::pump();
    addons::poll(paused);
    if(services::voice()){
        services::Tick timing(0);
        boxVoice::radioLive.store(services::radio()&&boxRadio::busy()&&!boxSound::audibleAlarm());
        boxVoice::tick(millis(),paused,lan::current.ip!=0);
    }
    if(services::radio()){
        services::Tick timing(1);
        boxRadio::tick(millis(),quiet::state.mute||boxVoice::powerOff.load(),
            lan::current.ip!=0,speechBridge::busy()||(services::voice()&&boxVoice::active()));
    }
    paused=panelPaused(); // 同一帧生效，关机不再提交旧画面。
#endif
#endif
    if(paused){
        if(!blankSent){
            // 直连 3V3 的外接屏也必须清空显存。仅入队一次，随后显示任务阻塞等候唤醒。
            frame.queued=micros();
            frame.plate.begin();
            frame.brightness=frame.prism=0;frame.reflect=false;
            memset(frame.pixels,0,W*H*sizeof(uint16_t));
            xQueueSend(finishedFrames,&frame,portMAX_DELAY);
            panelFps10=renderUs=spiUs=gapUs=0;performance.publish(0);
            blankSent=true;holdSince=millis();
            packages::cue.pending=false;
        }
        notes::persist(prefs,hasNvs);
        remote::pausedCapture();
        remote::publish(false);
        if(snapshot){
            snapshot=false;
            static const uint8_t black[W*2]={};
            Serial.println("RGB565LE 240 240");
            for(int y=0;y<H;y++)if(Serial.write(black,sizeof black)!=sizeof black)break;
            Serial.println();
        }
        // 保留消音键、闹钟、配网、资源上传与定时唤醒。上传按块推进，不降低吞吐。
        bool uploading=packages::db&&packages::db->upload;
#ifdef CYBERBOX_SPEAKER
        uploading|=boxFiles::upload!=nullptr;
#endif
        delay(uploading?1:30);
        return;
    }
    if(blankSent){
        if(xQueueReceive(availableFrames,&frame,pdMS_TO_TICKS(400))!=pdTRUE){note("panel timeout");return;}
        blankSent=false;elapsed=0;
        now=lastUs=micros();lastCount=sent;lastReport=millis();
        renderTotal=renderHigh=drawn=internalCount=internalTotal=0;
        spiTotal=gapTotal=measured=spiHigh=gapHigh=lateFrames=0;
    }
#else
    pond::rotationPlan.tick(millis());
#endif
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
#ifdef CYBER_PORTABLE_BANK
        portableFrame(pixels,top?0.f:elapsed);
#else
        pond::frame(pixels,top?0.f:elapsed);
#endif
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
    uint16_t *pixels=frame.pixels;
#ifdef CYBERBOX_S3
    frame.plate.begin();
    frameprep::current=panelDma?&frame.plate:nullptr;
    if(!boxgame::data.mode&&panelDma&&!frame.plate.copy)
        frame.plate.copy=static_cast<uint16_t*>(ps_malloc(W*H*2));
    if(boxgame::data.mode)boxgame::draw(pixels,elapsed);
    else
#endif
    pond::frame(pixels,elapsed);
#ifdef CYBERBOX_S3
    frameprep::current=nullptr;
#endif
#ifdef CYBERBOX_S3
    if(!boxgame::data.mode)boxgame::fishSignal();
    // 本地地址、访问码保留最高亮度，不进入截图。串口导出也保留原字节序。
    // 每帧带上一次设置快照，网页和截图保持原色，只有最终传屏时补偿。
#ifdef CYBERBOX_SPEAKER
    boxPower::draw();
#ifdef CYBERBOX_VOICE
    if(services::dates()){services::meter::Scope draw(2);boxCalendar::overlay(pixels);}
    if(services::voice())boxVoice::overlay(pixels);
#endif
#endif
    frame.prism=panel::prism;
    frame.reflect=panel::reflect;
    frame.brightness=pond::brightness;
    // 暗屏时留给传屏阶段统一调色，避免配网提示期间先按滑块、再按 10% 重复压暗。
    if((snapshot||lan::pinUntil||lan::showUntil)&&(quiet::display()==quiet::Normal||quietReveal)){
        if(frame.brightness<100)pond::dimFrame(pixels,frame.brightness);
        frame.brightness=100;
    }
    remote::capture(pixels,frame.brightness);
#else
    remote::capture(pixels);
#endif
    lan::overlay();
#ifdef CYBERBOX_S3
    // 暗屏仍可预览，完全黑屏已在绘制前处理。自动配网提示不会唤醒屏幕。
    // 临时唤醒在一帧中途到期时也等到下一轮再清屏，避免连续提交两张黑帧。
    if(quiet::display()!=quiet::Off)
        quiet::adjustDisplay(frame.brightness,frame.prism,millis(),quietReveal);
#endif
    remote::publish(false);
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
    frame.queued=micros();
    xQueueSend(finishedFrames,&frame,portMAX_DELAY);
#endif
    uint32_t span=millis()-lastReport;
    if(span>=2600) {
        uint32_t n=sent;
        panelFps10=((n-lastCount)*10000u+span/2)/span;
#ifdef CYBERBOX_S3
        renderUs=renderTotal/drawn;
        spiUs=measured?spiTotal/measured:0;
        gapUs=measured?gapTotal/measured:0;
        performance.publish(measured);
        spiTotal=gapTotal=measured=0;
#endif
#ifdef FISH_C3
        if(Serial)Serial.printf("Lagoon C3 | fps=%.1f render=%u/%uus SPImax=%u heap=%u min=%u maxblock=%u stack=%u online=%d\n",
            panelFps10*.1f,renderTotal/drawn,renderHigh,spiHigh,ESP.getFreeHeap(),ESP.getMinFreeHeap(),
            ESP.getMaxAllocHeap(),uxTaskGetStackHighWaterMark(nullptr),int(remote::online));
#else
        if(Serial)Serial.printf("Lagoon S3 | fps=%.1f frame=%u render=%u/%uus SPI=%u us %dMHz heap=%u dma=%d "
            "scene=%d event=%d visits=%u feed=%u bites=%u cast=%u caught=%u escaped=%u last=%d kind=%d auto=%d style=%d clients=%d "
            "ramUs=%u psUs=%u spiMax=%u gapMax=%u over40=%u stack=%u queueUs=%u\n",
            (n-lastCount)*1000.f/span,n,renderTotal/drawn,renderHigh,frame.spiUs,(int)requestedMHz,ESP.getFreeHeap(),(int)panelDma,
            pond::scene+1,(int)pond::action,pond::visits,pond::feeds,pond::meals,pond::casts,
            pond::caught,pond::escaped,pond::lastResult,pond::lastKind,(int)pond::autoPlay,pond::style,lan::apActive?WiFi.softAPgetStationNum():0u,
            internalCount?internalTotal/internalCount:0,drawn>internalCount?(renderTotal-internalTotal)/(drawn-internalCount):0,
            spiHigh,gapHigh,lateFrames,unsigned(uxTaskGetStackHighWaterMark(nullptr)),received?queuedUs/received:0);
        queuedUs=received=0;
#endif
        internalTotal=internalCount=spiHigh=gapHigh=lateFrames=0;
        renderHigh=renderTotal=drawn=0; lastCount=n;lastReport=millis();
    }
#ifdef CYBERBOX_S3
    // 等待空闲帧时已经让出 CPU。持续忙碌时仍定期让空闲任务执行。
    if(millis()-yielded>=50u){delay(1);yielded=millis();}
#else
    delay(1);
#endif
}
