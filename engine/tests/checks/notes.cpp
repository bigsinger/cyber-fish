// 使用设备端实际的轮播、字形和增删逻辑。虚拟毫秒时钟不依赖主机时区或睡眠。
#include "notes.h"
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

namespace ns=notes;
using Bytes=std::vector<uint8_t>;
static ns::Book memory;
static void choose(unsigned f){ns::config.mask=uint16_t(1u<<f);ns::resetQueue();}
static uint16_t target[W*H];

static void reset(uint32_t now=0) {
    memset(&memory,0,sizeof(memory));
    ns::init(&memory,ns::defaults(),123,now);
    assert(ns::valid(ns::config) && ns::status().playing==-1);
    assert(!ns::status().enabled && ns::status().wait==300);
}

static void step(uint32_t now,bool events=true) {
    ns::tick(now,events);
    ns::draw();
}

static void schedule() {
    static_assert(ns::period==300000,"five real minutes");
    reset();
    step(300000);
    assert(ns::playing==-1 && ns::remaining==300000);
    ns::enable(true);
    step(599999);
    assert(ns::playing==-1 && ns::remaining==1 && ns::status().wait==1);
    step(600000);
    assert(ns::automaticCard && ns::playing==2 && ns::indexNow==0 && ns::status().next==1);
    step(600001,false); // 主开关关掉时，停止自动卡片并冻结剩余时间。
    assert(ns::playing==-1 && ns::remaining==300000);
    step(910000,false);
    step(1209999);
    assert(ns::playing==-1 && ns::remaining==1);
    step(1210000);
    assert(ns::playing==2 && ns::indexNow==1);
    ns::enable(false);
    assert(ns::playing==-1);
    step(1510000);
    assert(ns::status().next==2 && ns::playing==-1);
    assert(ns::play(1,5,1510000,false)); // 关闭自动轮播仍可手动播放
    step(1511000,false);
    assert(ns::playing==1 && ns::status().next==2 && !ns::automaticCard);

    // 手动预览跨过触发点时，先读完预览，随后仍从原本应播的第一条开始。
    reset();ns::enable(true);
    step(299000);
    assert(ns::play(2,6,299000,false));
    uint32_t end=299000+memory.card.durationMs;
    step(300000);
    assert(ns::playing==2 && ns::indexNow==6 && ns::status().next==0 && ns::remaining==0);
    step(end-1);assert(ns::indexNow==6);
    step(end);assert(ns::playing==-1 && ns::status().next==0);
    step(end+1);assert(ns::indexNow==0 && ns::status().next==1 && ns::automaticCard);
    choose(3);
    assert(ns::playing==-1 && ns::remaining==300000 && ns::status().next==0);
    choose(2);
    assert(ns::status().next==0);

    // 分别让计时周期和播放窗口跨过 millis() 的 32 位回绕点。
    for(uint32_t start:{UINT32_MAX-1000u,UINT32_MAX-301000u}) {
        reset(start); ns::enable(true);
        step(start+299999);assert(ns::playing==-1 && ns::remaining==1);
        uint32_t due=start+300000;
        step(due);assert(ns::indexNow==0 && ns::playing==2);
        step(due+memory.card.durationMs-1);assert(ns::playing==2);
        step(due+memory.card.durationMs);assert(ns::playing==-1);
        step(due+300000);assert(ns::indexNow==1);
    }
}

// 记录格式由测试独立组装，不依赖网页生成器。
static Bytes record(const std::string &text,unsigned n) {
    Bytes data(2+text.size()+n*51,0);
    data[0]=uint8_t(n);
    memcpy(data.data()+1,text.data(),text.size());
    for(unsigned i=0;i<n;++i) {
        auto pos=2+text.size()+51*i;
        data[pos]=uint8_t(i%20+1);
        data[pos+1]=0x80;
    }
    return data;
}
static bool validRecord(const Bytes &b){return ns::check(b.data(),b.size());}

