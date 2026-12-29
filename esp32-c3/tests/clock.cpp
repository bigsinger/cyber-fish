// 不提供 TLS、网络请求或任务接口。基础版用虚拟时间检查校时和旧存档兼容性。
#include <cassert>
#include <cstring>
#include <ctime>
#include "widgets.h"
namespace ascii {static int timeOfDay=-1;}
struct Preferences {
    widgets::Config old=widgets::defaults;
    int writes=0;
    size_t getBytesLength(const char*){return sizeof(old);}
    size_t getBytes(const char*,void *p,size_t n){memcpy(p,&old,n);return n;}
    size_t putBytes(const char*,const void *p,size_t n){++writes;memcpy(&old,p,n);return n;}
};
namespace clockservice {
struct timeval { time_t tv_sec;int tv_usec; };
static int ntpCalls;
static time_t utc;
static time_t time(time_t*){return utc;}
static int settimeofday(timeval *t,void*){utc=t->tv_sec;return 0;}
static void configTime(int,int,const char*,const char*,const char*){++ntpCalls;}
}
// INSERT_CLOCK
int main(){
    using namespace widgets;
    Preferences prefs;
    prefs.old.mask=7;
    strcpy(prefs.old.place,"Beijing");
    clockservice::load(prefs);
    assert(on(Clock)&&on(Calendar)&&!on(Reserved));
    assert(clockservice::save(prefs)&&!prefs.writes&&prefs.old.mask==7);
    clockservice::tick(false);
    assert(!clockservice::ntpCalls);
    assert(clockservice::clock(1735689600,60));
    assert(ascii::timeOfDay==3600&&date==101&&weekday==3);
    ++clockservice::utc;
    clockservice::tick(true);
    clockservice::tick(true);
    assert(clockservice::ntpCalls==1&&ascii::timeOfDay==3601);
    assert(clockservice::save(prefs)&&prefs.writes==1&&prefs.old.mask==5);
    assert(!strcmp(prefs.old.place,"Beijing"));
}
