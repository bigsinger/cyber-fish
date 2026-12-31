// 使用和固件相同的日历调度器，只有时钟、音频驱动、网络任务和闪存使用替身。
#include "calendar-native/host.h"
namespace boxRadio {
static std::atomic<unsigned> selection{1},dismissed{0},decoded{0};
static std::atomic<bool> pending{false};
static void stop(){playing=false;++selection;}
static bool schedule(unsigned ref,bool,unsigned &ticket){
    if(ref!=UINT32_MAX)return false;
    stop();playing=true;ticket=selection.load();decoded=0;
    return true;
}
}
namespace boxSound {
static void stopAudio(){running=speakerDriver::output=false;}
}
#include "../../src/calendarstream.h"
#include "../../plugins/calendar/calendar.h"
namespace c=boxCalendar;
namespace s=boxSound;
namespace r=boxRadio;
namespace a=calendarAudio;
static bool tick(uint32_t n){uptime=n;return c::tick(n);}
static void arm(unsigned clip=4,unsigned ref=UINT32_MAX){
    auto &entry=s::alarms.rows[0];
    entry.used=1;entry.seconds=10;entry.clip=clip;s::alarms.radios[0]=ref;
    s::waiting=1;s::replays.begin(1);s::rings.clear();
    assert(tick(1000)&&s::isRinging()&&!s::silentAlarm());
}
int main(){
    assert(c::init(true));
    arm();
    assert(tick(8999)&&s::rings.empty());
    assert(tick(9000)&&!r::playing&&s::rings.back()==4);
    assert(!tick(19000)&&!s::isRinging());
    arm(alarmPlan::silentClip,17); // 地址变化，不能转播其他台
    assert(s::rings.back()==s::Woodbell&&!r::playing);
    assert(!tick(12000));
    arm();
    r::decoded=1;assert(tick(8000)); // 首帧才开始计算十秒
    r::decoded=100;assert(tick(15000)&&s::rings.empty());
    r::decoded=105;assert(tick(17999));assert(!tick(18000)&&!r::playing);
    arm();r::decoded=2;assert(tick(1100));assert(tick(3100));
    assert(!r::playing&&s::rings.back()==4&&s::ringUntil==11100);
    assert(!tick(11100));
    arm();r::dismissed.store(r::selection.load());r::stop();
    assert(!tick(2000)&&!s::isRinging()&&!s::replays.scheduled&&s::rings.empty());
    arm();quiet::state.blockAlarm=true;assert(!tick(1001));
    quiet::state.blockAlarm=false;services::radioOn=false;
    arm();assert(!r::playing&&s::rings.back()==4);assert(!tick(11001));
    services::radioOn=true;
    auto &t=*c::live;
    t.cfg.radios[c::Events]=UINT32_MAX;t.cfg.clips[c::Events]=5;
    c::add("测试",c::Events);c::announce=true;
    assert(tick(0xfffffe00)&&r::playing);
    assert(!tick(0xfffffe00u+8001)&&s::tones.back()==5&&!r::playing);
    c::announce=true;assert(tick(10000));
    r::decoded=5;assert(tick(12000));r::decoded=40;assert(tick(71000)&&r::playing);
    assert(!tick(72000)&&!r::playing&&s::tones.size()==1);
    c::announce=true;assert(tick(80000));
    quiet::state.mute=true;assert(!tick(80001)&&!r::playing);
    assert(c::init(false));
    puts("calendar stream ok");
}
