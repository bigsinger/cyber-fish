#pragma once
#include <esp_partition.h>
#include <esp_rom_crc.h>
#include <new>
#define CYBER_NATIVE_PACKS 1
#ifdef CYBER_PLAY_ABI
#include "moduletrust.h"
#endif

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
static void unlinkDecoration(uint8_t id);
#include "decorops.h"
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
static const Meta *policy(){
    const auto *m=meta();
    return m&&m->policy.bytes?m:nullptr;
}
static float interval(float fallback){
    const auto *m=policy();
    return m?m->autoMs*.001f:fallback;
}
static unsigned pool(unsigned mask){
    const auto *m=policy();return m?m->autoBits&mask:mask;
}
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
// 2.0 的 Profile 数组必须留在原位，避免更新时丢失已有农田、布局和动作引用。
// 仅保存资源编号和播放策略。留言、音频、音量、闹钟和设备开关仍由各自的库管理。
struct Interaction {
    uint32_t notes,sounds;
    uint16_t minutes,fire;
    uint8_t interval,direction,autoText,mixText;
    uint8_t speaker,timer,mixSound,linked;
    uint8_t fest,num,props[3][3],reserved;
};
struct Settings {
    uint32_t magic,selected;
    Profile row[slots];
    Interaction play[slots];
    // 目录提交和配置提交之间若断电，用分类名、音频目录校验值识别错位和槽位复用。
    uint32_t folders[6],uploads[20],pictures[decorCount];
};
constexpr unsigned legacyBytes=offsetof(Settings,play);
// 前 1720 字节完全保留，只有出现第四件点缀才在同一笔 NVS 记录末尾增加坐标。
// 目录和玩法压缩包的偏移均不变。旧版已保存的配置、农田和播放策略无需改写。
struct ExtraProps {uint8_t items[6][3];};
struct StoredSettings {Settings base;ExtraProps tail[slots];};
static_assert(legacyBytes==1096&&sizeof(Settings)==1720&&sizeof(StoredSettings)==2008,
              "cbp2 legacy layout and NVS budget");
