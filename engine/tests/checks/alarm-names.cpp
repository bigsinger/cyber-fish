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
    struct Request {uint32_t a,b,c;char name[33];bool alarmNamed,alarmRadioSet;uint32_t alarmRadio;} q={};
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
    assert(book.rev==3&&book.bytes()==namedBytes&&book.valid());
    Book named{};
    memcpy(&named,&book,namedBytes);
    assert(named.valid()&&!named.radios[0]&&!strcmp(named.names[0],q.name));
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
    // 电台键不是台号，必须完整保留无符号 32 位及本地备用铃声。
    for(const auto *bad:{"","-1","+1","4294967296","1x","0\nradio=3","1\nname=x"}){
        assert(!parse((full+"\nradio="+bad).c_str(),q));
    }
    const auto wire=full+"\nradio=4294967295";
    assert(parse(wire.c_str(),q)&&q.alarmRadioSet&&q.alarmRadio==UINT32_MAX&&q.alarmNamed);
    assert(alarm(7,q.b,book.rev,q.name,&q.alarmRadio));
    assert(book.bytes()==radioBytes&&book.valid()&&book.rows[7].clip==4);
    memcpy(&restored,&book,book.bytes());
    assert(restored.valid()&&restored.radios[7]==UINT32_MAX&&!strcmp(restored.names[7],maxName));
    // 原协议开关与备注编辑不会清掉引用。传零才解绑，删除后重用槽号也不能复活。
    assert(parse("7\n1\n485\n1\n30\n4\n0\nname=起床",q)&&!q.alarmRadioSet);
    assert(alarm(7,q.b,book.rev,q.name)&&book.radios[7]==UINT32_MAX);
    assert(parse("7\n1\n485\n1\n30\n4\n0\nradio=0",q)&&!q.alarmNamed&&q.alarmRadioSet);
    assert(alarm(7,q.b,book.rev,nullptr,&q.alarmRadio)&&book.bytes()==namedBytes);
    assert(!book.radios[7]&&!strcmp(book.names[7],"起床"));
    const uint32_t radio=3;
    assert(alarm(7,q.b,book.rev,nullptr,&radio)&&alarm(7,0,book.rev));
    assert(!book.radios[7]&&!book.names[7][0]&&book.valid());
    restored=book;restored.radios[7]=3;assert(!restored.valid());
    assert(alarm(7,q.b,book.rev)&&!book.radios[7]);
    Extra extra{};
    const std::string weekly="4\n1\n480\n3\n15\n4\n1\nname=运动\nradio=0\nweek=";
    for(auto bad:{"0","128","-1","1\ntts=x\nbad","1\nweek=2","1\ntts=\t"})assert(!parse((weekly+bad).c_str(),q,&extra));
    assert(parse((weekly+"65\ntts=准备跑步").c_str(),q,&extra));
    assert(extra.days==65&&extra.hasSpeech&&!strcmp(extra.speech,"准备跑步"));
    assert(!alarm(4,q.b,book.rev,q.name,&q.alarmRadio,extra.speech,0));
    assert(alarm(4,q.b,book.rev,q.name,&q.alarmRadio,extra.speech,extra.days));
    assert(book.valid()&&book.bytes()==sizeof(Book));
    restored=book;
    for(int epoch=0;epoch<31;++epoch){
        Calendar clock{};clock.minute=epoch*1440+480;clock.work=false;
        bool changed=false;
        const auto actual=clock.due(restored,changed)&(1u<<4);
        assert(!!actual==(epoch%7==3||epoch%7==4)); // Unix 纪元的周日、周一
        assert(!(clock.due(restored,changed)&(1u<<4)));
    }
    assert(alarm(4,q.b,book.rev,q.name,&q.alarmRadio,"",extra.days));
    assert(book.bytes()==weeklyBytes&&book.valid());
    assert(alarm(4,0,book.rev)&&!book.speech[4][0]&&!book.days[4]&&book.valid());
    puts("alarm notes: legacy, revisions, UTF-8, radio keys, archive, replay, delete and reuse passed");
}
