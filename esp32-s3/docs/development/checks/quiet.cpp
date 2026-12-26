// 主机上检查免打扰的时钟边界、命令、重叠规则及存档。
#include <assert.h>
#include <stdio.h>
#include "quiet.h"

struct Request {uint32_t a,b,c;char name[33];};
struct Storage {
    bool full=false;
    quiet::Plan last={};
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
int main(){
    using namespace quiet;
    Storage st;
    assert(valid(plan)&&!modified&&!plan.enabled);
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
    puts("PASS quiet hours, overnight, alarm priority, limits, invalid time and NVS retry");
}
