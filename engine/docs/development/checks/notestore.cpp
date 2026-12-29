#include "notestore_mock.h"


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
#ifdef CYBERBOX_S3
    partitions={{0x10000,0x7f0000},{0x800000,0x200000},{0xb00000,0x500000}};
    Partition own={start,span,esp_flash_default_chip,ESP_PARTITION_TYPE_DATA,0x40,"fishnotes",false};
    partitions.push_back(own);
    assert(notestore::begin()&&!mutations);
    partitions.push_back(own);rejected();partitions.pop_back();
    auto &v=partitions.back();
    v.encrypted=true;rejected();v=own;
    v.subtype=0x41;rejected();v=own;
    v.label="unrelated";rejected();v=own;
    v.size-=4096;rejected();v=own;
    v.flash_chip=nullptr;rejected();v=own;
    partitions=original;
#endif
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
