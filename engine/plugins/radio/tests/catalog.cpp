// 电台目录主机回归。只模拟旧键、分区和断电，直接使用固件的双目录、页分配和日志实现。
// 在仓库根目录以 C++14 编译本文件，不需要 ESP SDK、网络或设备。
#undef NDEBUG
#include <cassert>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <new>
#include <string>
#include <vector>
#include "../protocol.h"

static bool noMemory=false;
static void *ps_malloc(size_t n){return noMemory?nullptr:malloc(n);}
static void *ps_calloc(size_t n,size_t bytes){return noMemory?nullptr:calloc(n,bytes);}
struct esp_partition_t {unsigned base,offset,size;};
enum {ESP_OK=0};
namespace packages {
static uint32_t crc32(uint32_t prior,const void *data,unsigned n){
    auto p=static_cast<const uint8_t*>(data);
    uint32_t crc=~prior;
    while(n--){
        crc^=*p++;
        for(int i=0;i<8;i++)crc=(crc>>1)^((crc&1)?0xedb88320u:0u);
    }
    return ~crc;
}
static bool validImage(const uint8_t*,unsigned,unsigned){assert(false);return false;}
static bool readDisk(unsigned,void*,unsigned);
static bool writeDisk(unsigned,const void*,unsigned);
}
#include "../../../src/bundleio.h"

namespace packages {
static Store store,*db=&store;
static std::vector<uint8_t> flash((pages+2)*page,255);
static unsigned writes,cut,flip,appends,lastAppend;
static bool tornLog,failRead;
// 模拟两块美术分区的尾部，逻辑页不能直接当作 esp_partition_write 的分区偏移。
static const esp_partition_t banks[]={{0x60000,0,first*page},{0xa0000,first*page,0x160000}};
static bool storage(unsigned &at,unsigned bytes,const esp_partition_t *&part){
    part=&banks[at>=first*page];
    at-=part->offset;
    if(at>=part->size||bytes>part->size-at)return false;
    at+=part->base;
    return true;
}
static bool readDisk(unsigned at,void *out,unsigned n){
    assert(at<flash.size()&&n&&n<=page-at%page);
    if(failRead)return false;
    memcpy(out,flash.data()+at,n);
    return true;
}
static bool writeDisk(unsigned at,const void *buf,unsigned n){
    assert(at<flash.size()&&!(at%page)&&n&&n<=page);
    ++writes;
    memset(flash.data()+at,255,page);
    memcpy(flash.data()+at,buf,writes==cut?n/2:n);
    if(writes==flip)flash[at]^=1; // 设备报告成功，但回读不相符。
    return writes!=cut;
}
}
static int esp_partition_write(const esp_partition_t *part,unsigned off,const void *buf,unsigned n){
    using namespace packages;
    assert((part==banks||part==banks+1)&&n==8&&off%8==0);
    assert(off>=part->base&&off+n<=part->base+part->size);
    lastAppend=part->offset+off-part->base;
    assert(lastAppend>=2*page&&db->disk.owner[lastAppend/page-2]==stationOwner);
    for(unsigned i=0;i<n;i++)assert(flash[lastAppend+i]==255);
    memcpy(flash.data()+lastAppend,buf,tornLog?4:n);
    ++appends;
    return tornLog?-1:ESP_OK;
}
namespace boxRadio {
// load() 是旧 NVS 与新目录之间的边界。键名使用生产代码，值保留旧版的单行分隔格式。
constexpr unsigned rowMax=nameMax+urlMax+2;
static std::map<std::string,std::string> nvs;
static unsigned legacyReads;
static bool validName(const char *s){return *s&&strlen(s)<=nameMax&&strchr(s,'\n')==nullptr;}
static char *load(unsigned id,char (&row)[rowMax]){
    StationKey key;
    assert(stationKey(id,key));
    ++legacyReads;
    auto it=nvs.find(key);
    if(it==nvs.end()){*row=0;return row;}
    assert(it->second.size()<rowMax);
    strcpy(row,it->second.c_str());
    char *sep=strchr(row,'\n');
    assert(sep);*sep=0;
    return sep+1;
}
}
#include "../catalog.h"
#include "../feedstore.h"

