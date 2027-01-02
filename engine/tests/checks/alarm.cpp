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
#include "alarmplan.h"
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
    uint8_t data[sizeof(alarmPlan::Book)]={};
    size_t length=0;
    unsigned writes=0;
    bool fail=false;
    uint64_t getULong64(const char *name,uint64_t d){
        if(playlist&&!strcmp(name,"speaker-v1"))return playlist;
        if(alarm&&!strcmp(name,"alarm-v1"))return alarm;
        return d;
    }
    unsigned putULong64(const char *name,uint64_t v){
        if(!strcmp(name,"speaker-v1"))playlist=v;
        else{assert(!strcmp(name,"alarm-v1"));alarm=v;}
        return 8;
    }
    size_t getBytesLength(const char *name){
        assert(!strcmp(name,"alarm-v2"));return length;
    }
    size_t getBytes(const char *name,void *to,size_t n){
        assert(n==getBytesLength(name)&&n<=sizeof(data));
        memcpy(to,data,n);return n;
    }
    size_t putBytes(const char *name,const void *from,size_t n){
        assert(!strcmp(name,"alarm-v2")&&(n==sizeof(data)||n==alarmPlan::weeklyBytes||n==alarmPlan::radioBytes||n==alarmPlan::namedBytes||n==alarmPlan::originalBytes));
        if(fail)return 0;
        memcpy(data,from,n);++writes;return length=n;
    }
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
namespace services {static bool dates(){return true;}}
namespace boxCalendar {
static bool available(int id){return boxSound::availableSound(id);}
static bool advance(int32_t){return false;}
static void notify(uint32_t){}
#define CAL_API
#include "../../plugins/calendar/ring.h"
#undef CAL_API
}
namespace snd=boxSound;
namespace ap=alarmPlan;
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
// 模拟一次断电，保留存档和音频分区，清除运行状态与已使用页的 RAM 索引。
static void reboot(Preferences &prefs){
    snd::stop();speakerDriver::disable();
    snd::plan=snd::Program{};snd::hidden=0;boxPower::enabled=false;
    boxFiles::ready=boxFiles::empty=false;boxFiles::present=0;boxFiles::upload=nullptr;
    memset(boxFiles::used,0,sizeof(boxFiles::used));
    snd::restore(prefs,true);
}
static void setAlarm(unsigned slot,unsigned minute,unsigned repeat,unsigned seconds,unsigned clip,bool on=true){
    ap::Entry e;
    e.minute=minute;e.seconds=seconds;e.clip=clip;e.repeat=repeat;e.enabled=on;
    assert(boxCalendar::alarm(slot,e.pack(),snd::alarms.rev));
    const auto &saved=snd::alarms.rows[slot];
    assert(saved.used&&saved.pack()==e.pack());
}
static void removeAlarm(unsigned slot){
    assert(boxCalendar::alarm(slot,0,snd::alarms.rev));
    assert(!snd::alarms.rows[slot].used);
}
static void commands(){
    Preferences prefs;
    reboot(prefs);
    assert(!snd::alarms.enabled()&&!snd::clockDirty&&snd::alarms.rows[0].repeat==ap::Workday);
    struct Request {uint32_t a,b,c;char name[33];bool alarmNamed,alarmRadioSet;uint32_t alarmRadio;} q={};
    const char *bad[]={
        "", "-1\n1\ndel","8\n1\ndel","0\n0\ndel","0\n2147483648\ndel","0\n1\ndel\n",
        "0\n1\n1440\n1\n30\n0\n1","0\n1\n1\n3\n30\n0\n1","0\n1\n1\n1\n0\n0\n1",
        "0\n1\n1\n1\n301\n0\n1","0\n1\n1\n1\n30\n35\n1","0\n1\n1\n1\n30\n0\n2",
        "0\n1\n1\n1\n30\n0","0\n1\n1\n1\n30\n0\n1x","0\n1\n1\n1\n30\n0\n1\n"
    };
    for(const char *text:bad)assert(!ap::parse(text,q));
    assert(ap::parse("7\n2147483647\n1439\n2\n300\n30\n1",q));
    assert(q.a==7&&q.c==0x7fffffffu&&ap::Entry::unpack(q.b).minute==1439);
    assert(!boxCalendar::alarm(q.a,q.b,1)); // 尚未上传第 20 份音频。
    assert(ap::parse("0\n1\n0\n0\n1\n0\n0",q)&&q.b);
    assert(!boxCalendar::alarm(ap::limit,q.b,q.c)&&!boxCalendar::alarm(0,0,1));
    assert(!boxCalendar::alarm(0,q.b|0x80000000u,1)&&!boxCalendar::alarm(0,1,1));
    assert(!snd::clockDirty&&snd::alarms.rev==1);
    assert(boxCalendar::alarm(q.a,q.b,q.c));
    assert(!boxCalendar::alarm(0,0,q.c)); // 另一个浏览器编辑后拒绝旧页面的删除请求。
    assert(ap::parse("0\n2\ndel",q)&&!q.b&&boxCalendar::alarm(q.a,q.b,q.c));
    for(unsigned n=0;n<ap::limit;++n)setAlarm(n,100+n,n%3,30,n,n%2==0);
    const auto prev=snd::alarms.rows[2].pack();
    const auto revision=snd::alarms.rev;
    setAlarm(1,820,ap::Daily,120,6);
    assert(snd::alarms.rev==revision+1&&snd::alarms.rows[2].pack()==prev);
    setAlarm(1,820,ap::Daily,120,6);
    assert(snd::alarms.rev==revision+1); // 重复提交同一份编辑无副作用。
    setAlarm(1,820,ap::Daily,120,6,false);
    assert(!snd::alarms.rows[1].enabled&&snd::alarms.rows[2].enabled);
    removeAlarm(1);
    assert(snd::alarms.rows[2].pack()==prev&&snd::alarms.rows[7].used);
    prefs.fail=true;
    assert(!snd::persist(prefs)&&snd::clockDirty&&!prefs.writes);
    prefs.fail=false;
    const auto book=snd::alarms;
    assert(snd::persist(prefs)&&!snd::clockDirty&&prefs.writes==1);
    assert(snd::persist(prefs)&&prefs.writes==1);
    reboot(prefs);
    assert(!memcmp(&book,&snd::alarms,sizeof(book)));
    assert(prefs.length==104);
    assert(boxCalendar::alarm(7,book.rows[7].pack(),snd::alarms.rev,"晨间新闻"));
    assert(snd::persist(prefs)&&prefs.length==368);reboot(prefs);
    assert(!strcmp(snd::alarms.names[7],"晨间新闻")&&!snd::alarms.radios[7]);
    const uint32_t radio=0xfedcba98u;
    assert(boxCalendar::alarm(7,book.rows[7].pack(),snd::alarms.rev,nullptr,&radio));
    prefs.fail=true;assert(!snd::persist(prefs)&&prefs.length==368&&snd::clockDirty);
    prefs.fail=false;assert(snd::persist(prefs)&&prefs.length==400);reboot(prefs);
    assert(snd::alarms.radios[7]==radio&&!strcmp(snd::alarms.names[7],"晨间新闻"));
    assert(snd::alarms.rows[7].clip==book.rows[7].clip&&snd::alarms.rows[7].used);
    prefs.data[0]=0; // 无效版本只恢复旧键的兼容闹钟。
    reboot(prefs);
    assert(snd::alarms.rows[0].repeat==ap::Daily&&!snd::alarms.rows[7].used&&snd::clockDirty);
    prefs.length=0;
    prefs.alarm=(1ull<<38)|(420ull<<13)|(30ull<<24)|(10ull<<33);
    reboot(prefs);
    assert(!snd::alarms.rows[0].used&&!snd::alarms.uses(10)); // 未启用的出厂默认值不占槽。
    prefs.alarm=(1ull<<38)|(1ull<<11)|(1ull<<12)|(485ull<<13)|(45ull<<24)|(9ull<<33);
    reboot(prefs);
    const auto &migrated=snd::alarms.rows[0];
    assert(snd::clockDirty&&migrated.used&&migrated.enabled&&migrated.repeat==ap::Daily);
    assert(migrated.minute==485&&migrated.seconds==45&&migrated.clip==snd::Woodbell&&boxPower::enabled);
    assert(snd::persist(prefs));reboot(prefs);
    assert(!snd::clockDirty&&migrated.enabled&&migrated.clip==snd::Woodbell&&boxPower::enabled);
}
// 本地时间按初始时区 UTC+8，从 2026 年 1 月 1 日 00:00 起算。
static void at(int day,int minute){
    utc=1767225600-8*3600+(day-1)*86400+minute*60;
    snd::tick(now+=17);
}
static void soundReferences(){
    Preferences prefs;
    reboot(prefs);utc=0;
    struct Request {uint32_t a,b,c;char name[33];bool alarmNamed,alarmRadioSet;uint32_t alarmRadio;} q={};
    // 第 28 位扩展，不与旧版的重复模式、开关混用。
    for(unsigned clip=0;clip<=ap::silentClip;++clip){
        char text[80];
        sprintf(text,"0\n%u\n421\n2\n3\n%u\n1",snd::alarms.rev,clip);
        assert(ap::parse(text,q));
        const auto entry=ap::Entry::unpack(q.b);
        assert(entry.clip==clip&&entry.enabled&&entry.repeat==ap::Daily&&entry.pack()==q.b);
        if(clip<31)assert(q.b==(421u|(3u<<11)|(clip<<20)|(2u<<25)|(1u<<27)));
        if(clip>=snd::Birds){
            assert(boxCalendar::alarm(q.a,q.b,q.c));
            if(clip!=ap::silentClip)assert(!snd::command(9,clip)); // 引用保护也覆盖环境音。
            assert(snd::persist(prefs));reboot(prefs);
            assert(snd::alarms.rows[0].clip==clip&&!snd::sceneHidden&&!snd::clockDirty);
        }
    }
    assert(!snd::start(ap::silentClip,false,3));
    assert(snd::command(9,snd::Birds));
    ap::Entry hidden;hidden.clip=snd::Birds;
    assert(!boxCalendar::alarm(1,hidden.pack(),snd::alarms.rev));
    assert(snd::command(10,snd::Birds));
    setAlarm(1,430,ap::Daily,2,snd::Express);
    static uint16_t panel[240*240]={};
    assert(!boxCalendar::drawSilentAlarm(panel));
    assert(snd::command(snd::Enable,1)&&snd::command(snd::Mask,1u<<snd::Bubbles));
    assert(snd::command(snd::Minutes,0)&&snd::command(snd::Timer,1));
    at(1,420);
    assert(snd::timed&&snd::track==snd::Bubbles);
    at(1,421);
    assert(snd::silentAlarm()&&!snd::audibleAlarm()&&speakerDriver::playing()&&snd::track==snd::Bubbles);
    assert(boxCalendar::drawSilentAlarm(panel)&&panel[12*240+74]!=0);
    drain();snd::tick(++now); // 静音提醒不会暂停歌单，也不会关掉零间隔定时。
    assert(snd::silentAlarm()&&snd::plan.timer&&snd::timed&&snd::track==snd::Bubbles);
    assert(snd::press(0)&&!snd::isRinging()&&!snd::replays.scheduled&&snd::plan.timer);
    assert(speakerDriver::playing()&&snd::track==snd::Bubbles&&snd::command(snd::Stop,0));
    at(1,430);
    assert(snd::audibleAlarm()&&snd::track==snd::Express&&speakerDriver::playing());
    assert(speakerDriver::detail::snapshot().duration==32000&&snd::press(0));
    at(2,421);
    for(unsigned n=0;n<ap::maxRings;++n){
        assert(snd::silentAlarm()&&!speakerDriver::playing()&&snd::replays.played[0]==n+1);
        snd::tick(now+=3000);
        assert(!snd::isRinging()&&!boxCalendar::drawSilentAlarm(panel));
        snd::tick(now+=ap::intervalMs-3000);
    }
    assert(!snd::isRinging()&&!snd::replays.scheduled);
    puts("PASS legacy words, scene and silent alarms, protected deletion, overlay, playlist continuity and retries");
}
static void calendar(){
    Preferences prefs;
    reboot(prefs);utc=0;
    setAlarm(0,0,ap::Once,2,snd::Cat);
    setAlarm(2,420,ap::Daily,1,snd::Dog);
    setAlarm(6,480,ap::Workday,30,snd::Woodbell);
    const auto &once=snd::alarms.rows[0];
    snd::tick(now+=17);
    assert(once.day<0&&once.enabled&&!snd::isRinging()&&!snd::calendar.year);
    at(0,1439);
    assert(snd::calendar.year==2025&&once.day>0&&snd::persist(prefs));
    reboot(prefs);at(1,0);
    assert(snd::calendar.year==2026&&snd::ringing==0&&!once.enabled&&snd::track==snd::Cat);
    snd::Status info={};snd::capture(info);
    assert(info.synced&&info.year==2026&&info.active==0&&info.clocks.enabled()&&!info.clocks.rows[0].enabled);
    assert(!snd::plan.enabled&&snd::press(0)&&snd::persist(prefs));
    reboot(prefs);at(1,0);
    assert(!once.enabled&&!snd::isRinging());
    setAlarm(0,0,ap::Once,3,snd::Cat); // 当前分钟再开启，约到次日。
    assert(once.day==snd::calendar.minute/1440+1);
    at(1,420);assert(snd::ringing==2&&snd::press(0));
    setAlarm(2,420,ap::Daily,15,snd::Cat);
    assert(snd::persist(prefs));
    reboot(prefs);at(1,420);
    assert(!snd::isRinging()); // 只改铃声或时长，重启后同一分钟也不重响。
    at(1,419);at(1,420);assert(!snd::isRinging());
    at(1,480);assert(!snd::isRinging()&&!snd::calendar.work); // 元旦周四放假。
    reboot(prefs);at(2,1);
    assert(!snd::isRinging()&&!once.enabled); // 断电错过的一次性闹钟不补响。
    at(2,420);assert(snd::ringing==2&&snd::track==snd::Cat&&snd::press(0));
    at(4,480);assert(snd::calendar.work&&snd::ringing==6); // 1 月 4 日周日补班。
    assert(snd::press(0));at(4,480);assert(!snd::isRinging());
    at(5,480);assert(snd::ringing==6&&snd::press(0)); // 普通周一。
    at(10,480);assert(!snd::isRinging()&&!snd::calendar.work);
    setAlarm(0,481,ap::Once,3,snd::Cat);
    quiet::state.blockAlarm=true;at(10,481);
    assert(!snd::isRinging()&&!once.enabled);
    quiet::state.blockAlarm=false;at(10,481);
    assert(!snd::isRinging());
}
static void muted(){
    Preferences prefs;
    reboot(prefs);at(11,419);
    assert(!snd::plan.enabled&&snd::command(snd::Volume,0));
    assert(!snd::command(snd::Volume,101)&&!snd::command(snd::Volume,~0u));
    setAlarm(0,420,ap::Daily,1,snd::Cat);
    assert(snd::persist(prefs));
    reboot(prefs);at(11,419);at(11,420);
    assert(!snd::plan.volume&&!snd::plan.enabled&&snd::isRinging());
    drain();assert(output&&!peak);
    assert(snd::press(0)&&snd::command(snd::Volume,1));
    at(12,420);assert(snd::isRinging());
    drain();assert(output&&peak);
    assert(snd::press(0));
}
static void simultaneous(){
    Preferences prefs;
    reboot(prefs);at(11,419);
    setAlarm(5,420,ap::Daily,2,snd::Cat);
    setAlarm(3,420,ap::Once,4,snd::Dog);
    setAlarm(1,420,ap::Daily,1,snd::Hen);
    at(11,420);
    assert(snd::ringing==1&&snd::waiting==((1u<<3)|(1u<<5))&&!snd::alarms.rows[3].enabled);
    assert(!snd::command(9,snd::Dog)); // 未启用的条目也保留铃声引用。
    snd::tick(now+=999);assert(snd::ringing==1);
    snd::tick(now+=1);assert(snd::ringing==3&&snd::track==snd::Dog);
    snd::tick(now+=4000);assert(snd::ringing==5&&snd::track==snd::Cat);
    snd::tick(now+=2000);assert(!snd::isRinging()&&!snd::waiting);
    at(12,420);assert(snd::ringing==1&&snd::waiting&&snd::press(0));
    at(12,420);assert(!snd::isRinging()&&!snd::waiting);
    at(13,420);assert(snd::ringing==1&&snd::waiting&&snd::command(snd::Stop,0));
    at(13,420);assert(!snd::isRinging()&&!snd::waiting);
    at(14,420);assert(snd::ringing==1&&snd::waiting);
    removeAlarm(5);assert(!snd::waiting&&snd::ringing==1);
    removeAlarm(1);assert(!snd::isRinging()&&!speakerDriver::playing());
    removeAlarm(3);assert(snd::command(9,snd::Dog));
}
// 每条日程只触发一轮，首次与两次重响分别在 0、10、20 分钟开始。
static void reminders(){
    constexpr uint32_t gap=600000u;
    Preferences prefs;
    reboot(prefs);at(10,1437);
    setAlarm(4,1438,ap::Once,30,snd::Cat);
    now=0xfffff000u;
    at(10,1438);
    const uint32_t initial=now;
    assert(snd::ringing==4&&!snd::alarms.rows[4].enabled);
    assert(snd::persist(prefs));
    const unsigned writes=prefs.writes;
    snd::Status status={};
    for(unsigned i=0;i<3;++i){
        snd::capture(status);
        assert(status.active==4&&status.played[4]==i+1&&snd::track==snd::Cat);
        snd::tick(now+=29999);
        assert(snd::isRinging());
        snd::tick(++now);
        assert(!snd::isRinging()&&!speakerDriver::playing());
        snd::capture(status);
        if(i<2)assert(status.played[4]==i+1&&status.retryMinutes[4]==10);
        else assert(!status.played[4]&&!status.retryMinutes[4]);
        utc+=600;
        snd::tick(now=initial+gap*(i+1)-1);
        assert(!snd::isRinging());
        snd::tick(now+=i==0?28:1); // 第二次晚 27 ms 执行，第三次仍应在首响后 20 分钟。
    }
    assert(!snd::isRinging()&&!snd::replays.scheduled&&!snd::waiting);
    assert(snd::persist(prefs)&&prefs.writes==writes);
    // 独立取消等待中的一条，保留同一分钟其他条目和原本的每日开关。
    reboot(prefs);at(11,419);
    setAlarm(0,420,ap::Daily,1,snd::Cat);
    setAlarm(5,420,ap::Workday,1,snd::Dog);
    at(12,420);assert(snd::ringing==0&&snd::waiting==(1u<<5));
    snd::tick(now+=1000);assert(snd::ringing==5);
    snd::tick(now+=1000);assert(!snd::isRinging()&&snd::replays.scheduled==33);
    struct Request {uint32_t a,b,c;char name[33];bool alarmNamed,alarmRadioSet;uint32_t alarmRadio;} q={};
    assert(ap::parse("0\n1\ndismiss",q)&&!q.a&&q.b==ap::dismiss&&q.c==1);
    assert(!ap::parse("0\n1\ndismiss\n",q));
    assert(!boxCalendar::alarm(0,ap::dismiss,snd::alarms.rev-1));
    assert(boxCalendar::alarm(0,ap::dismiss,snd::alarms.rev));
    assert(!boxCalendar::alarm(0,ap::dismiss,snd::alarms.rev));
    assert(snd::alarms.rows[0].enabled&&snd::replays.scheduled==32);
    snd::tick(now+=gap-2000);assert(!snd::isRinging());
    snd::tick(now+=1000);assert(snd::ringing==5&&snd::replays.played[5]==2);
    assert(snd::command(snd::Stop,0));
    snd::tick(now+=gap);assert(!snd::isRinging());
    // 不同时间相互独立。按键在间歇可停止最近一轮，不误取消另一条。
    setAlarm(5,421,ap::Daily,1,snd::Dog);
    at(13,420);snd::tick(now+=1000);
    now+=59000;at(13,421);snd::tick(now+=1000);
    assert(snd::replays.scheduled==33&&snd::press(0)&&snd::replays.scheduled==32);
    snd::tick(now+=gap);assert(snd::ringing==5);
    assert(snd::press(40)&&!snd::replays.scheduled&&!snd::press(0));
    // 关闹钟、重新编辑、删除或重启都不留下旧的重响。
    at(14,420);snd::tick(now+=1000);
    setAlarm(0,420,ap::Daily,1,snd::Cat,false);
    assert(!snd::replays.scheduled);
    at(14,421);snd::tick(now+=1000);
    setAlarm(5,422,ap::Daily,1,snd::Dog);
    assert(!snd::replays.scheduled);
    at(14,422);snd::tick(now+=1000);
    removeAlarm(5);assert(!snd::replays.scheduled);
    setAlarm(1,423,ap::Daily,1,snd::Hen);
    at(14,423);snd::tick(now+=1000);
    assert(snd::replays.scheduled&&snd::persist(prefs));
    reboot(prefs);snd::tick(now+=gap);assert(!snd::isRinging()&&!snd::replays.scheduled);
    // 声效试听、停止普通声音不应取消重响。免打扰禁止闹铃时，余下两次也不补响。
    at(15,423);snd::tick(now+=1000);
    assert(snd::command(snd::Enable,1)&&snd::command(snd::Play,snd::Dog)&&snd::press(0));
    assert(snd::replays.scheduled==2);
    quiet::state.blockAlarm=true;snd::tick(now+=10);
    assert(!snd::replays.scheduled);
    quiet::state={};snd::tick(now+=gap);
    assert(!snd::isRinging());
    // 首响和另一条的重响相遇，先响新闹钟，停止新闹钟不影响旧轮次。
    setAlarm(2,433,ap::Daily,1,snd::Cat);
    at(16,423);snd::tick(now+=1000);
    now+=gap-1017;at(16,433);
    assert(snd::ringing==2&&snd::waiting==2&&snd::command(snd::Stop,0));
    snd::tick(++now);assert(snd::ringing==1&&snd::replays.played[1]==2);
    snd::tick(now+=1000);assert(snd::replays.scheduled==2&&!snd::isRinging());
    assert(snd::command(snd::Stop,0)&&!snd::replays.scheduled);
    puts("PASS alarm retries 0/10/20, rollover, midnight, queue, edits, DND and dismiss");
}
// 默认生成 MPEG-1 Layer III 空帧。可额外传入已去标签、有信号的本地 MP3 检查解码输出。
static void nativeAudio(const char *file){
    flashMock::reset();
    Preferences prefs;
    reboot(prefs);
    assert(snd::command(snd::Enable,1));
    static uint8_t data[64+boxFiles::maxBytes];
    strcpy(reinterpret_cast<char*>(data),"MP3-test");
    uint8_t *raw=data+64;
    unsigned bytes=417*15;
    if(file){
        FILE *fp=fopen(file,"rb");
        assert(fp);bytes=unsigned(fread(raw,1,boxFiles::maxBytes,fp));assert(fgetc(fp)==EOF);fclose(fp);
    }else{
        memset(raw,0,bytes);
        for(unsigned i=0;i<bytes;i+=417){raw[i]=255;raw[i+1]=0xfb;raw[i+2]=0x90;}
    }
    boxMp3::Info info;
    assert(!boxMp3::inspect(raw,nullptr,bytes-1,info));
    raw[1]^=2;
    assert(!boxMp3::inspect(raw,nullptr,bytes,info));
    raw[1]^=2;
    assert(boxMp3::inspect(raw,nullptr,bytes,info));
    expectedRate=int(info.rate);
    const unsigned before=boxFiles::available();
    assert(boxFiles::begin(data,bytes,true));
    int result;
    do{result=snd::uploadStep();}while(!result);
    boxFiles::upload=nullptr;
    assert(result==1&&!(snd::plan.mask&(1u<<snd::Custom)));
    assert(snd::persist(prefs));
    reboot(prefs);
    snd::Status status={};snd::capture(status);
    assert(status.mp3==(1u<<snd::Custom)&&status.user[0].bytes==bytes);
    assert(snd::command(snd::Play,snd::Custom));
    drain();
    assert(!speakerDriver::failed()&&boxMp3::decodedRate==info.rate);
    assert(boxMp3::decodedFrames*(info.rate>24000?1152:576)==info.samples);
    assert(file?peak>0:peak==0);
    printf("PASS MP3 %u Hz, %u frames, peak %u, %u bytes\n",info.rate,boxMp3::decodedFrames,peak,bytes);
    assert(snd::start(snd::Custom,false,2));drain();
    assert(!speakerDriver::failed()&&output>=2*info.rate);
    assert(snd::command(snd::Play,snd::Custom)&&snd::press(0));
    assert(snd::command(9,snd::Custom)&&boxFiles::available()==before);
    expectedRate=32000;
}
int main(int argc,char **argv){
    flashMock::reset();
    commands();calendar();simultaneous();reminders();muted();soundReferences();
    now=0;utc=0;
    Preferences prefs;
    reboot(prefs);
    const auto &first=snd::alarms.rows[0];
    static_assert(snd::Woodbell==9&&snd::Candle==10&&snd::Custom==11,"preserve existing clip IDs");
    assert(first.seconds==30&&!first.enabled&&!snd::plan.enabled&&first.clip==10);
    assert(snd::exists(9)&&(snd::plan.mask&(1u<<9)));
    // 老存档中已开启的闹钟绑定了停用的 9 号。保留时间与时长，关掉闹钟，不替用户换铃开播。
    snd::Program old;
    old.enabled=old.timer=true;
    old.mask=(1u<<9)|(1u<<10)|(1u<<4);
    prefs.playlist=old.pack();
    prefs.alarm=(1ull<<12)|(480ull<<13)|(30ull<<24)|(9ull<<33);
    snd::restore(prefs,true);
    assert(first.used&&!first.enabled&&first.clip==10&&first.minute==480&&first.seconds==30);
    assert(first.repeat==ap::Daily&&snd::clockDirty);
    assert(snd::plan.enabled&&snd::plan.timer&&snd::plan.mask==((1u<<10)|(1u<<4)));
    assert(snd::command(6,9)&&snd::command(9,9)&&snd::command(10,9));
    assert(snd::command(4,1u<<9)&&snd::command(4,old.mask)&&!speakerDriver::playing());
    // 如果歌单只剩这一条，升级后清空歌单，同时停掉定时。
    old.mask=1u<<9;
    prefs.playlist=old.pack();
    snd::restore(prefs,true);
    assert(!snd::plan.mask&&!snd::plan.timer&&!first.enabled&&snd::exists(9));
    assert(snd::command(0,0)&&snd::command(4,snd::visible()));
    assert(!snd::command(13,1440)&&!snd::command(14,0)&&!snd::command(14,301));
    assert(!snd::command(15,31)&&!snd::command(15,11));
    assert(snd::command(13,480)&&snd::command(12,1));
    snd::tick(100);
    assert(!speakerDriver::playing());
    now=0xffffff00u;
    utc=1704067200; // UTC 零点，默认当地时间 08:00
    snd::tick(now);
    assert(snd::isRinging()&&speakerDriver::detail::snapshot().duration==480000);
    assert(!snd::command(9,snd::Candle));
    assert(snd::press(0)&&!snd::press(0));
    snd::tick(now+=250);
    assert(!snd::isRinging()&&!speakerDriver::playing()&&first.enabled);
    {
        assert(snd::command(15,snd::Candle));
        utc+=86400;
        snd::tick(now+=1000);
        assert(snd::isRinging());
        drain(); // 短音频持续循环 30 秒
        assert(output==30*32000+22*256&&peak>500*256);
        snd::tick(now+=30000);
        assert(!snd::isRinging());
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
    assert(!snd::command(18,8)&&!speakerDriver::playing()); // 已移除的编号不能触发播放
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
    const unsigned prior=snd::plan.mask,available=boxFiles::available();
    assert(boxFiles::begin(body,65535));
    flashMock::failWrite=true;
    assert(snd::uploadStep()==-1&&snd::plan.mask==prior&&!snd::exists(11));
    flashMock::failWrite=false;boxFiles::upload=nullptr;
    assert(boxFiles::available()==available&&boxFiles::begin(body,65535));
    int result=0;
    while(!result){
        assert(snd::plan.mask==prior);
        result=snd::uploadStep();
    }
    boxFiles::upload=nullptr;
    assert(result==1&&snd::plan.mask==prior&&available==boxFiles::available()+65536);
    assert(snd::command(4,prior|(1u<<11))); // 在当前玩法手动选入歌单。
    assert(snd::command(15,11)&&!snd::command(9,11));
    setAlarm(6,755,ap::Workday,90,11,false);
    assert(snd::persist(prefs));reboot(prefs);
    assert(snd::plan.mask==(prior|(1u<<11))&&snd::exists(11)&&snd::alarms.rows[6].clip==11);
    utc+=86400;
    assert(snd::command(14,2));
    snd::tick(now=0xffffff00u);
    assert(snd::isRinging());
    snd::tick(now+=1999);
    assert(snd::isRinging());
    snd::tick(now+=1);
    assert(!snd::isRinging());
    assert(snd::command(6,11));
    drain();
    assert(output==65536*2+22*256&&peak>500*256);
    assert(snd::command(15,3)&&!snd::command(9,11)); // 第七格仍引用同一条用户铃声。
    removeAlarm(6);
    assert(snd::command(9,11)&&!snd::command(6,11)&&snd::plan.mask==prior);
    assert(boxFiles::available()==available);
    // 检查真实的命令路径，使用模拟 I²S，无物理扬声器。
    assert(snd::command(0,0)&&snd::command(4,0)&&snd::command(5,0));
    assert(!snd::command(16,1)&&!snd::command(17,1));
    assert(snd::command(4,0x405)&&!snd::command(16,1)); // 0、2、10
    assert(snd::command(0,1)&&snd::command(1,1)&&snd::command(16,1));
    assert(snd::running&&snd::track==0);
    assert(snd::command(17,0)&&snd::track==10&&snd::running);
    drain();snd::tick(now+=900000u);
    assert(snd::track<0&&snd::running&&snd::plan.wait(now,true)==300);
    snd::tick(now+=299999);assert(!speakerDriver::playing());
    snd::tick(++now);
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
    assert(snd::isRinging()&&snd::track==3&&!snd::running);
    assert(!snd::command(16,1)&&!snd::command(17,1));
    assert(snd::command(4,0)&&speakerDriver::playing()&&snd::press(0));
    assert(!snd::isRinging()&&!snd::running);
    // 开启跟随前按键只操作画面。播放期间不抢占，按下消音后才能开始下一声。
    assert(snd::command(4,(1u<<snd::Hen)|(1u<<snd::Bubbles)));
    snd::manualEvent();assert(!speakerDriver::playing());
    assert(snd::command(snd::Linked,1)&&snd::command(18,7));
    const unsigned selected[]={snd::Bubbles,snd::Hen,snd::Birds,snd::Grill,snd::Express,snd::Bubbles};
    for(unsigned id:selected){
        snd::manualEvent();
        assert(speakerDriver::playing()&&unsigned(snd::track)==id);
        snd::manualEvent();
        assert(unsigned(snd::track)==id);
        assert(snd::press(0)&&!speakerDriver::playing()&&!snd::press(0));
    }
    assert(snd::command(4,0)&&snd::command(18,1));
    assert(snd::command(9,snd::Birds)&&!snd::plan.playlist());
    assert(!snd::command(18,1)&&!snd::command(snd::Play,snd::Birds));
    snd::manualEvent();assert(!speakerDriver::playing());
    assert(snd::persist(prefs));reboot(prefs);
    assert(snd::sceneHidden==1&&snd::command(10,snd::Birds));
    assert(snd::command(18,3)&&snd::command(snd::Minutes,0));
    assert(snd::command(snd::Timer,1));snd::tick(now);
    assert(snd::track==snd::Birds&&snd::timed);drain();snd::tick(++now);
    assert(snd::track==snd::Grill&&snd::timed);
    assert(snd::command(snd::Stop,0)&&!snd::plan.timer);
    snd::tick(++now);assert(!speakerDriver::playing());
    assert(snd::command(snd::Enable,0));
    snd::manualEvent();assert(!speakerDriver::playing());
    const auto playlistBefore=snd::plan.playlist();
    assert(snd::command(snd::Volume,29));
    assert(snd::command(19,4)&&snd::preview&&speakerDriver::playing()&&!snd::plan.enabled);
    assert(snd::command(20,5)&&speakerDriver::playing());
    assert(snd::command(20,4)&&!snd::preview&&!speakerDriver::playing());
    assert(snd::command(19,snd::Birds));drain();snd::tick(++now);
    assert(!snd::preview&&!speakerDriver::playing()&&!snd::plan.enabled&&!snd::plan.timer);
    assert(snd::plan.playlist()==playlistBefore&&!snd::command(19,999));
    assert(snd::command(snd::Volume,0)&&!snd::command(19,4));
    assert(snd::command(snd::Volume,29));
    // 进入免打扰立即结束普通音效。被禁止的闹钟当日不补响，次日允许豁免。
    assert(snd::command(0,1)&&snd::command(6,4)&&speakerDriver::playing());
    quiet::state.mute=quiet::state.blockAlarm=true;
    utc+=86400;snd::tick(now+=5000);
    assert(!snd::isRinging()&&!speakerDriver::playing()&&!snd::command(6,4));
    assert(!snd::command(19,4));
    quiet::state.blockAlarm=false;snd::tick(now+=100);
    assert(!snd::isRinging()&&!speakerDriver::playing());
    utc+=86400;snd::tick(now+=5000);
    assert(snd::isRinging()&&speakerDriver::playing());
    quiet::state.blockAlarm=true;snd::tick(now+=100);
    assert(!snd::isRinging()&&!speakerDriver::playing());
    quiet::state={};
    snd::Program test;
    assert(test.update(0,1,0)&&test.update(4,1u<<30,0)&&test.update(1,1,0));
    assert(test.restore(test.pack(),0)&&test.next(300000,0)==30);
    nativeAudio(nullptr);
    for(int i=1;i<argc;++i)nativeAudio(argv[i]);
    puts("PASS multi-alarm, migration, edits, clock sync, exceptions, daily/once, queue, DND, custom audio and playlist");
}
