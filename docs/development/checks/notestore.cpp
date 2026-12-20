// 内存模拟单向写入的 NOR 闪存。直接编译固件的扫描、读写和提交代码。
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#define NOTESTORE_TEST
#define DRAM_ATTR
constexpr int ESP_OK=0, ESP_PARTITION_TYPE_ANY=255, ESP_PARTITION_SUBTYPE_ANY=255;
static int chip;
static int *esp_flash_default_chip=&chip;
struct Partition {uint32_t address,size;};
static std::vector<Partition> partitions={{0x10000,0x1f0000},{0x200000,0x600000}};
static size_t esp_partition_find(int,int,const char*){return partitions.empty()?0:1;}
static const Partition *esp_partition_get(size_t it){return &partitions.at(it-1);}
static void esp_partition_iterator_release(size_t it){assert(it&&it<=partitions.size());}
static size_t esp_partition_next(size_t it){return it<partitions.size()?it+1:0;}

constexpr uint32_t start=0xa00000,span=0x40000;
static uint32_t capacity=0x1000000;
static std::vector<uint8_t> flash(span,0xff);
static int esp_flash_get_size(int*,uint32_t *n){*n=capacity;return capacity?ESP_OK:-1;}
static uint8_t *region(uint32_t addr,uint32_t n){
    assert(addr>=start && addr<start+span && n<=start+span-addr);
    return flash.data()+(addr-start);
}
static uint32_t esp_rom_crc32_le(uint32_t v,const uint8_t *src,uint32_t n){
    v=~v;
    while(n--){
        v^=*src++;
        for(unsigned i=0;i<8;i++)v=(v>>1)^((v&1)?0xedb88320u:0u);
    }
    return ~v;
}
static int mutations,readFault=-1,stop=-1;
static uint32_t prefix;
static const uint8_t *internal;
static int esp_flash_read(int*,void *dest,uint32_t addr,uint32_t n){
    assert(dest==internal && n<=512);
    if(--readFault==0)return -1;
    memcpy(dest,region(addr,n),n);
    return ESP_OK;
}
// 第 stop 次操作只完成前 prefix 字节即掉电，可模拟写完但尚未收到确认。
static int esp_flash_write(int*,const void *src,uint32_t addr,uint32_t n){
    assert(src==internal && n<=512 && !(n&3) && !(addr&3));
    ++mutations;
    auto *bytes=region(addr,n);
    bool fail=--stop==0;
    if(fail && prefix<n)n=prefix;
    for(uint32_t i=0;i<n;i++){
        assert((bytes[i]&internal[i])==internal[i]);
        bytes[i]&=internal[i];
    }
    return fail?-1:ESP_OK;
}
static int esp_flash_erase_region(int*,uint32_t addr,uint32_t n){
    assert(!(addr%4096) && n==4096);
    ++mutations;
    auto *bytes=region(addr,n);
    bool fail=--stop==0;
    memset(bytes,0xff,fail && prefix<n?prefix:n);
    return fail?-1:ESP_OK;
}
#include "notestore.h"