using namespace packages;
using namespace boxRadio;
static unsigned gameSerial;
static const uint8_t plugin[]={42,17,5,66};
static void reboot(){
    const unsigned before=writes;
    store=Store{};
    assert(db->mount()&&db->ready&&writes==before);
    assert(db->disk.serial==gameSerial&&db->disk.hiddenClouds==1);
    if(db->disk.plugin[0].bytes[0]){
        auto p=db->loadPlugin(0);
        assert(p&&!memcmp(p,plugin,sizeof(plugin)));free(p);
    }
}
static std::string title(unsigned id){return "电台"+std::to_string(1000+id).substr(1);}
static std::string url(unsigned id){
    std::string s="http://radio.invalid/"+std::to_string(id)+"/";
    return s+std::string(57-s.size(),'a');
}
static void checkRow(const Record *r,unsigned id,unsigned hits=0,bool pinned=false){
    assert(r->id()==id&&r->pinned()==pinned&&r->hits==hits);
    assert(r->name()==title(id)&&r->url()==url(id));
}
static void checkAll(unsigned n,unsigned hits=0){
    Book b;
    assert(b.read()&&b.count==n);
    for(unsigned i=0;i<n;i++)checkRow(b.list[i],i,i==19?hits:0);
}
static void migrate(){
    assert(db->mount()&&db->ready&&db->disk.api==2);
    assert(db->modifyPicture(4,cloudFirst,0));
    gameSerial=db->disk.serial;
    reboot();
    unsigned before=writes;
    checkAll(0);
    assert(writes==before&&db->freeBytes()==pages*page);
    static_assert(legacySlots==20,"4.3.3 NVS");
    for(unsigned i=0;i<legacySlots;i++)nvs["radio"+std::to_string(i)]=title(i)+"\n"+url(i);
    checkAll(20);
    assert(writes==before);
    // 首次写入前后分别让 CBP3 升级、数据页、目录提交中断，仍能从旧键读取 20 台。
    const auto oldFlash=flash;
    for(unsigned stop=1;stop<=3;stop++){
        flash=oldFlash;reboot();
        Book b;assert(b.read());
        cut=writes+stop;
        assert(!b.hit(19,url(19).c_str())&&writes==cut);
        cut=0;reboot();checkAll(20);
    }
    Book b;assert(b.read()&&b.hit(19,url(19).c_str()));
    reboot();assert(db->disk.api==3);checkAll(20,1);
    assert(db->installPlugin(0,"test.foreign",plugin,sizeof(plugin),true));
    reboot();
}
static void subscriptions(){
    const unsigned space=db->freeBytes(),rev=bookRevision.load();
    const std::string line="#EXTINF:-1,中国之声\nhttp://station.invalid/audio.m3u8\n";
    std::string old="#EXTM3U\n";
    while(old.size()<page*2)old+=line;
    const std::string fresh="#EXTM3U\n"+line;
    FeedStore a;
    assert(!a.save(old.data(),old.size(),5,false));
    assert(a.read()&&!a.text&&!a.size&&a.clear());
    assert(!a.save("",0,5,false)&&!a.save("A\0B",3,5,false));
    assert(a.save(old.data(),old.size(),5,false));
    assert(a.size==old.size()&&a.text==old&&a.stamp==5&&!a.backup);
    reboot();checkAll(20,1);
    const unsigned start=writes;
    assert(db->freeBytes()==space-page*3);
    FeedStore b;
    assert(b.read()&&b.size==old.size()&&b.text==old&&!b.backup&&b.stamp==5);
    assert(b.save(old.data(),old.size(),120,true)&&writes==start&&!b.backup&&b.stamp==5);
    noMemory=true;FeedStore oom;
    assert(!oom.read()&&!b.save(fresh.data(),fresh.size(),200,true));noMemory=false;
    failRead=true;FeedStore err;assert(!err.read());failRead=false;
    db->upload=db->scratch;
    assert(!b.save(fresh.data(),fresh.size(),200,true)&&!b.clear());
    db->upload=nullptr;
    for(auto &v:db->disk.owner)if(!v)v=1;
    assert(!b.save(fresh.data(),fresh.size(),200,true)&&writes==start);reboot();

    for(unsigned edge=1;edge<=2;++edge){
        cut=writes+edge;assert(!b.save(fresh.data(),fresh.size(),200,true));cut=0;
        reboot();checkAll(20,1);
        FeedStore c;assert(c.read()&&c.text==old&&c.stamp==5);
    }
    flip=writes+1;assert(!b.save(fresh.data(),fresh.size(),200,true));flip=0;
    assert(b.save(fresh.data(),fresh.size(),200,true)&&b.text==fresh);
    reboot();checkAll(20,1);
    assert(db->freeBytes()==space-page);
    unsigned p=0;
    while(p<pages&&db->disk.owner[p]!=subscriptionOwner)++p;
    assert(p<pages);
    for(unsigned offset:{0u,4u,8u,12u,16u,20u}){
        auto &byte=flash[(p+2)*page+offset];byte^=1;
        FeedStore bad;assert(!bad.read());byte^=1;
    }
    FeedStore d;assert(d.read()&&d.text==fresh&&d.stamp==200&&d.backup);
    std::string big(feedLimit,'T');
    assert(!d.save(big.data(),feedLimit+1,1,true));
    assert(d.save(big.data(),feedLimit,1,true));
    reboot();checkAll(20,1);
    FeedStore e;assert(e.read()&&e.text==big&&e.size==feedLimit);
    cut=writes+1;assert(!e.clear());cut=0;reboot();
    FeedStore f;assert(f.read()&&f.text==big);
    p=0;while(p<pages&&db->disk.owner[p]!=subscriptionOwner)++p;
    assert(p<pages);flash[(p+2)*page]^=1;
    FeedStore broken;assert(!broken.read());
    noMemory=true;assert(broken.clear()&&!broken.text&&!broken.size);noMemory=false;
    reboot();checkAll(20,1);
    FeedStore g;assert(g.read()&&!g.size&&db->freeBytes()==space&&rev==bookRevision.load());
}
static void grow(){
    for(unsigned i=20;i<151;i++){
        Book b;assert(b.read()&&b.count==i);
        alignas(4) uint8_t data[sizeof(Record)+rowMax+4];
        auto *r=Book::fill(data,i,title(i).c_str(),url(i).c_str());
        assert(r->length()==80);
        b.list[b.count++]=r;
        assert(b.save()&&db->disk.serial==gameSerial);
        if(i==20||i==100||i==150){reboot();checkAll(i+1,1);}
    }
}
static void reorder(){
    Book b;assert(b.read());
    b.move(1,150);b.move(149,0);
    b.pin(b.find(19),true);b.pin(b.find(105),true);
    b.pin(0,true); // 重复置顶不能反转状态。
    assert(b.save());reboot();
    Book c;assert(c.read()&&c.count==151);
    checkRow(c.list[0],105,0,true);checkRow(c.list[1],19,1,true);
    checkRow(c.list[2],150);checkRow(c.list[150],1);
    c.move(1,0);c.pin(0,false);
    assert(c.save());reboot();
    Book d;assert(d.read());
    checkRow(d.list[0],105,0,true);checkRow(d.list[1],19,1);
    d.pin(0,false);
    for(unsigned i=0;i<d.count;i++)d.move(d.find(i),i);
    assert(d.save());reboot();checkAll(151,1);
}
static void failures(){
    Book b;assert(b.read());
    b.move(0,1);
    const unsigned rev=bookRevision.load(),blocks=b.total/page;
    assert(blocks==4);
    // 每一个新数据页或备用目录只写一半时，主目录和旧内容仍然有效。
    for(unsigned step=1;step<=blocks+1;step++){
        cut=writes+step;
        assert(!b.save()&&writes==cut);
        cut=0;reboot();checkAll(151,1);
    }
    flip=writes+1;assert(!b.save());flip=0;
    reboot();checkAll(151,1);
    const unsigned start=writes;
    db->upload=db->scratch;assert(!b.save());db->upload=nullptr;
    noMemory=true;Book oom;assert(!oom.read()&&!b.save());noMemory=false;
    failRead=true;Book err;assert(!err.read());failRead=false;
    for(auto &p:db->disk.owner)if(!p)p=1; // 只在内存中模拟无空闲页。
    assert(!b.save()&&writes==start&&bookRevision.load()==rev);
    reboot();checkAll(151,1);
}
static void fragmented(){
    // 按逻辑顺序复制到四个远隔的空闲页，第三页跨过分区边界，第四页恰为末页。
    const unsigned where[]={16,first-3,first+7,pages-1};
    db->next=db->disk;
    unsigned n=0;
    for(unsigned p=0;p<pages;p++)if(db->disk.owner[p]==stationOwner){
        assert(n<4&&!db->disk.owner[where[n]]);
        assert(db->write(where[n]+2,flash.data()+(p+2)*page,page));
        db->next.owner[p]=0;db->next.owner[where[n++]]=stationOwner;
    }
    assert(n==4&&db->commit(true));reboot();checkAll(151,1);
    const unsigned rev=bookRevision.load(),start=writes;
    Book b;assert(b.read()&&b.total==4*page&&b.cursor==16+80*151+8&&b.recent()==19);
    assert(b.hit(19,"http://radio.invalid/stale")&&b.hit(999,url(19).c_str()));
    assert(!appends&&bookRevision.load()==rev);
    tornLog=true;assert(!b.hit(19,url(19).c_str()));tornLog=false;
    assert(lastAppend==(where[2]+2)*page+b.cursor%page);
    reboot();checkAll(151,1);
    unsigned successes=0;
    while(true){
        Book cur;assert(cur.read());
        assert(cur.cursor==b.cursor+8*(successes+1));
        if(cur.cursor==cur.total)break;
        assert(cur.hit(19,url(19).c_str()));
        ++successes;
    }
    assert(lastAppend+8==flash.size()&&writes==start&&bookRevision.load()==rev+successes);
    reboot();checkAll(151,successes+1);
    // 满日志合并入新表。先中断目录切换，再正常提交，旧计数不丢也不重复。
    Book full;assert(full.read()&&full.cursor==full.total);
    cut=writes+5;assert(!full.hit(19,url(19).c_str()));cut=0;
    reboot();checkAll(151,successes+1);
    Book retry;assert(retry.read()&&retry.hit(19,url(19).c_str()));
    reboot();checkAll(151,successes+2);
    Book compact;assert(compact.read()&&compact.cursor==b.cursor);
}
static void history(){
    Book b;assert(b.read()&&b.recent()==19);
    assert(b.hit(7,url(7).c_str()));
    reboot();
    Book c;assert(c.read()&&c.recent()==7);
    assert(c.hit(11,url(11).c_str()));
    reboot();
    Book d;assert(d.read()&&d.recent()==11);
    d.pin(11,true);assert(d.save());reboot();
    Book e;assert(e.read()&&e.recent()==0&&e.list[0]->hits==1);
    alignas(4) uint8_t copy[sizeof(Record)+rowMax+4];
    e.list[0]=Book::fill(copy,11|pinBit,"换地址","https://example.invalid/new");
    assert(e.save());reboot();
    Book f;assert(f.read()&&f.recent()==f.find(7)&&f.list[f.recent()]->hits==1);
    f.move(f.recent(),int(f.count-1));--f.count;assert(f.save());reboot();
    Book g;assert(g.read()&&g.recent()==g.find(19));
}
static void corruptionAndDelete(){
    unsigned p=0;
    while(p<pages&&db->disk.owner[p]!=stationOwner)++p;
    assert(p<pages);
    const unsigned start=(p+2)*page;
    for(unsigned off:{0u,4u,8u,12u,32u}){
        flash[start+off]^=1;
        reboot();
        Book damaged;assert(!damaged.read()); // 不允许回退到过期 NVS。
        flash[start+off]^=1;
    }
    Book b;assert(b.read()&&b.count==151);
    b.count=0;
    cut=writes+2;assert(!b.save());cut=0;reboot();
    Book old;assert(old.read()&&old.count==151);
    assert(b.save());reboot();checkAll(0);
    assert(db->freeBytes()==(pages-2)*page); // 只剩插件和空表头各一页。
    assert(nvs.size()==20&&db->locatePlugin("test.foreign")==0);
    assert(db->removePlugin(0));reboot();checkAll(0);
    assert(db->freeBytes()==(pages-1)*page);
}
static void reuseAfterDelete(){
    Book b;assert(b.read()&&!b.count);
    std::string name;
    for(int i=0;i<16;i++)name+="听";
    std::string address=url(0);address.resize(urlMax,'x');
    assert(name.size()==nameMax);
    alignas(4) uint8_t data[sizeof(Record)+rowMax+4];
    b.list[b.count++]=Book::fill(data,0,name.c_str(),address.c_str());
    b.list[0]->hits=UINT32_MAX-1;
    assert(b.save());reboot();
    Book c;assert(c.read()&&c.count==1);
    assert(c.list[0]->name()==name&&c.list[0]->url()==address);
    unsigned key=c.list[0]->reference();
    assert(key&&c.resolve(key)==0);
    alignas(4) uint8_t copy[sizeof(Record)+rowMax+4];
    assert(Book::fill(copy,pinBit,"新名字",address.c_str())->reference()==key);
    assert(Book::fill(copy,0,"新台","http://other.test/r")->reference()!=key);
    assert(c.hit(0,address.c_str()));reboot();
    Book d;assert(d.read()&&d.list[0]->hits==UINT32_MAX);
    const unsigned before=appends;
    assert(d.hit(0,address.c_str())&&appends==before);
    d.count=0;assert(d.save());reboot();checkAll(0);
}
#ifndef BOX_RADIO_CATALOG_FIXTURE
int main(){
    migrate();
    const unsigned reads=legacyReads;
    subscriptions();grow();reorder();failures();fragmented();
    const auto saved=flash;history();flash=saved;reboot();
    corruptionAndDelete();reuseAfterDelete();
    assert(legacyReads==reads);
    puts("radio catalog OK: 20 -> 151 -> 0, migration, pins, fragmented flash, counters, power cuts");
}
#endif