static void presets() {
    reset();
    assert(!ns::play(0,0,0,false) && !ns::play(1,8,0,false) && !ns::play(6,0,0,false));
    constexpr auto letters=sizeof(notepresets::alphabet)/sizeof(noteart::Glyph);
    for(unsigned f=1;f<6;++f) {
        choose(f);
        assert(ns::count(f)==8);
        for(unsigned i=0;i<8;++i) {
            const auto &p=notepresets::groups[f-1][i];
            assert(p.count>0 && p.count<=32 && !strcmp(p.text,ns::text(f,i)));
            Bytes data=record(p.text,p.count);
            auto *first=data.data()+2+strlen(p.text);
            for(int j=0;j<p.count;++j) {
                assert(p.glyphs[j]<letters);
                const auto &g=notepresets::alphabet[p.glyphs[j]];
                memcpy(first+51*j,&g,51);
            }
            assert(validRecord(data));
            ns::config.direction=i%5;
            assert(ns::play(f,i,0,false));
            assert(ns::heading>=0 && ns::heading<=3 && (i%5==4||unsigned(ns::heading)==i%5));
            assert(memory.card.category==f && memory.card.direction==ns::heading);
            assert(!memcmp(memory.glyphs,first,p.count*51));
            step(1000);
            assert(ns::playing==int(f) && ns::indexNow==int(i) && ns::status().next==0);
            step(memory.card.durationMs);assert(ns::playing==-1);
        }
    }
    reset();ns::enable(true);
    for(unsigned i=1;i<=9;++i) {
        step(i*300000);
        assert(ns::indexNow==int((i-1)%8) && ns::status().next==i%8);
        step(i*300000+memory.card.durationMs);
    }
}

static void records() {
    assert(!ns::check(nullptr,0));
    auto single=record("A",1);
    assert(single.size()==54 && validRecord(single));
    assert(validRecord(record("A 鱼🌙",4)));
    assert(!validRecord(record(" \xE3\x80\x80",2)));
    assert(!validRecord(record("AB",1)));
    assert(!validRecord(record("A\nB",3)));
    assert(!validRecord(record("\xED\xA0\x80",1))); // UTF-16 代理区
    assert(!validRecord(record("\xC0\x80",1)));     // 超长编码
    assert(!validRecord(record("\xF4\x90\x80\x80",1)));
    assert(!validRecord(record("\xE9\xB1",1)));     // 截断的汉字
    auto bad=single;bad[2]='x';assert(!validRecord(bad));
    bad=single;bad[3]=0;assert(!validRecord(bad));
    bad=single;bad[3]=21;assert(!validRecord(bad));
    bad=single;bad[4]=0;assert(!validRecord(bad));
    bad=single;bad[4]=0x40;assert(!validRecord(bad)); // 唯一的点在宽度 1 之外
    bad=single;bad[3]=19;bad.back()|=1;
    assert(!validRecord(bad)); // 正常笔画之外，末行第 20 列还有一个越界点
    bad[3]=20;assert(validRecord(bad));
    assert(!validRecord(record(std::string(65,'A'),65)));
    std::string full;
    for(int i=0;i<64;i++)full+="🌙";
    auto maxRecord=record(full,64);
    assert(maxRecord.size()==3522 && validRecord(maxRecord));
    assert(!ns::check(maxRecord.data(),maxRecord.size()-1));
    maxRecord.push_back(0);assert(!validRecord(maxRecord));
}

