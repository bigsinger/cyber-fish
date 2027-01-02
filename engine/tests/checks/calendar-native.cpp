// 本地模拟日期时间插件。仅连接内存中的 HTTP、声音和闪存，不打开串口。
// cl /std:c++14 /EHsc /utf-8 calendar-native.cpp   （在测试临时目录编译）
#ifdef NDEBUG
#error Compile tests with assertions enabled
#endif
#define CYBERBOX_VOICE 1
#include "calendar-native/host.h"
#include "../../plugins/calendar/calendar.h"

namespace cal=boxCalendar;
namespace snd=boxSound;
namespace flash=servicebank::io;
using std::string;
static string request(int method,const string &in="",int expected=200,bool pin=true,bool local=true){
    httpd_req_t q;
    q.in=in;q.method=method;q.content_len=unsigned(in.size());q.pin=pin;q.local=local;
    assert(!cal::http(&q));
    if(q.status!=expected)fprintf(stderr,"expected %d got %d: %.256s\n",expected,q.status,q.out.c_str());
    assert(q.status==expected);
    return q.out;
}
static void includes(const string &s,const string &key){assert(s.find(key)!=string::npos);}
static string payload(unsigned rev,bool enabled=false){
    return "{\"rev\":"+std::to_string(rev)+",\"cfg\":{\"enabled\":"+(enabled?"true":"false")+
           R"(,"minute":540,"clip":3,"holiday":true,"terms":false,"lunar":false,"events":true},)"
           R"("years":[{"year":2028,"label":"测试年","days":[[20280101,1,"上班"],[20280103,0,"放假"]]}],)"
           R"("events":[[20280104,"元旦"],[20280104,"春节"],[20280104,"春节"],[20280105,"元旦"],[20280106,"元旦"],)"
           R"([20280107,"元旦"],[20280108,"元旦"],[20280109,"元旦"],[20280110,"元旦"],[20280111,"元旦"]]})";
}
static bool at(int day,int minute,uint32_t now){
    // 2028-01-01 是周六，模拟将其改成工作日；1 月 3 日周一改成假日。
    snd::mockMinute=(21184+day-1)*1440+minute;
    uptime=now;
    return cal::tick(now);
}
static void restart(){
    assert(cal::init(false));
    assert(!cal::published.load()&&!cal::live&&!cal::pending.load());
    assert(!snd::isRinging()&&!snd::waiting&&!snd::replays.scheduled);
    request(HTTP_GET,"",503);
    assert(cal::init(true));
}
static void protocol(){
    request(HTTP_GET,"",503);
    noHeap=true;assert(!cal::init(true));noHeap=false;
    flash::readError=true;assert(!cal::init(true));flash::readError=false;
    assert(cal::init(true));
    const auto baseline=request(HTTP_GET);
    includes(baseline,"\"rev\":1,");includes(baseline,"\"today\":0,");
    auto data=payload(1);
    request(HTTP_POST,data,401,false);
    request(HTTP_GET,"",401,false);
    request(HTTP_POST,data,403,true,false);
    request(HTTP_POST,string(cal::maxInput+1,'x'),413);
    request(HTTP_POST,"",409);
    request(HTTP_POST,data.substr(0,data.size()-1),409);
    request(HTTP_POST,data+string("\0bad",4),409);
    request(HTTP_POST,data+"x",409);
    request(HTTP_POST,"{\"rev\":1,\"rev\":1}",409);
    auto bad=data;bad.replace(bad.find("20280101"),8,"20280230");
    request(HTTP_POST,bad,409);
    bad=data;bad.replace(bad.find("20280101,1")+9,1,"2");
    request(HTTP_POST,bad,409);
    bad=data;bad.replace(bad.find("20280103"),8,"20280101");
    request(HTTP_POST,bad,409);
    noHeap=true;request(HTTP_GET,"",503);noHeap=false;
    flash::noInternal=true;request(HTTP_POST,data,409);flash::noInternal=false;
    assert(!flash::writes&&request(HTTP_GET)==baseline);
    const auto saved=request(HTTP_POST,data);
    includes(saved,"\"rev\":2,");includes(saved,"[20280101,1,\"上班\"]");
    includes(saved,"[20280103,0,\"放假\"]");
    assert(cal::live->rev==1&&cal::published.load()->rev==2);
    request(HTTP_GET,"",503);request(HTTP_POST,payload(2),503);
    assert(!cal::tick(0));assert(request(HTTP_GET)==saved);
    request(HTTP_POST,data,409);
    assert(request(HTTP_GET)==saved&&flash::writes==1);
    restart();assert(request(HTTP_GET)==saved);
}
static void interruptedWrites(){
    assert(flash::crc(0,"123456789",9)==0xcbf43926u);
    const auto saved=request(HTTP_GET),data=payload(2,true);
    const auto old=flash::mem;
    string large=data;large.resize(cal::maxInput,' ');
    for(int i=0;i<6;++i){
        flash::mem=old;flash::failAt=i;
        request(HTTP_POST,large,409);
        flash::failAt=-1;
        restart();assert(request(HTTP_GET)==saved);
    }
    flash::mem=old;
    const auto committed=request(HTTP_POST,large);
    includes(committed,"\"rev\":3,");
    // 写完即断电，主循环还未接管新数据。
    restart();assert(request(HTTP_GET)==committed);
    const auto good=flash::mem;
    for(auto pos:{0u,8u,12u,23u,23999u}){
        flash::mem=good;
        flash::mem[cal::stride+pos]^=1;
        restart();assert(request(HTTP_GET)==saved);
    }
    flash::mem=good;
    restart();assert(request(HTTP_GET)==committed);
}
static uint32_t arm(unsigned slot,unsigned minute,unsigned clip,unsigned repeat=alarmPlan::Workday){
    alarmPlan::Entry e;
    e.minute=uint16_t(minute);e.clip=uint8_t(clip);e.seconds=2;
    e.enabled=1;e.repeat=uint8_t(repeat);
    uint32_t rev=snd::alarms.rev;
    assert(cal::alarm(slot,e.pack(),rev));
    assert(!cal::alarm(slot,e.pack(),rev));
    return e.pack();
}
static void alarms(){
    assert(!at(1,418,600));
    assert(snd::calendar.work);
    includes(request(HTTP_GET),"\"today\":20280101");
    arm(0,420,8);
    assert(at(1,420,1000));assert(snd::replays.played[0]==1);
    assert(at(1,420,2999));assert(!at(1,420,3000));
    assert(!at(1,429,600999));
    assert(at(1,430,601000));assert(snd::replays.played[0]==2);
    assert(!at(1,430,603000));
    assert(at(1,440,1201000));assert(snd::replays.played[0]==3);
    assert(!at(1,440,1203000));assert(!at(1,450,1801000));
    assert(!snd::replays.scheduled&&snd::rings==std::vector<unsigned>({8,8,8}));
    assert(!at(3,420,2001000));assert(!snd::calendar.work);
    assert(at(4,420,3001000));
    auto saved=snd::alarms;
    restart();assert(!memcmp(&saved,&snd::alarms,sizeof saved));
    assert(!at(4,420,3002000));assert(!at(4,430,3601000));
    assert(at(5,420,4001000));
    assert(!at(5,420,4003000));
    assert(cal::alarm(0,alarmPlan::dismiss,snd::alarms.rev));
    assert(!at(5,430,4601000));
    quiet::state.blockAlarm=true;
    assert(!at(6,420,5001000));
    quiet::state.blockAlarm=false;
    assert(!at(6,420,5001500));
    arm(1,422,5,alarmPlan::Once);
    assert(at(6,422,5101000));
    assert(!snd::alarms.rows[1].enabled);
    quiet::state.blockAlarm=true;
    assert(!at(6,422,5101500));assert(!snd::replays.scheduled);
    quiet::state.blockAlarm=false;
    assert(cal::alarm(0,0,snd::alarms.rev));
    assert(cal::alarm(1,0,snd::alarms.rev));
    assert(!snd::alarms.enabled());
}
static void sameMinuteAndCollisions(){
    // 当天热更新应及时修正调休判定，不需要重启或等到次日。
    assert(!at(3,418,5300000)&&!snd::calendar.work);
    string patch=payload(cal::live->rev,true);
    patch.replace(patch.find("20280103,0")+9,1,"1");
    request(HTTP_POST,patch);
    assert(!snd::calendar.work);
    assert(!at(3,418,5300010)&&snd::calendar.work);
    arm(0,420,7);
    arm(1,420,6);
    assert(at(3,420,5410000)&&snd::ringing==0);
    assert(at(3,420,5412000)&&snd::ringing==1);
    assert(!at(3,420,5414000));
    assert(snd::replays.scheduled==3);
    assert(at(3,430,6010000)&&snd::ringing==0);
    snd::stop(); // 模拟按键整组取消，两条都不得在 10 分钟后再次触发。
    assert(!at(3,430,6012000)&&!snd::replays.scheduled);
    assert(!at(3,440,6612000));
    // 将已消费的工作日来回切换，回到同一日期和时刻也不重复响铃。
    request(HTTP_POST,payload(cal::live->rev,true));
    assert(!at(3,420,6613000)&&!snd::calendar.work);
    patch=payload(cal::live->rev,true);
    patch.replace(patch.find("20280103,0")+9,1,"1");
    request(HTTP_POST,patch);
    assert(!at(3,420,6614000)&&snd::calendar.work);
    for(unsigned slot=0;slot<2;++slot)assert(cal::alarm(slot,0,snd::alarms.rev));
    // 毫秒计数回绕时仍按 10 分钟整重响。
    arm(0,425,9);
    const uint32_t start=0xffffff00u;
    assert(at(3,425,start));assert(!at(3,426,start+60000u));
    assert(!at(3,434,start+599999u));
    assert(at(3,435,start+600000u));
    assert(cal::alarm(0,alarmPlan::dismiss,snd::alarms.rev));
    assert(!snd::isRinging()&&!snd::replays.scheduled);
    assert(cal::alarm(0,0,snd::alarms.rev));
}
static std::vector<uint16_t> screen(unsigned now,bool expected){
    uptime=now;
    std::vector<uint16_t> pixels(240*240+2,0);
    pixels.front()=pixels.back()=91;
    cal::overlay(&pixels[1]);
    assert(pixels.front()==91&&pixels.back()==91);
    bool drawn=std::find(pixels.begin(),pixels.end(),0xffff)!=pixels.end();
    assert(drawn==expected);
    if(!expected)assert(std::count(pixels.begin(),pixels.end(),0)==240*240);
    return pixels;
}
static void reminders(){
    assert(!at(4,540,6000000));
    assert(snd::tones==std::vector<unsigned>{3}&&cal::cards==2);
    auto first=screen(6000000,true);assert(first==screen(6007999,true));
    auto second=screen(6008000,true);assert(first!=second);
    screen(6016000,false);
    assert(!at(4,540,6020000));assert(snd::tones.size()==1);
    quiet::state.mute=true;assert(!at(5,540,6100000));screen(6100001,false);
    quiet::state.mute=false;assert(!at(5,540,6100100));screen(6100101,false);
    screenOff=true;assert(!at(6,540,6200000));screen(6200001,false);screenOff=false;
    boxVoice::powerOff=true;assert(!at(7,540,6300000));screen(6300001,false);boxVoice::powerOff=false;
    boxRadio::playing=true;assert(!at(8,540,6400000));screen(6400001,true);boxRadio::playing=false;
    boxVoice::talking=true;assert(!at(9,540,6500000));screen(6500001,true);boxVoice::talking=false;
    packages::hidden=1u<<3;assert(!at(10,540,6600000));screen(6600001,true);packages::hidden=0;
    assert(snd::tones.size()==1);
    quiet::state.mute=true;screen(6600002,false);quiet::state.mute=false;
    assert(!at(11,540,6700000));assert(snd::tones.size()==2);
    assert(cal::init(false));screen(6700010,false);
}
static void references(){
    // 使用旧单音效存档，模拟停用服务后文件被删除、同槽换成其他音频。
    auto legacy=payload(9,true);
    legacy.replace(legacy.find("\"clip\":3"),8,"\"clip\":11");
    std::fill(flash::mem.begin(),flash::mem.end(),uint8_t(0xff));
    const cal::Header header={cal::magic,10,unsigned(legacy.size()),flash::crc(0,legacy.data(),unsigned(legacy.size()))};
    memcpy(flash::mem.data(),&header,sizeof(header));
    memcpy(flash::mem.data()+sizeof(header),legacy.data(),legacy.size());
    boxFiles::library[0].check=0x89827162;
    flash::failAt=0;assert(!cal::init(true));flash::failAt=-1;
    assert(!memcmp(flash::mem.data()+sizeof(header),legacy.data(),legacy.size()));
    // 写入过程中断电后仍可从旧副本重新执行绑定。
    assert(cal::init(true));
    assert(cal::live->rev==11);
    includes(request(HTTP_GET),R"("clips":{"holiday":11,"events":11,"lunar":11,"terms":11})");
    const auto writes=flash::writes;
    restart();assert(cal::live->rev==11&&flash::writes==writes);
    assert(!at(4,540,6800000)&&snd::tones.back()==11);
    const auto previous=cal::soundRevision();
    assert(cal::init(false));
    boxFiles::library[0].check=0x12345678;
    assert(cal::init(true));
    includes(request(HTTP_GET),R"("clips":{"holiday":-1,"events":-1,"lunar":-1,"terms":-1})");
    snd::tones.clear();
    assert(!at(5,540,6900000)&&snd::tones.empty());
    auto perType=payload(cal::live->rev,true);
    perType.replace(perType.find("\"clip\":3"),8,R"("clips":{"holiday":31,"events":11,"lunar":-1,"terms":33})");
    request(HTTP_POST,perType.substr(0,perType.size()-1)+",\"soundRev\":"+std::to_string(previous)+"}",409);
    packages::hidden=1u<<11;request(HTTP_POST,perType,409);packages::hidden=0;
    snd::scenes=3;request(HTTP_POST,perType,409);snd::scenes=7;
    string missing=perType;missing.replace(missing.find("\"events\":11")+9,2,"27");
    request(HTTP_POST,missing,409);
    perType=perType.substr(0,perType.size()-1)+",\"soundRev\":"+std::to_string(cal::soundRevision())+"}";
    perType=perType.substr(0,perType.size()-1)+string(cal::maxInput-perType.size(),' ')+"}";
    const auto response=request(HTTP_POST,perType);
    includes(response,R"("clips":{"holiday":31,"events":11,"lunar":-1,"terms":33})");
    restart();assert(response==request(HTTP_GET));
    assert(!at(3,540,7000000)&&snd::tones==std::vector<unsigned>{31});
    assert(!at(4,540,7100000)&&snd::tones.back()==11);
    assert(!at(4,540,7108000)&&snd::tones.size()==2);
    boxFiles::library[0].check=0x77777777;
    assert(!at(5,540,7200000)&&snd::tones.size()==2);
    includes(request(HTTP_GET),R"("clips":{"holiday":31,"events":-1,"lunar":-1,"terms":33})");
    restart();includes(request(HTTP_GET),R"("clips":{"holiday":31,"events":-1,"lunar":-1,"terms":33})");
}
static void categories(){
    // 找到农历提醒与节气重合的一天，再加纪念日和放假表，逐项检查四种声音。
    cal::Date date{};
    int day=18000;
    for(;day<29000;++day){
        date.set(day*1440+540);
        if((date.lunarDay==1||date.lunarDay==15)&&date.term[0])break;
    }
    assert(day<29000);
    const auto key=std::to_string(date.date);
    string update="{\"rev\":"+std::to_string(cal::live->rev)+
        R"(,"cfg":{"enabled":true,"minute":540,"holiday":true,"events":true,"lunar":true,"terms":true,)"
        R"("clips":{"lunar":31,"events":3,"terms":32,"holiday":33}},"years":[{"year":)"+key.substr(0,4)+
        R"(,"label":"调休","days":[[)"+key+R"(,0,"放假"]]}],"events":[[)"+key+",\"纪念日\"]]}";
    request(HTTP_POST,update);restart();
    snd::tones.clear();snd::mockMinute=day*1440+540;
    for(unsigned i=0;i<4;++i){
        assert(!cal::tick(8000000+i*8000));
        assert(!cal::tick(8000001+i*8000));
        assert(snd::tones.size()==i+1);
    }
    assert(snd::tones==std::vector<unsigned>({3,33,32,31}));
    assert(!cal::tick(8032000)&&!cal::cards);
    // 同一类别下连续多张卡片，不占用正在播放的声音。
    snd::tones.clear();
    cal::cards=0;
    cal::add("甲",cal::Events);cal::add("乙",cal::Events);cal::add("丙",cal::Holiday);
    cal::announce=true;
    speakerDriver::output=true;
    assert(!cal::tick(8100000));speakerDriver::output=false;
    assert(!cal::tick(8108000)&&snd::tones.empty());
    assert(!cal::tick(8116000)&&snd::tones==std::vector<unsigned>{33});
    assert(cal::init(false));
}
static void annualEvents(){
    assert(cal::init(true));
    auto rules=payload(cal::live->rev,true);
    rules.replace(rules.find("\"holiday\":true")+10,4,"false");
    rules.erase(rules.find("\"events\":["));
    rules+=R"("annual":1,"events":[[101,"新春","lunar"],[229,"生日","solar"],[20270206,"仅本次"]]})";
    request(HTTP_POST,rules);
    restart();
    const auto saved=request(HTTP_GET);
    includes(saved,R"("annual":1)");
    includes(saved,R"("events":[[101,"新春","lunar"],[229,"生日","solar"],[20270206,"仅本次"]])");
    const auto legacy=payload(cal::live->rev);
    request(HTTP_POST,legacy,409);
    assert(request(HTTP_GET)==saved);
    snd::tones.clear();
    cal::Date d{};
    for(int i=20454;i<21600;++i){
        d.set(i*1440);
        if(d.date!=20260217&&d.date!=20260228&&d.date!=20270206&&d.date!=20270228&&d.date!=20280229)continue;
        snd::mockMinute=i*1440+540;
        assert(!cal::tick(i*100000u));
        includes(request(HTTP_GET),d.date==20270206?R"("due":[0,2])":
            d.date==20260217?R"("due":[0])":R"("due":[1])");
        assert(cal::cards==(d.date==20270206?2u:1u));
        assert(!cal::tick(i*100000u+16000u));
    }
    assert(snd::tones==std::vector<unsigned>({3,3,3,3,3}));
    request(HTTP_POST,legacy.substr(0,legacy.size()-1)+R"(,"annual":1})");
    restart();assert(!cal::live->hasAnnual());assert(cal::init(false));
}
static void radioReferences(){
    assert(cal::init(true));
    const string none=R"("radios":{"holiday":0,"events":0,"lunar":0,"terms":0})";
    const string keys=R"("radios":{"holiday":4294967295,"events":2147483648,"lunar":0,"terms":83})";
    includes(request(HTTP_GET),none);
    auto body=[](const string &radios){
        auto req=payload(cal::live->rev,true);
        req.replace(req.find("\"clip\":3"),8,"\"clip\":11"+(radios.empty()?string():","+radios));
        return req;
    };
    for(const char *bad:{"-1","4294967296","123.4","00","\"1\"","null","1,\"holiday\":2"}){
        string wrong=keys;
        wrong.replace(wrong.find("4294967295"),10,bad);
        request(HTTP_POST,body(wrong),409);
    }
    request(HTTP_POST,body(R"("radios":{"holiday":1})"),409);
    const auto first=body(keys);
    includes(request(HTTP_POST,first),keys);
    restart();request(HTTP_POST,first,409);
    auto saved=request(HTTP_GET);
    includes(saved,keys);
    includes(saved,R"("clips":{"holiday":11,"events":11,"lunar":11,"terms":11})");
    assert(cal::live->identified&&cal::live->cfg.radios[cal::Holiday]==UINT32_MAX);
    // 同名、同后备音但电台不同的卡片不能合并。
    cal::cards=0;
    cal::add("生日",cal::Events);cal::add("生日",cal::Holiday);cal::add("生日",cal::Events);
    assert(cal::cards==2);
    // 旧页面没有 radios 也可改日历，重启后保留四种引用及原上传文件标识。
    request(HTTP_POST,body(""));restart();
    includes(request(HTTP_GET),keys);
    assert(cal::live->audio[cal::Events]==boxFiles::library[0].check);
    flash::failAt=0;request(HTTP_POST,body(none),409);flash::failAt=-1;
    restart();includes(request(HTTP_GET),keys);
    request(HTTP_POST,body(none));restart();
    includes(request(HTTP_GET),none);
    assert(cal::init(false));
}
static void alarmReferences(){
    assert(cal::init(true));
    alarmPlan::Entry e;
    e.enabled=1;
    e.clip=11;packages::hidden=1u<<11;
    assert(!cal::alarm(0,e.pack(),snd::alarms.rev));
    packages::hidden=0;
    e.clip=30;assert(!cal::alarm(0,e.pack(),snd::alarms.rev)); // 未上传的空槽。
    e.clip=33;snd::scenes=3;
    assert(!cal::alarm(0,e.pack(),snd::alarms.rev));
    snd::scenes=7;
    arm(0,432,alarmPlan::silentClip,alarmPlan::Daily);
    const auto played=snd::rings.size();
    speakerDriver::output=true;
    assert(!at(8,432,9001000)&&snd::silentAlarm());
    screen(9001500,true);
    assert(snd::rings.size()==played&&speakerDriver::output);
    restart(); // 插件卸载只清掉屏幕闹钟及其重响，不中断其他音效。
    assert(speakerDriver::output);
    speakerDriver::output=false;
    screen(9001600,false);
    assert(cal::alarm(0,0,snd::alarms.rev));
    assert(cal::init(false));
}
static void spokenDates(){
    assert(cal::init(true));
    const auto json=R"({"rev":)"+std::to_string(cal::live->rev)+
        R"(,"schedule":1,"annual":1,"cfg":{"enabled":true,"minute":540,"clip":3,)"
        R"("holiday":false,"lunar":false,"terms":false,"events":true,)"
        R"("radios":{"holiday":0,"events":0,"lunar":0,"terms":0},"tts":{"events":"今天{标题}"}},)"
        R"("years":[],"events":[[15,"交房租","month"],[15,"订牛奶","month"]]})";
    request(HTTP_POST,json);
    restart();
    const auto saved=request(HTTP_GET);
    includes(saved,R"("schedule":1)");
    includes(saved,R"("tts":{"events":"今天{标题}"})");
    includes(saved,R"([15,"交房租","month"])");
    request(HTTP_POST,payload(cal::live->rev),409);
    speechBridge::on=true;
    assert(at(15,540,12000000));
    assert(!speechBridge::isAlarm&&speechBridge::spoken=="今天交房租");
    speechBridge::state=0;assert(!at(15,540,12001100));
    assert(at(15,540,12009100)&&speechBridge::spoken=="今天订牛奶");
    speechBridge::state=0;assert(!at(15,540,12010000));
    alarmPlan::Entry e;e.enabled=1;e.minute=550;e.clip=3;e.repeat=alarmPlan::Weekly;
    assert(!cal::alarm(0,e.pack(),snd::alarms.rev,nullptr,nullptr,"起床",0));
    uint32_t ref=34;
    assert(!cal::alarm(0,e.pack(),snd::alarms.rev,nullptr,&ref,"起床",32));
    assert(cal::alarm(0,e.pack(),snd::alarms.rev,nullptr,nullptr,"起床",32));
    assert(at(15,550,13000000)&&speechBridge::isAlarm&&speechBridge::spoken=="起床");
    speechBridge::state=-1;assert(at(15,550,13004000)&&snd::rings.back()==3);
    snd::stop();assert(!snd::replays.scheduled);
    assert(!at(16,550,14000000));
    assert(at(22,550,15000000)&&speechBridge::state==1);
    speechBridge::state=0;assert(!at(22,550,15002000)&&snd::replays.scheduled);
    assert(at(22,560,15600000)&&speechBridge::state==1);
    snd::stop();assert(speechBridge::state==-2&&!snd::replays.scheduled);
    speechBridge::on=false;
    assert(at(29,550,16000000)&&snd::rings.back()==3);
    assert(cal::init(false));
}
int main(){
    protocol();
    interruptedWrites();
    alarms();
    sameMinuteAndCollisions();
    reminders();
    references();
    categories();
    annualEvents();
    alarmReferences();
    radioReferences();
    spokenDates();
    puts("calendar-native: HTTP, revisions, flash cuts, alarm retries, reminders and overlay passed");
}