using Bytes=std::vector<uint8_t>;
static Bytes sample(size_t n,int seed){
    Bytes v(n);
    for(size_t i=0;i<n;i++)v[i]=uint8_t(seed+37*i);
    return v;
}
static void expect(unsigned slot,const Bytes &wanted){
    Bytes out(3524,0xa5);
    assert(notestore::read(slot,out.data()+1)==int(wanted.size()));
    assert(out[0]==0xa5 && out[wanted.size()+1]==0xa5);
    if(!wanted.empty())assert(!memcmp(out.data()+1,wanted.data(),wanted.size()));
}
static void save(unsigned slot,const Bytes &bytes){
    assert(notestore::write(slot,bytes.empty()?nullptr:bytes.data(),bytes.size()));
    expect(slot,bytes);
}
static void rejected(){
    const auto before=flash;
    const int changes=mutations;
    assert(!notestore::begin());
    uint8_t b=0;
    assert(!notestore::write(0,&b,1) && !notestore::write(31,nullptr,0));
    assert(notestore::read(0,&b)==-1);
    assert(before==flash && changes==mutations);
}
static void geometry(){
    capacity=0;rejected();capacity=0x800000;rejected();capacity=start+span-1;rejected();
    capacity=0x1000000;
    auto original=partitions;partitions.clear();rejected();partitions=original;
    for(const auto &p:std::vector<Partition>{{start-1,2},{start+span-1,2},{start+128,0x1000},
            {start-0x1000,span+0x2000},{0x1000,0xffffffff}}){
        partitions.push_back(p);rejected();partitions.pop_back();
    }
    partitions.push_back({start-0x1000,0x1000});
    partitions.push_back({start+span,0x1000});
    readFault=512;rejected();
    for(unsigned pos:{0u,1800u,4095u,span/2,span-1}){
        flash[pos]=0;rejected();flash[pos]=0xff;
    }
    assert(!mutations && notestore::begin() && !mutations);
}
static void capacityAndIsolation(){
    uint8_t data[3523]={};
    assert(!notestore::write(32,data,1) && notestore::read(32,data)==-1);
    assert(!notestore::write(0,nullptr,1) && !notestore::write(0,data,sizeof(data)));
    save(0,{});assert(!mutations);
    for(unsigned i=0;i<32;i++){
        expect(i,{});
        save(i,sample(i==31?3522:i*101+1,i));
        save(i,sample(3522-i,i+2));
        save(i,sample(3522-i,i+4));
    }
    assert(notestore::begin());
    for(unsigned i=0;i<32;i++)expect(i,sample(3522-i,i+4));
    assert(notestore::read(0,nullptr)==-1);
    save(31,{});assert(notestore::begin());expect(31,{});
    save(31,sample(512,9));expect(30,sample(3492,34));
    int changes=mutations;
    flash[4096+3550]=0; // 启动后非活动扇区出现陌生数据，不可擦除。
    assert(!notestore::write(0,data,10) && changes==mutations);rejected();
}
static void powerLoss(){
    flash.assign(span,0xff);
    assert(notestore::begin());
    auto old=sample(3522,73),next=sample(3522,74);
    stop=2;prefix=31; // 首次创建时正在写正文，尚无已提交副本。
    assert(!notestore::write(0,old.data(),old.size()));
    assert(notestore::begin());expect(0,{});
    save(0,sample(3522,10));save(0,old);
    auto stable=flash;
    for(bool clear:{false,true}){
        const Bytes value=clear?Bytes{}:next;
        const int before=mutations;
        save(0,value);
        const int steps=mutations-before;
        assert(steps==(clear?3:10));
        for(int step=1;step<=steps;step++)for(uint32_t bytes:{0u,2u,113u,2048u,4096u}){
            flash=stable;
            stop=step;prefix=bytes;
            assert(!notestore::write(0,clear?nullptr:next.data(),value.size()));
            assert(!memcmp(flash.data()+4096,stable.data()+4096,4096));
            if(step==2 && bytes==2){
                // 头部只来得及写两个字节，不能确认为本程序数据，整区拒绝写入。
                rejected();flash=stable;assert(notestore::begin());continue;
            }
            assert(notestore::begin());
            expect(0,step==steps && bytes>=4?value:old);
            save(0,value);
        }
        flash=stable;assert(notestore::begin());
    }
    // 有效头下的内容损坏应回读旧副本。两个都坏时拒绝覆盖。
    flash[4096+70]^=1;
    assert(notestore::begin());expect(0,sample(3522,10));
    flash[70]^=1;
    uint8_t out[3522];
    assert(notestore::read(0,out)==-1 && !notestore::write(0,old.data(),old.size()));
    flash=stable;
    readFault=9;
    int previous=mutations;
    assert(!notestore::write(0,old.data(),old.size()) && mutations==previous);
    assert(notestore::begin());expect(0,old);
    using namespace notestore::detail;
    auto setHeader=[](unsigned index,uint32_t format,uint32_t sequence){
        auto *ptr=region(start+index*4096+headerOffset,sizeof(Header));
        Header h;memcpy(&h,ptr,sizeof(h));
        h.format=format;h.sequence=sequence;h.headerCrc=checksum(h);
        memcpy(ptr,&h,sizeof(h));
    };
    setHeader(1,version+1,2);rejected(); // 未来版本即使头校验正确也不能接管。
    flash=stable;flash[headerOffset+12]^=1;rejected();
    flash=stable;memcpy(flash.data()+4096,flash.data(),4096);rejected();
    flash=stable;setHeader(0,version,0xfffffffeu);setHeader(1,version,0xffffffffu);
    assert(notestore::begin());expect(0,old);save(0,next);assert(notestore::begin());expect(0,next);
}
int main(){
    internal=notestore::detail::buffer;
    assert(!notestore::write(0,nullptr,0));
    geometry();capacityAndIsolation();powerLoss();
    puts("PASS note storage: 32 pairs, CRC, interrupted writes/deletes, sequence wrap and foreign data.");
}
