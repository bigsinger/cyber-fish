#pragma once
#include <atomic>
#include "bundleformat.h"

namespace packages {
// 前 1024 B 沿用 CBP2 的玩法和点缀位置。首装插件时才升级，仍在原来的两页中交替写。
// 物理提交序号独立于玩法 serial，启停插件、改自启和安装新包无需重载当前玩法。
constexpr unsigned pluginSlots=8,pluginLimit=96*1024,pluginFirst=slots+2+decorCount;
constexpr uint32_t sharedSignature=0x33504243; // CBP3
constexpr unsigned pluginOwner(unsigned i,unsigned copy=0){return pluginFirst+i*2+copy;}
// 36 号页所有者存放原生电台的独立可变长度目录，不占用 Lua 插件位。
constexpr uint8_t stationOwner=pluginOwner(pluginSlots);
constexpr uint8_t classOwner=stationOwner+1; // 可选分类目录，首次更改时才分配。
constexpr uint8_t subscriptionOwner=classOwner+1; // 独立的电台订阅快照，清除后整页归还。
struct PluginSlot {
    char id[48];
    uint32_t bytes[2],crc[2];
    uint8_t autostart,reserved[3];
};
struct SharedDirectory:Directory {
    uint32_t sequence;
    PluginSlot plugin[pluginSlots];
    uint32_t checksum;
    unsigned length()const{return api==3?sizeof(*this):sizeof(Directory);}
    uint32_t order()const{return api==3?sequence:serial;}
};
static_assert(sizeof(PluginSlot)==68&&sizeof(SharedDirectory)==1576&&sizeof(SharedDirectory)<=page,"CBP3 catalog");
inline bool pluginIdValid(const char *id){
    if(!id||*id<'a'||*id>'z')return false;
    for(unsigned i=1;i<sizeof(PluginSlot::id);++i){
        char c=id[i];
        if(!c)return true;
        if(!(c>='a'&&c<='z')&&!(c>='0'&&c<='9')&&c!='-'&&c!='.')return false;
    }
    return false;
}
inline bool valid(const SharedDirectory &d){
    if(d.api==2)return valid(static_cast<const Directory&>(d));
    if(d.api!=3||d.magic!=sharedSignature||crc32(0,&d,sizeof(d)-4)!=d.checksum||
       !validBase(d,subscriptionOwner))return false;
    unsigned count[2*pluginSlots]={};
    for(uint8_t v:d.owner)if(v>=pluginFirst&&v<stationOwner)++count[v-pluginFirst];
    for(unsigned i=0;i<pluginSlots;++i){
        const auto &r=d.plugin[i];
        if(r.autostart>1||r.reserved[0]||r.reserved[1]||r.reserved[2])return false;
        if(r.bytes[0]){
            if(!pluginIdValid(r.id))return false;
            for(unsigned j=0;j<i;++j)if(!strcmp(d.plugin[j].id,r.id))return false;
        }else if(r.id[0]||r.bytes[1]||r.autostart)return false;
        for(unsigned j=0;j<2;++j){
            const unsigned n=r.bytes[j];
            if(n>pluginLimit||(!n&&r.crc[j])||count[i*2+j]!=(n+page-1)/page)return false;
        }
    }
    return true;
}
// 玩法上传由主循环处理，热安装由服务任务处理。两个写者互斥，忙时直接拒绝，渲染不等锁。
static std::atomic_flag storeWriting=ATOMIC_FLAG_INIT;
struct StoreGuard {
    bool acquired=!storeWriting.test_and_set();
    ~StoreGuard(){if(acquired)storeWriting.clear();}
};
} // namespace packages
