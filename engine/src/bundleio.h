#pragma once
#include "plugstore.h"

namespace packages {
// 目录只描述已提交页。写入中停电仍可读取前一份，旧版包在更新后可手动回滚。
struct Store {
    SharedDirectory disk,next;
    Meta items[slots+1],incoming;
    uint16_t map[pages],start[slots+1],part[limit/page];
    int active=0,target=-1;
    unsigned done=0;
    bool ready=false;
    uint8_t *upload=nullptr;
    uint8_t scratch[page];
    // 数据与主题包共用空闲页，放在 PSRAM 的缓存避免每帧读闪存。
    uint16_t pixels[decorCount][decorSize/2];
    bool pictures(){
        for(unsigned i=0;i<decorCount;++i){
            const Picture &meta=disk.picture[i];
            if(!meta.name[0])continue;
            if(!pictureName(meta.name))return false;
            uint8_t *dst=(uint8_t*)pixels[i];
            for(unsigned p=0;p<pages;++p)if(disk.owner[p]==slots+2+i){
                if(!readDisk((p+2)*page,dst,page))return false;
                dst+=page;
            }
            if(crc32(0,pixels[i],decorSize)!=u32(meta.checksum))return false;
        }
        return true;
    }
    bool importPicture(const uint8_t *file,unsigned bytes,uint32_t seq){
        StoreGuard guard;
        if(!guard.acquired)return false;
        if(!ready||upload||!file||bytes!=46+decorSize||seq!=disk.serial||
           freeBytes()<decorSize||!pictureName((const char*)file))return false;
        unsigned i=0;
        while(i<decorCount&&disk.picture[i].name[0])++i;
        if(i==decorCount)return false;
        auto *src=file+46;
        unsigned x=0;
        while(x<decorSize&&u16(src+x)==0xf81f)x+=2;
        if(x==decorSize)return false;
        if(!disk.serial){next=disk;if(!commit())return false;}
        next=disk;
        auto &pic=next.picture[i];
        memcpy(pic.name,file,strlen((const char*)file)+1);
        uint32_t sum=crc32(0,src,decorSize);
        memcpy(pic.checksum,&sum,4);
        unsigned done=0;
        for(unsigned p=0;p<pages&&done<decorSize;++p)if(!disk.owner[p]){
            if(!write(p+2,src+done,page))return false;
            next.owner[p]=slots+2+i;done+=page;
        }
        if(done!=decorSize||!commit())return false;
        memcpy(pixels[i],src,decorSize);
        return true;
    }
    bool modifyPicture(unsigned op,unsigned id,uint32_t seq){
        StoreGuard guard;
        if(!guard.acquired)return false;
        if(!ready||upload||seq!=disk.serial)return false;
        next=disk;
        if(op==3&&id>=decorFirst&&id<decorFirst+decorCount){
            unsigned i=id-decorFirst;
            if(!next.picture[i].name[0])return false;
            next.picture[i]={};
            for(auto &v:next.owner)if(v==slots+2+i)v=0;
        }else if((op==4||op==5)&&(isFlock(id)||isCloud(id))){
            auto &bits=isCloud(id)?next.hiddenClouds:next.hiddenFlocks;
            const uint8_t bit=uint8_t(1u<<(id-(isCloud(id)?cloudFirst:flockFirst)));
            const uint8_t old=bits;
            bits=op==4?old|bit:old&~bit;
            if(bits==old)return false;
        }else if((op==4||op==5)&&id<decorFirst){
            uint32_t old=u32(disk.removed),bit=1u<<id;
            uint32_t mask=op==4?old|bit:old&~bit;
            if(mask==old)return false;
            memcpy(next.removed,&mask,4);
        }else return false;
        return commit();
    }
    unsigned freeBytes() const{
        unsigned n=0;
        for(auto b:disk.owner)if(!b)n+=page;
        return n;
    }
    void index(){
        unsigned n=0;
        for(unsigned s=0;s<=slots;++s){
            start[s]=n;
            for(unsigned p=0;p<pages;++p)if(disk.owner[p]==s+1)map[n++]=p+2;
        }
    }
    bool read(unsigned s,File f,uint8_t *out) const{
        if(!out||s>slots||!f.bytes||f.pos>disk.bytes[s]||f.bytes>disk.bytes[s]-f.pos)return false;
        while(f.bytes){
            unsigned k=start[s]+f.pos/page,within=f.pos%page;
            unsigned n=page-within;
            if(n>f.bytes)n=f.bytes;
            if(k>=pages||!readDisk(map[k]*page+within,out,n))return false;
            out+=n;f.bytes-=n;f.pos+=n;
        }
        return true;
    }
    uint8_t *load(unsigned s,File f) const{
        if(!f.bytes||f.bytes>limit)return nullptr;
        auto *buf=(uint8_t*)ps_malloc(f.bytes);
        if(buf&&!read(s,f,buf)){free(buf);return nullptr;}
        return buf;
    }
    bool catalog(int which){
        if(!readDisk(which*page,&disk,sizeof(disk))||!valid(disk))return false;
        if(disk.api==2)memset(disk.plugin,0,sizeof(disk.plugin));
        index();
        if(!pictures())return false;
        for(unsigned s=0;s<=slots;++s){
            items[s]={};
            if(!disk.bytes[s])continue;
            auto *buf=load(s,{0,disk.bytes[s]});
            bool ok=buf&&crc32(0,buf,disk.bytes[s])==disk.crc[s]&&parse(buf,disk.bytes[s],items[s],false);
            free(buf);
            if(!ok)return false;
            if(s<9&&(items[s].mode!=s||strncmp(items[s].id,"cyber.",6)))return false;
            if(s>=9&&s<slots&&!strncmp(items[s].id,"cyber.",6))return false;
            for(unsigned k=0;k<s&&s<slots;k++)if(!strcmp(items[k].id,items[s].id))return false;
        }
        active=which;return true;
    }
    bool mount(){
        ready=false;upload=nullptr;
        if(!readDisk(0,&disk,sizeof(disk))||!readDisk(page,&next,sizeof(next)))return false;
        int best=valid(next)&&(!valid(disk)||int32_t(next.order()-disk.order())>0);
        if(catalog(best)||catalog(1-best))return ready=true;
        // 无法识别时不覆盖存量数据。仅全擦除区域允许通过控制台初始化。
        for(unsigned p=0;p<pages+2;p++){
            if(!readDisk(p*page,scratch,page))return false;
            for(auto b:scratch)if(b!=255)return false;
        }
        memset(&disk,0,sizeof(disk));disk.magic=signature;disk.api=2;active=1;
        memset(items,0,sizeof(items));return ready=true;
    }
    int locate(const char *id) const{
        for(int i=0;i<int(slots);i++)if(disk.bytes[i]&&!strcmp(items[i].id,id))return i;
        return -1;
    }
    int rollbackSlot() const{
        return disk.bytes[undo]?locate(items[undo].id):-1;
    }
    bool write(unsigned p,const void *data,unsigned bytes){
        if(!writeDisk(p*page,data,bytes)||!readDisk(p*page,scratch,bytes))return false;
        return !memcmp(scratch,data,bytes);
    }
    bool commit(bool onlyPlugins=false){
        if(!onlyPlugins)next.serial=disk.serial+1;
        next.check=crc32(0,&next,sizeof(Directory)-4);
        if(next.api==3){
            next.sequence=disk.order()+1;
            next.checksum=crc32(0,&next,sizeof(next)-4);
        }
        if(!valid(next)||!write(1-active,&next,next.length()))return false;
        active=1-active;
        if(onlyPlugins){
            // 不改写正在由主循环、语音和 Web 预览读取的玩法页索引、序号与点缀。
            disk.magic=next.magic;disk.api=next.api;disk.check=next.check;
            disk.sequence=next.sequence;disk.checksum=next.checksum;
            memcpy(disk.plugin,next.plugin,sizeof(disk.plugin));
            for(unsigned p=0;p<pages;++p)if(disk.owner[p]!=next.owner[p])disk.owner[p]=next.owner[p];
        }else{disk=next;index();}
        return true;
    }
    int locatePlugin(const char *id) const{
        if(ready&&pluginIdValid(id))
            for(unsigned i=0;i<pluginSlots;++i)if(!strcmp(id,disk.plugin[i].id))return int(i);
        return -1;
    }
    uint8_t *loadPlugin(unsigned i,unsigned copy=0) const{
        StoreGuard guard;
        if(!guard.acquired||!ready||i>=pluginSlots||copy>1)return nullptr;
        const auto &r=disk.plugin[i];
        unsigned size=r.bytes[copy],pos=0;
        if(!size||size>pluginLimit)return nullptr;
        auto *buf=static_cast<uint8_t*>(ps_malloc(size));
        if(!buf)return nullptr;
        // 逐包校验，损坏的独立插件不能阻止其他插件和所有玩法启动。
        for(unsigned p=0;p<pages&&pos<size;++p)if(disk.owner[p]==pluginOwner(i,copy)){
            unsigned n=size-pos>page?page:size-pos;
            if(!readDisk((p+2)*page,buf+pos,n)){free(buf);return nullptr;}
            pos+=n;
        }
        if(pos==size&&crc32(0,buf,size)==r.crc[copy])return buf;
        free(buf);return nullptr;
    }
    bool pluginWritable(unsigned i)const{
        return ready&&!upload&&i<pluginSlots&&disk.plugin[i].bytes[0];
    }
    void dropPluginCopy(unsigned i,unsigned copy){
        for(auto &v:next.owner)if(v==pluginOwner(i,copy))v=0;
        next.plugin[i].bytes[copy]=next.plugin[i].crc[copy]=0;
    }
    bool installPlugin(unsigned i,const char *id,const uint8_t *zip,unsigned size,bool autostart){
        StoreGuard guard;
        if(!guard.acquired||!ready||upload||!zip||!size||size>pluginLimit||i>=pluginSlots||
           !pluginIdValid(id)||freeBytes()<size)return false;
        if(locatePlugin(id)!=(disk.plugin[i].bytes[0]?int(i):-1))return false;
        // 先提交无插件的 CBP3 副本，再写新包和另一份目录。任意一步断电都有完整的旧状态。
        // 成功后两个目录均为 CBP3，旧写入器不会误读 CBP2 过期映射。
        if(disk.api==2){
            next=disk;next.api=3;next.magic=sharedSignature;
            if(!commit(true))return false;
        }
        next=disk;
        auto &r=next.plugin[i];
        dropPluginCopy(i,1);
        for(auto &v:next.owner)if(v==pluginOwner(i))v=pluginOwner(i,1);
        r.bytes[1]=r.bytes[0];r.crc[1]=r.crc[0];
        memcpy(r.id,id,strlen(id)+1);
        r.autostart=autostart;r.bytes[0]=size;r.crc[0]=crc32(0,zip,size);
        unsigned pos=0;
        for(unsigned p=0;p<pages&&pos<size;++p)if(!disk.owner[p]){
            unsigned n=size-pos>page?page:size-pos;
            if(!write(p+2,zip+pos,n))return false;
            next.owner[p]=pluginOwner(i);pos+=n;
#ifdef ESP_PLATFORM
            if(pos<size)vTaskDelay(1); // 大包写入期间给绘图、网络和声音输出让出调度时间。
#endif
        }
        return pos==size&&commit(true);
    }
    bool autoPlugin(unsigned i,bool on){
        StoreGuard guard;
        if(!guard.acquired||!pluginWritable(i))return false;
        if(bool(disk.plugin[i].autostart)==on)return true;
        next=disk;next.plugin[i].autostart=on;
        return commit(true);
    }
    bool rollbackPlugin(unsigned i){
        StoreGuard guard;
        if(!guard.acquired||!pluginWritable(i)||!disk.plugin[i].bytes[1])return false;
        next=disk;
        for(auto &v:next.owner)if(v==pluginOwner(i)||v==pluginOwner(i,1))v^=1;
        for(unsigned j=0;j<2;++j){
            next.plugin[i].bytes[j]=disk.plugin[i].bytes[1-j];
            next.plugin[i].crc[j]=disk.plugin[i].crc[1-j];
        }
        return commit(true);
    }
    bool releasePlugin(unsigned i){
        StoreGuard guard;
        if(!guard.acquired||!pluginWritable(i)||!disk.plugin[i].bytes[1])return false;
        next=disk;dropPluginCopy(i,1);return commit(true);
    }
    bool removePlugin(unsigned i){
        StoreGuard guard;
        if(!guard.acquired||!pluginWritable(i))return false;
        next=disk;dropPluginCopy(i,0);dropPluginCopy(i,1);next.plugin[i]={};
        return commit(true);
    }
    void discard(unsigned s){
        for(auto &v:next.owner)if(v==s+1)v=0;
        next.bytes[s]=next.crc[s]=0;
    }
    bool remove(unsigned s){
        StoreGuard guard;
        if(!guard.acquired)return false;
        if(!ready||upload||s>slots||!disk.bytes[s])return false;
        next=disk;
#ifdef CYBER_PLAY_ABI
        if(s<sceneMode)for(unsigned i=9;i<slots;i++)
            if(disk.bytes[i]&&items[i].mode==s&&!items[i].play.bytes)return false;
#endif
        bool both=int(s)==rollbackSlot();
        if(both)discard(undo);
        discard(s);
        if(!commit())return false;
        if(both)items[undo]={};
        items[s]={};return true;
    }
    bool rollback(unsigned s){
        StoreGuard guard;
        if(!guard.acquired)return false;
        if(!ready||upload||s>=slots||int(s)!=rollbackSlot())return false;
#ifdef CYBER_PLAY_ABI
        if(s<sceneMode&&!items[undo].play.bytes)return false;
#endif
        next=disk;
        for(auto &v:next.owner)if(v==s+1||v==undo+1)v=v==s+1?undo+1:s+1;
        next.bytes[s]=disk.bytes[undo];next.crc[s]=disk.crc[undo];
        next.bytes[undo]=disk.bytes[s];next.crc[undo]=disk.crc[s];
        if(!commit())return false;
        incoming=items[s];items[s]=items[undo];items[undo]=incoming;
        return true;
    }
    // expected 为 none 表示只添加。更新只能覆盖用户确认的同 ID、同渲染器槽位。
    bool begin(uint8_t *body,unsigned bytes,unsigned expected,uint32_t revision){
        StoreGuard guard;
        if(!guard.acquired)return false;
        if(!ready||upload||revision!=disk.serial||bytes>freeBytes()||!parse(body,bytes,incoming,true))return false;
#ifdef CYBER_PLAY_ABI
        if(incoming.mode<sceneMode&&!incoming.play.bytes&&
           (!strncmp(incoming.id,"cyber.",6)||!items[incoming.mode].play.bytes))return false;
#endif
        int id=locate(incoming.id);
        if(id<0){
            if(expected!=none)return false;
            if(!strncmp(incoming.id,"cyber.",6))id=incoming.mode;
            else for(unsigned i=9;i<slots;++i)if(!disk.bytes[i]){id=i;break;}
            if(id<0||disk.bytes[id])return false;
        }else if(unsigned(id)!=expected||items[id].mode!=incoming.mode)return false;
        if(!disk.serial){next=disk;if(!commit())return false;}
        next=disk;
        if(disk.bytes[id]){
            discard(undo);
            next.bytes[undo]=disk.bytes[id];next.crc[undo]=disk.crc[id];
            for(auto &v:next.owner)if(v==id+1)v=undo+1;
        }
        next.bytes[id]=bytes;next.crc[id]=crc32(0,body,bytes);
        unsigned count=0;
        for(unsigned p=0;p<pages&&count*page<bytes;p++)if(!disk.owner[p]){
            part[count++]=p+2;next.owner[p]=id+1;
        }
        if(count*page<bytes)return false;
        target=id;done=0;upload=body;return true;
    }
    int step(){
        StoreGuard guard;
        if(!guard.acquired)return 0;
        if(!upload)return -1;
        unsigned n=next.bytes[target]-done;
        if(n){
            if(n>page)n=page;
            if(!write(part[done/page],upload+done,n))return -1;
            done+=n;return 0;
        }
        const bool replace=disk.bytes[target]!=0;
        if(!commit())return -1;
        if(replace)items[undo]=items[target];
        items[target]=incoming;return 1;
    }
};
} // namespace packages
