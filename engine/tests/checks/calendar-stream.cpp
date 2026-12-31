// 使用和固件相同的日历调度器，只有时钟、音频驱动、网络任务和闪存使用替身。
#define CYBERBOX_CALENDAR_STREAM 1
namespace calendarAudio {static void cancel();}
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
    assert(s::replays.next[0]==609000);
    assert(!tick(19000)&&!s::isRinging());
    arm(alarmPlan::silentClip,17); // 地址变化，不能转播其他台
    assert(s::rings.back()==s::Woodbell&&!r::playing);
    assert(!tick(12000));
    arm();
    const auto ticket=r::selection.load();
    r::decoded=1;assert(tick(8000));
    // 另一槽的旧铃声等待重响，不能抢走直播。自身也不能定时重新连接。
    s::replays.begin(2);s::replays.started(1,8000,false);
    for(unsigned t=9000;t<=1209000;t+=1000){
        ++r::decoded;
        assert(tick(t)&&r::playing&&r::selection.load()==ticket&&s::ringing==0);
    }
    assert(!s::waiting&&!s::replays.scheduled&&!s::replays.played[1]&&s::rings.empty());
    assert(tick(1210999)&&r::playing);
    // 收听超过 20 分钟后断流，备用铃声仍完整响十秒，后续最多重响两次。
    const unsigned failAt=1211000;
    assert(tick(failAt)&&!r::playing&&s::rings.back()==4&&s::ringUntil==failAt+10000);
    assert(!tick(failAt+10000));
    services::radioOn=false;
    for(unsigned i=1;i<=2;++i){
        const unsigned next=failAt+i*alarmPlan::intervalMs;
        assert(s::replays.next[0]==next&&!tick(next-1));
        assert(tick(next)&&s::rings.size()==i+1&&s::ringing==0);
        assert(!tick(next+10000));
    }
    assert(!s::replays.scheduled&&!s::replays.played[0]);
    services::radioOn=true;
    arm();r::dismissed.store(r::selection.load());r::stop();
    assert(!tick(2000)&&!s::isRinging()&&!s::replays.scheduled&&s::rings.empty());
    arm();s::stop();
    assert(!tick(2000)&&!r::playing&&!s::replays.played[0]&&s::rings.empty());
    arm();assert(c::alarm(0,alarmPlan::dismiss,s::alarms.rev));
    assert(!tick(2000)&&!r::playing&&!s::replays.played[0]&&s::rings.empty());
    arm();quiet::state.blockAlarm=true;assert(!tick(1001));
    assert(!s::replays.played[0]&&!r::playing&&!s::isRinging());
    quiet::state.blockAlarm=false;
    // millis 回绕时仍可持续收听，备用铃声照常支持最大 300 秒。
    s::alarms.rows[0].seconds=300;
    s::waiting=1;s::replays.begin(1);
    assert(tick(0xfffff000u)&&r::playing);
    r::decoded=7;assert(tick(0xffffff00u));
    r::decoded=9;assert(tick(305000)&&r::playing);
    assert(tick(307000)&&!r::playing&&s::ringUntil==607000);
    assert(tick(606999)&&!tick(607000));
    services::radioOn=false;
    arm();assert(!r::playing&&s::rings.back()==4);assert(!tick(11001));
    services::radioOn=true;
    // 同一分钟先响本地闹钟，再播放首个电台。下一分钟有新闹钟时直接接管。
    s::mockMinute=29000000;
    for(unsigned i=0;i<4;++i){
        auto &e=s::alarms.rows[i];
        e.used=e.enabled=1;e.repeat=alarmPlan::Daily;e.minute=(s::mockMinute+(i==3))%1440;
        e.clip=4;e.seconds=1;s::alarms.radios[i]=(i%2==0)?UINT32_MAX:0;
    }
    assert(tick(20000)&&s::ringing==1&&!r::playing);
    assert(tick(21000)&&s::ringing==0&&r::playing&&!s::waiting);
    r::decoded=2;assert(tick(23000)&&s::ringing==0);
    ++s::mockMinute;
    assert(tick(80000)&&!r::playing&&s::ringing==3&&!s::replays.played[0]);
    assert(!tick(81000));
    s::cancelAlarms((1u<<alarmPlan::limit)-1);
    s::mockMinute=-1;
    assert(!tick(82000));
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
