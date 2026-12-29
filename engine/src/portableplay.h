#pragma once
// 4 MiB 无 PSRAM 设备共用。调用方先在 portableplay 中声明 readDisk、writeDisk 和 erasePage。
// 字节地址与扇区号均相对本区开头。文件直接使用 S3 版 aquarium.zip，绘制仍用本机引擎。
#include <stdint.h>
#include <memory>
#include <new>

namespace packages {
// 与 ZIP、CBP2 的 CRC32 相同。16 项半字节表避免占用 1 KiB 常驻内存。
inline uint32_t crc32(uint32_t seed,const void *input,unsigned n){
    static const uint32_t table[16]={
        0,0x1db71064,0x3b6e20c8,0x26d930ac,0x76dc4190,0x6b6b51f4,0x4db26158,0x5005713c,
        0xedb88320,0xf00f9344,0xd6d6a3e8,0xcb61b38c,0x9b64c2b0,0x86d3d2d4,0xa00ae278,0xbdbdf21c
    };
    const auto *p=static_cast<const uint8_t*>(input);
    uint32_t c=~seed;
    while(n--){
        c^=*p++;
        c=(c>>4)^table[c&15];
        c=(c>>4)^table[c&15];
    }
    return ~c;
}
// 本端仅解析鱼缸包，禁止借用整包解析器加载外部位图。
inline bool validImage(const uint8_t*,unsigned,unsigned){return false;}
}
#include "bundleformat.h"

namespace portableplay {
// 80 个扇区中前两个分别存放新旧目录。每代最多 26 页，始终保留当前包和上版包。
constexpr unsigned dataPages=78, maxPages=dataPages/3, maxBytes=maxPages*packages::page;
namespace detail {
using packages::page;
using packages::u16;
using packages::u32;
inline void service(){
#if defined(ARDUINO_ARCH_ESP8266)
    optimistic_yield(1500);
#endif
}

struct Slot {
    uint32_t bytes,crc;
    uint8_t sector[maxPages]; // 按文件顺序排列的物理扇区号，范围 2～79
    unsigned count()const{return (bytes+page-1)/page;}
    bool read(unsigned pos,void *output,unsigned n)const{
        if(pos>bytes||n>bytes-pos)return false;
        auto *out=static_cast<uint8_t*>(output);
        while(n){
            unsigned offset=pos%page,part=page-offset;
            if(part>n)part=n;
            if(!readDisk(sector[pos/page]*page+offset,out,part))return false;
            pos+=part;out+=part;n-=part;
        }
        return true;
    }
    void save(packages::Directory &d,unsigned index)const{
        d.bytes[index]=bytes;d.crc[index]=crc;
        for(unsigned i=0;i<count();i++)d.owner[sector[i]-2]=index+1;
    }
};

struct Catalog {
    Slot live,previous;
    uint32_t serial;
    unsigned which;
    bool decode(const packages::Directory &d,unsigned index){
        if(!packages::valid(d)||!d.bytes[0]||d.bytes[0]>maxBytes||d.bytes[packages::undo]>maxBytes)return false;
        // CBP2 目录固定 1024 字节，绝不能把 S3 的其他槽或大区页号当作本区空闲页。
        unsigned a=0,b=0;
        for(unsigned i=0;i<packages::pages;i++){
            if(!d.owner[i])continue;
            if(i>=dataPages)return false;
            if(d.owner[i]==1)live.sector[a++]=i+2;
            else if(d.owner[i]==packages::undo+1)previous.sector[b++]=i+2;
            else return false;
        }
        live.bytes=d.bytes[0];live.crc=d.crc[0];
        previous.bytes=d.bytes[packages::undo];previous.crc=d.crc[packages::undo];
        serial=d.serial;which=index;
        return true;
    }
};

struct Loaded {
    packages::Meta info;
    char labels[8][32];
};

// 只在挂载、提交、回滚期间申请。目录与 ZIP 读取缓冲区按阶段复用。
struct Work {
    packages::Directory dir;
    Loaded next;
    uint8_t *buffer(){return reinterpret_cast<uint8_t*>(&dir);}
    bool checked(const Slot &file,unsigned pos,unsigned n,uint32_t expected){
        uint32_t crc=0;
        while(n){
            unsigned part=n>sizeof(dir)?sizeof(dir):n;
            if(!file.read(pos,buffer(),part))return false;
            crc=packages::crc32(crc,buffer(),part);
            n-=part;pos+=part;
            service();
        }
        return crc==expected;
    }