// 使用真实的双副本写入和提交逻辑；仅替换硬件、计时与 NVS。
#include "notestore_mock.h"
#include <cstdlib>
#include <map>
static std::map<std::string,Bytes> nvs;
static bool failIndex=false;
constexpr int NVS_READONLY=1,ESP_ERR_NVS_NOT_FOUND=-7;
using nvs_handle_t=int;
static int nvs_open(const char*,int,nvs_handle_t *h){*h=1;return ESP_OK;}
static void nvs_close(nvs_handle_t){}
static int nvs_get_blob(nvs_handle_t,const char *key,void *data,size_t *len){
    auto it=nvs.find(key);if(it==nvs.end())return ESP_ERR_NVS_NOT_FOUND;
    auto &v=it->second;
    if(*len<v.size())return -2;
    memcpy(data,v.data(),v.size());*len=v.size();return ESP_OK;
}
struct Preferences {
    size_t putBytes(const char *key,const void *data,size_t len){
        if(failIndex&&(!strcmp(key,"tips2")||!strcmp(key,"tips4")))return 0;
        const uint8_t *p=static_cast<const uint8_t*>(data);
        nvs[key]=Bytes(p,p+len);return len;
    }
};
static Preferences prefs;
static uint32_t esp_random(){static uint32_t seed=100;return ++seed;}
static uint32_t millis(){return ns::last;}
static void *ps_malloc(size_t n){return malloc(n);}
namespace remote {
enum Op {NOTE_AUTO,NOTE_MASK,NOTE_DIR,NOTE_PLAY,NOTE_STOP,NOTE_REMOVE,NOTE_SHUFFLE,NOTE_MINUTES,NOTE_STEP,NOTE_RUN,NOTE_FOLLOW,NOTE_TEXT};
enum Reply {ACCEPT,BUSY,VISITING,NEED_FISH,INVALID,FULL,EMPTY,NEED_PAIR,NO_SAVE,NOTE_STALE,NOTE_EMPTY,NOTE_READONLY};
struct Request {Op op;uint32_t a,b,c;uint8_t *body;};
constexpr int pdTRUE=1,libraryLock=1;
inline int pdMS_TO_TICKS(int n){return n;}
inline int xSemaphoreTake(int,int){return pdTRUE;}
inline void xSemaphoreGive(int){}
}
#include "notemanager.h"
using namespace remote;
static void boot(){
    if(ns::book&&ns::book!=&memory){
        for(auto *p:ns::book->custom)free(p);
        free(ns::book);
    }
    ns::begin(prefs,true);
    assert(ns::book);
}
static Reply cmd(Op op,unsigned a=0,unsigned b=0,unsigned c=0){
    Reply r=ns::handle({op,a,b,c,nullptr});
    ns::persist(prefs,true);
    return r;
}
static Reply replace(unsigned f,const std::string &label,const std::vector<Bytes> &lines,uint32_t rev=0){
    Bytes packet(5);packet.push_back(uint8_t(label.size()));
    packet.insert(packet.end(),label.begin(),label.end());
    for(auto &line:lines){
        // 两个字节表示直接引用该组之前的行，也用于构造损坏的长度字段。
        if(line.size()!=2){
            packet.push_back(uint8_t(line.size()));packet.push_back(uint8_t(line.size()>>8));
        }
        packet.insert(packet.end(),line.begin(),line.end());
    }
    return ns::handle({NOTE_TEXT,f,rev?rev:ns::revision,uint32_t(packet.size()-5),packet.data()});
}
static void library(){
    internal=notestore::detail::buffer;
    assert(notestore::begin());
    ns::Legacy original={};
    original.version=1;original.direction=4;original.enabled=1;original.next[0]=1;
    for(unsigned i=0;i<32;i++)original.order[i]=31-i;
    prefs.putBytes("tips1",&original,sizeof(original));
    auto a=record("早安",2),b=record("晚安",2),c=record("明天见",3);
    assert(notestore::write(0,b.data(),b.size())&&notestore::write(17,a.data(),a.size()));
    boot();
    assert(ns::writable&&ns::config.mask==1&&ns::status().next==1&&ns::count(0)==2);
    assert(!strcmp(ns::text(0,0),"早安")&&!strcmp(ns::text(0,1),"晚安"));
    assert(!nvs.count("tips2"));
    unsigned startRev=ns::revision;
    assert(replace(6,"家人",{b,c})==ACCEPT&&ns::count(6)==2&&ns::config.mask==65);
    assert(!strcmp(ns::text(6,0),"晚安")&&!strcmp(ns::text(6,1),"明天见"));
    assert(ns::status().count==4&&ns::revision!=startRev);
    assert(replace(6,"家人",{a},startRev)==NOTE_STALE);
    assert(replace(7,"家人",{})==INVALID);
    assert(replace(7,"",{})==INVALID);
    assert(replace(7," \t",{})==INVALID);
    assert(replace(7,"0123456789abcdefg",{})==INVALID);
    assert(replace(7,"猫猫",{})==ACCEPT);
    assert(replace(0,"给自己",{{1,128},{0,128}})==ACCEPT);
    assert(ns::count(0)==2&&!strcmp(ns::text(0,0),"晚安")&&!strcmp(ns::text(0,1),"早安"));
    assert(replace(0,"给自己",{{1,128},{1,128}})==INVALID);
    assert(replace(0,"给自己",{{2,128}})==INVALID);
    assert(replace(0,"给自己",{{255,127}})==INVALID);
    auto bad=c;bad[0]=64;
    int writes=mutations;
    assert(replace(0,"给自己",{a,b,bad})==INVALID&&mutations==writes);
    boot();
    assert(ns::writable&&ns::status().count==4&&ns::config.mask==193);
    assert(!strcmp(ns::text(0,0),"晚安")&&!strcmp(ns::text(6,1),"明天见"));
    assert(cmd(NOTE_REMOVE,6,ns::revision)==ACCEPT);
    assert(ns::config.mask==65&&ns::book->library.folders==7&&!strcmp(ns::book->library.names[6],"猫猫"));
    assert(cmd(NOTE_REMOVE,1,ns::revision)==INVALID);
    assert(cmd(NOTE_MASK,512,ns::revision)==INVALID);
    const auto &p=notepresets::groups[0][0];
    auto sentence=record(p.text,p.count);
    assert(replace(1,"爱",{sentence,b,sentence})==ACCEPT);
    assert(ns::count(1)==3&&ns::idAt(1,0)==32&&ns::idAt(1,1)<32&&ns::idAt(1,2)<32);
    assert(replace(1,"爱",{sentence})==ACCEPT&&ns::idAt(1,0)==32);
    boot();assert(ns::writable&&ns::count(1)==1);
    for(unsigned f=7;f<12;f++)assert(replace(f,"类型"+std::to_string(f),{})==ACCEPT);
    assert(replace(12,"第十三类",{})==INVALID);
    assert(replace(0,"给自己",{})==ACCEPT);
    std::vector<Bytes> many(32,record(std::string(64,'A'),64));
    assert(replace(6,"慢慢来",many)==ACCEPT&&ns::count(6)==32);
    assert(replace(7,"类型7",{a})==FULL);
    many.push_back(b);
    assert(replace(6,"慢慢来",many)==FULL&&ns::count(6)==32);
    boot();assert(ns::writable&&ns::count(6)==32);
    assert(replace(6,"慢慢来",{a,b})==ACCEPT);
    assert(cmd(NOTE_PLAY,6,1,ns::revision)==ACCEPT&&ns::book->card.category==0);
    assert(!memcmp(ns::book->glyphs,b.data()+8,2*51));
}
static void powerAndConcurrency(){
    auto a=record("早安",2),b=record("晚安",2),c=record("明天见",3);
    auto before=flash;
    unsigned rev=ns::revision;
    failIndex=true;  // 所有字形已写完，NVS 目录提交失败
    assert(replace(6,"新名称",{c,c})==NO_SAVE);
    assert(ns::revision==rev&&!strcmp(ns::text(6,0),"早安"));
    failIndex=false;
    boot();
    assert(ns::writable&&!strcmp(ns::book->library.names[6],"慢慢来"));
    assert(!strcmp(ns::text(6,0),"早安")&&!strcmp(ns::text(6,1),"晚安"));
    auto oldCatalog=nvs;
    flash=before;boot();
    int first=mutations;
    assert(replace(6,"新名称",{c,c})==ACCEPT);
    int ops=mutations-first;
    assert(ops>4);
    for(int cut=1;cut<=ops;cut++)for(unsigned n:{0u,2u,128u,4096u}){
        flash=before;nvs=oldCatalog;boot();stop=cut;prefix=n;
        assert(replace(6,"新名称",{c,c})==NO_SAVE);
        stop=-1;boot();
        // 非活动扇区头不完整时禁止再次写入，但仍能读取已提交的记录。
        assert(ns::count(6)==2&&!strcmp(ns::text(6,0),"早安")&&!strcmp(ns::text(6,1),"晚安"));
        if(ns::writable)assert(replace(6,"新名称",{b,a})==ACCEPT);
    }
    flash=before;nvs=oldCatalog;boot();
    assert(replace(6,"新名称",{c,c})==ACCEPT);boot();
    assert(!strcmp(ns::text(6,0),"明天见")&&!strcmp(ns::text(6,1),"明天见"));
    auto catalog=nvs["tips2"];
    nvs["tips2"].pop_back();boot();
    assert(!ns::writable&&replace(6,"拒绝",{b})==NOTE_READONLY);
    assert(ns::count(1)==8);
    nvs["tips2"]=catalog;boot();assert(ns::writable);
}
static void playlist(){
    assert(cmd(NOTE_MASK,0,ns::revision)==ACCEPT);
    boot();
    assert(ns::status().mask==0&&ns::status().count==0&&cmd(NOTE_STEP,1)==NOTE_EMPTY);
    assert(cmd(NOTE_MASK,6,ns::revision)==ACCEPT&&ns::status().count==9);
    assert(cmd(NOTE_MINUTES,1)==ACCEPT&&ns::remaining==60000);
    assert(cmd(NOTE_AUTO,1)==ACCEPT);
    ns::tick(60000,true);ns::persist(prefs,true);
    assert(ns::playing==1&&ns::indexNow==0&&ns::status().folder==2&&ns::status().next==0);
    boot();
    assert(ns::status().count==9&&ns::config.minutes==1&&ns::status().folder==2&&ns::status().next==0);
    for(unsigned i=0;i<8;i++)assert(cmd(NOTE_STEP,1)==ACCEPT&&ns::playing==2&&unsigned(ns::indexNow)==i);
    assert(cmd(NOTE_STEP,1)==ACCEPT&&ns::playing==1);
    assert(cmd(NOTE_STEP,0)==ACCEPT&&ns::playing==2&&ns::indexNow==7);
    assert(cmd(NOTE_STEP,1)==ACCEPT&&ns::playing==1);
    assert(cmd(NOTE_SHUFFLE,1)==ACCEPT);
    assert(cmd(NOTE_MASK,126,ns::revision)==ACCEPT);
    int prev=-1;
    for(int round=0;round<128;round++){
        bool played[ns::tracks]={};
        for(unsigned i=0;i<ns::status().count;i++){
            if(i%8==0){ns::dirty=true;ns::persist(prefs,true);boot();}
            assert(cmd(NOTE_STEP,1)==ACCEPT);
            int item=ns::idAt(ns::playing,ns::indexNow);
            assert(prev!=item&&!played[item]);
            played[item]=true;
            if(prev!=-1){
                assert(cmd(NOTE_STEP,0)==ACCEPT&&ns::idAt(ns::playing,ns::indexNow)==prev);
                assert(cmd(NOTE_STEP,1)==ACCEPT&&ns::idAt(ns::playing,ns::indexNow)==item);
            }
            prev=item;
        }
    }
    assert(cmd(NOTE_RUN,1)==ACCEPT&&ns::status().running);
    uint8_t f=ns::status().folder,i=ns::status().next;
    step(ns::book->card.durationMs,false);
    step(ns::last+1,false);
    assert(ns::status().running&&ns::playing==f&&ns::indexNow==i);
    assert(cmd(NOTE_PLAY,1,0,ns::revision)==ACCEPT&&!ns::running);
    assert(cmd(NOTE_STOP)==ACCEPT&&ns::playing==-1);
}
#if defined(CYBERBOX_S3)
static void intervals(){
    ns::last=0;nvs.clear();flash.assign(span,255);boot();
    assert(cmd(NOTE_MASK,1u<<6,ns::revision,1)==ACCEPT);
    assert(ns::interval(0)&&ns::interval(1)&&ns::interval(255)&&!ns::interval(256));
    for(unsigned minutes:{1u,0u})for(bool timer:{true,false}){
        assert(cmd(NOTE_MINUTES,minutes)==ACCEPT);
        assert(cmd(timer?NOTE_AUTO:NOTE_RUN,1)==ACCEPT);
        step(ns::last+1,false);assert(ns::playing==6);
        const int current=ns::indexNow;
        step(ns::started+ns::book->card.durationMs,false);
        assert(ns::playing<0&&ns::remaining==minutes*60000);
        if(minutes){step(ns::last+59999,false);assert(ns::playing<0&&ns::remaining==1);}
        step(ns::last+1,false);assert(ns::playing==6&&ns::indexNow!=current);
        assert(cmd(NOTE_STOP)==ACCEPT);
        step(ns::last+600000,false);assert(ns::playing<0&&!ns::running&&!ns::config.enabled);
    }
}
static void followNotes(){
    ns::last=0;nvs.clear();flash.assign(span,255);boot();
    ns::setMode(0);
    const unsigned selection=(1u<<1)|(1u<<6)|(1u<<9);
    assert(!ns::status().follow&&ns::status().effective==ns::status().mask);
    assert(cmd(NOTE_MASK,selection,ns::revision)==ACCEPT);
    assert(cmd(NOTE_AUTO,1)==ACCEPT);
    assert(cmd(NOTE_FOLLOW,2)==INVALID&&cmd(NOTE_FOLLOW,1)==ACCEPT);
    assert(ns::status().mask==selection&&ns::status().count==16&&ns::status().effective==66);
    assert(ns::status().folder==6&&ns::status().follow);
    assert(cmd(NOTE_MINUTES,5)==ACCEPT);
    step(241000,false);assert(ns::remaining==59000);
    ns::setMode(5);assert(ns::status().folder==11&&ns::remaining==59000);
    step(300000,false);assert(ns::playing==11&&ns::automaticCard);
    ns::setMode(2);assert(ns::playing==-1&&ns::remaining==300000);
    assert(cmd(NOTE_RUN,1)==ACCEPT&&ns::playing==8);
    for(unsigned m=0;m<9;m++){
        ns::setMode(m);step(300001+m);
        assert(ns::status().running&&ns::playing==int(m+6)&&ns::indexNow==0);
        assert(ns::status().effective==(2u|(1u<<(m+6))));
    }
    assert(cmd(NOTE_MASK,2|(1u<<15),ns::revision)==ACCEPT);
    assert(ns::status().count==40&&ns::status().follow);
    ns::setMode(9);assert(ns::theme==14);
    ns::setMode(3);assert(ns::status().count==48&&ns::status().follow);
    ns::setMode(5);step(300015);
    assert(cmd(NOTE_MASK,2,ns::revision)==ACCEPT);
    step(300016);
    assert(cmd(NOTE_STOP)==ACCEPT);
    for(int i=1;i<=8;i++)assert(cmd(NOTE_STEP,1)==ACCEPT&&ns::playing==(i==8?1:11));
    assert(cmd(NOTE_MASK,4,ns::revision)==ACCEPT);
    assert(ns::status().mask==selection+2&&ns::status().effective==(4|2048));
    assert(replace(16,"通用一",{record("早安",2)})==ACCEPT);
    assert(replace(17,"通用二",{record("晚安",2)})==ACCEPT);
    assert(ns::status().mask==selection+2); // 资源入库不勾选
    assert(cmd(NOTE_MASK,4|(3u<<16),ns::revision)==ACCEPT);
    assert(cmd(NOTE_REMOVE,16,ns::revision)==ACCEPT);
    boot();assert(ns::status().follow&&ns::writable&&ns::status().count==17);
    assert(ns::status().mask==selection+2+65536&&ns::status().effective==(4|2048|65536));
    assert(cmd(NOTE_SHUFFLE,1)==ACCEPT);
    bool seen[ns::tracks]={};
    for(int i=0;i<17;i++){
        assert(cmd(NOTE_STEP,1)==ACCEPT);
        assert(ns::playing==2||ns::playing==11||ns::playing==16);
        unsigned id=ns::idAt(ns::playing,ns::indexNow);assert(!seen[id]);seen[id]=true;
    }
    assert(cmd(NOTE_FOLLOW,0)==ACCEPT);boot();
    assert(!ns::status().follow&&ns::status().count==33&&ns::status().effective==selection+2+65536);
    assert(cmd(NOTE_FOLLOW,1)==ACCEPT&&cmd(NOTE_MASK,0,ns::revision)==ACCEPT);
    assert(replace(11,"空星海",{})==ACCEPT);
    assert(ns::status().count==0&&cmd(NOTE_RUN,1)==NOTE_EMPTY);
    ns::setMode(1);assert(ns::status().count==8);
    // 旧版仅清除通用项。明确手选请求会一次性退出跟随并替换整个列表。
    assert(cmd(NOTE_RUN,1)==ACCEPT&&ns::running);
    assert(cmd(NOTE_MASK,0,ns::revision+1,1)==NOTE_STALE);
    assert(cmd(NOTE_MASK,0,ns::revision,2)==INVALID);
    assert(ns::status().follow&&ns::status().running);
    assert(cmd(NOTE_MASK,0,ns::revision,1)==ACCEPT);
    assert(!ns::status().follow&&!ns::status().running&&ns::status().playing<0);
    boot();ns::setMode(3);step(ns::last+600000);
    assert(!ns::status().enabled&&!ns::status().follow&&!ns::status().mask);
    assert(ns::status().playing<0&&ns::status().count==0&&cmd(NOTE_RUN,1)==NOTE_EMPTY);
    assert(cmd(NOTE_FOLLOW,1)==ACCEPT&&ns::status().effective==(1u<<9));
    const unsigned all=(1u<<ns::book->library.folders)-1;
    assert(cmd(NOTE_MASK,all,ns::revision,1)==ACCEPT);
    boot();assert(!ns::status().follow&&ns::status().effective==all);
    assert(ns::status().count==137);
}
static void moveNotes(){
    nvs.clear();flash.assign(span,255);boot();
    auto move=[](uint8_t f,uint8_t i,uint8_t to,unsigned rev=0){
        uint8_t packet[]={uint8_t(128+f),0,0,0,0,0,i,to};
        return ns::handle({NOTE_TEXT,f,rev?rev:ns::revision,3,packet});
    };
    const std::string original=ns::text(15,3);
    const auto id=ns::idAt(15,3);
    assert(move(15,3,15)==INVALID&&move(15,3,22)==INVALID&&move(15,99,1)==INVALID);
    failIndex=true;assert(move(15,3,0)==NO_SAVE);failIndex=false;
    boot();assert(ns::idAt(15,3)==id&&!ns::count(0));
    const auto rev=ns::revision;
    assert(move(15,3,0)==ACCEPT&&move(15,3,0,rev)==NOTE_STALE);
    boot();assert(ns::count(15)==23&&ns::idAt(0,0)==id&&ns::text(0,0)==original);
    assert(cmd(NOTE_PLAY,0,0,ns::revision)==ACCEPT&&ns::book->card.rows);
    assert(replace(16,"转组目录",{record("晚安",2)})==ACCEPT);
    const int writes=mutations;
    assert(move(0,0,16)==ACCEPT&&move(16,0,1)==ACCEPT);
    boot();assert(!ns::count(0)&&ns::count(16)==1&&ns::idAt(16,0)==id&&ns::text(16,0)==original);
    assert(cmd(NOTE_PLAY,16,0,ns::revision)==ACCEPT&&ns::book->card.rows);
    assert(ns::text(1,8)==std::string("晚安")&&mutations==writes);
    // 源组重新填入同文时不能让两个组引用同一预置编号。
    assert(replace(15,"语录",{record(original,notepresets::groups[14][3].count)})==ACCEPT);
    boot();assert(ns::idAt(15,0)!=id&&ns::text(15,0)==original&&ns::text(16,0)==original);
    assert(move(16,0,15)==ACCEPT&&cmd(NOTE_REMOVE,16,ns::revision)==ACCEPT);
    boot();assert(ns::idAt(15,1)==id&&ns::valid(ns::book->library));
}
static void boxNotes(){
    static_assert(ns::groups==22&&ns::presetGroups==16&&ns::tracks==176,"S3 catalog");
    internal=notestore::detail::buffer;
    assert(notestore::begin());
    boot();
    for(unsigned f=1;f<ns::presetGroups;f++){
        assert(ns::count(f)==(f==15?24:f==9?16:8));
        for(unsigned i=0;i<ns::presets(f);i++){
            const auto &p=notepresets::groups[f-1][i];
            assert(ns::play(f,i,0,false));
            assert(ns::book->card.category<6&&ns::book->card.rows>0);
            assert(ns::book->card.width<=228&&ns::book->card.height<=174);
            Bytes packet=record(p.text,p.count);
            memcpy(packet.data()+strlen(p.text)+2,ns::book->glyphs,51*p.count);
            assert(validRecord(packet));step(1000);
        }
    }
    // 旧版保留六个自定义组，末组勾选，首组与新主题重名。原有项目仅保留“英语单词”第一条。
    auto text=record("明天见",3);
    assert(notestore::write(0,text.data(),text.size()));
    ns::v2::Directory old={};
    old.initial={1,991,0,8,2,1,3,0,5,0};old.count=12;
    for(unsigned f=0;f<12;f++){
        snprintf(old.names[f],65,"名称%u",f);
        old.offset[f+1]=f<3?0:f<11?1:2;
    }
    strcpy(old.names[6],notepresets::themes[0]);
    old.id[0]=48;old.id[1]=0;
    prefs.putBytes("tips2",&old,sizeof old);
    auto player=old.initial;player.mask=8|(1<<11);player.cursor=1;player.minutes=15;
    prefs.putBytes("tipsPlay",&player,sizeof player);
    const int writes=mutations;boot();
    assert(ns::writable&&ns::book->library.folders==22&&mutations==writes&&!nvs.count("tips4"));
    assert(ns::config.mask==(8|(1u<<21))&&ns::status().mask==ns::config.mask);
    assert(ns::status().count==2&&ns::status().folder==21&&ns::status().minutes==15);
    assert(strcmp(ns::book->library.names[6],ns::book->library.names[16]));
    assert(!strcmp(ns::book->library.names[16],notepresets::themes[0]));
    assert(!strcmp(ns::text(21,0),"明天见"));
    assert(ns::count(3)==1&&ns::idAt(3,0)==48&&ns::count(2)==0);
    for(unsigned f=6;f<16;f++)assert(ns::count(f)==ns::presets(f));
    // 关闭随机互动时，定时留言按自己的计时器播放。
    ns::tick(ns::last+15*60000,false);assert(ns::playing==21);
    assert(cmd(NOTE_MASK,(1u<<22)-1,ns::revision)==ACCEPT);
    boot();assert(ns::status().count==106&&ns::status().mask==4194303);
    assert(cmd(NOTE_MASK,1u<<22,ns::revision)==INVALID);
    assert(cmd(NOTE_REMOVE,11,ns::revision)==INVALID);
    assert(replace(22,"溢出",{})==INVALID);
    assert(replace(11,"星空",{text,{1,128}})==ACCEPT);
    boot();assert(ns::count(11)==2&&!strcmp(ns::text(11,0),"明天见")&&ns::idAt(11,1)==121);
    failIndex=true;assert(replace(11,"星空",{record("早安",2)})==NO_SAVE);failIndex=false;
    boot();assert(ns::count(11)==2&&!strcmp(ns::text(11,0),"明天见"));
    assert(cmd(NOTE_REMOVE,16,ns::revision)==ACCEPT);
    boot();assert(ns::config.mask==2097151&&!strcmp(ns::text(20,0),"明天见"));
    nvs["tips4"].pop_back();boot();assert(!ns::writable);
    nvs.clear();flash.assign(span,255);boot();
    // 上一版 S3 的猫狗预置、用户改写的狗留言、重名的通用组均应保留。
    assert(notestore::write(0,text.data(),text.size()));
    ns::v3::Directory old3={};
    old3.initial={2,701,0,0,3,1,3,0,5,0};old3.count=13;
    for(unsigned f=0;f<13;++f){
        strcpy(old3.names[f],ns::book->library.names[f]);
        old3.offset[f+1]=f<9?0:f==9?1:f==10?3:4;
    }
    strcpy(old3.names[9],"猫屋来信");strcpy(old3.names[10],"汪队出动");
    strcpy(old3.names[12],"毛主席语录");
    old3.id[0]=97;old3.id[1]=0;old3.id[2]=110;old3.id[3]=119;
    prefs.putBytes("tips3",&old3,sizeof old3);
    auto oldPlayer=old3.initial;
    for(unsigned sel:{1u<<9,1u<<10,3u<<9}){
        oldPlayer.mask=sel|(1u<<11)|(1u<<12)|ns::followBit;
        prefs.putBytes("tipsPlay3",&oldPlayer,sizeof oldPlayer);
        boot();assert(ns::writable&&ns::book->library.folders==17&&!nvs.count("tips4"));
        assert(ns::following()&&ns::manual(ns::config)==((1u<<9)|(1u<<11)|(1u<<16)));
        assert(ns::count(9)==3&&ns::idAt(9,0)==97&&ns::idAt(9,2)==110);
        assert(!strcmp(ns::text(9,1),"明天见")&&ns::idAt(11,0)==127);
        assert(!strcmp(ns::book->library.names[9],"萌宠来信"));
        assert(!strcmp(ns::book->library.names[16],"毛主席语录"));
        assert(!strcmp(ns::book->library.names[15],"毛主席语录 1"));
    }
    std::vector<Bytes> refs;
    for(unsigned k=0;k<24;k++)refs.push_back({uint8_t(23-k),128});
    assert(replace(15,"语录倒序",refs)==ACCEPT);
    boot();assert(ns::count(15)==24&&ns::idAt(15,0)==175&&ns::idAt(15,23)==152);
    assert(ns::writable&&nvs.count("tips4")&&nvs.count("tips3"));
    nvs.clear();flash.assign(span,255);boot();
    // 满载时检查编辑、全选、打乱和掉电后的队列。
    std::vector<Bytes> slots(32,text);
    assert(replace(0,"我的留言",slots)==ACCEPT);
    assert(cmd(NOTE_MASK,65535,ns::revision)==ACCEPT&&ns::status().count==176);
    assert(cmd(NOTE_SHUFFLE,1)==ACCEPT);
    int prev=-1;
    for(int round=0;round<8;round++){
        bool seen[176]={};
        for(int i=0;i<176;i++){
            if(i%24==0){ns::dirty=true;ns::persist(prefs,true);boot();}
            assert(cmd(NOTE_STEP,1)==ACCEPT);
            int id=ns::idAt(ns::playing,ns::indexNow);
            assert(id!=prev&&!seen[id]);seen[id]=true;prev=id;
        }
    }
    nvs.clear();flash.assign(span,255);
    ns::Legacy v1={};v1.version=1;v1.enabled=1;v1.folder=5;v1.next[5]=2;
    for(unsigned i=0;i<32;i++)v1.order[i]=i;
    prefs.putBytes("tips1",&v1,sizeof v1);
    boot();assert(ns::writable&&ns::config.mask==32&&ns::status().next==2&&ns::count(11)==8);
    v1.folder=6;prefs.putBytes("tips1",&v1,sizeof v1);boot();assert(!ns::writable);
}
#endif
static void escapedLines(){
    ns::last=0; nvs.clear();flash.assign(span,255);boot();
    const std::string text="甲\\n乙\\n丙\\n丁\\n戊\\n己\\n庚\\n辛";
    assert(replace(0,"我的留言",{record("\\n \\n",5)})==INVALID);
    assert(replace(0,"我的留言",{record(text,22),record("末",1)})==ACCEPT);
    boot();
    assert(ns::count(0)==2&&ns::text(0,0)==text);
    assert(cmd(NOTE_PLAY,0,0,ns::revision)==ACCEPT);
    assert(ns::book->card.rows==7);
    step(ns::started+ns::book->card.durationMs);
    assert(ns::playing==0&&ns::indexNow==0&&ns::book->card.rows==1);
    assert(ns::book->card.lines[0].first==21);
    step(ns::started+ns::book->card.durationMs);assert(ns::playing==-1);
    assert(cmd(NOTE_PLAY,0,0,ns::revision)==ACCEPT);
    assert(cmd(NOTE_PLAY,0,1,ns::revision)==ACCEPT);
    assert(ns::book->card.rows==1&&!ns::book->card.queued);
    assert(cmd(NOTE_STOP)==ACCEPT);
}

int main() {
    canvas=target;
#if defined(CYBERBOX_S3)
    records();boxNotes();followNotes();intervals();moveNotes();
    printf("PASS notes S3: %zu B host, 22 folders, 144 presets, migration, 176 tracks, follow mode and custom playlists\n",sizeof(ns::Book));
#else
    schedule();presets();records();library();powerAndConcurrency();playlist();
    printf("PASS notes: %zu B idle book on host, 12 folders, 40 presets, 32 custom slots, atomic edits, migration, 128 shuffled rounds and restored cursor\n",sizeof(ns::Book));
#endif
    escapedLines();
}
