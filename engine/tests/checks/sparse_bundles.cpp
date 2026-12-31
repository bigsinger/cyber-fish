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
        if(m.artMask)assert(m.api==3&&((i==3&&m.artMask==0x029)||(i==8&&m.artMask==0x19d)));
        for(unsigned j=0;j<count[i];++j){
            unsigned bytes=~0u;
            auto *block=image(i,j,bytes);
            if(m.artMask&&!(m.artMask&(1u<<j))){assert(!block&&!bytes);continue;}
            assert(block&&bytes==m.image[j].bytes&&validImage(block,bytes,115200));free(block);
        }
    }
    for(auto &plugin:db->disk.plugin)for(auto n:plugin.bytes)available-=((n+page-1)/page)*page;
    assert(nextSlot(previous)==initial&&db->freeBytes()==available&&writes==before);
}
static void install(unsigned slot,unsigned &mask,unsigned &rev,bool update=false){
    auto &zip=zips[slot];
    unsigned n=unsigned(zip.size()),before=writes;
    assert(has(slot)==update&&db->begin(zip.data(),n,update?slot:none,rev)&&db->target==int(slot));
    for(unsigned i=0;i<n;i+=page)assert(db->step()==0&&has(slot)==update&&db->disk.serial==rev);
    assert(db->step()==1&&writes==before+(n+page-1)/page+1);
    db->upload=nullptr;
    ++rev;
    if(update){
        assert(db->rollbackSlot()==int(slot)&&db->freeBytes()<0x160000);
        assert(db->remove(undo));++rev;
    }
    mask|=1u<<slot;
    reboot(mask,rev);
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
    // 旧版全图跨 A/B 两段。精简版九包只占 A，更新信仰之光时强制跨段读写。
    for(unsigned i=9;i--;)if(!has(i))install(i,mask,rev);
    assert(mask==0x1ff);
    if(db->items[8].artMask){
        assert(db->items[3].artMask==0x029&&db->freeBytes()>=0x160000);
        // 精简底图后信仰包可能恰好不再跨段。用同一页池中的插件占位，覆盖 A/B 两段。
        const unsigned rounded=unsigned((zips[8].size()+page-1)/page)*page;
        const unsigned bytes=db->freeBytes()-0x160000;
        const unsigned pad=bytes>=rounded?bytes-rounded+page:0;
        assert(pad<=pluginLimit);
        Bytes plugin(pad,0x5a);
        if(pad)assert(db->installPlugin(0,"test.pad",plugin.data(),pad,false));
        const unsigned freeBefore=db->freeBytes();
        install(8,mask,rev,true);
        assert(db->freeBytes()==freeBefore);
        assert(db->map[db->start[8]]<first&&db->map[db->start[8]+(zips[8].size()-1)/page]>=first);
        if(pad){
            auto *p=db->loadPlugin(0);
            assert(p&&!memcmp(p,plugin.data(),pad));free(p);
            assert(db->removePlugin(0)&&db->freeBytes()==freeBefore+pad);
            reboot(mask,rev);
        }
    }else assert(!db->items[3].artMask&&db->freeBytes()<0x160000);
    assert(db->remove(0));mask&=~1u;
    reboot(mask,++rev);
    install(0,mask,rev);
    printf("PASS CBP2 mask %s, free %u -> %u, all nine ZIPs, reboot and reinstall\n",
           argv[1],available,db->freeBytes());
    db->~Store();free(db);
}
