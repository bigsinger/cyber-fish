#pragma once
#include <stdint.h>
#include <string.h>

// Only the animation task owns this state. IDs remain stable across moves,
// so a second phone cannot accidentally act on a newly occupied tank slot.
namespace care {
#if defined(CYBERBOX_S3) || (defined(FISH_VIEWER) && !defined(FISH_C3))
#define CARE_ELEMENTS 1
constexpr int tankLimit=24, boxLimit=0, maxLevel=10;
#else
constexpr int tankLimit=9, boxLimit=20, maxLevel=10;
#endif
constexpr int colorCount=10;
#ifdef FISH_C3
constexpr int speciesCount=20;
#else
constexpr int speciesCount=24;
#endif
constexpr uint32_t formatV1=0x43415201U, formatV2=0x43415202U;
#ifdef CARE_ELEMENTS
constexpr uint32_t format=0x43415203U;
#else
constexpr uint32_t format=formatV2;
#endif

struct Pet {
    uint32_t id;
    int species, color, level, xp, hunger;
    char name[33];                    // up to 8 Unicode code points in UTF-8
    uint8_t rewardWait;               // seconds until the next tap earns XP
    uint8_t reserved[2];
};
template<int Residents,int Stored>
struct SaveImage {
    uint32_t version, nextId;
    Pet tank[Residents], box[Stored];
    int count, stored, oxygen;
    bool aerator;
    uint8_t reserved[3];
};
using SaveV1=SaveImage<6,12>;
using SaveV2=SaveImage<9,20>;
#ifdef CARE_ELEMENTS
// 一种元素只有一条养成记录。活动元素在前，末尾只保留取消勾选的属性和 ID。
// 旧版两组数组共 29 项，新记录仅 24 项，预览和 NVS 都不需要额外仓库。
struct Save {
    uint32_t version, nextId;
    Pet tank[tankLimit];
    int count, stored, oxygen;
    bool aerator;
    uint8_t reserved[3];
};
static_assert(sizeof(Save)==1464 && speciesCount==tankLimit,"S3 element image");
#else
using Save=SaveV2;
#endif
static_assert(sizeof(Pet)==60 && sizeof(SaveV1)==1104 && sizeof(SaveV2)==1764,
              "Check the NVS save layouts");
static Save data={};
static float elapsed=0;
static int hungerSeconds=0, oxygenDebt=0;

inline int goal(int level) {
    return level>=1 && level<maxLevel ? 6+(level-1)*4 : 0;
}
inline int slot(uint32_t id) {
    for(int i=0;i<data.count;i++) if(data.tank[i].id==id) return i;
    return -1;
}
inline int boxSlot(uint32_t id) {
#ifdef CARE_ELEMENTS
    for(int i=data.count;i<data.count+data.stored;i++) if(data.tank[i].id==id) return i;
#else
    for(int i=0;i<data.stored;i++) if(data.box[i].id==id) return i;
#endif
    return -1;
}

// Incoming names and bytes restored from NVS use the same strict parser.
// An empty string means "use the default species name" in the controller.
inline bool validName(const char* s,int maxChars=8) {
    if(!s) return true;
    int chars=0;
    const uint8_t *p=(const uint8_t*)s;
    while(*p) {
        if(++chars>maxChars) return false;
        uint32_t u=*p++;
        if(u<0x20 || u==0x7f) return false;
        if(u<0x80) continue;
        if(u<0xc2 || u>0xf4) return false;
        const int tails=u<0xe0?1:u<0xf0?2:3;
        u&=(0x3fU>>tails);
        for(int j=0;j<tails;j++) {
            if((*p&0xc0)!=0x80) return false;
            u=(u<<6)|(*p++&0x3f);
        }
        if(u<0xa0 || (tails==2 && u<0x800) || (tails==3 && u<0x10000) ||
           (u>=0xd800 && u<=0xdfff) || u>0x10ffff) return false;
    }
    return true;
}
template<int Residents,int Stored>
inline bool validImage(const SaveImage<Residents,Stored>& s, uint32_t expected) {
    if(s.version!=expected || !s.nextId || (unsigned)s.count>Residents ||
       (unsigned)s.stored>Stored || (unsigned)s.oxygen>100) return false;
    uint8_t enabled;
    memcpy(&enabled,&s.aerator,1);
    if(enabled>1) return false;
    uint32_t ids[Residents+Stored];
    for(int i=0;i<s.count+s.stored;i++) {
        const Pet& p=i<s.count?s.tank[i]:s.box[i-s.count];
        if(!p.id || p.id==s.nextId || (unsigned)p.species>=speciesCount ||
           (unsigned)p.color>=colorCount || p.level<1 || p.level>maxLevel ||
           p.xp<0 || (p.level==maxLevel?p.xp!=0:p.xp>=goal(p.level)) ||
           (unsigned)p.hunger>100 || p.rewardWait>10 ||
           p.name[32]!=0 || !validName(p.name)) return false;
        for(int j=0;j<i;j++) if(ids[j]==p.id) return false;
        ids[i]=p.id;
    }
    return true;
}

#ifdef CARE_ELEMENTS
inline uint32_t elementMask(){
    uint32_t mask=0;
    for(int i=0;i<data.count;++i)mask|=1u<<data.tank[i].species;
    return mask;
}
inline bool valid(const Save& s){
    if(s.version!=format||!s.nextId||unsigned(s.count)>tankLimit||
       unsigned(s.stored)>unsigned(tankLimit-s.count)||unsigned(s.oxygen)>100)return false;
    uint8_t enabled;
    memcpy(&enabled,&s.aerator,1);
    if(enabled>1)return false;
    uint32_t seen=0;
    for(int i=0;i<s.count+s.stored;i++){
        const auto &p=s.tank[i];
        if(!p.id||p.id==s.nextId||unsigned(p.species)>=speciesCount||
           (seen&(1u<<p.species))||unsigned(p.color)>=colorCount||
           p.level<1||p.level>maxLevel||p.xp<0||(p.level==maxLevel?p.xp!=0:p.xp>=goal(p.level))||
           unsigned(p.hunger)>100||p.rewardWait>10||p.name[32]||!validName(p.name))return false;
        for(int j=0;j<i;++j)if(s.tank[j].id==p.id)return false;
        seen|=1u<<p.species;
    }
    return true;
}
// 同种重复记录优先保留原来在缸中的第一只；旧键保留原始记录供回退。
template<int Residents,int Stored>
inline bool migrate(const SaveImage<Residents,Stored> &old,Save &dest){
    if(!validImage(old,Residents==6?formatV1:formatV2))return false;
    dest=Save{};dest.version=format;dest.nextId=old.nextId;
    dest.oxygen=old.oxygen;dest.aerator=old.aerator;
    unsigned seen=0;
    for(int i=0;i<old.count+old.stored;++i){
        const Pet &p=i<old.count?old.tank[i]:old.box[i-old.count];
        if(seen&(1u<<p.species))continue;
        seen|=1u<<p.species;
        dest.tank[dest.count+dest.stored]=p;
        if(i<old.count)++dest.count;else ++dest.stored;
    }
    return true;
}
#else
inline bool valid(const Save& s) { return validImage(s,format); }

// V1 and V2 have different array offsets. Validate the old record in its own
// layout before copying live entries, leaving all spare positions empty.
inline bool migrate(const SaveV1& prior,Save& dest) {
    if(!validImage(prior,formatV1))return false;
    memset(&dest,0,sizeof(dest));
    dest.version=format;dest.nextId=prior.nextId;
    dest.count=prior.count;dest.stored=prior.stored;
    dest.oxygen=prior.oxygen;dest.aerator=prior.aerator;
    memcpy(dest.tank,prior.tank,prior.count*sizeof(Pet));
    memcpy(dest.box,prior.box,prior.stored*sizeof(Pet));
    return true;
}

#endif
inline bool add(int species,int color,const char *name) {
    if(data.count>=tankLimit || (unsigned)species>=speciesCount ||
       (unsigned)color>=colorCount || !validName(name)) return false;
#ifdef CARE_ELEMENTS
    if(data.count+data.stored>=tankLimit)return false;
    for(int i=0;i<data.count+data.stored;++i)if(data.tank[i].species==species)return false;
    if(data.stored)data.tank[data.count+data.stored]=data.tank[data.count];
#endif
    Pet p={};
    p.id=data.nextId;
    p.species=species; p.color=color; p.level=1; p.hunger=40;
    if(name) memcpy(p.name,name,strlen(name)+1);
    data.tank[data.count++]=p;
    do {
        if(++data.nextId==0) data.nextId=1;
    } while(slot(data.nextId)>=0 || boxSlot(data.nextId)>=0);
    return true;
}
inline void init() {
    data=Save{};
    data.version=format; data.nextId=1; data.oxygen=92;
    elapsed=0; hungerSeconds=0; oxygenDebt=0;
    const int kinds[]={0,4,3,2,8,7}, colors[]={0,6,1,2,4,3};
    // Keep the original six starter pets, with three free positions.
    constexpr int starters=sizeof(kinds)/sizeof(kinds[0]);
    static_assert(starters<=tankLimit && sizeof(kinds)==sizeof(colors),"starter list");
    for(int i=0;i<starters;i++) add(kinds[i],colors[i],"");
}

inline bool rename(uint32_t id,const char *name) {
    int i=slot(id);
    Pet *p=i>=0?&data.tank[i]:nullptr;
#ifndef CARE_ELEMENTS
    if(!p && (i=boxSlot(id))>=0) p=&data.box[i];
#endif
    if(!p || !validName(name)) return false;
    const size_t n=name?strlen(name):0;
    if(n) memmove(p->name,name,n);
    memset(p->name+n,0,sizeof(p->name)-n);
    return true;
}
#ifdef CARE_ELEMENTS
inline bool select(uint32_t mask){
    if(mask>>speciesCount)return false;
    // 稳定地保留已在场的元素，运动插值和点按仍跟随原来的 ID。
    for(int i=data.count-1;i>=0;--i){
        if(mask&(1u<<data.tank[i].species))continue;
        Pet p=data.tank[i];
        for(int j=i;j+1<data.count;j++)data.tank[j]=data.tank[j+1];
        data.tank[--data.count]=p;++data.stored;
    }
    mask&=~elementMask();
    for(int k=0;k<speciesCount;k++)if(mask&(1u<<k)){
        int j=data.count;
        while(j<data.count+data.stored&&data.tank[j].species!=k)++j;
        if(j<data.count+data.stored){
            Pet p=data.tank[j];data.tank[j]=data.tank[data.count];
            data.tank[data.count++]=p;--data.stored;
        }else if(!add(k,0,""))return false;
    }
    return true;
}
#else
inline void removeAt(Pet *pets,int& count,int i) {
    for(int j=i+1;j<count;j++) pets[j-1]=pets[j];
    pets[--count]=Pet{};
}
inline bool store(uint32_t id) {
    const int i=slot(id);
    if(i<0 || data.stored>=boxLimit) return false;
    data.box[data.stored++]=data.tank[i];
    removeAt(data.tank,data.count,i);
    return true;
}
// A full tank can admit a newcomer without releasing an existing pet.
// Check everything before either move. Only the animation owner calls this.
inline bool admit(uint32_t id,int species,int color,const char *name) {
    if(data.count!=tankLimit || slot(id)<0 || data.stored>=boxLimit ||
        (unsigned)species>=speciesCount || (unsigned)color>=colorCount || !validName(name))return false;
    return store(id) && add(species,color,name);
}
inline bool retrieve(uint32_t id) {
    const int i=boxSlot(id);
    if(i<0 || data.count>=tankLimit) return false;
    data.tank[data.count++]=data.box[i];
    removeAt(data.box,data.stored,i);
    return true;
}
inline bool release(uint32_t id) {
    const int i=slot(id);
    if(i>=0) { removeAt(data.tank,data.count,i); return true; }
    const int j=boxSlot(id);
    if(j<0) return false;
    removeAt(data.box,data.stored,j);
    return true;
}
#endif
inline void earn(Pet& p) {
    if(p.level<maxLevel && ++p.xp>=goal(p.level)) { ++p.level; p.xp=0; }
}
inline bool react(uint32_t id) {
    const int i=slot(id);
    if(i<0) return false;
    Pet& p=data.tank[i];
    if(!p.rewardWait && p.level<maxLevel) { earn(p); p.rewardWait=10; }
    return true;
}
inline void meal(int i) {
    if((unsigned)i>=(unsigned)data.count) return;
    Pet& p=data.tank[i];
    p.hunger=p.hunger>6?p.hunger-6:0;
    earn(p);
}

// All rates are based on time in the tank, never on frame rate or wall
// clock time while the device is off. Stored pets keep a frozen snapshot.
inline void step(float dt) {
    if(!(dt>0)) return;
    // All meters saturate within an hour, even with a single pet.
    elapsed+=dt>3600.f?3600.f:dt;
    if(elapsed<1.f) return;
    const int seconds=int(elapsed);
    elapsed-=seconds;
    hungerSeconds+=seconds;
    const int hungerGain=hungerSeconds/6;
    hungerSeconds%=6;
    for(int i=0;i<data.count;i++) {
        Pet& p=data.tank[i];
        p.hunger+=hungerGain;
        if(p.hunger>100) p.hunger=100;
        p.rewardWait=p.rewardWait>seconds?uint8_t(p.rewardWait-seconds):0;
    }
    if(data.aerator || !data.count) {
        oxygenDebt=0;
        data.oxygen+=seconds*(data.aerator?4:1);
        if(data.oxygen>100) data.oxygen=100;
    } else {
        oxygenDebt+=seconds*data.count;
        data.oxygen-=oxygenDebt/36;
        oxygenDebt%=36;
        if(data.oxygen<20) data.oxygen=20;
    }
}
} // namespace care
