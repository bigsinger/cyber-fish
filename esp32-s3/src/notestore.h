#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#if defined(FISH_8266_STORE)
#include "persist8266.h"
#elif !defined(NOTESTORE_TEST)
#include <esp_attr.h>
#include <esp_flash.h>
#include <esp_partition.h>
#include <esp_rom_crc.h>
#endif

// 只在主循环调用。每个槽占两个扇区，先写非活动副本，最后单独提交。
// 固件升级不能认领无标识数据。begin 只读，格式未知时全区禁止写入。
namespace notestore {
constexpr unsigned slots=32, maxBytes=3522;
namespace detail {
#if defined(FISH_8266_STORE)
constexpr uint32_t base=persist8266::notes,sector=persist8266::sector,end=base+slots*2*sector;
static_assert(end==persist8266::limit,"ESP8266 notes range");
inline uint32_t esp_rom_crc32_le(uint32_t value,const uint8_t *data,size_t size){
    return persist8266::checksum(value,data,size);
}
#elif defined(FISH_C3)
constexpr uint32_t base=0x3C0000, sector=4096, end=base+slots*2*sector;
static const void *region=nullptr;
static spi_flash_mmap_handle_t handle;
#else
constexpr uint32_t base=0xA00000, sector=4096, end=base+slots*2*sector;
#endif
constexpr uint32_t magic=0x45544f4e, version=1, seal=0x54494d43;
struct Header {
    uint32_t signature, format, index, sequence, length, crc, headerCrc;
};
static_assert(sizeof(Header)==28 && end-base==0x40000,"note storage layout");
// 前 7 块存内容，余下 512 字节首尾分置提交标记和头，分别在独立写入页。
#if defined(FISH_8266_STORE)
static auto &buffer=persist8266::block;
#else
alignas(4) static DRAM_ATTR uint8_t buffer[512];
#endif
constexpr uint32_t markOffset=sector-sizeof(buffer), headerOffset=sector-sizeof(Header);
static_assert(maxBytes<=markOffset && headerOffset>=markOffset+256,"note pages overlap");
static bool ready=false,mapped=false;

inline bool available(){
#if defined(FISH_8266_STORE)
    return persist8266::initialized;
#else
    uint32_t size=0;
    if(!esp_flash_default_chip || esp_flash_get_size(esp_flash_default_chip,&size)!=ESP_OK || size<end)return false;
    auto it=esp_partition_find(ESP_PARTITION_TYPE_ANY,ESP_PARTITION_SUBTYPE_ANY,nullptr);
    if(!it)return false;
#if defined(FISH_C3) || defined(CYBERBOX_S3)
    const esp_partition_t *notesPart=nullptr;
#endif
    while(it){
        const auto *p=esp_partition_get(it);
#if defined(FISH_C3) || defined(CYBERBOX_S3)
        // 只认领同芯片、精确地址和长度、未加密的唯一 fishnotes 声明。旧 S3 允许该范围未声明。
        if(p&&!notesPart&&p->flash_chip==esp_flash_default_chip&&p->type==ESP_PARTITION_TYPE_DATA&&
           int(p->subtype)==0x40&&!strcmp(p->label,"fishnotes")&&!p->encrypted&&
           p->address==base&&p->size==end-base){
            notesPart=p;it=esp_partition_next(it);continue;
        }
#endif
        if(!p || !p->size || uint64_t(p->address)+p->size>size ||
                (p->address<end && uint64_t(p->address)+p->size>base)){
            esp_partition_iterator_release(it);
            return false;
        }
        it=esp_partition_next(it);
    }
#if defined(FISH_C3)
    if(!notesPart)return false;
    if(!region&&esp_partition_mmap(notesPart,0,end-base,SPI_FLASH_MMAP_DATA,&region,&handle)!=ESP_OK)return false;
#endif
    return true;
#endif
}
inline uint32_t address(unsigned index){return base+sector*index;}
inline bool erased(const uint8_t *p,size_t n){
    for(size_t i=0;i<n;++i)if(p[i]!=0xff)return false;
    return true;
}
inline uint32_t checksum(const Header &h){
    return esp_rom_crc32_le(0,reinterpret_cast<const uint8_t*>(&h),offsetof(Header,headerCrc));
}
inline bool fetch(uint32_t addr){
#if defined(FISH_8266_STORE)
    return addr>=base&&persist8266::read(addr,buffer,sizeof(buffer));
#else
    return esp_flash_read(esp_flash_default_chip,buffer,addr,sizeof(buffer))==ESP_OK;
#endif
}
// 写入源可能在 PSRAM。关缓存时驱动只会碰内部 RAM，末块补齐到 4 字节。
inline bool program(uint32_t addr,const void *src,size_t n){
    if(!n || n>sizeof(buffer))return false;
    size_t aligned=(n+3)&~size_t(3);
    memcpy(buffer,src,n);
    memset(buffer+n,0xff,aligned-n);
#if defined(FISH_8266_STORE)
    return addr>=base&&persist8266::write(addr,buffer,aligned);
#else
    return esp_flash_write(esp_flash_default_chip,buffer,addr,uint32_t(aligned))==ESP_OK;
#endif
}

enum State { Empty, Pending, Valid, Damaged };
struct Copy {Header header; State state; uint32_t actual;};

inline bool inspect(unsigned index,Copy &copy){
    const uint32_t addr=address(index);
    if(!fetch(addr+markOffset))return false;
    Header &h=copy.header;
    uint32_t mark;
    memcpy(&mark,buffer,sizeof(mark));
    memcpy(&h,buffer+headerOffset-markOffset,sizeof(h));
    const bool blank=erased(buffer,sizeof(buffer));
    if(!blank && (h.signature!=magic || h.format!=version || h.index!=index ||
            h.length>maxBytes || h.headerCrc!=checksum(h) || (mark&seal)!=seal ||
            !erased(buffer+sizeof(mark),headerOffset-markOffset-sizeof(mark))))return false;

    // 全部保留区也必须为空，不能仅凭头部或扇区开头的 0xff 判断可写。
    const uint32_t length=blank?0:h.length;
    copy.actual=0;
    for(uint32_t pos=0;pos<markOffset;pos+=sizeof(buffer)){
        if(!fetch(addr+pos))return false;
        uint32_t n=pos<length?length-pos:0;
        if(n>sizeof(buffer))n=sizeof(buffer);
        if(n)copy.actual=esp_rom_crc32_le(copy.actual,buffer,n);
        if(!erased(buffer+n,sizeof(buffer)-n))return false;
    }
    copy.state=blank?Empty:mark!=seal?Pending:copy.actual==h.crc?Valid:Damaged;
    return true;
}

// 正常轮换的两个有效序号总相差 1，含 UINT32_MAX 到 0 的回绕。
inline bool select(unsigned slot,Copy (&pair)[2],int &active){
    if(!ready || slot>=slots)return false;
    if(!inspect(slot*2,pair[0]) || !inspect(slot*2+1,pair[1])){
        ready=false;
        return false;
    }
    const bool a=pair[0].state==Valid,b=pair[1].state==Valid;
    if(a && b){
        if(pair[1].header.sequence==pair[0].header.sequence+1u)active=1;
        else if(pair[0].header.sequence==pair[1].header.sequence+1u)active=0;
        else return false;
    }else{
        active=a?0:b?1:-1;
        if(active<0 && (pair[0].state==Damaged || pair[1].state==Damaged))return false;
    }
    return true;
}
}

inline bool begin(){
    using namespace detail;
    ready=false;
    mapped=available();if(!mapped)return false;
    Copy copy;
    for(unsigned i=0;i<slots*2;++i){
        if(!inspect(i,copy))return false;
#if defined(FISH_8266_STORE)
        if(i%8==7)yield();
#endif
    }
#if defined(FISH_8266_STORE)
    if(!persist8266::writable())return false;
#endif
    ready=true;
    return true;
}

#if defined(FISH_8266_STORE)
// 8266 的程序映射窗口不覆盖 0x330000。只借一块前缀缓存，下一次读取会覆盖它。
inline const char *message(unsigned slot,unsigned bank,size_t bytes){
    using namespace detail;
    alignas(4) static uint8_t prefix[260];
    if(!mapped||slot>=slots||bank>1||bytes>maxBytes||bytes<54||
       !persist8266::read(address(slot*2+bank),prefix,sizeof(prefix)))return "";
    const size_t n=prefix[0];
    if(!n||n>64||bytes<2+n*52||bytes>2+n*55)return "";
    const size_t endPos=bytes-n*51-1;
    if(prefix[endPos]!=0||memchr(prefix+1,0,endPos-1))return "";
    return reinterpret_cast<const char*>(prefix+1);
}
inline bool loadGlyphs(unsigned slot,unsigned bank,unsigned bytes,unsigned count,void *dst){
    using namespace detail;
    if(!mapped||slot>=slots||bank>1||!count||count>64||bytes<count*51||bytes>maxBytes)return false;
    const unsigned index=slot*2+bank;
    Copy copy;
    if(!inspect(index,copy)||copy.state!=Valid||copy.header.length!=bytes)return false;
    auto *out=static_cast<uint8_t*>(dst);
    const unsigned start=bytes-count*51;
    for(unsigned pos=0;pos<bytes;pos+=sizeof(buffer)){
        if(!fetch(address(index)+pos))return false;
        unsigned first=pos?0:start;
        unsigned n=bytes-pos;if(n>sizeof(buffer))n=sizeof(buffer);
        if(first>=n)return false;
        memcpy(out,buffer+first,n-first);out+=n-first;
    }
    return true;
}
#elif defined(FISH_C3)
// 只借用已校验的活动副本。地址在板子整个运行期间有效，不能写入或释放。
inline uint8_t *view(unsigned slot,unsigned bank){
    using namespace detail;
    if(!mapped||!region||slot>=slots||bank>1)return nullptr;
    return const_cast<uint8_t*>(static_cast<const uint8_t*>(region)+(slot*2+bank)*sector);
}
#endif

// 旧格式从最新有效版本迁移。新格式只读取目录引用的副本。
// 未提交的另一副本即使已有完整 CRC，也不能混进上次的整组记录。
inline int read(unsigned slot,uint8_t *out,int required=-1,int *bank=nullptr){
    using namespace detail;
    Copy pair[2];int active=required;
    if(active>=0){
        if(!mapped||active>1||slot>=slots||!inspect(2*slot+active,pair[active])||
           pair[active].state!=Valid)return -1;
    }else if(!select(slot,pair,active))return -1;
    if(active<0)return 0;
    if(bank)*bank=active;
    const Header &h=pair[active].header;
    if(!h.length)return 0;
    if(!out)return -1;
    for(uint32_t pos=0;pos<h.length;pos+=sizeof(buffer)){
        if(!fetch(address(h.index)+pos))return -1;
        size_t n=h.length-pos;
        memcpy(out+pos,buffer,n<sizeof(buffer)?n:sizeof(buffer));
    }
    return esp_rom_crc32_le(0,out,h.length)==h.crc?int(h.length):-1;
}

// 批量保存受目录保护的旧副本，失败后重试仍只会写另一份。
inline bool write(unsigned slot,const uint8_t *data,size_t n,int protect=-1,int *written=nullptr){
    using namespace detail;
    Copy pair[2];int active;
    if(n>maxBytes || (n&&!data) || !select(slot,pair,active))return false;
    if(protect>=0){
        if(protect>1||pair[protect].state!=Valid)return false;
        active=protect;
    }
    if(!n && (active<0 || !pair[active].header.length))return true;
    const unsigned target=active==0?1:0;
    if(written)*written=int(target);
    const uint32_t index=slot*2+target,addr=address(index);
    const uint32_t seq=active<0?1u:pair[active].header.sequence+1u;
    Header h={magic,version,index,seq,uint32_t(n),n?esp_rom_crc32_le(0,data,uint32_t(n)):0,0};
    h.headerCrc=checksum(h);

    // 删除也写一条带序号的空记录，绝不先擦掉当前副本。
    if(pair[target].state!=Empty){
#if defined(FISH_8266_STORE)
        if(!persist8266::erase(addr))return false;
#else
        if(esp_flash_erase_region(esp_flash_default_chip,addr,sector)!=ESP_OK)return false;
#endif
        if(!inspect(index,pair[target]) || pair[target].state!=Empty)return false;
    }
    if(!program(addr+headerOffset,&h,sizeof(h)))return false;
    for(size_t pos=0;pos<n;pos+=sizeof(buffer)){
        size_t count=n-pos;
        if(!program(addr+uint32_t(pos),data+pos,count<sizeof(buffer)?count:sizeof(buffer)))return false;
    }
    Copy check;
    if(!inspect(index,check) || check.state!=Pending || memcmp(&h,&check.header,sizeof(h)) ||
            check.actual!=h.crc)return false;
    if(!program(addr+markOffset,&seal,sizeof(seal)) || !fetch(addr+markOffset))return false;
    return !memcmp(buffer,&seal,sizeof(seal));
}
}
