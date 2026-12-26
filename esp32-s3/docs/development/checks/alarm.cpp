// 通过两个已有的硬件模拟层直接运行扬声器版闹钟。不会访问真实时间、扬声器或闪存。
#undef NDEBUG
#define CYBERBOX_S3 1
#include <stdio.h>
#include <assert.h>
#if defined(_MSC_VER)
#include <intrin.h>
#define __builtin_popcount __popcnt
static int __builtin_ctz(unsigned v){unsigned long i=0;_BitScanForward(&i,v);return int(i);}
#endif
#include "notes.h"
#include "powerstatus.h"
namespace boxgame {
enum Mode {Fish,Fireworks,Farm,Pets,Grass,Space,Market,City,Faith};
struct Archive { unsigned size; };
static const Archive image={614746};
static const Archive *art=&image;
static struct {unsigned mode;struct {unsigned mask=0xc3;} game[9];} data;
static int lit=-1,flashAt=-1;
static unsigned firstCake=6;
inline int t(){return 0;}
}
struct Preferences {
    uint64_t playlist=0,alarm=0;
    uint64_t getULong64(const char *name,uint64_t d){
        if(playlist&&!strcmp(name,"speaker-v1"))return playlist;
        if(alarm&&!strcmp(name,"alarm-v1"))return alarm;
        return d;
    }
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
    static_assert(snd::Woodbell==9&&snd::Candle==10&&snd::Custom==11,"preserve existing clip IDs");
    assert(snd::alarm.seconds==30&&!snd::alarm.enabled&&!snd::plan.enabled&&snd::alarm.clip==10);
    assert(snd::exists(9)&&(snd::plan.mask&(1u<<9)));
    // 老存档中已开启的闹钟绑定了停用的 9 号。保留时间与时长，关掉闹钟，不替用户换铃开播。
    snd::Program old;
    old.enabled=old.timer=true;
    old.mask=(1u<<9)|(1u<<10)|(1u<<4);
    prefs.playlist=old.pack();
    prefs.alarm=(1ull<<12)|(480ull<<13)|(30ull<<24)|(9ull<<33);
    snd::restore(prefs,true);
    assert(!snd::alarm.enabled&&snd::alarm.clip==10&&snd::alarm.minute==480&&snd::alarm.seconds==30);
    assert(snd::plan.enabled&&snd::plan.timer&&snd::plan.mask==((1u<<10)|(1u<<4)));
    assert(snd::command(6,9)&&snd::command(9,9)&&snd::command(10,9));
    assert(snd::command(4,1u<<9)&&snd::command(4,old.mask)&&!speakerDriver::playing());
    // 如果歌单只剩这一条，升级后清空歌单，同时停掉定时。
    old.mask=1u<<9;
    prefs.playlist=old.pack();
    snd::restore(prefs,true);
    assert(!snd::plan.mask&&!snd::plan.timer&&!snd::alarm.enabled&&snd::exists(9));
    assert(snd::command(0,0)&&snd::command(4,snd::visible()));
    assert(!snd::command(13,1440)&&!snd::command(14,0)&&!snd::command(14,301));
    assert(!snd::command(15,31)&&!snd::command(15,11));
    assert(snd::command(13,480)&&snd::command(12,1));
    snd::tick(100);
    assert(!speakerDriver::playing());
    now=0xffffff00u;
    utc=1704067200; // UTC 零点，默认当地时间 08:00
    snd::tick(now);
    assert(snd::alarm.ringing&&speakerDriver::detail::snapshot().duration==480000);
    assert(!snd::command(9,snd::Candle));
    assert(snd::press(0)&&!snd::press(0));
    snd::tick(now+=250);
    assert(!snd::alarm.ringing&&!speakerDriver::playing()&&snd::alarm.enabled);
    {
        assert(snd::command(15,snd::Candle));
        utc+=86400;
        snd::tick(now+=1000);
        assert(snd::alarm.ringing);
        drain(); // 短音频持续循环 30 秒
        assert(output==30*32000+22*256&&peak>500*256);
        snd::tick(now+=30000);
        assert(!snd::alarm.ringing);
    }
    assert(snd::command(0,1));
    {
        constexpr uint8_t id=snd::Candle;
        static int16_t cached[boxChime::size(id)];
        auto &c=snd::score;
        c.pcm=cached;
        assert(!c.append(snd::Woodbell,128)&&!c.ready(snd::Woodbell)&&!c.filled);
        assert(c.append(id,119)==119&&!c.ready(id));
        // 旧编号长度为零，切勿让 size(id)-filled 回绕后覆盖缓存。
        assert(!c.append(snd::Woodbell,128)&&!c.ready(snd::Woodbell)&&c.filled==119);
        assert(snd::command(6,id)&&speakerDriver::detail::snapshot().read==boxChime::sample);
        while(c.append(id,128)){}
        assert(c.ready(id)&&speakerDriver::detail::snapshot().read==boxChime::sample);
        assert(!c.append(snd::Woodbell,128)&&!c.ready(snd::Woodbell)&&c.ready(id)==cached);
        assert(snd::command(6,id));
        auto data=speakerDriver::detail::snapshot();
        assert(data.read==snd::presetSample&&data.bytes==boxChime::size(id));
        for(unsigned j=0;j<data.bytes;++j)assert(data.read(data.data,j)==boxChime::sample(&id,j));
        assert(snd::command(7,0));
    }
    assert(!snd::command(18,0)&&!speakerDriver::playing()); // 已移除的编号不能触发播放
    assert(snd::command(6,4));
    auto stored=speakerDriver::detail::snapshot();
    assert(stored.bytes==soundArt::clips[4].frames&&stored.read==snd::presetSample);
    for(unsigned i=0;i<stored.bytes;i++)
        assert(stored.read(stored.data,i)==soundArt::data[soundArt::clips[4].offset+i]);
    assert(snd::press(40)&&!speakerDriver::playing());
    assert(snd::command(6,2)&&snd::command(7,0)&&!speakerDriver::playing());
    assert(snd::command(9,8)&&!snd::command(6,8)&&snd::command(10,8));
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
    assert(snd::command(4,0x405)&&!snd::command(16,1)); // 0、2、10
    assert(snd::command(0,1)&&snd::command(1,1)&&snd::command(16,1));
    assert(snd::running&&snd::track==0);
    assert(snd::command(17,0)&&snd::track==10&&snd::running);
    drain();snd::tick(now+=900000u);
    assert(snd::track==0&&snd::running&&snd::plan.last==-1);
    assert(snd::command(17,1)&&snd::track==2);
    assert(snd::command(4,0x400)&&snd::running&&snd::track==10);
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
    // 开启跟随前按键只操作画面。播放期间不抢占，按下消音后才能开始下一声。
    boxgame::data.mode=boxgame::Farm;
    snd::game(6,0);assert(!speakerDriver::playing());
    assert(snd::command(snd::Linked,1));
    const unsigned farm[]={snd::Hen,snd::Bubbles,snd::Meteor,snd::Meteor,
                           snd::Hen,snd::Bubbles,snd::Hen,snd::Firework};
    for(unsigned i=0;i<8;++i){
        snd::game(6,i);
        assert(speakerDriver::playing()&&unsigned(snd::track)==farm[i]);
        snd::game(6,(i+1)%8);
        assert(unsigned(snd::track)==farm[i]);
        assert(snd::press(0)&&!speakerDriver::playing()&&!snd::press(0));
    }
    const unsigned theme[]={snd::Bubbles,snd::Firework,snd::Hen,snd::Cat,snd::Birds,snd::Meteor,snd::Grill,snd::Meteor,snd::Woodbell};
    for(unsigned m=0;m<9;++m){
        boxgame::data.mode=m;snd::game(6,0);
        assert(speakerDriver::playing()&&unsigned(snd::track)==theme[m]);
        assert(snd::press(0));
    }
    boxgame::data.mode=boxgame::Space;
    assert(snd::command(9,snd::Meteor));
    snd::game(6,3);assert(!speakerDriver::playing()); // 尊重已移除的预置音
    assert(snd::command(10,snd::Meteor)&&snd::command(snd::Enable,0));
    snd::game(6,3);assert(!speakerDriver::playing());
    // 进入免打扰立即结束普通音效。被禁止的闹钟当日不补响，次日允许豁免。
    assert(snd::command(0,1)&&snd::command(6,4)&&speakerDriver::playing());
    quiet::state.mute=quiet::state.blockAlarm=true;
    utc+=86400;snd::tick(now+=5000);
    assert(!snd::alarm.ringing&&!speakerDriver::playing()&&!snd::command(6,4));
    quiet::state.blockAlarm=false;snd::tick(now+=100);
    assert(!snd::alarm.ringing&&!speakerDriver::playing());
    utc+=86400;snd::tick(now+=5000);
    assert(snd::alarm.ringing&&speakerDriver::playing());
    quiet::state.blockAlarm=true;snd::tick(now+=100);
    assert(!snd::alarm.ringing&&!speakerDriver::playing());
    quiet::state={};
    snd::Program test;
    assert(test.update(0,1,0)&&test.update(4,1u<<30,0)&&test.update(1,1,0));
    assert(test.restore(test.pack(),0)&&test.next(300000,0)==30);
    puts("PASS daily alarm, midnight, button, custom sound, retired ID, cached synthesis and 31-bit playlist");
}
