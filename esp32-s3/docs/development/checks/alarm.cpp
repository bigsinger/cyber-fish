// 通过两个已有的硬件模拟层直接运行扬声器版闹钟。不会访问真实时间、扬声器或闪存。
#undef NDEBUG
#define CYBERBOX_S3 1
#include <stdio.h>
#include <assert.h>
#include "notes.h"
#include "powerstatus.h"
namespace boxgame {
struct Archive { unsigned size; };
static const Archive image={614746};
static const Archive *art=&image;
static struct {unsigned mode;} data;
static int lit=-1,flashAt=-1;
static unsigned firstCake=6;
inline int t(){return 0;}
}
struct Preferences {
    uint64_t getULong64(const char*,uint64_t d){return d;}
    unsigned putULong64(const char*,uint64_t){return 8;}
};
struct {void println(const char*){assert(false);}} Serial;
static uint32_t now;
static time_t utc;
static uint32_t millis(){return now;}
static uint32_t esp_random(){return 87;}
static void changed(){}
#define ESP_OK PARTITION_OK
#include <esp_partition.h>
#undef ESP_OK
#define time(x) utc
#include "speaker.h"
#undef time
namespace snd=boxSound;
static unsigned output,peak;
static int i2s_write(int,const void *buf,size_t n,size_t *written,int){
    assert(n==2048);
    for(unsigned i=0;i<n/8;i++){
        int s=sampleQ23(buf,i);
        unsigned v=s<0?-s:s;
        if(v>peak)peak=v;
    }
    output+=n/8;*written=n;return ESP_OK;
}
static void drain(){
    peak=output=0;
    if(setjmp(idle)==0)workerTask(nullptr);
    assert(!speakerDriver::playing()&&installed==released);
}
int main(){
    flashMock::reset();
    Preferences prefs;
    snd::restore(prefs,true);
    assert(snd::alarm.seconds==30&&!snd::alarm.enabled&&!snd::plan.enabled);
    assert(!snd::command(13,1440)&&!snd::command(14,0)&&!snd::command(14,301));
    assert(!snd::command(15,31)&&!snd::command(15,11));
    assert(snd::command(13,480)&&snd::command(12,1));
    snd::tick(100);
    assert(!speakerDriver::playing());
    now=0xffffff00u;
    utc=1704067200; // UTC 零点，默认当地时间 08:00
    snd::tick(now);
    assert(snd::alarm.ringing&&speakerDriver::detail::snapshot().duration==480000);
    assert(!snd::command(9,9));
    assert(snd::press(0)&&!snd::press(0));
    snd::tick(now+=250);
    assert(!snd::alarm.ringing&&!speakerDriver::playing()&&snd::alarm.enabled);
    for(unsigned i=9;i<11;i++){
        assert(snd::command(15,i));
        utc+=86400;
        snd::tick(now+=1000);
        assert(snd::alarm.ringing);
        drain(); // 短音频持续循环 30 秒
        assert(output==30*32000+22*256&&peak>500*256);
        snd::tick(now+=30000);
        assert(!snd::alarm.ringing);
    }
    assert(!snd::command(18,0)&&snd::command(0,1));
    assert(!snd::command(18,1)&&snd::command(18,0)&&!snd::command(18,0));
    drain();assert(peak==0&&output>=4*32000);
    assert(snd::command(6,4)&&!snd::command(18,0));
    auto stored=speakerDriver::detail::snapshot();
    assert(stored.bytes==soundArt::clips[4].frames&&stored.read==snd::presetSample);
    for(unsigned i=0;i<stored.bytes;i++)
        assert(stored.read(stored.data,i)==soundArt::data[soundArt::clips[4].offset+i]);
    assert(snd::press(40)&&!speakerDriver::playing());
    assert(snd::command(6,2)&&snd::command(7,0)&&!speakerDriver::playing());
    assert(snd::command(9,9)&&!snd::command(6,9)&&snd::command(10,9));
    static uint8_t body[64+65535];
    strcpy((char*)body,"demo");
    assert(boxFiles::begin(body,65535));
    int result=0;
    while(!result)result=boxFiles::step();
    assert(result==1&&snd::command(15,11)&&!snd::command(9,11));
    utc+=86400;
    assert(snd::command(14,2));
    snd::tick(now=0xffffff00u);
    assert(snd::alarm.ringing);
    snd::tick(now+=1999);
    assert(snd::alarm.ringing);
    snd::tick(now+=1);
    assert(!snd::alarm.ringing);
    assert(snd::command(6,11));
    drain();
    assert(output==65536*2+22*256&&peak>500*256);
    assert(snd::command(15,3)&&snd::command(9,11)&&!snd::command(6,11));
    // 检查真实的命令路径，使用模拟 I²S，无物理扬声器。
    assert(snd::command(0,0)&&snd::command(4,0)&&snd::command(5,0));
    assert(!snd::command(16,1)&&!snd::command(17,1));
    assert(snd::command(4,0x205)&&!snd::command(16,1)); // 0、2、9
    assert(snd::command(0,1)&&snd::command(1,1)&&snd::command(16,1));
    assert(snd::running&&snd::track==0);
    assert(snd::command(17,0)&&snd::track==9&&snd::running);
    drain();snd::tick(now+=900000u);
    assert(snd::track==0&&snd::running&&snd::plan.last==-1);
    assert(snd::command(17,1)&&snd::track==2);
    assert(snd::command(4,0x200)&&snd::running&&snd::track==9);
    assert(snd::command(4,0)&&!snd::running&&!snd::plan.timer&&!speakerDriver::playing());
    assert(!snd::command(16,1)&&!snd::command(17,0));
    assert(snd::command(4,3)&&snd::command(16,1)&&snd::command(6,4));
    assert(!snd::running&&snd::track==4);
    assert(snd::command(17,1)&&snd::track==0&&!snd::running);
    assert(snd::command(16,1)&&snd::press(0)&&!snd::running);
    assert(snd::command(16,1)&&snd::command(16,0)&&!snd::running&&!speakerDriver::playing());
    assert(snd::command(16,1)&&snd::command(0,0)&&!snd::running&&!speakerDriver::playing());
    assert(snd::command(0,1)&&snd::command(16,1));
    utc+=86400; snd::tick(now+=5000);
    assert(snd::alarm.ringing&&snd::track==3&&!snd::running);
    assert(!snd::command(16,1)&&!snd::command(17,1));
    assert(snd::command(4,0)&&speakerDriver::playing()&&snd::press(0));
    assert(!snd::alarm.ringing&&!snd::running);
    snd::Program test;
    assert(test.update(0,1,0)&&test.update(4,1u<<30,0)&&test.update(1,1,0));
    assert(test.restore(test.pack(),0)&&test.next(300000,0)==30);
    puts("PASS daily alarm, midnight, button, custom sound, synthesis and 31-bit playlist");
}