    // ZIP_STORED。逐项核对中央目录、本地记录与数据 CRC。S3 模块和浏览器代码只作附件保存，
    // 不在低配板加载或执行。本机仅应用 manifest 和 PLY3 的参数与八个动作标题。
    bool load(const Slot &file){
        using packages::File;
        if(file.bytes<100||!checked(file,0,file.bytes,file.crc))return false;
        const unsigned tail=file.bytes-22;
        uint8_t *p=buffer();
        if(!file.read(tail,p,22)||u32(p)!=0x06054b50||u32(p+4)||u16(p+8)!=5||
           u16(p+10)!=5||u16(p+20))return false;
        const unsigned stop=u32(p+16);
        if(stop>tail||u32(p+12)!=tail-stop)return false;
        memset(&next,0,sizeof(next));
        auto &m=next.info;
        unsigned local=0,pos=stop;
        for(unsigned i=0;i<5;i++){
            uint8_t c[46+13],h[30+13];
            if(tail-pos<46||stop-local<30||!file.read(pos,c,46))return false;
            unsigned n=u16(c+28),len=u32(c+20);
            if(!n||n>13||n>tail-pos-46||n>stop-local-30||
               !file.read(pos+46,c+46,n)||!file.read(local,h,30+n)||
               u32(c)!=0x02014b50||u32(h)!=0x04034b50||u16(c+8)||u16(c+10)||
               u16(c+30)||u16(c+32)||u16(c+34)||u16(h+28)||u32(c+42)!=local||
               u32(c+24)!=len||memcmp(c+8,h+6,22)||memcmp(c+46,h+30,n)||memchr(c+46,0,n))return false;
            local+=30+n;pos+=46+n;
            if(!len||len>stop-local||!checked(file,local,len,u32(c+16)))return false;
            // 不超过 1024 字节的条目已完整留在 buffer 中。
            char key[14];memcpy(key,c+46,n);key[n]=0;
            File f{local,len};
            if(!strcmp(key,"manifest.json")){
                if(m.id[0]||len>sizeof(dir)||!packages::manifest(p,len,m)||m.api!=3||
                   m.mode||strcmp(m.id,"cyber.aquarium"))return false;
            }else if(!strcmp(key,"policy.bin")){
                if(!packages::readPolicy(p,f,m))return false;
                memcpy(next.labels,p+16,sizeof(next.labels));
            }else if(!strcmp(key,"play.bin")){
                if(m.play.bytes||len<=201||len>57545||!file.read(local,p,32)||
                   memcmp(p,"CBM1",4)||u16(p+4)!=1||u16(p+6)||u32(p+28)!=len-201)return false;
                m.play=f;
            }else if(!strcmp(key,"view.bin")){
                if(m.preview.bytes||len<18||len>98304||!file.read(local,p,3)||
                   p[0]!=31||p[1]!=139||p[2]!=8)return false;
                m.preview=f;
            }else if(!strcmp(key,"fish-ui.json")){
                if(m.fishUI.bytes||len>8192)return false;
                m.fishUI=f;
            }else return false;
            local+=len;
        }
        return pos==tail&&local==stop&&m.id[0]&&m.policy.bytes&&m.play.bytes&&m.preview.bytes&&m.fishUI.bytes;
    }
};
} // namespace detail

class Store {
    detail::Loaded loaded{};
    detail::Catalog current{};
    detail::Slot pending{};
    unsigned written=0;
    bool blank=false;

