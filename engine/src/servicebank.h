#pragma once
#include <stdint.h>
#include "ttsabi.h"
#include <stddef.h>
#include <string.h>

#ifndef SERVICEBANK_TEST
#include <atomic>
#include <esp_timer.h>
#include <esp_flash.h>
#include <esp_flash_encrypt.h>
#include <esp_heap_caps.h>
#include <esp_partition.h>
#include <esp_rom_crc.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "moduletrust.h"
#endif

// 仅由管理线程操作。正在映射服务时只可上传到备用区，apply/remove 前必须封锁入口并等所有工作线程离开 XIP。
namespace servicebank {
// 保持原有目录长度。第四个槽按独立的 TTS1 ABI 验证，不能加载旧原生服务。
constexpr unsigned slots=4;
#if defined(SERVICEBANK_TEST) && !defined(CYBERBOX_RADIO_413)
constexpr uint32_t address(unsigned id){ return id==0?0x630000u:id==3?0x700000u:id<slots?0x740000u+((id-1)<<16):0; }
constexpr uint32_t capacity(unsigned id){ return id==0?0xd0000u:id==3?0x40000u:id<slots?0x10000u:0; }
#else
// 声音识别、网络电台和 TTS 按物理页连续排列。保留旧日历和用户数据的地址。
constexpr uint32_t address(unsigned id){ return id==0?0x630000u:id==1?0x6c0000u:id==2?0x750000u:id==3?0x700000u:0; }
constexpr uint32_t capacity(unsigned id){ return id==0?0x90000u:id==1||id==3?0x40000u:id==2?0x10000u:0; }
static_assert(address(0)+capacity(0)==address(1)&&address(1)+capacity(1)==address(3),"XIP slots");
#endif
constexpr uint32_t zipOverhead=482;
namespace detail {
constexpr unsigned page=4096;
constexpr uint32_t indexBase=0xAF0000, imageMagic=0x31505643, indexMagic=0x32445643;
inline uint32_t backup(unsigned id,uint32_t offset){
#if !defined(SERVICEBANK_TEST) || defined(CYBERBOX_RADIO_413)
    if(id==1)return 0xA40000+offset;
#endif
    if(id==3)return 0xA80000+offset;
    if(id>0)return 0xAC0000+((id-1)<<16)+offset;
    return offset<0x90000?0x770000+offset:0xA40000+(offset-0x90000);
}
struct Manifest {
    uint32_t magic;
    uint16_t abi,id;
    uint32_t target,version,size;
    uint8_t build[32],hash[32];
};
struct Record { Manifest h; uint8_t signature[72]; uint32_t n; };
struct Index { uint32_t magic,serial,autostart,pending,purge; Record slot[slots]; uint32_t crc; };
static_assert(sizeof(Manifest)==84&&sizeof(Record)==160&&sizeof(Index)==664,"CVP1/CVD2");
}

// 主机回归用模拟闪存和独立签名校验替换此层，不跳过事务、解析或读回核验。
#ifndef SERVICEBANK_TEST
namespace io {
// Flash 擦写会暂停另一个核的任务，不应计入独立脚本的执行预算。
static portMUX_TYPE measure=portMUX_INITIALIZER_UNLOCKED;
static unsigned flashUs=0,writing=0;
inline unsigned executionClock(){
    portENTER_CRITICAL(&measure);
    unsigned t=(writing?writing:unsigned(esp_timer_get_time()))-flashUs;
    portEXIT_CRITICAL(&measure);
    return t;
}
inline bool read(uint32_t at,void *p,unsigned n){
    return esp_flash_read(esp_flash_default_chip,p,at,n)==ESP_OK;
}
inline bool replace(uint32_t at,const void *p,unsigned n){
    if((at&(detail::page-1))||n>detail::page||
       !((at>=0x630000&&at<0x800000)||(at>=0xA40000&&at<0xB00000)))return false;
    // 每次独立擦写一扇区，间歇让出 CPU 给 Wi-Fi 和看门狗。
    vTaskDelay(1);
    portENTER_CRITICAL(&measure);
    writing=unsigned(esp_timer_get_time());
    portEXIT_CRITICAL(&measure);
    bool ok=esp_flash_erase_region(esp_flash_default_chip,at,detail::page)==ESP_OK&&
            (!n||esp_flash_write(esp_flash_default_chip,p,at,n)==ESP_OK);
    portENTER_CRITICAL(&measure);
    flashUs+=unsigned(esp_timer_get_time())-writing;
    writing=0;
    portEXIT_CRITICAL(&measure);
    return ok;
}
inline bool available(){
    uint32_t size=0;
    if(!esp_flash_default_chip||esp_flash_encryption_enabled()||
       esp_flash_get_size(esp_flash_default_chip,&size)!=ESP_OK||size!=0x1000000)return false;
    unsigned found=0;
    auto it=esp_partition_find(ESP_PARTITION_TYPE_ANY,ESP_PARTITION_SUBTYPE_ANY,nullptr);
    while(it){
        const auto *p=esp_partition_get(it);
        if(p&&p->flash_chip==esp_flash_default_chip){
            bool data=p->type==ESP_PARTITION_TYPE_DATA&&!p->encrypted;
            if(data&&int(p->subtype)==0x43&&!strcmp(p->label,"resources")&&
               p->address==0x400000&&p->size==0x400000&&!(found&1))found|=1;
            else if(data&&int(p->subtype)==0x40&&!strcmp(p->label,"fishnotes")&&
                    p->address==0xA00000&&p->size==0x40000)found|=2;
            else if(data&&int(p->subtype)==0x42&&!strcmp(p->label,"boxart")&&
                    p->address==0xB00000&&p->size==0x500000)found|=4;
            else if((p->address<0x800000&&p->address+p->size>0x630000)||
                    (p->address<0xB00000&&p->address+p->size>0xA40000)){
                esp_partition_iterator_release(it);
                return false;
            }
        }
        it=esp_partition_next(it);
    }
    uint32_t h[6];
    return found==7&&read(0x400000,h,sizeof(h))&&h[0]==0x31524243&&h[1]==1&&h[5]>=32&&h[5]<=0x230000;
}
inline uint8_t *allocate(){
    return static_cast<uint8_t *>(heap_caps_malloc(detail::page,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
}
inline void release(uint8_t *p){ heap_caps_free(p); }
inline uint32_t crc(uint32_t seed,const void *p,unsigned n){
    return esp_rom_crc32_le(seed,static_cast<const uint8_t *>(p),n);
}
inline bool verify(const void *p,unsigned n,const uint8_t *sig,unsigned length){
    uint8_t hash[32];
    mbedtls_pk_context key;
    mbedtls_pk_init(&key);
    bool ok=mbedtls_sha256_ret(static_cast<const uint8_t *>(p),n,hash,0)==0&&
            mbedtls_pk_parse_public_key(&key,playabi::publisher,sizeof(playabi::publisher))==0&&
            mbedtls_pk_verify(&key,MBEDTLS_MD_SHA256,hash,sizeof(hash),sig,length)==0;
    mbedtls_pk_free(&key);
    return ok;
}
struct Hash {
    mbedtls_sha256_context ctx;
    Hash(){ mbedtls_sha256_init(&ctx); }
    ~Hash(){ mbedtls_sha256_free(&ctx); }
    bool begin(){ return mbedtls_sha256_starts_ret(&ctx,0)==0; }
    bool add(const uint8_t *p,unsigned n){ return mbedtls_sha256_update_ret(&ctx,p,n)==0; }
    bool finish(uint8_t *out){ return mbedtls_sha256_finish_ret(&ctx,out)==0; }
};
}
#endif

namespace detail {
inline bool authorized(const Record &r,unsigned id,const uint8_t *build){
    const Manifest &h=r.h;
#if !defined(SERVICEBANK_TEST) || defined(CYBERBOX_RADIO_413)
    if(id<2&&h.version<0x040d00u)return false;
#endif
    if(h.magic!=imageMagic||h.abi!=1||h.id!=id||h.target!=0x33535A58||
       !h.version||h.version>0xFFFFFF||!h.size||h.size>capacity(id)||
       memcmp(h.build,id==3?(const uint8_t*)CB_TTS_BUILD:build,32)||!r.n||r.n>sizeof(r.signature))return false;
    for(unsigned j=r.n;j<sizeof(r.signature);++j)if(r.signature[j])return false;
    return io::verify(&h,sizeof(h),r.signature,r.n);
}
inline bool check(const Manifest &h,bool shadow,uint8_t *pageBuffer){
    io::Hash hash;
    if(!hash.begin())return false;
    for(uint32_t off=0;off<h.size;off+=page){
        unsigned n=h.size-off<page?h.size-off:page;
        uint32_t addr=shadow?backup(h.id,off):address(h.id)+off;
        if(!io::read(addr,pageBuffer,n)||!hash.add(pageBuffer,n))return false;
    }
    uint8_t actual[32];
    return hash.finish(actual)&&!memcmp(actual,h.hash,32);
}
inline bool valid(const Index &d){
    return d.magic==indexMagic&&
           !((d.autostart|d.pending|d.purge)>>slots)&&
           !(d.purge&d.pending)&&d.crc==io::crc(0,&d,offsetof(Index,crc));
}
inline bool blank(const void *p,unsigned n){
    const auto *b=static_cast<const uint8_t *>(p);
    for(unsigned i=0;i<n;++i)if(b[i]!=0xff)return false;
    return true;
}
// 复制中断后可重复执行，已拷贝的扇区不再擦写。
inline bool same(uint32_t addr,const uint8_t *p,unsigned n){
    uint8_t chunk[128];
    while(n){
        unsigned len=n<sizeof(chunk)?n:sizeof(chunk);
        if(!io::read(addr,chunk,len)||memcmp(chunk,p,len))return false;
        addr+=len;
        p+=len;
        n-=len;
    }
    return true;
}
}

class Upload;
class Bank {
    friend class Upload;
    detail::Index current{};
    uint32_t active=0,validMask=0,damagedMask=0;
    uint8_t buildId[32]{};
    bool busy=false;
    bool commit(detail::Index &next){
        next.magic=detail::indexMagic;
        next.serial=current.serial+1;
        next.crc=io::crc(0,&next,offsetof(detail::Index,crc));
        unsigned target=1-active;
        uint32_t addr=detail::indexBase+target*detail::page;
        if(!io::replace(addr,&next,sizeof(next))||!detail::same(addr,reinterpret_cast<const uint8_t *>(&next),sizeof(next))){
            ready=false; // 写入后结果不明，重启重读目录前不再操作。
            return false;
        }
        current=next;
        active=target;
        return true;
    }
    bool cleanup(unsigned id){
        uint32_t bit=1u<<id;
        auto *buffer=io::allocate();
        if(!buffer)return false;
        auto erase=[buffer](uint32_t at){
            return io::read(at,buffer,detail::page)&&
                   (detail::blank(buffer,detail::page)||io::replace(at,nullptr,0));
        };
        bool ok=true;
        for(unsigned off=0;ok&&off<capacity(id);off+=detail::page)
            ok=erase(address(id)+off)&&erase(detail::backup(id,off));
        io::release(buffer);
        if(!ok)return false;
        auto next=current;
        next.purge&=~bit;
        return commit(next);
    }
    bool activate(unsigned id,uint8_t *buffer){
        const auto &r=current.slot[id];
        if(!detail::authorized(r,id,buildId)||!detail::check(r.h,true,buffer)){
            // 不匹配或损坏的备用镜像不能激活，但允许用重新验签的新上传修复。
            damagedMask|=1u<<id;
            return false;
        }
        damagedMask&=~(1u<<id);
        validMask&=~(1u<<id);
        for(unsigned off=0;off<r.h.size;off+=detail::page){
            uint32_t addr=address(id)+off;
            if(!io::read(detail::backup(id,off),buffer,detail::page)||
               (!detail::same(addr,buffer,detail::page)&&!io::replace(addr,buffer,detail::page)))return false;
        }
        if(!detail::check(r.h,false,buffer))return false;
        auto next=current;
        next.pending&=~(1u<<id);
        if(!commit(next))return false;
        validMask|=1u<<id;
        return true;
    }
public:
    bool ready=false;
    uint32_t serial() const { return current.serial; }
    bool installed(unsigned id) const { return ready&&id<slots&&(validMask&(1u<<id)); }
    bool autostart(unsigned id) const { return ready&&id<slots&&(current.autostart&(1u<<id)); }
    bool pending(unsigned id) const { return ready&&id<slots&&(current.pending&(1u<<id)); }
    uint32_t version(unsigned id) const { return id<slots?current.slot[id].h.version:0; }
    uint32_t size(unsigned id) const { return id<slots?current.slot[id].h.size:0; }
    bool mount(const uint8_t build[32]){
        if(busy)return false;
        ready=false;
        validMask=damagedMask=0;
        if(!build||!io::available())return false;
#ifndef SERVICEBANK_TEST
        // 无目录的出厂镜像也能让 Tools 区分各代原生服务区。
        static const char layout[]="CBXIP4T1:CBRAD413";
        asm volatile("" :: "r"(layout));
#endif
        memcpy(buildId,build,32);
        detail::Index d[2];
        if(!io::read(detail::indexBase,&d[0],sizeof(d[0]))||
           !io::read(detail::indexBase+detail::page,&d[1],sizeof(d[1])))return false;
        bool a=detail::valid(d[0]),b=detail::valid(d[1]);
        if(a||b){
            active=b&&(!a||int32_t(d[1].serial-d[0].serial)>0)?1:0;
            current=d[active];
        }else{
            bool emptyA=detail::blank(&d[0],sizeof(d[0])),emptyB=detail::blank(&d[1],sizeof(d[1]));
            if(!emptyA&&!emptyB)return false;
            active=emptyA?0:1;
            current={};
        }
        ready=true;
        for(unsigned id=0;id<slots&&ready;++id){
            if(current.purge&(1u<<id)){
                cleanup(id);
                continue;
            }
            const auto &r=current.slot[id];
            if(!r.h.magic)continue;
            uint8_t *buffer=io::allocate();
            if(!buffer)continue;
            if(pending(id))activate(id,buffer);
            else if(detail::authorized(r,id,buildId)&&detail::check(r.h,false,buffer))validMask|=1u<<id;
            io::release(buffer);
        }
        return ready;
    }
    bool setAuto(unsigned id,bool on){
        if(busy||!(installed(id)||pending(id)))return false;
        if(autostart(id)==on)return true;
        auto next=current;
        next.autostart^=1u<<id;
        return commit(next);
    }
    bool apply(unsigned id){
        if(busy||!pending(id))return false;
        uint8_t *buffer=io::allocate();
        if(!buffer)return false;
        bool ok=activate(id,buffer);
        io::release(buffer);
        return ok;
    }
    // 目录事务立即释放固定槽。原生镜像仅含公开代码和模型，不含用户配置。
    // 延迟到复用扇区时再擦写，避免在显示和播放期间连续擦除数百页。
    bool detach(unsigned id){
        if(!ready||busy||id>=slots)return false;
        auto next=current;
        uint32_t bit=1u<<id;
        next.slot[id]={};
        next.autostart&=~bit;next.pending&=~bit;next.purge&=~bit;
        if(!commit(next))return false;
        validMask&=~bit;damagedMask&=~bit;
        return true;
    }
    bool remove(unsigned id,bool defer=false){
        if(!ready||busy||id>=slots)return false;
        uint32_t bit=1u<<id;
        if(current.purge&bit)return defer||cleanup(id);
        if(!current.slot[id].h.magic)return true;
        auto next=current;
        next.slot[id]={};
        next.autostart&=~bit;
        next.pending&=~bit;
        next.purge|=bit;
        if(!commit(next))return false;
        validMask&=~bit;
        return defer||cleanup(id);
    }
};

class Upload {
    Bank *bank=nullptr;
    unsigned plugin=0,total=0,used=0;
    uint32_t imageCrc=0;
    detail::Record record{};
    uint8_t prefix[286],suffix[196];
    uint8_t *buffer=nullptr;
    static uint16_t u16(const uint8_t *p){ return uint16_t(p[0])|uint16_t(p[1])<<8; }
    static uint32_t u32(const uint8_t *p){ return uint32_t(u16(p))|uint32_t(u16(p+2))<<16; }
    static bool local(const uint8_t *p,const char *name,unsigned n,uint32_t crc){
        unsigned length=unsigned(strlen(name));
        return u32(p)==0x04034B50&&u16(p+4)==20&&u32(p+6)==0&&u16(p+10)==0&&u16(p+12)==0x5c21&&
               u32(p+14)==crc&&u32(p+18)==n&&u32(p+22)==n&&u32(p+26)==length&&
               !memcmp(p+30,name,length);
    }
    bool header(){
        // 三条固定顺序的无压缩记录。任何附加字段、数据描述符和自定义路径均拒绝。
        memcpy(&record.h,prefix+42,sizeof(record.h));
        memcpy(&record.signature,prefix+169,sizeof(record.signature));
        record.n=u32(prefix+241);
        return local(prefix,"manifest.bin",84,io::crc(0,prefix+42,84))&&
               local(prefix+126,"signature.bin",76,io::crc(0,prefix+169,76))&&
               local(prefix+245,"service.bin",total-zipOverhead,u32(prefix+259))&&
               record.h.size==total-zipOverhead&&detail::authorized(record,plugin,bank->buildId);
    }
    bool trailer() const {
        const uint8_t *p=suffix;
        const unsigned offsets[]={0,126,245};
        for(unsigned offset:offsets){
            const uint8_t *h=prefix+offset;
            unsigned length=u16(h+26);
            if(u32(p)!=0x02014B50||u16(p+4)!=20||memcmp(p+6,h+4,26)||
               u32(p+32)!=0||u16(p+36)!=0||u32(p+38)!=32||u32(p+42)!=offset||
               memcmp(p+46,h+30,length))return false;
            p+=46+length;
        }
        return u32(p)==0x06054B50&&u32(p+4)==0&&u32(p+8)==0x00030003&&
               u32(p+12)==174&&u32(p+16)==total-sizeof(suffix)&&u16(p+20)==0;
    }
    bool fail(){ abort();return false; }
public:
    Upload()=default;
    Upload(const Upload &)=delete;
    Upload &operator=(const Upload &)=delete;
    ~Upload(){ abort(); }
    void abort(){
        if(bank)bank->busy=false;
        bank=nullptr;
        if(buffer)io::release(buffer);
        buffer=nullptr;
    }
    bool begin(Bank &store,unsigned id,unsigned zipSize){
        if(bank||!store.ready||store.busy||id>=slots||zipSize<=zipOverhead||zipSize>zipOverhead+capacity(id)||
           (store.current.purge&(1u<<id))||
           (store.pending(id)&&!(store.damagedMask&(1u<<id))))return false;
        buffer=io::allocate();
        if(!buffer)return false;
        bank=&store;
        store.busy=true;
        plugin=id;
        total=zipSize;
        used=imageCrc=0;
        return true;
    }
    bool feed(const void *data,unsigned n){
        if(!bank||n>total-used||(!data&&n))return fail();
        auto p=static_cast<const uint8_t *>(data);
        while(n){
            unsigned take=n;
            if(used<sizeof(prefix)){
                if(take>sizeof(prefix)-used)take=sizeof(prefix)-used;
                memcpy(prefix+used,p,take);
                if(used+take==sizeof(prefix)&&!header())return fail();
            }else if(used<total-sizeof(suffix)){
                unsigned off=used-sizeof(prefix),part=off%detail::page;
                if(take>detail::page-part)take=detail::page-part;
                if(take>record.h.size-off)take=record.h.size-off;
                memcpy(buffer+part,p,take);
                imageCrc=io::crc(imageCrc,buffer+part,take);
                if(part+take==detail::page||off+take==record.h.size){
                    memset(buffer+part+take,0xff,detail::page-part-take);
                    uint32_t shadow=detail::backup(plugin,off-part);
                    if(!detail::same(shadow,buffer,detail::page)&&!io::replace(shadow,buffer,detail::page))return fail();
                }
            }else{
                memcpy(suffix+used-(total-sizeof(suffix)),p,take);
            }
            p+=take;
            used+=take;
            n-=take;
        }
        return true;
    }
    bool finish(){
        if(!bank||used!=total||imageCrc!=u32(prefix+259)||!trailer()||
           !detail::check(record.h,true,buffer))return fail();
        auto next=bank->current;
        if(!next.slot[plugin].h.magic)next.autostart|=1u<<plugin;
        next.slot[plugin]=record;
        next.pending|=1u<<plugin;
        if(!bank->commit(next))return fail();
        // 目录指向备用区，不能将新长度套到旧主区进行映射。
        bank->validMask&=~(1u<<plugin);
        bank->damagedMask&=~(1u<<plugin);
        abort();
        return true;
    }
};
} // namespace servicebank
