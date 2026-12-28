#pragma once
#include <esp_partition.h>
#include <esp_rom_crc.h>
#include <new>
#define CYBER_NATIVE_PACKS 1

namespace packages {
// 两段地址都是原美术区尾部。每次写入都按分区边界和页号再次校验。
static const esp_partition_t *areas[2];
static bool storage(unsigned &at,unsigned bytes,const esp_partition_t *&p){
    unsigned i=at>=0x1a0000;
    if(i)at-=0x1a0000;
    unsigned base=i?0xa0000:0x60000;
    if(at>=0x200000-base||bytes>0x200000-base-at)return false;
    at+=base;p=areas[i];return p!=nullptr;
}
static bool readDisk(unsigned at,void *buf,unsigned bytes){
    const esp_partition_t *p;
    return storage(at,bytes,p)&&esp_partition_read(p,at,buf,bytes)==ESP_OK;
}
static bool writeDisk(unsigned at,const void *buf,unsigned bytes){
    const esp_partition_t *p;
    return !(at%4096)&&bytes<=4096&&storage(at,4096,p)&&
        esp_partition_erase_range(p,at,4096)==ESP_OK&&esp_partition_write(p,at,buf,bytes)==ESP_OK;
}
static uint32_t crc32(uint32_t init,const void *p,unsigned n){
    return esp_rom_crc32_le(init,static_cast<const uint8_t*>(p),n);
}
static bool validImage(const uint8_t *p,unsigned n,unsigned bytes){
    auto *out=sceneStorage::decode(p,n,bytes,true);
    if(!out)return false;
    free(out);return true;
}
} // namespace packages
#include "bundleio.h"

namespace packages {
static Store *db;
static unsigned selected=none;
static bool mount(){
    areas[0]=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,esp_partition_subtype_t(0x41),"themes");
    areas[1]=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,esp_partition_subtype_t(0x42),"boxart");
    if(!areas[0]||!areas[1]||areas[0]->address!=0x800000||areas[1]->address!=0xb00000||
       areas[0]->size!=0x200000||areas[1]->size!=0x500000)return false;
    for(auto p:areas)if(p->encrypted||p->flash_chip!=esp_flash_default_chip)return false;
    const auto *a=sceneStorage::book;
    if(!a||a->bytes>0x60000-16)return false;
    void *raw=ps_calloc(1,sizeof(Store));
    if(!raw)return false;
    db=new(raw)Store{};
    if(db->mount())return true;
    db->ready=false;return false;
}
static bool has(unsigned s){return db&&db->ready&&s<slots&&db->disk.bytes[s];}
static const Meta *meta(){return has(selected)?db->items+selected:nullptr;}
static unsigned nextSlot(unsigned s){
    for(unsigned i=0;i<slots;++i){
        s=s>=slots?0:(s+1)%slots;
        if(has(s))return s;
    }
    return none;
}
static uint8_t *image(unsigned slot,unsigned n,unsigned &size){
    if(!has(slot)||n>=10)return nullptr;
    const auto f=db->items[slot].image[n];size=f.bytes;
    return db->load(slot,f);
}
struct Profile {
    uint32_t key,refs[5],mask,high[2];
    uint8_t bg,style,extra,star;
    uint32_t harvest;
    uint8_t fields[24];
};
struct Settings {uint32_t magic,selected;Profile row[slots];};
static Settings *settings;
static uint32_t saveAt;
static uint8_t rotation[3],messageIndex[22];
static uint32_t zeroRefs[5];
static uint32_t *refs(){
    return settings&&has(selected)?settings->row[selected].refs:zeroRefs;
}
static void dirty(){
    if(!saveAt)saveAt=(millis()+1400u)|1u;
}
static void bind(unsigned s){
    if(!settings||!has(s))return;
    auto &profile=settings->row[s];
    const Meta &item=db->items[s];
    unsigned hash=crc32(item.mode,item.id,strlen(item.id))|1u;
    if(profile.key!=hash){
        profile={};profile.key=hash;profile.mask=item.elements;profile.extra=1;
        if(item.mode==1)profile.style=1;
        if(item.mode==5){profile.mask=0xffffffff;profile.high[0]=0xffffffff;profile.high[1]=0xffffff;}
        if(item.mode==2)for(unsigned i=0;i<12;++i){
            profile.fields[2*i]=1+i%6;profile.fields[2*i+1]=i%4?15+i*6:100;
        }
    }
    if(!item.sound.bytes)profile.refs[3]=0;
    if(!item.prop.bytes)profile.refs[4]=0;
}
static bool assign(unsigned slot,unsigned type,uint32_t mask){
    constexpr unsigned widths[]={22,31,30,1,1};
    if(!settings||!has(slot)||slot!=selected||type>=5||mask>>widths[type])return false;
    auto &p=db->items[slot];
    if((type==3&&!p.sound.bytes)||(type==4&&!p.prop.bytes))return false;
    refs()[type]=mask;dirty();return true;
}
static void unlink(unsigned type,unsigned bit,bool shift){
    if(!settings||bit>=31)return;
    for(auto &row:settings->row){
        auto &v=row.refs[type];uint32_t a=1u<<bit;
        auto next=shift?((v&(a-1))|((v>>1)&~(a-1))):(v&~a);
        if(next!=v){v=next;dirty();}
    }
}
static int rotate(unsigned category,uint32_t mask){
    if(mask)for(unsigned k=0;k<32;k++){
        unsigned bit=rotation[category]++%32;
        if(mask&(1u<<bit))return int(bit);
    }
    return -1;
}
struct Cue {uint32_t seq,start,duration;int action;bool pending;};
static Cue cue={0,0,0,-1,false};
static int accent=-1;
static uint16_t *privateArt;
static bool badge;
static void resetEffects(){
    cue.pending=false;cue.duration=0;cue.action=-1;
    accent=-1;badge=false;free(privateArt);privateArt=nullptr;
    memset(rotation,0,sizeof(rotation));memset(messageIndex,0,sizeof(messageIndex));
}
static unsigned remaining(uint32_t now){
    uint32_t dt=now-cue.start;
    return dt<cue.duration?cue.duration-dt:0;
}
static bool overlay(){
    return (badge||accent>=0)&&remaining(millis())>0;
}
static void trigger(unsigned action,unsigned duration=0){
    const auto *m=meta();
    if(action>7)action=0;
    if(!duration)duration=m?m->duration[action]:3400;
    cue={cue.seq+1,millis(),duration,int(action),true};
}
static void visual(){
    accent=rotate(2,refs()[2]);
    badge=refs()[4]&&meta()&&meta()->prop.bytes;
    if(badge&&!privateArt){
        auto f=meta()->prop;
        auto raw=db->load(selected,f);
        if(raw){privateArt=(uint16_t*)sceneStorage::decode(raw,f.bytes,8192,true);free(raw);}
        if(!privateArt)badge=false;
    }
    unsigned mask=refs()[0];
    if(!notes::book||notes::running)return;
    for(int i=0;i<22&&mask;i++){
        int k=rotate(0,mask);
        if(k<0||k>=22)break;
        unsigned n=notes::count(k);
        if(n){notes::play(k,messageIndex[k]++%n,millis(),false);break;}
        mask&=~(1u<<k);
    }
}
} // namespace packages
