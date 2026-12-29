// 配合 sparse_bundles.py，模拟分区读写，以 0xff 表示所有未提供的扇区。
#undef NDEBUG
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <new>
#include <string>
#include <vector>

using Bytes=std::vector<uint8_t>;
static Bytes file(const std::string &path){
    std::ifstream f(path,std::ios::binary);
    assert(f);
    return Bytes(std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>());
}
constexpr int ESP_OK=0,ESP_PARTITION_TYPE_DATA=1,esp_flash_default_chip=1;
using esp_partition_subtype_t=unsigned;
struct esp_partition_t {
    unsigned address,size;
    bool encrypted=false;
    int flash_chip=esp_flash_default_chip;
};
static esp_partition_t a{0x800000,0x200000},b{0xb00000,0x500000};
static Bytes flash(0x1000000,255);
static unsigned writes=0;
static const esp_partition_t *esp_partition_find_first(int type,unsigned sub,const char *label){
    assert(type==ESP_PARTITION_TYPE_DATA);
    if(sub==0x41&&!strcmp(label,"themes"))return &a;
    if(sub==0x42&&!strcmp(label,"boxart"))return &b;
    return nullptr;
}
static uint8_t *region(const esp_partition_t *p,unsigned at,unsigned n){
    // 逻辑页跨过留言区和图集，任何实际读写都只能落到规定的两段中。
    assert(p==&a||p==&b);
    assert(at>=(p==&a?0x60000u:0xa0000u)&&at<0x200000&&n<=0x200000-at);
    assert(n&&n<=4096-at%4096);
    return flash.data()+p->address+at;
}
static int esp_partition_read(const esp_partition_t *p,unsigned at,void *out,unsigned n){
    memcpy(out,region(p,at,n),n);return ESP_OK;
}
static int esp_partition_erase_range(const esp_partition_t *p,unsigned at,unsigned n){
    assert(!(at%4096)&&n==4096);
    memset(region(p,at,n),255,n);++writes;return ESP_OK;
}
static int esp_partition_write(const esp_partition_t *p,unsigned at,const void *src,unsigned n){
    assert(!(at%4096));
    memcpy(region(p,at,n),src,n);return ESP_OK;
}
static uint32_t esp_rom_crc32_le(uint32_t seed,const uint8_t *data,unsigned n){
    static uint32_t table[256]={};
    if(!table[1])for(unsigned i=0;i<256;++i){
        uint32_t c=i;
        for(unsigned j=0;j<8;++j)c=(c>>1)^((c&1)?0xedb88320u:0);
        table[i]=c;
    }
    uint32_t c=~seed;
    while(n--)c=(c>>8)^table[(c^*data++)&255];
    return ~c;
}
static void *ps_malloc(size_t n){return malloc(n);}
static void *ps_calloc(size_t n,size_t size){return calloc(n,size);}
namespace sceneStorage {
struct Book { unsigned bytes; };
static const Book archive{0x60000-16},*book=&archive;
static void *decode(const uint8_t *p,unsigned n,unsigned bytes,bool){
    static const auto pool=file("../images.dat");
    assert(bytes==115200);
    for(size_t at=0;at<pool.size();){
        uint32_t len=0;
        assert(at+4<=pool.size());
        memcpy(&len,pool.data()+at,4);at+=4;
        assert(at+len<=pool.size());
        if(n==len&&!memcmp(p,pool.data()+at,n))return malloc(1);
        at+=len;
    }
    return nullptr;
}
}
#include "reader.h"
namespace packages { static void unlinkDecoration(uint8_t){assert(false);} }
using namespace packages;

static Bytes zips[9];
static void reboot(unsigned mask,unsigned rev){
    if(db){db->~Store();free(db);db=nullptr;}
    const unsigned before=writes;
    assert(packages::mount()&&db->ready&&db->disk.serial==rev);
    assert(db->rollbackSlot()<0);
    unsigned available=pages*page,previous=none,initial=none;
    for(unsigned i=0;i<slots;++i){
        const bool installed=(mask&(1u<<i))!=0;
        assert(has(i)==installed);
        if(!installed){
            assert(!db->disk.bytes[i]&&!db->items[i].id[0]);
            continue;
        }
        if(initial==none)initial=i;
        assert(nextSlot(previous)==i);
        previous=i;
        const auto &zip=zips[i];
        const auto &m=db->items[i];
        assert(m.mode==i&&m.id==std::string("cyber.")+ids[i]&&db->locate(m.id)==int(i));
        assert(db->disk.bytes[i]==zip.size());
        available-=unsigned((zip.size()+page-1)/page)*page;
        auto raw=db->load(i,{0,unsigned(zip.size())});
        assert(raw&&!memcmp(raw,zip.data(),zip.size()));free(raw);
        for(unsigned j=0;j<count[i];++j){
            unsigned bytes=0;
            auto *block=image(i,j,bytes);
            assert(block&&validImage(block,bytes,115200));free(block);
        }
    }
    assert(nextSlot(previous)==initial&&db->freeBytes()==available&&writes==before);
}
static void add(unsigned slot,unsigned &mask,unsigned &rev){
    auto &zip=zips[slot];
    unsigned n=unsigned(zip.size()),before=writes;
    assert(!has(slot)&&db->begin(zip.data(),n,none,rev)&&db->target==int(slot));
    for(unsigned i=0;i<n;i+=page)assert(db->step()==0&&!has(slot)&&db->disk.serial==rev);
    assert(db->step()==1&&writes==before+(n+page-1)/page+1);
    db->upload=nullptr;
    mask|=1u<<slot;
    reboot(mask,++rev);
    assert(!db->begin(zip.data(),n,none,rev)); // 已装条目不能以“新增”覆盖。
}
int main(int argc,char **argv){
    assert(argc==2);
    unsigned mask=unsigned(std::atoi(argv[1])),rev=1;
    for(unsigned i=0;i<9;++i)zips[i]=file(std::string("../")+ids[i]+".zip");
    auto seed=file("a.bin");
    assert(!seed.empty()&&seed.size()<=0x1a0000&&!(seed.size()%page));
    memcpy(flash.data()+0x860000,seed.data(),seed.size());
    if(std::ifstream("b.bin",std::ios::binary)){
        assert(seed.size()==0x1a0000);
        seed=file("b.bin");
        assert(!seed.empty()&&seed.size()<=0x160000&&!(seed.size()%page));
        memcpy(flash.data()+0xba0000,seed.data(),seed.size());
    }
    reboot(mask,rev);
    const unsigned available=db->freeBytes();
    // 从仅鱼缸开始时，先装含十张场景的信仰之光，再补其它包，跨过 A/B 边界。
    for(unsigned i=9;i--;)if(!has(i))add(i,mask,rev);
    assert(mask==0x1ff&&db->freeBytes()<0x160000);
    assert(db->remove(0));mask&=~1u;
    reboot(mask,++rev);
    add(0,mask,rev);
    printf("PASS CBP2 mask %s, free %u -> %u, all nine ZIPs, reboot and reinstall\n",
           argv[1],available,db->freeBytes());
    db->~Store();free(db);
}
