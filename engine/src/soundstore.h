#pragma once
#include <esp_partition.h>

// boxart 的前 2 MiB 专属图集。尾部 3 MiB 只有在分区、图集边界和所有权都确认后才可写。
// 一个扇区一个目录项，记录一条声音占用的离散数据页。先逐页回读，最后提交带 CRC 的目录。
namespace boxFiles {
constexpr unsigned page=4096, slots=20, offset=0x200000, span=0x300000;
constexpr unsigned first=1+slots, pages=span/page-first, maxBytes=120*16000;
constexpr unsigned minBytes=1600, minMp3Bytes=256, maxPages=(maxBytes+page-1)/page;
// 原生 MP3 使用独立标识，旧固件遇到未知目录时会拒绝挂载，避免把压缩码流当 μ-law 播放。
constexpr uint32_t tag=0x31445541, mp3Tag=0x3133504d; // AUD1、MP31
constexpr uint16_t mp3Format=1;
struct Entry {
    uint32_t magic,bytes,crc;
    char name[64];
    uint16_t list[maxPages],format; // 原目录保留位。AUD1 的解释方式不变。
    uint32_t check;
};
static_assert(sizeof(Entry)==1020 && offsetof(Entry,check)==1016,"保留原版目录及校验位置");
inline bool isMp3(const Entry &e){return e.magic==mp3Tag&&e.format==mp3Format;}
inline bool validSize(unsigned bytes,bool mp3){
    return bytes>=(mp3?minMp3Bytes:minBytes)&&bytes<=maxBytes;
}
static const esp_partition_t *part;
static const uint8_t *region;
static bool ready=false,empty=false;
static bool used[pages];
static uint32_t present;
static const char signature[]="CyberBox sound library v1";
inline unsigned blocks(unsigned n){return (n+page-1)/page;}
inline uint32_t crc(const void *p,unsigned n,uint32_t prev=0){
    return esp_rom_crc32_le(prev,static_cast<const uint8_t*>(p),n);
}
inline bool validName(const char *name){
    unsigned n=strnlen(name,64);
    if(!n||n>62||!notes::chars((const uint8_t*)name,n))return false;
    for(;n<64;++n)if(name[n])return false;
    return true;
}
inline const Entry &entry(unsigned i){return *reinterpret_cast<const Entry*>(region+page*(1+i));}
inline const uint8_t *block(unsigned id){return region+(first+id)*page;}
// 调用方在播放期间保留这些页。接近文件尾或遇到非法页，返回实际读取的字节数。
inline unsigned read(const Entry &e,unsigned pos,uint8_t *dst,unsigned n){
    if(!ready||!region||!dst||!n)return 0;
    const bool mp3=isMp3(e);
    const unsigned bytes=e.bytes;
    if((!mp3&&e.magic!=tag)||!validSize(bytes,mp3)||pos>=bytes)return 0;
    if(n>bytes-pos)n=bytes-pos;
    unsigned done=0;
    while(done<n){
        const unsigned k=e.list[pos/page],inPage=pos%page;
        if(k>=pages)break;
        const unsigned count=n-done<page-inPage?n-done:page-inPage;
        memcpy(dst+done,block(k)+inPage,count);
        pos+=count;done+=count;
    }
    return done;
}
inline bool erased(const void *p,unsigned n){
    auto b=static_cast<const uint32_t*>(p);
    for(;n>=4;n-=4)if(*b++!=0xffffffffu)return false;
    return true;
}
inline bool inspect(const Entry &e){
    const bool mp3=isMp3(e);
    if((!mp3&&e.magic!=tag)||!validSize(e.bytes,mp3)||
       e.check!=crc(&e,offsetof(Entry,check))||!validName(e.name))return false;
    uint32_t sum=0;
    for(unsigned i=0;i<blocks(e.bytes);i++){
        unsigned k=e.list[i];
        if(k>=pages||used[k])return false;
        used[k]=true;
        unsigned n=e.bytes-i*page;
        sum=crc(block(k),n<page?n:page,sum);
    }
    return sum==e.crc;
}
inline bool mount(){
    part=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,esp_partition_subtype_t(0x42),"boxart");
    if(!part||part->address!=0xb00000||part->size!=offset+span||part->encrypted||
       !boxgame::art||boxgame::art->size>offset||part->flash_chip!=esp_flash_default_chip)return false;
    const void *ptr=nullptr;
    static spi_flash_mmap_handle_t handle;
    if(esp_partition_mmap(part,offset,span,SPI_FLASH_MMAP_DATA,&ptr,&handle)!=ESP_OK)return false;
    region=static_cast<const uint8_t*>(ptr);
    if(memcmp(region,signature,sizeof(signature))){
        if(!erased(region,span))return false;
        empty=true;
    }
    for(unsigned i=0;i<slots;i++){
        const auto &e=entry(i);
        if(erased(&e,sizeof(e)))continue;
        if(!inspect(e))return false;
        present|=1u<<i;
    }
    ready=true;
    return true;
}
inline unsigned available(){
    unsigned n=0;
    if(ready)for(bool busy:used)if(!busy)n+=page;
    return n;
}
inline bool removeFile(unsigned i){
    if(!ready||i>=slots||!(present&(1u<<i)))return false;
    const auto &e=entry(i);
    const auto count=blocks(e.bytes);
    // 删目录后即释放全部页，下次分配再擦除旧数据。
    static uint16_t old[maxPages];
    memcpy(old,e.list,sizeof(old));
    if(esp_partition_erase_range(part,offset+(i+1)*page,page)!=ESP_OK||!erased(&e,sizeof(e)))return false;
    for(unsigned j=0;j<count;j++)used[old[j]]=false;
    present&=~(1u<<i);
    return true;
}
static Entry draft;
static unsigned slot,progress;
static uint8_t *upload;
inline bool writePage(unsigned p,const void *data,unsigned len){
    const unsigned at=offset+p*page;
    if(!erased(region+p*page,page)&&esp_partition_erase_range(part,at,page)!=ESP_OK)return false;
    return esp_partition_write(part,at,data,len)==ESP_OK&&!memcmp(region+p*page,data,len);
}
inline bool begin(uint8_t *body,unsigned bytes,bool mp3=false){
    if(!ready||upload||!body||!validSize(bytes,mp3)||bytes>available()||
       !validName(reinterpret_cast<const char*>(body)))return false;
    for(slot=0;slot<slots&&(present&(1u<<slot));slot++){}
    if(slot==slots)return false;
    if(empty){
        if(!writePage(0,signature,sizeof(signature)))return false;
        empty=false;
    }
    memset(&draft,0,sizeof(draft));
    draft.magic=mp3?mp3Tag:tag;draft.format=mp3?mp3Format:0;draft.bytes=bytes;
    memcpy(draft.name,body,64);
    unsigned n=0;
    for(unsigned i=0;i<pages&&n<blocks(bytes);i++)if(!used[i])draft.list[n++]=i;
    if(n!=blocks(bytes))return false;
    draft.crc=crc(body+64,bytes);
    draft.check=crc(&draft,offsetof(Entry,check));
    progress=0;upload=body;
    return true;
}
// 每次主循环至多写一页，期间仍处理按键、时钟和画面。返回 0 等待，1 已提交，-1 失败。
inline int step(){
    if(progress<blocks(draft.bytes)){
        unsigned k=draft.list[progress],at=progress++*page;
        unsigned n=draft.bytes-at;
        return writePage(first+k,upload+64+at,n<page?n:page)?0:-1;
    }
    if(!writePage(1+slot,&draft,sizeof(draft)))return -1;
    for(unsigned j=0;j<blocks(draft.bytes);j++)used[draft.list[j]]=true;
    present|=1u<<slot;
    return 1;
}
} // namespace boxFiles