    bool publish(const detail::Slot &file){
        std::unique_ptr<detail::Work> work(new(std::nothrow) detail::Work);
        if(!work||!work->load(file))return false;
        auto &d=work->dir;
        memset(&d,0,sizeof(d));
        d.magic=packages::signature;d.api=2;d.serial=current.serial+1;
        file.save(d,0);current.live.save(d,packages::undo);
        const uint32_t crc=packages::crc32(0,&d,sizeof(d)-4);
        d.check=crc;
        const unsigned target=1-current.which,offset=target*packages::page;
        if(!erasePage(target)||!writeDisk(offset,&d,sizeof(d))||
           !readDisk(offset,&d,sizeof(d))||d.check!=crc||!packages::valid(d))return false;
        // 此前所有操作都只写空闲数据页和另一份目录。提交成功才替换正在使用的策略。
        current.previous=current.live;current.live=file;
        current.serial=d.serial;current.which=target;
        loaded=work->next;blank=false;
        return true;
    }
public:
    bool ready()const{return current.live.bytes!=0;}
    bool canRollback()const{return current.previous.bytes!=0;}
    unsigned size()const{return current.live.bytes;}
    uint32_t revision()const{return current.serial;}
    const packages::Meta &meta()const{return loaded.info;}
    const char *action(unsigned i)const{return i<8?loaded.labels[i]:"";}
    void abort(){pending.bytes=0;written=0;}

    bool mount(){
        abort();blank=false;
        memset(&current,0,sizeof(current));
        memset(&loaded,0,sizeof(loaded));
        std::unique_ptr<detail::Work> work(new(std::nothrow) detail::Work);
        if(!work)return false;
        detail::Catalog copies[2]={};
        bool valid[2],empty=true;
        for(unsigned i=0;i<2;i++){
            if(!readDisk(i*packages::page,&work->dir,sizeof(work->dir)))return false;
            valid[i]=copies[i].decode(work->dir,i);
            for(unsigned j=0;empty&&j<sizeof(work->dir);j++)empty=work->buffer()[j]==255;
        }
        if(empty){blank=true;current.which=1;return false;}
        unsigned first=valid[1]&&(!valid[0]||int32_t(copies[1].serial-copies[0].serial)>0);
        for(unsigned i=0;i<2;i++){
            unsigned k=first^i;
            if(!valid[k]||!work->load(copies[k].live))continue;
            current=copies[k];loaded=work->next;
            auto &old=current.previous;
            if(old.bytes&&!work->checked(old,0,old.bytes,old.crc))old.bytes=old.crc=0;
            return true;
        }
        return false;
    }

    bool begin(unsigned bytes){
        if((!ready()&&!blank)||pending.bytes||bytes<100||bytes>maxBytes)return false;
        bool used[dataPages]={};
        for(unsigned i=0;i<current.live.count();i++)used[current.live.sector[i]-2]=true;
        for(unsigned i=0;i<current.previous.count();i++)used[current.previous.sector[i]-2]=true;
        pending.bytes=bytes;pending.crc=0;written=0;
        unsigned n=0;
        for(unsigned i=0;i<dataPages&&n<pending.count();i++)if(!used[i])pending.sector[n++]=i+2;
        return true;
    }

    bool append(const uint8_t *data,unsigned n){
        if(!pending.bytes||(!data&&n)||n>pending.bytes-written){abort();return false;}
        while(n){
            unsigned sector=pending.sector[written/packages::page];
            unsigned offset=written%packages::page,part=packages::page-offset;
            if(part>n)part=n;
            if((!offset&&!erasePage(sector))||!writeDisk(sector*packages::page+offset,data,part)){
                abort();return false;
            }
            pending.crc=packages::crc32(pending.crc,data,part);
            written+=part;data+=part;n-=part;
            detail::service();
        }
        return true;
    }

    bool finish(){
        bool ok=pending.bytes&&written==pending.bytes&&publish(pending);
        abort();return ok;
    }
    bool rollback(){
        if(pending.bytes||!canRollback())return false;
        const detail::Slot old=current.previous;
        return publish(old);
    }
};
} // namespace portableplay
