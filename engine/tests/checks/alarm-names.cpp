// 闹钟备注与原控制协议、原 104 B 存档及响铃队列的兼容性。
#ifdef NDEBUG
#error Compile tests with assertions enabled
#endif
#include "calendar-native/host.h"
namespace boxCalendar {
static bool available(int id){return boxSound::availableSound(id);}
static bool advance(int32_t){return false;}
static void notify(uint32_t){}
#define CAL_API
#include "../../plugins/calendar/ring.h"
#undef CAL_API
}
int main(){
    using boxCalendar::alarm;
    using namespace alarmPlan;
    auto &book=boxSound::alarms;
    const char *legacy="0\n1\n485\n1\n30\n4\n1";
    struct Request {uint32_t a,b,c;char name[33];bool alarmNamed;} q={};
    assert(parse(legacy,q)&&!q.alarmNamed);
    assert(alarm(q.a,q.b,q.c));
    assert(book.bytes()==104&&book.valid());
    Book old{};
    memcpy(&old,&book,originalBytes);
    assert(old.valid()&&!old.names[0][0]&&old.rows[0].minute==485);
    assert(parse("0\n2\n485\n1\n30\n4\n1\nname=早起\"🎂",q)&&q.alarmNamed);
    assert(!strcmp(q.name,"早起\"🎂"));
    boxSound::ringing=0;
    boxSound::replays.played[0]=1;
    book.rows[0].day=321;
    assert(alarm(q.a,q.b,q.c,q.name));
    assert(book.rev==3&&book.bytes()==sizeof(Book)&&book.valid());
    assert(boxSound::ringing==0&&boxSound::replays.played[0]==1&&book.rows[0].day==321);
    assert(!alarm(q.a,q.b,q.c,"过期")&&!strcmp(book.names[0],q.name));
    assert(alarm(0,q.b,3,q.name)&&book.rev==3);
    // 旧客户端不带备注时仍能改动开关。
    assert(parse("0\n3\n485\n1\n30\n4\n0",q)&&!q.alarmNamed);
    assert(alarm(q.a,q.b,q.c)&&!book.rows[0].enabled&&!strcmp(book.names[0],"早起\"🎂"));
    assert(parse("0\n4\n485\n1\n30\n4\n0\nname=",q)&&q.alarmNamed&&!*q.name);
    assert(alarm(q.a,q.b,q.c,q.name)&&book.bytes()==104);
    for(const auto *bad:{"\n","\nname=name\nextra","\nname=\r","\nname=123456789","\nname=\xc0\x80","\nnote=bad"}){
        const std::string wire=std::string(legacy)+bad;
        assert(!parse(wire.c_str(),q));
    }
    const char *maxName="🎂🎂🎂🎂🎂🎂🎂🎂";
    const std::string full=std::string(legacy)+"\nname="+maxName;
    assert(parse(full.c_str(),q)&&q.alarmNamed&&strlen(q.name)==32);
    for(unsigned i=0;i<limit;++i)assert(alarm(i,q.b,book.rev,q.name));
    Book restored{};
    memcpy(&restored,&book,book.bytes());assert(restored.valid());
    for(const auto &name:restored.names)assert(!strcmp(name,maxName));
    memset(restored.names[1],'X',33);assert(!restored.valid());
    assert(alarm(0,0,book.rev)&&!book.names[0][0]&&book.valid());
    assert(alarm(0,q.b,book.rev)&&!book.names[0][0]&&book.rows[0].used);
    assert(!strcmp(book.names[7],maxName));
    puts("alarm notes: legacy, revisions, UTF-8, archive, replay, delete and reuse passed");
}
