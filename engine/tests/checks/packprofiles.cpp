// packprofiles.py 插入当前源码的玩法命令和存档逻辑。真实 ZIP、双目录、分页读写、
// 切换、自动轮换和互动状态在同一进程内运行。仅模拟闪存、NVS、时钟与屏幕。
#undef NDEBUG
#define CYBERBOX_S3 1
#define CYBERBOX_SPEAKER 1
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstddef>
#include <algorithm>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>
#ifdef _MSC_VER
#include <intrin.h>
static int __builtin_popcount(unsigned v){return __popcnt(v);}
static int __builtin_ctz(unsigned v){unsigned long i=0;_BitScanForward(&i,v);return int(i);}
#endif
#include "swim.h"
#include "boxtour.h"
#include "skypick.h"
#include "soundplan.h"
using std::min;
using std::max;
using Bytes=std::vector<uint8_t>;
#define CHECK(expr) do { if(!(expr)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#expr);exit(1);} } while(false)
static uint32_t clockMs=100;
static uint32_t millis(){return clockMs;}
static uint32_t esp_random(){return 1234;}
static bool layoutDirty;
static uint32_t layoutDeadline;
static void changed(){layoutDirty=true;layoutDeadline=millis()+2300;}
static struct {void println(const char *s){fprintf(stderr,"%s\n",s);}} Serial;
struct Preferences {
    std::map<std::string,Bytes> nv;
    bool isKey(const char *s){return nv.count(s)!=0;}
    size_t getBytesLength(const char *s){return isKey(s)?nv[s].size():0;}
    size_t getBytes(const char *s,void *out,size_t n){
        if(!isKey(s)||n<nv[s].size())return 0;
        memcpy(out,nv[s].data(),nv[s].size());return nv[s].size();
    }
    size_t putBytes(const char *s,const void *src,size_t n){
        auto p=static_cast<const uint8_t*>(src);
        nv[s]=Bytes(p,p+n);return n;
    }
} prefs;
namespace sceneStorage {
static struct Book {unsigned bytes;} head={256},*book=&head;
// 对照 Python 已压缩的 64×64 全零测试图。实际 zlib 校验在 scene_host.py 执行。
static void *decode(const uint8_t *p,unsigned n,unsigned bytes,bool compressed){
    std::ifstream file("element.rgbz",std::ios::binary);
    Bytes tile((std::istreambuf_iterator<char>(file)),std::istreambuf_iterator<char>());
    CHECK(compressed&&bytes==8192&&n==tile.size()&&!memcmp(p,tile.data(),n));
    return calloc(1,bytes);
}
}
using esp_partition_subtype_t=int;
enum {ESP_OK=0,ESP_PARTITION_TYPE_DATA=1,esp_flash_default_chip=0};
struct esp_partition_t {unsigned address,size;bool encrypted;int flash_chip;};
static esp_partition_t banks[]={{0x800000,0x200000,false,0},{0xb00000,0x500000,false,0}};
static Bytes flash(0x1000000,255);
static const esp_partition_t *esp_partition_find_first(int,int type,const char*){
    return type==0x41?banks:type==0x42?banks+1:nullptr;
}
static uint8_t *address(const esp_partition_t *p,unsigned at,unsigned n){
    unsigned a=p->address+at;
    CHECK((a>=0x860000&&a+n<=0xa00000)||(a>=0xba0000&&a+n<=0xd00000));
    return flash.data()+a;
}
static int esp_partition_read(const esp_partition_t *p,unsigned at,void *out,unsigned n){
    memcpy(out,address(p,at,n),n);return 0;
}
static int esp_partition_erase_range(const esp_partition_t *p,unsigned at,unsigned n){
    CHECK(n==4096&&at%4096==0);memset(address(p,at,n),255,n);return 0;
}
static int esp_partition_write(const esp_partition_t *p,unsigned at,const void *src,unsigned n){
    memcpy(address(p,at,n),src,n);return 0;
}
static uint32_t esp_rom_crc32_le(uint32_t initial,const uint8_t *p,unsigned n){
    unsigned v=~initial;
    while(n--){
        v^=*p++;
        for(int b=0;b<8;++b)v=(v>>1)^((v&1)?0xedb88320u:0u);
    }
    return ~v;
}
static void *ps_calloc(size_t n,size_t bytes){return calloc(n,bytes);}
static void *ps_malloc(size_t n){return malloc(n);}
#include "bundles.h"
namespace boxgame {
static struct Archive {uint32_t size;} graphics={128},*art=&graphics;
static bool mount(){return true;}
static void drop(unsigned){}
static void clear(){}
static void forgetWorld(){}
static void fishOverlay(float){}
// INSERT_BOXGAME
static void resetShow(){}
static unsigned globalFire(unsigned,int,int){return 100;}
static void clearGlobalFire(){}
static void tap(int,int){}
static bool tapProp(int,int){return false;}
static void start(int op,int,int,int){action[data.mode]=op;}
}
// 使用真实播放方案和队列。仅在硬件输出、文件目录、闹钟响铃状态的边界提供替身。
namespace speakerDriver {
static bool on,active;
static bool enable(){return on=true;}
static bool playing(){return active;}
static bool releasedFile(const uint8_t*){return true;}
static void disable(){on=active=false;}
static bool play(uint8_t*,unsigned,unsigned,int(*)(const uint8_t*,uint32_t)){return active=on;}
}
namespace boxFiles {
constexpr unsigned slots=20;
static struct Entry {uint32_t check;} files[slots];
static const Entry &entry(unsigned slot){return files[slot];}
}
namespace quiet {static struct State {bool mute;} state;}
namespace boxSound {
constexpr unsigned Custom=11,count=Custom+boxFiles::slots;
using Program=Plan<count>;
static Program plan;
static Order<count> order;
static unsigned library=(1u<<Custom)-1;
static unsigned visible(){return library;}
static int track=-1;
static bool running,timed,alarm;
static bool isRinging(){return alarm;}
static void stop(){CHECK(!alarm);speakerDriver::active=running=timed=false;track=-1;}
static unsigned sceneAvailable(){return 7;}
static void resetOrder(int anchor=-1){order.reset(plan,esp_random(),anchor);}
static int presetSample(const uint8_t*,uint32_t){return 0;}
static bool start(int id,bool byTimer){
    if(!plan.enabled||!(library&(1u<<id))||alarm)return false;
    track=id;timed=byTimer;return speakerDriver::active=true;
}
}
#include "packevents.h"
using namespace boxgame;
namespace pk=packages;
static void install(const char *name,int dest,bool running=true,bool update=false){
    std::ifstream in(std::string(name)+".zip",std::ios::binary);
    CHECK(in);
    Bytes zip((std::istreambuf_iterator<char>(in)),std::istreambuf_iterator<char>());
    auto &db=*pk::db;
    CHECK(db.begin(zip.data(),unsigned(zip.size()),update?unsigned(dest):pk::none,db.disk.serial));
    int status=0;
    do{status=db.step();}while(status==0);
    CHECK(status==1&&db.target==dest);
    db.upload=nullptr;
    if(running)packageChanged(dest,update);
}
static void erase(unsigned s){
    CHECK(pk::manage(1,s,pk::db->disk.serial));
    CHECK(!pk::has(s));
}
static void reboot(){
    free(pk::settings);pk::settings=nullptr;
    free(pk::db);pk::db=nullptr;
    pk::selected=pk::none;pk::saveAt=0;pk::resetEffects();pk::cue={};
    current={};previous={};dirty=writable=false;saveAfter=0;layoutDirty=false;
    begin(prefs,true);CHECK(writable&&valid(current));
    mountPackages(prefs,true);CHECK(pk::settings&&pk::db&&pk::db->ready);
    resume(millis());beginEffects();
}
static void flush(unsigned elapsed=2400){
    clockMs+=elapsed;
    // 与 main.cpp 相同的顺序。layout3、pets3 各自的字节格式由独立测试负责。
    const bool layout=layoutDirty&&int32_t(clockMs-layoutDeadline)>=0;
    const bool checkpoint=layout||(dirty&&int32_t(clockMs-saveAfter)>=0);
    CHECK(savePackages(prefs,millis(),checkpoint));
    if(layout)layoutDirty=false;
    CHECK(persist(prefs,millis()));
}
static void selectSlot(unsigned s){
    CHECK(pk::manage(0,s,pk::db->disk.serial)&&pk::selected==s);
}
static void setup(){
    static uint16_t base[W*H],night[W*H];
    static notes::Book book;
    care::init();pond::init(base,73,night);
    notes::init(&book,notes::defaults(),43,0);
    CHECK(pk::mount());
    install("0",0,false);install("1",1,false);install("2",2,false);install("5",5,false);
    begin(prefs,true);
    data.mode=Farm;data.harvest=43;data.plots[4]={5,92};view().bg=2;view().style=1;
    setSky(SkySet::all());data.star=67;
    CHECK(valid(current));
    prefs.putBytes("box5",&current,sizeof(current));
    reboot();
    CHECK(pk::selected==Farm&&data.harvest==43&&pk::settings->row[Farm].fields[9]==92);
    CHECK(pk::settings->row[Fish].mask==care::elementMask());
    CHECK(pk::settings->row[Space].star==67);
    CHECK(!prefs.isKey("cbp2"));flush();CHECK(prefs.isKey("cbp2"));
    selectSlot(Space);CHECK(command(15,6,0)&&command(10,83,0));
    selectSlot(Farm);CHECK(data.plots[4].age==92&&view().style==1);
    install("a",9);install("b",10);
}
static void elementAppearanceTest(){
    selectSlot(Fish);
    const unsigned mask=care::elementMask(),extra=mask|(1u<<23);
    const int original=pond::style;
    const care::Pet first=care::data.tank[0];
    CHECK(extra!=mask&&command(3,extra,0)&&pond::style==original);
    auto &last=care::data.tank[care::data.count-1];
    last.level=4;last.xp=2;
    CHECK(last.species==23&&care::rename(last.id,"金龙"));
    const care::Pet saved=last;
    const int next=pond::style;
    CHECK(command(3,extra,0)&&pond::style==next&&last.color==saved.color);
    CHECK(command(3,mask,0)&&pond::style==next);
    CHECK(command(3,extra,0)&&pond::style==next&&last.color!=saved.color);
    CHECK(last.id==saved.id&&last.level==4&&last.xp==2&&!strcmp(last.name,"金龙"));
    CHECK(!memcmp(&first,&care::data.tank[0],sizeof(first)));
    CHECK(!command(3,0x1000000,0)&&care::elementMask()==extra);
    CHECK(command(3,0xffffff,0)&&care::valid(care::data));
    CHECK(command(3,mask,0));const int savedStyle=pond::style;
    selectSlot(Space);
    unsigned skyStyle=view().style;
    CHECK(command(10,83,0)&&view().style==skyStyle);
    const auto star=elementink::get(83);
    CHECK(star&&command(15,5,(1u<<11)|1)&&view().style==skyStyle);
    CHECK(elementink::get(72)&&elementink::get(83)==star);
    // 同一批次有移除也有新增，数量未变。包含最高编号 87。
    CHECK(command(15,5,(1u<<11)|(1u<<15)));
    CHECK(elementink::get(87)&&elementink::get(83)==star&&view().style==skyStyle);
    skyStyle=view().style;
    CHECK(command(15,5,1u<<11)&&view().style==skyStyle);
    selectSlot(Fireworks);
    CHECK(command(3,0,0)&&command(2,1,0));
    CHECK(elementink::active.empty());
    const auto at=pond::rotationPlan.styleAt;
    const auto tour=route;
    CHECK(command(3,7,0)&&view().style==1);
    const auto c0=elementink::get(0),c1=elementink::get(1),c2=elementink::get(2);
    CHECK(c0&&c1&&c2&&!elementink::get(3));
    CHECK(command(3,3,0)&&command(3,7,0)&&elementink::get(2)!=c2);
    CHECK(elementink::get(0)==c0&&elementink::get(1)==c1);
    CHECK(pond::rotationPlan.styleAt==at&&!memcmp(&tour,&route,sizeof(tour)));
    unsigned style=view().style;
    CHECK(command(3,7,0)&&command(3,3,0)&&view().style==style);
    CHECK(command(2,2,0)&&view().style==2);
    flush();reboot();
    CHECK(elementink::get(0)==c0&&elementink::get(1)==c1&&view().style==2);
    selectSlot(Space);CHECK(elementink::get(83)==star&&elementink::get(87));
    selectSlot(Fish);
    CHECK(care::elementMask()==mask&&pond::style==savedStyle);
    selectSlot(Farm);
    puts("PASS per-ID colors, fixed style/timer, batch replacement, constellation groups and reload");
}
static void fishTest(){
    const unsigned old=care::elementMask();
    install("fish",11);selectSlot(11);
    CHECK(data.mode==Fish&&care::elementMask()==7);
    flush();CHECK(!pk::saveAt&&!dirty);
    CHECK(command(3,1u<<23,0));
    CHECK(layoutDirty&&!pk::saveAt);
    flush(2300);
    // 原生布局尚未恢复时，cbp2 仍应能独自恢复本包勾选。
    CHECK(pond::selectElements(old));
    reboot();CHECK(pk::selected==11&&care::elementMask()==(1u<<23));
    selectSlot(Fish);CHECK(care::elementMask()==old);
    selectSlot(11);CHECK(care::elementMask()==(1u<<23));
    erase(11);CHECK(pk::selected==0&&care::elementMask()==old);
    flush();
}
static void cueTest(){
    CHECK(pk::assign(9,0,3)&&pk::assign(9,1,4)&&pk::assign(9,2,9));
    CHECK(!pk::assign(10,0,3)&&!pk::assign(9,1,1u<<31));
    CHECK(!pk::assign(9,2,1u<<30)&&!pk::assign(9,0,1u<<22));
    CHECK(!pk::assign(9,3,1)&&!pk::assign(9,4,1)&&!pk::assign(9,5,1));
    clockMs=0xffffff00;
    pk::trigger(2);
    Snapshot s={};capture(s);
    CHECK(s.show==2&&s.remain==3000&&s.duration==3000&&s.bundle==9&&s.refs[2]==9);
    const unsigned seq=s.pulse;
    pk::dispatch();CHECK(!pk::cue.pending&&!pk::overlay()&&pk::refs()[2]==9);
    clockMs+=1200;capture(s);CHECK(s.remain==1800&&s.pulse==seq);
    pk::trigger(2,1500);pk::dispatch();capture(s);
    CHECK(s.pulse==seq+1&&s.remain==1500&&!pk::overlay()&&pk::refs()[2]==9);
    clockMs+=1500;capture(s);CHECK(!s.remain&&s.show==-1&&!pk::overlay());
    pk::trigger(0);pk::dispatch();CHECK(!pk::overlay());
    // 模拟已解码的主题点缀。触发、倒计时结束不应收起它。
    auto &file=pk::db->items[9].prop;
    file.bytes=1;pk::privateArt=(uint16_t*)malloc(8192);
    CHECK(pk::assign(9,4,1)&&pk::overlay());
    pk::trigger(2);pk::dispatch();clockMs+=5000;capture(s);
    CHECK(!s.remain&&s.localActive&&!s.dynamic&&pk::overlay());
    CHECK(pk::assign(9,4,0)&&!pk::overlay());
    file.bytes=0;
}
static void farmTest(bool interrupted){
    selectSlot(9);CHECK(view().mask==3);
    CHECK(command(1,1,0)&&command(2,2,0)&&command(3,8,0));
    data.harvest=123;data.plots[0]={4,75};change();
    flush();CHECK(!pk::saveAt&&!dirty);
    CHECK(command(4,0,0)&&!pk::saveAt);
    const auto before=prefs.nv.at("cbp2");
    flush(2399);CHECK(before==prefs.nv.at("cbp2"));
    flush(1);CHECK(before!=prefs.nv.at("cbp2"));
    reboot();CHECK(pk::selected==9&&!view().extra&&data.harvest==123);
    cueTest();flush();
    selectSlot(10);CHECK(view().mask==5&&!pk::refs()[0]&&!pk::overlay()&&pk::cue.action==-1);
    CHECK(command(1,4,0)&&command(2,1,0)&&command(3,16,0));
    data.harvest=234;data.plots[0]={5,67};change();CHECK(pk::assign(10,0,6));
    flush();reboot();
    CHECK(pk::selected==10&&data.harvest==234&&view().mask==16&&pk::refs()[0]==6);
    selectSlot(9);
    CHECK(data.harvest==123&&data.plots[0].age==75&&view().mask==8&&view().style==2);
    CHECK(pk::refs()[0]==3&&pk::refs()[1]==4&&pk::refs()[2]==9);
    flush(interrupted?1600:2400);
    if(interrupted){
        Record stillOld={};
        CHECK(prefs.getBytes("box5",&stillOld,sizeof(stillOld))==sizeof(stillOld));
        CHECK(stillOld.state.harvest==234);
        pk::StoredSettings saved={};
        CHECK(prefs.getBytes("cbp2",&saved,sizeof(saved))==sizeof(saved)&&saved.base.selected==9);
    }
    reboot();
    CHECK(pk::selected==9&&view().mask==8&&data.harvest==123&&!view().extra);
    selectSlot(10);CHECK(data.harvest==234&&data.plots[0].age==67&&view().bg==4);
    selectSlot(Farm);CHECK(data.harvest==43&&data.plots[4].age==92&&view().bg==2);
    selectSlot(Space);CHECK(data.star==83&&skySet(current).count()==1&&skySet(current).has(83));
    pk::unlink(0,0,true);CHECK(pk::settings->row[9].refs[0]==1&&pk::settings->row[10].refs[0]==3);
}
static void profileTest(){
    namespace snd=boxSound;
    // 旧记录只有 16 组原生玩法档。点缀在 box5、两个定时器分别在各自的旧记录里。
    CHECK(pk::selected==Space&&command(8,8,1)&&command(5,2,0)&&command(13,5,0));
    flush();auto legacy=prefs.nv.at("cbp2");legacy.resize(pk::legacyBytes);
    prefs.nv["cbp2"]=legacy;
    const unsigned common=notes::followBit|4u;
    notes::config.mask=common;notes::config.minutes=10;notes::config.enabled=1;
    notes::config.direction=1;notes::config.shuffle=1;
    snd::plan.mask=12;snd::plan.enabled=snd::plan.timer=snd::plan.linked=true;
    snd::plan.volume=37;snd::plan.minutes=7;
    reboot();flush();
    CHECK(prefs.nv.at("cbp2").size()==sizeof(pk::Settings));
    for(unsigned slot:{5u,9u,10u}){
        selectSlot(slot);
        CHECK(data.fest==2&&decor().num==1&&decor().props[0].k==8&&decor().mask==5);
        CHECK(notes::config.mask==(4u|(1u<<(notes::baseGroups+data.mode)))&&notes::theme==notes::baseGroups+data.mode);
        CHECK(notes::config.minutes==10&&notes::config.shuffle&&notes::config.direction==1);
        CHECK(snd::plan.enabled&&snd::plan.linked&&snd::plan.minutes==7&&snd::plan.mask==12);
    }
    CHECK(pk::refs()[0]==3&&data.harvest==234); // 旧版动作引用与农田不变。
    // 共享一个农场渲染器，定时器、位置、勾选和动作引用均应隔离。
    CHECK(command(8,0,2)&&command(8,0,1)&&command(9,0,(135<<8)|96));
    CHECK(command(5,5,0)&&command(13,0,0));
    notes::config.mask=8;notes::config.minutes=30;notes::config.direction=0;
    notes::config.shuffle=0;notes::remaining=67000;notes::running=true;
    CHECK(snd::plan.update(snd::Enable,0,millis()));
    snd::plan.mask=1;
    selectSlot(9);
    CHECK(!notes::running&&notes::config.mask==(4u|(1u<<8))&&data.fest==2&&decor().mask==5);
    CHECK(snd::plan.enabled&&snd::plan.mask==12&&snd::plan.timer&&speakerDriver::on);
    snd::plan.start=millis()-80000;snd::plan.last=2;snd::plan.volume=13;
    snd::alarm=speakerDriver::active=true;
    selectSlot(10);
    CHECK(!snd::plan.enabled&&snd::plan.volume==13&&snd::alarm&&speakerDriver::playing());
    CHECK(notes::remaining==67000&&notes::config.mask==8&&notes::config.minutes==30);
    CHECK(decor().num==1&&decor().props[0].x==96&&decor().props[0].y==135&&data.fest==5);
    snd::alarm=false;snd::stop();speakerDriver::disable();
    clockMs+=100000;selectSlot(9);
    CHECK(snd::plan.last==2&&snd::plan.wait(millis())==340&&snd::plan.volume==13);
    snd::running=true;snd::track=2;speakerDriver::active=true;
    selectSlot(10);
    CHECK(!speakerDriver::active&&!speakerDriver::on&&!snd::running&&snd::track==-1);
    flush();
    snd::plan.enabled=true;snd::plan.mask=3;notes::config=notes::defaults();
    reboot();CHECK(pk::selected==10&&!snd::plan.enabled&&snd::plan.mask==1);
    CHECK(notes::config.mask==8&&notes::config.minutes==30&&notes::config.direction==0);
    CHECK(data.fest==5&&decor().props[0].x==96&&!decor().mask);
    // 资源删除同步清理所有玩法，即使另一个页面尚未切换到该包。
    const unsigned high=1u<<31,clip=1u<<30;
    Bytes image(46+pk::decorSize,0);image[0]='a';image[46]=22;
    CHECK(pk::db->importPicture(image.data(),unsigned(image.size()),pk::db->disk.serial));
    image[0]='b';image[46]=65;
    CHECK(pk::db->importPicture(image.data(),unsigned(image.size()),pk::db->disk.serial));
    boxFiles::files[19].check=1234;snd::library|=clip;
    auto &lib=notes::book->library;
    lib.folders=18;lib.offset[17]=lib.offset[18]=lib.offset[16];
    strcpy(lib.names[16],"first");strcpy(lib.names[17],"last");
    for(unsigned slot:{9u,10u}){
        selectSlot(slot);
        CHECK(command(8,0,2)&&command(8,31,1)&&command(8,6,1));
        CHECK(pk::assign(slot,2,high|64)&&pk::assign(slot,1,clip|8));
        CHECK(pk::assign(slot,0,(3u<<16)|2));
        snd::plan.mask=clip;notes::config.mask=notes::followBit|(1u<<17);
    }
    flush();reboot();
    CHECK(decor().props[0].k==31&&pk::refs()[2]==(high|64));
    CHECK(pk::manage(3,31,pk::db->disk.serial));
    CHECK(!pk::overlay()&&decor().num==1&&decor().props[0].k==6);
    CHECK(pk::manage(4,6,pk::db->disk.serial)&&!decor().num&&!command(8,6,1));
    CHECK(!pk::assign(10,2,high)&&!pk::assign(10,2,64)&&!command(8,31,1));
    CHECK(pk::manage(5,6,pk::db->disk.serial)&&pk::hasDecoration(6));
    snd::plan.mask=0;snd::plan.timer=false;snd::library&=~clip;pk::unlink(1,30,false);
    lib.folders=17;strcpy(lib.names[16],"last");lib.names[17][0]=0;
    notes::config.mask=notes::followBit|(1u<<16);++notes::config.epoch;
    pk::unlink(0,16,true);
    for(unsigned slot:{9u,10u}){
        selectSlot(slot);
        CHECK(!decor().num&&!pk::refs()[2]&&pk::refs()[1]==8&&!snd::plan.mask&&!snd::plan.timer);
        CHECK(notes::config.mask==(notes::followBit|(1u<<16))&&pk::refs()[0]==((1u<<16)|2));
    }
    // 上面的变更仍未写入 cbp2。模拟目录已提交、缓存未刷入就掉电、同编号文件已替换。
    image[0]='c';image[46]=66;
    CHECK(pk::db->importPicture(image.data(),unsigned(image.size()),pk::db->disk.serial));
    boxFiles::files[19].check=5678;snd::library|=clip;
    reboot();selectSlot(9);
    CHECK(decor().num==1&&decor().props[0].k==6&&pk::refs()[2]==64);
    CHECK(pk::refs()[1]==8&&!snd::plan.mask&&!snd::plan.timer);
    CHECK(notes::config.mask==(notes::followBit|(1u<<16))&&pk::refs()[0]==((1u<<16)|2));
    selectSlot(Space);flush();
    printf("PASS per-package decor, text, sound, alarm isolation, cleanup, cbp2 %zu -> %zu bytes\n",
           size_t(pk::legacyBytes),sizeof(pk::Settings));
}
static void flockTest(){
    const unsigned original=pk::selected;
    for(unsigned slot:{9u,10u}){
        selectSlot(slot);
        CHECK(command(8,0,2)&&command(8,0,1)&&command(8,32,1)&&command(8,39,1));
        CHECK(decor().num==3&&!command(8,44,1));
    }
    flush();reboot();
    CHECK(decor().num==3&&decor().props[1].k==32&&decor().props[2].k==39);
    CHECK(pk::manage(4,32,pk::db->disk.serial));
    CHECK(!pk::hasDecoration(32)&&pk::hasDecoration(0)&&pk::hasDecoration(39));
    CHECK(pk::manage(4,39,pk::db->disk.serial));
    CHECK(pk::hiddenDecor(pk::db->disk)==(uint64_t(129)<<32));
    flush();reboot();
    for(unsigned slot:{9u,10u}){
        selectSlot(slot);
        CHECK(decor().num==1&&decor().props[0].k==0&&!command(8,39,1));
        CHECK(command(8,0,2));
    }
    CHECK(pk::manage(5,32,pk::db->disk.serial)&&pk::manage(5,39,pk::db->disk.serial));
    CHECK(!pk::hiddenDecor(pk::db->disk)&&command(8,39,1)&&command(8,39,0));
    for(unsigned slot:{9u,10u}){
        selectSlot(slot);
        CHECK(command(8,0,2));
        for(unsigned id:{32u,0u,40u,41u,42u,43u,7u,8u,39u})CHECK(command(8,id,1));
        CHECK(!command(8,1,1)&&decor().num==9);
        CHECK(command(9,43,(int(slot*10)<<8)|120));
    }
    flush();CHECK(prefs.nv.at("cbp2").size()==pk::propsBytes);reboot();
    for(unsigned slot:{9u,10u}){
        selectSlot(slot);
        CHECK(decor().num==9&&decor().props[5].k==43&&decor().props[5].y==slot*10);
    }
    CHECK(pk::manage(4,40,pk::db->disk.serial)&&pk::manage(4,43,pk::db->disk.serial));
    CHECK(pk::hiddenDecor(pk::db->disk)==(uint64_t(9)<<40));
    flush();reboot();
    for(unsigned slot:{9u,10u}){
        selectSlot(slot);
        CHECK(decor().num==7&&decor().props[2].k==41&&decor().props[3].k==42&&decor().props[6].k==39);
        CHECK(!command(8,43,1)&&command(8,0,2));
    }
    CHECK(pk::manage(5,40,pk::db->disk.serial)&&pk::manage(5,43,pk::db->disk.serial));
    flush();CHECK(prefs.nv.at("cbp2").size()==sizeof(pk::Settings));reboot();
    CHECK(!pk::hiddenDecor(pk::db->disk)&&!decor().num);
    selectSlot(original);
}
static void resourceTest(){
    namespace snd=boxSound;
    const unsigned original=pk::selected;
    // 隐藏音效和点缀、用户编辑的预置分类不会被作者的默认值选中。
    CHECK(pk::manage(4,11,pk::db->disk.serial));
    snd::library&=~(1u<<5);
    auto &id=notes::book->library.id[notes::book->library.offset[3]];
    auto before=id;id=0;
    install("refs",11);
    id=before;snd::library|=1u<<5;
    CHECK(pk::manage(5,11,pk::db->disk.serial));
    selectSlot(11);
    CHECK(pk::refs()[0]==4&&snd::plan.mask==4&&!pk::refs()[2]&&pk::refs()[3]&&pk::refs()[4]);
    CHECK(pk::overlay()&&decor().num==4&&decor().props[0].k==10&&decor().props[3].k==41);
    CHECK(decor().props[3].x==110&&decor().props[3].y==132);
    CHECK(!snd::plan.enabled);
    CHECK(snd::plan.update(snd::Enable,1,millis())&&speakerDriver::enable());
    snd::plan.linked=true;
    pk::trigger(1);pk::dispatch();
    CHECK(notes::playing==2&&snd::track==-1&&!pk::clip&&!speakerDriver::playing());
    CHECK(pk::playLocal(false)&&snd::track==34&&pk::clip);
    snd::stop();pk::trigger(1);pk::dispatch();
    CHECK(snd::track==-1&&!pk::clip&&!speakerDriver::playing());
    snd::stop();flush();reboot();
    CHECK(pk::selected==11&&pk::overlay()&&decor().num==4&&snd::plan.mask==4);
    CHECK(command(8,0,2)&&pk::assign(11,4,0)&&pk::assign(11,3,0)&&pk::assign(11,1,8));
    CHECK(pk::assign(11,0,0));
    flush();install("update",11,true,true);
    CHECK(!pk::overlay()&&!decor().num&&!pk::refs()[0]&&pk::refs()[1]==8);
    CHECK(pk::manage(2,11,pk::db->disk.serial));
    flush();reboot();
    CHECK(!pk::overlay()&&!decor().num&&!pk::refs()[0]&&pk::refs()[1]==8&&!pk::refs()[3]);
    selectSlot(original);erase(11);flush();
    puts("PASS REF1 defaults, hidden and personal resources, mix, update, rollback and reboot");
}
static void playlistTest(){
    const auto original=pk::selected;
    const auto saved=pk::settings->row[Farm].harvest;
    resetInteractionDefaults();
    for(unsigned slot:{0u,1u,2u,5u}){
        selectSlot(slot);
        constexpr unsigned audio[]={2,0,3,4,31,6};
        CHECK(notes::effective()==(1u<<(notes::baseGroups+slot)));
        CHECK(boxSound::plan.playlist()==(1ull<<audio[slot]));
        CHECK(!boxSound::plan.linked&&!boxSound::plan.timer&&!notes::config.enabled);
    }
    CHECK(pk::settings->row[Farm].harvest==saved);
    selectSlot(0);
    notes::config.mask=0;boxSound::plan.mask=0;
    notes::config.minutes=boxSound::plan.minutes=0;
    flush();reboot();
    CHECK(!notes::effective()&&!boxSound::plan.playlist());
    CHECK(!notes::config.minutes&&!boxSound::plan.minutes);
    boxSound::plan.layers=7;changed();flush();reboot();
    CHECK(boxSound::plan.layers==7);
    pk::unlinkSceneSound(32);
    CHECK((pk::settings->play[0].reserved&7u)==5);
    resetInteractionDefaults();flush();reboot();
    CHECK(notes::effective()==64&&boxSound::plan.playlist()==4);
    // 删除前面的全局分类后，专属引用跟随新编号。移除声音不影响文字。
    auto &lib=notes::book->library;
    lib.folders=18;lib.offset[17]=lib.offset[18]=lib.offset[16];
    strcpy(lib.names[16],"first");strcpy(lib.names[17],"private");
    boxFiles::files[19].check=5678;boxSound::library|=1u<<30;
    pk::ownerLinks(0,false,1u<<17);pk::ownerLinks(0,true,1u<<30);
    CHECK(!pk::privateMask(false,0)&&pk::privateMask(true,1)==(1u<<30));
    pk::unlink(0,16,true);--lib.folders;strcpy(lib.names[16],"private");flush();reboot();
    CHECK(prefs.nv.at("cbp2").size()==pk::ownerBytes);
    CHECK(pk::owned(0,false)==(1u<<16)&&pk::owned(0,true)==(1u<<30));
    selectSlot(Fireworks);
    CHECK(elementink::active.empty()&&command(3,0,0)&&command(3,1,0));
    const auto picked=elementink::get(0);
    flush();reboot();
    CHECK(prefs.nv.at("cbp2").size()==sizeof(pk::StoredSettings));
    CHECK(picked&&elementink::get(0)==picked);
    CHECK(pk::owned(0,false)==(1u<<16)&&pk::owned(0,true)==(1u<<30));
    selectSlot(Fish);CHECK(elementink::active.empty());
    pk::unlink(1,30,false);CHECK(!pk::owned(0,true)&&pk::owned(0,false)==(1u<<16));
    pk::unlink(0,16,true);CHECK(!pk::privateMask(false));
    selectSlot(original);
    puts("PASS per-theme references, defaults, zero interval, empty lists, scene audio and restart");
}
static void tourTest(){
    CHECK(data.mode==Space&&data.tour);
    CHECK(pk::nextSlot(5)==9&&pk::nextSlot(10)==0);
    pond::rotationPlan.sceneMinutes=pond::rotationPlan.styleMinutes=1;
    resetTour(clockMs);
    for(int k=0;k<3;++k){clockMs+=60000;tick(clockMs);}
    CHECK(pk::selected==9&&data.mode==Farm);
    erase(9);CHECK(pk::selected==0);
    install("c",9);selectSlot(9);
    CHECK(view().mask==9&&!pk::refs()[0]&&!pk::refs()[1]);
    for(unsigned slot:{0u,1u,2u,5u,10u,9u})erase(slot);
    CHECK(pk::selected==pk::none&&data.mode==Fish&&!data.tour);
    flush();reboot();
    CHECK(pk::selected==pk::none&&!pk::meta()&&data.mode==Fish&&!data.tour);
}
int main(int argc,char**){
    setup();elementAppearanceTest();fishTest();farmTest(argc>1);profileTest();flockTest();resourceTest();playlistTest();tourTest();
    if(argc>1)puts("PASS mixed-age box5 / cbp2 restart after 1600 ms");
    puts("PASS S3 profile migration, two custom farms, NVS restart, refs, cue, rotation, removal");
}
