// 主机上检查免打扰、手动显示、临时唤醒和存档。
#include <assert.h>
#include <stdio.h>
#include "quiet.h"

struct Request {uint32_t a,b,c;char name[33];};
struct Storage {
    bool full=false;
    quiet::Plan last={};
    int screen=-1;
    unsigned writes=0;
    uint8_t getUChar(const char* key,uint8_t fallback){
        assert(!strcmp(key,"screenMode"));
        return screen<0?fallback:uint8_t(screen);
    }
    size_t putUChar(const char* key,uint8_t value){
        assert(!strcmp(key,"screenMode"));
        ++writes;
        if(full)return 0;
        screen=value;return 1;
    }
    size_t getBytesLength(const char*){return sizeof(last);}
    size_t getBytes(const char*,void *dst,size_t n){memcpy(dst,&last,n);return n;}
    size_t putBytes(const char*,const void *src,size_t n){
        if(full)return 0;
        memcpy(&last,src,n);return n;
    }
};
static bool apply(const char* wire){
    Request r={};
    return quiet::parse(wire,r)&&quiet::apply(r);
}
static void check(int minute,int mask,bool dark=false,bool mute=false,bool veto=false){
    quiet::tick(minute);
    const auto &s=quiet::state;
    assert(s.synced==(minute>=0&&minute<1440));
    assert(s.matches==mask&&s.black==dark&&s.mute==mute&&s.blockAlarm==veto);
}
static void displayStorage(){
    using namespace quiet;
    Storage st;
    manual=Off;loadDisplay(st); // 旧存档没有 screenMode
    assert(manual==Normal&&saveDisplay(st)&&!st.writes);
    manual=Dim;assert(saveDisplay(st)&&st.writes==1);
    manual=Normal;loadDisplay(st);
    assert(manual==Dim&&saveDisplay(st)&&st.writes==1);
    st.full=true;manual=Off;
    assert(!saveDisplay(st)&&manual==Off&&st.screen==Dim);
    st.full=false;assert(saveDisplay(st));
    manual=Normal;loadDisplay(st);assert(manual==Off);
    manual=Normal;assert(saveDisplay(st)&&st.screen==Normal);
    st.screen=3;manual=Dim;loadDisplay(st);assert(manual==Normal);
    st.screen=255;manual=Off;loadDisplay(st);assert(manual==Normal);
    assert(!modified);
}
static void output(uint8_t mode,uint32_t now=0,uint32_t until=0,bool visible=false){
    assert(quiet::display()==mode);
    uint8_t brightness=70,prism=3;
    uint32_t reveal=until;
    quiet::adjustDisplay(brightness,prism,now,reveal);
    assert(reveal==(visible?until:0));
    if(mode==quiet::Normal||visible)assert(brightness==70&&prism==3);
    else assert(brightness==(mode==quiet::Off?0:10)&&!prism);
}
static void displayPriority(){
    using namespace quiet;
    for(uint8_t mode=Normal;mode<=Off;++mode){
        manual=mode;
        check(-1,0);output(mode); // 未校时也要尊重手动选择
        check(389,1,true,true);output(Off);
        check(390,33,true,true,true);output(Off);
        // BOOT 临时唤醒，只显示画面，不改变静音、禁用闹钟和手动选择。
        output(Off,24999,25000,true);output(Off,25000,25000);
        assert(state.mute&&state.blockAlarm);
        check(420,32,false,false,true);
        const uint8_t morning=mode==Off?Off:Dim;
        output(morning);
        output(morning,UINT32_MAX-3999,8000,true); // millis() 即将回绕
        output(morning,7999,8000,true);output(morning,8001,8000);
        check(510,0);output(mode);
        output(mode,1000,13000,mode!=Normal);
        output(mode,13000,13000);
        assert(manual==mode);
    }
    manual=Normal;
}
int main(){
    using namespace quiet;
    Storage st;
    assert(valid(plan)&&!modified&&!plan.enabled);
    displayStorage();
    assert(localMinute(0,480)==-1);
    assert(localMinute(1577836800LL,480)==480);
    assert(localMinute(1577836800LL,-60)==1380);
    check(1380,0);
    assert(apply("6\n1")&&modified);
    check(-1,0);check(1440,0);
    check(1379,0);check(1380,1,true,true);check(1439,1,true,true);
    check(0,1,true,true);check(419,1,true,true);check(420,0);
    assert(apply("5\n390\n510\n1\n晨间"));
    check(389,1,true,true);check(390,33,true,true,true);check(420,32,false,false,true);
    check(510,0);
    displayPriority();
    assert(apply("1\n720\n810\n5\n午睡"));
    check(720,2,false,true,true);
    assert(apply("1\n720\n810\n4\n午睡"));
    check(720,0);
    assert(apply("1\n0"));
    assert(!plan.periods[1].name[0]);
    st.full=true;assert(!save(st)&&modified);
    st.full=false;assert(save(st)&&!modified);
    assert(apply("6\n0"));check(399,0);
    load(st);check(399,33,true,true,true);
    st.last.enabled=0;st.last.periods[0].start=1440;
    load(st);check(399,33,true,true,true);
    const char* invalid[]={"6\n2","7\n0","1\n1440\n60\n1\na","0\n0\n0\n15\na",
        "2\n1\n1440\n15\na","0\n0\n1\n16\na","2\n1\n2\n1\n","5\n0\n1\n1\n123456789",
        "1\n0\n1\n1\nbad\nname","6\n1junk","2\n-1\n2\n1\na","2\n0\n"};
    for(auto wire:invalid)assert(!apply(wire));
    check(399,33,true,true,true);
    puts("PASS quiet hours, alarm and screen priority, BOOT reveal, clock rollover and NVS retry");
}
