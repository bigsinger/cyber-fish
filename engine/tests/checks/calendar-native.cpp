// 本地模拟日期时间插件。仅连接内存中的 HTTP、声音和闪存，不打开串口。
// cl /std:c++14 /EHsc /utf-8 calendar-native.cpp   （在测试临时目录编译）
#ifdef NDEBUG
#error Compile tests with assertions enabled
#endif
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
int main(){
    protocol();
    interruptedWrites();
    alarms();
    sameMinuteAndCollisions();
    reminders();
    puts("calendar-native: HTTP, revisions, flash cuts, alarm retries, reminders and overlay passed");
}