// 切换时暂停计时，切回再继续。定时进度不随每帧更新 NVS。
struct Progress {
    uint32_t textLeft,seed,round,epoch,soundElapsed;
    uint8_t cursor;
    int8_t lastSound;
    bool saved;
};
struct Session {StoredSettings stored;Progress queue[slots];};
static StoredSettings *record;
static Settings *settings;
static Progress *queue;
static uint8_t *propAt(unsigned slot,unsigned i){
    return i<3?settings->play[slot].props[i]:record->tail[slot].items[i-3];
}
#ifdef CYBERBOX_SPEAKER
static void rememberAudio(Interaction &p,Progress *q);
static void useAudio(const Interaction &p,const Progress *q);
static void checkAudio(bool restore);
static unsigned availableSounds();
#endif
static uint32_t saveAt;
static uint8_t rotation[3],messageIndex[22];
static uint32_t zeroRefs[5];
static uint32_t *refs(){
    return settings&&has(selected)?settings->row[selected].refs:zeroRefs;
}
static void dirty(){
    if(!saveAt)saveAt=(millis()+1400u)|1u;
}
// 只在新 ID 建档时应用默认选择。同 ID 更新和切换继续使用用户自己的引用与摆放。
static void defaultRefs(unsigned slot,const ResourceRefs &r){
    auto *mask=settings->row[slot].refs;
    static_assert(notes::presetGroups==16,"REF1 note IDs");
    // 预置分类也允许用户编辑。已有个人内容的分类留给用户选择。
    for(unsigned f=1;f<notes::presetGroups;++f)if(r.notes&(1u<<f)){
        unsigned i=0,n=notes::count(f);
        while(i<n&&notes::belongs(notes::idAt(f,i),f))++i;
        if(n&&i==n)mask[0]|=1u<<f;
    }
#ifdef CYBERBOX_SPEAKER
    mask[1]=r.sounds&availableSounds();
    mask[3]=r.local&1;
#endif
    mask[4]=(r.local>>1)&1;
    auto &n=settings->play[slot].num;
    for(unsigned i=0;i<r.num;++i)
        if(hasDecoration(r.props[i][0]))memcpy(propAt(slot,n++),r.props[i],3);
}
static void bind(unsigned s){
    if(!settings||!has(s))return;
    auto &profile=settings->row[s];
    const Meta &item=db->items[s];
    unsigned hash=crc32(item.mode,item.id,strlen(item.id))|1u;
    if(profile.key!=hash){
        profile={};profile.key=hash;profile.mask=item.elements;profile.extra=1;
        settings->play[s]={};record->tail[s]={};queue[s]={};
        settings->play[s].minutes=settings->play[s].interval=5;
        settings->play[s].direction=4;
        if(!item.resources.empty())defaultRefs(s,item.resources);
        if(item.mode==1)profile.style=1;
        if(item.mode==5){profile.mask=0xffffffff;profile.high[0]=0xffffffff;profile.high[1]=0xffffff;}
        if(item.mode==2)for(unsigned i=0;i<12;++i){
            profile.fields[2*i]=1+i%6;profile.fields[2*i+1]=i%4?15+i*6:100;
        }
    }
    if(!item.sound.bytes)profile.refs[3]=0;
    if(!item.prop.bytes)profile.refs[4]=0;
}
// 主题自带的点缀在勾选或切换时一次解码，持续显示，取消或离开后释放。
// 旧版本保存的 refs[2] 只保留在档案中，普通点缀统一从 play.props 读取。
static uint16_t *privateArt;
static bool useBadge(bool enabled){
    if(!enabled){free(privateArt);privateArt=nullptr;return true;}
    if(privateArt)return true;
    const auto *m=meta();
    if(!m||!m->prop.bytes)return false;
    auto *raw=db->load(selected,m->prop);
    if(!raw)return false;
    privateArt=(uint16_t*)sceneStorage::decode(raw,m->prop.bytes,8192,true);
    free(raw);
    return privateArt!=nullptr;
}
static bool assign(unsigned slot,unsigned type,uint32_t mask){
    constexpr uint32_t allowed[]={(1u<<22)-1,0x7fffffffu,0xffffffffu,1,1};
    if(!settings||!has(slot)||slot!=selected||type>=5||(mask&~allowed[type]))return false;
    if(type==2)for(unsigned pending=mask;pending;pending&=pending-1)
        if(!hasDecoration(__builtin_ctz(pending)))return false;
    auto &p=db->items[slot];
    if((type==3&&!p.sound.bytes)||(type==4&&!p.prop.bytes))return false;
    if(type==4&&!useBadge(mask!=0))return false;
    refs()[type]=mask;dirty();return true;
}
static void unlink(unsigned type,unsigned bit,bool shift){
    if(!settings||type>=3||(bit>=32&&(type!=2||(!isFlock(bit)&&!isCloud(bit)))))return;
    auto remove=[&](uint32_t &v){
        uint32_t a=1u<<bit;
        auto next=shift?((v&(a-1))|((v>>1)&~(a-1))):(v&~a);
        if(next!=v){v=next;dirty();}
    };
    for(unsigned i=0;i<slots;++i){
        if(bit<32)remove(settings->row[i].refs[type]);
        auto &p=settings->play[i];
        if(!type){
            uint32_t mask=p.notes&~notes::followBit;
            remove(mask);p.notes=mask|(p.notes&notes::followBit);
        }else if(type==1){
            remove(p.sounds);
            if(!p.sounds)p.timer=0;
            if(queue[i].lastSound==int(bit))queue[i].lastSound=-1;
        }else if(type==2){
            for(unsigned j=0;j<p.num;++j)if(propAt(i,j)[0]==bit){
                --p.num;
                for(;j<p.num;++j)memcpy(propAt(i,j),propAt(i,j+1),3);
                memset(propAt(i,p.num),0,3);
                dirty();break;
            }
        }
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
static void resetEffects(){
    cue.pending=false;cue.duration=0;cue.action=-1;
    useBadge(false);
    memset(rotation,0,sizeof(rotation));memset(messageIndex,0,sizeof(messageIndex));
}
static unsigned remaining(uint32_t now){
    uint32_t dt=now-cue.start;
    return dt<cue.duration?cue.duration-dt:0;
}
static bool overlay(){
    return privateArt!=nullptr;
}
static void trigger(unsigned action,unsigned duration=0){
    const auto *m=meta();
    if(action>7)action=0;
    if(!duration)duration=m?m->duration[action]:3400;
    cue={cue.seq+1,millis(),duration,int(action),true};
}
static void visual(){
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
#include "scenebridge.h"
