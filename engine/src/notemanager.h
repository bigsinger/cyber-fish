#pragma once
#include "notestore.h"
#include <new>

namespace notes {
static_assert(notestore::slots==capacity&&notestore::maxBytes==maxBytes,"note storage layout");
static_assert(sizeof(Legacy)==42,"tips1 layout");
static bool settingsOK=true,catalogSaved=false;
static Preferences *storage;
#if defined(CYBERBOX_S3)
constexpr const char *indexKey="tips4",*playerKey="tipsPlay4";
#else
constexpr const char *indexKey="tips2",*playerKey="tipsPlay";
#endif

inline bool valid(const Legacy &c){
    if(c.version!=1||c.enabled>1||c.folder>=baseGroups||c.direction>4)return false;
    uint32_t used=0;
    for(unsigned id:c.order){
        if(id>=capacity||(used&(1u<<id)))return false;
        used|=1u<<id;
    }
    for(unsigned f=0;f<baseGroups;f++)if(c.next[f]>=(f?8:capacity))return false;
    return true;
}
inline bool title(const uint8_t *p,size_t bytes){
    if(bytes>titleBytes)return false;
    unsigned n=chars(p,bytes);
    return n&&n<=16;
}
inline bool valid(const Catalog &l){
    if(!valid(l.initial)||l.folders<presetGroups||l.folders>groups||l.offset[0]||
       manual(l.initial)>=(1u<<l.folders))return false;
    bool used[tracks]={};
    for(unsigned f=0;f<l.folders;f++){
        const auto n=strnlen(l.names[f],titleBytes+1);
        if(!title(reinterpret_cast<const uint8_t*>(l.names[f]),n))return false;
        for(unsigned j=0;j<f;++j)if(!strcmp(l.names[f],l.names[j]))return false;
        if(l.offset[f]>l.offset[f+1]||l.offset[f+1]>tracks||unsigned(l.offset[f+1]-l.offset[f])>perGroup)return false;
        for(unsigned j=l.offset[f];j<l.offset[f+1];j++){
            unsigned id=l.id[j];
            if(id>=tracks||used[id]||(id>=capacity&&!belongs(id,sourceFolder(f,id))))return false;
            used[id]=true;
        }
    }
    return true;
}
inline void *allocate(size_t n){
#if defined(FISH_C3)
    return malloc(n);
#else
    return ps_malloc(n);
#endif
}
#if !defined(FISH_C3)
inline uint8_t *copyRecord(const uint8_t *data,size_t n){
    auto *p=(uint8_t*)ps_malloc(n);
    if(p)memcpy(p,data,n);
    return p;
}
#endif
// 缺失的键与长度不符、版本未知等错误分开处理，避免以默认值覆盖原资料。
template<class T> inline int readKey(nvs_handle_t handle,const char *key,T& item){
    size_t len=sizeof(item);
    auto rc=nvs_get_blob(handle,key,&item,&len);
    return rc==ESP_ERR_NVS_NOT_FOUND?0:rc==ESP_OK&&len==sizeof(item)?1:-1;
}
#if defined(CYBERBOX_S3)
// tips2 保持原有布局。新版只读旧键，首次编辑或调整播放顺序时才保存新键。
// 按原顺序移动自定义组，已选项与队列位置不变，新增预置组默认不勾选。
namespace v2 {
constexpr unsigned folders=12,items=72,added=presetGroups-baseGroups;
struct Player {
    uint32_t epoch,seed,round;
    uint16_t mask;
    uint8_t version,enabled,direction,shuffle,minutes,cursor;
};
struct Directory {
    Player initial;
    uint32_t bank;
    uint8_t count,offset[folders+1],id[items];
    char names[folders][titleBytes+1];
};
static_assert(sizeof(Player)==20&&sizeof(Directory)==892,"tips2 layout");
inline bool lift(const Player &src,Config &out){
    if(src.version!=2||src.mask>=(1u<<folders)||src.cursor>=items)return false;
    constexpr unsigned keep=(1u<<baseGroups)-1;
    Mask mask=(src.mask&keep)|((src.mask&~keep)<<added);
    out={src.epoch,src.seed,src.round,mask,format,src.enabled,src.direction,src.shuffle,src.minutes,src.cursor};
    return valid(out);
}
inline bool lift(const Directory &src,Catalog &out){
    if(!lift(src.initial,out.initial)||src.count<baseGroups||src.count>folders||
       src.offset[0]||src.initial.mask>=(1u<<src.count))return false;
    out.bank=src.bank;out.folders=src.count+added;
    unsigned n=0;
    for(unsigned f=0;f<out.folders;f++){
        if(f>=baseGroups&&f<presetGroups){
            // 旧版可能已有同名自定义组，不更改用户的名称。
            const char *label=notepresets::themes[f-baseGroups];
            char *name=out.names[f];
            memcpy(name,label,strlen(label)+1);
            for(unsigned i=1;;++i){
                unsigned j=0;
                while(j<src.count&&strncmp(name,src.names[j],titleBytes+1))++j;
                if(j==src.count)break;
                snprintf(name,titleBytes+1,"%s %u",label,i);
            }
            for(unsigned j=0;j<presets(f);j++)out.id[n++]=firstPreset(f)+j;
        }else{
            const unsigned k=f<baseGroups?f:f-added;
            if(src.offset[k]>src.offset[k+1]||src.offset[k+1]>items)return false;
            memcpy(out.names[f],src.names[k],titleBytes+1);
            for(unsigned j=src.offset[k];j<src.offset[k+1];j++){
                if(src.id[j]>=items)return false;
                out.id[n++]=src.id[j];
            }
        }
        out.offset[f+1]=n;
    }
    return valid(out);
}
inline int readCatalog(nvs_handle_t h,Catalog &out){
    auto *data=(Directory*)allocate(sizeof(Directory));
    if(!data)return -1;
    int rc=readKey(h,"tips2",*data);
    if(rc==1&&!lift(*data,out))rc=-1;
    free(data);return rc;
}
inline int readPlayer(nvs_handle_t h,Config &out){
    Player data={};
    int rc=readKey(h,"tipsPlay",data);
    if(rc==1&&!lift(data,out))return -1;
    return rc;
}
} // namespace v2
// tips3 原有 6 组通用、6 组玩法与最多 6 组自编。猫狗合并，旧的 16 条
// 内置文字保留原始编号。所有自编插槽、目录排序与删改结果直接沿用。
namespace v3 {
constexpr unsigned fixed=12,folders=18,items=120,added=presetGroups-fixed;
struct Directory {
    Config initial;
    uint32_t bank;
    uint8_t count,offset[folders+1],id[items];
    char names[folders][titleBytes+1];
};
static_assert(sizeof(Config)==24&&sizeof(Directory)==1340,"tips3 layout");
inline bool lift(const Config &src,Config &out){
    const Mask selected=manual(src);
    if(src.version!=3||selected>=(1u<<folders)||src.cursor>=items)return false;
    out=src;out.version=format;
    out.mask=(src.mask&followBit)|(selected&0xbffu)|((selected&(1u<<10))>>1)|
             ((selected&~0xfffu)<<added);
    return valid(out);
}
inline bool lift(const Directory &src,Catalog &out){
    if(!lift(src.initial,out.initial)||src.count<fixed||src.count>folders||src.offset[0]||
       manual(src.initial)>=(1u<<src.count))return false;
    for(unsigned k=0;k<src.count;++k){
        auto len=strnlen(src.names[k],titleBytes+1);
        if(!title(reinterpret_cast<const uint8_t*>(src.names[k]),len)||
           src.offset[k]>src.offset[k+1]||src.offset[k+1]>items)return false;
        for(unsigned i=src.offset[k];i<src.offset[k+1];++i){
            unsigned id=src.id[i];
            if(id>=items||(id>=capacity&&1+(id-capacity)/8!=k))return false;
        }
    }
    out.bank=src.bank;out.folders=src.count+added;
    unsigned n=0;
    for(unsigned f=0;f<out.folders;++f){
        const bool fresh=f==10||(f>=12&&f<presetGroups);
        unsigned k=f<presetGroups?f:f-added;
        if(f==9&&!strcmp(src.names[9],"猫屋来信"))k=10;
        if(fresh||(f==9&&k==10&&!strcmp(src.names[10],"汪队出动"))){
            const char *label=notepresets::themes[f-baseGroups];
            auto *name=out.names[f];
            strcpy(name,label);
            for(unsigned seq=1;;++seq){
                unsigned j=0;
                while(j<src.count&&strcmp(name,src.names[j]))++j;
                if(j==src.count)break;
                snprintf(name,titleBytes+1,"%s %u",label,seq);
            }
        }else memcpy(out.names[f],src.names[k],titleBytes+1);
        if(fresh){
            for(unsigned i=0;i<presets(f);++i)out.id[n++]=firstPreset(f)+i;
        }else{
            unsigned first=f==9?9:k,end=f==9?11:k+1;
            for(unsigned i=src.offset[first];i<src.offset[end];++i){
                unsigned id=src.id[i];
                // 插入草原后，星海仍是第 11 组，但其预置编号顺延 8 位。
                if(f==11&&id>=capacity)id+=8;
                out.id[n++]=id;
            }
        }
        out.offset[f+1]=n;
    }
    return valid(out);
}
inline int readCatalog(nvs_handle_t h,Catalog &out){
    auto *data=(Directory*)allocate(sizeof(Directory));
    if(!data)return -1;
    int rc=readKey(h,"tips3",*data);
    if(rc==1&&!lift(*data,out))rc=-1;
    free(data);return rc;
}
inline int readPlayer(nvs_handle_t h,Config &out){
    Config data={};
    int rc=readKey(h,"tipsPlay3",data);
    if(rc==1&&!lift(data,out))return -1;
    return rc;
}
} // namespace v3
#endif
inline bool loadLibrary(Catalog &l,Legacy *old,bool scanned,uint8_t *tmp){
    unsigned total=old?capacity:l.offset[l.folders],n=0;
    if(old&&!scanned)return false;
    uint8_t ids[capacity];
    for(unsigned i=0;i<total;i++){
        unsigned slot=old?old->order[i]:l.id[i];
        if(slot>=capacity)continue;
        int selected=0;
        int bytes=notestore::read(slot,tmp,old?-1:int((l.bank>>slot)&1),&selected);
        if(old&&!bytes)continue;
        if(bytes<=0||!check(tmp,bytes))return false;
#if defined(FISH_8266_STORE)
        book->custom[slot]=uint16_t(bytes);
#elif defined(FISH_C3)
        book->custom[slot]=notestore::view(slot,selected);
        if(!book->custom[slot]||memcmp(tmp,book->custom[slot],bytes))return false;
#else
        if(!(book->custom[slot]=copyRecord(tmp,bytes)))return false;
#endif
        if(old){
            ids[n++]=slot;
            if(selected)l.bank|=1u<<slot;
        }
    }
    if(old){
        memmove(l.id+n,l.id,tracks-capacity);memcpy(l.id,ids,n);
        for(unsigned i=1;i<=l.folders;++i)l.offset[i]+=n;
        l.initial.enabled=old->enabled;l.initial.direction=old->direction;
        l.initial.mask=1u<<old->folder;l.initial.cursor=old->next[old->folder];
    }
    return true;
}
#if defined(FISH_8266_STORE)
// 8266 单线程同步请求。在非绘制阶段借用全局屏幕条带，初始化与批量编辑错时使用。
static uint8_t *scratchSpace=nullptr;
#endif
inline void begin(Preferences &prefs,bool hasNvs){
    settingsOK=false;catalogSaved=false;storage=&prefs;
    void *space=allocate(sizeof(Book));
    if(!space)return;
    init(new(space)Book{},defaults(),esp_random(),millis());
    nvs_handle_t h;
    if(!hasNvs||nvs_open("lagoon",NVS_READONLY,&h)!=ESP_OK)return;
    Catalog candidate=book->library;
    Legacy old={};Config progress={};
    int current=readKey(h,indexKey,candidate);
    int state=readKey(h,playerKey,progress);
#if defined(CYBERBOX_S3)
    if(!current){
        current=v3::readCatalog(h,candidate);
        if(!state)state=v3::readPlayer(h,progress);
    }
    if(!current){
        current=v2::readCatalog(h,candidate);
        if(!state)state=v2::readPlayer(h,progress);
    }
#endif
    const int v1=current?0:readKey(h,"tips1",old);
    nvs_close(h);
    if(current<0||v1<0||state<0||(current&&!valid(candidate))||(v1&&!valid(old))||(state&&!valid(progress)))return;
    if(!v1){
        old.enabled=0;old.folder=2;old.direction=4;
        for(unsigned i=0;i<capacity;i++)old.order[i]=i;
    }
    const bool scanned=notestore::begin();
#if defined(FISH_8266_STORE)
    auto *tmp=scratchSpace?scratchSpace:(uint8_t*)allocate(maxBytes);
#else
    auto *tmp=(uint8_t*)allocate(maxBytes);
#endif
    bool ok=tmp&&loadLibrary(candidate,current?nullptr:&old,scanned,tmp);
#if defined(FISH_8266_STORE)
    if(!scratchSpace)free(tmp);
#else
    free(tmp);
#endif
    if(!ok){
#if defined(FISH_C3)
        memset(book->custom,0,sizeof(book->custom));
#else
        for(auto &ptr:book->custom){free(ptr);ptr=nullptr;}
#endif
        return;
    }
    book->library=candidate;
    config=candidate.initial;
    if(state&&progress.epoch==config.epoch&&manual(progress)<(1u<<candidate.folders))config=progress;
    remaining=duration();rebuild();
    settingsOK=true;catalogSaved=current;writable=scanned;
}
inline bool saveIndex(const Catalog &l){
    return storage->putBytes(indexKey,&l,sizeof(l))==sizeof(l);
}
inline void persist(Preferences &prefs,bool hasNvs){
    if(!dirty)return;
    dirty=false;
    if(!hasNvs||!writable){settingsOK=false;return;}
    settingsOK=prefs.putBytes(playerKey,&config,sizeof(config))==sizeof(config);
}

// 整组提交。先完整校验和分配，再写未被当前目录引用的副本。目录是唯一提交点。
// 解析、掉电或 NVS 提交失败时，旧目录和旧记录不动，下一次仍可重试。
struct Edit {
    Catalog next;
#if !defined(FISH_8266_STORE)
    uint8_t *staged[capacity];
    uint16_t lengths[capacity];
#endif
    uint32_t reserved;
#if defined(FISH_8266_STORE)
    struct Row {const uint8_t *data;uint16_t length;uint8_t id;} rows[perGroup];
#else
    struct Row {const uint8_t *data;unsigned length;uint8_t id;} rows[perGroup];
#endif

#if !defined(FISH_C3)
    ~Edit(){for(auto *p:staged)free(p);}
#endif
    void reserve(unsigned id){
        if(id<capacity)reserved|=1u<<id;
    }
    remote::Reply lines(unsigned f,const uint8_t *p,unsigned bytes,unsigned &n){
        using namespace remote;
        if(!bytes||bytes<=p[0]||!title(p+1,p[0]))return INVALID;
        char *name=next.names[f];
        memset(name,0,titleBytes+1);memcpy(name,p+1,p[0]);
        for(unsigned i=0;i<next.folders;i++)if(i!=f&&!strcmp(name,next.names[i]))return INVALID;
        int first=1+p[0];bytes-=first;p+=first;
        uint32_t originals=0;
#if defined(CYBERBOX_S3)
        // 已移到别处的预置句仍被引用，恢复同名文字时不可分配重复 ID。
        for(unsigned j=0;j<next.offset[next.folders];++j)if(j<next.offset[f]||j>=next.offset[f+1]){
            const unsigned id=next.id[j];
            if(belongs(id,f))originals|=1u<<(id-firstPreset(f));
        }
#endif
        uint64_t referenced=0;
        while(bytes){
            if(bytes<2)return INVALID;
            if(n>=perGroup)return FULL;
            unsigned len=p[0]+256u*p[1];p+=2;bytes-=2;
            Row &r=rows[n++];
            if(len&0x8000){
                unsigned ref=len&0x7fff;
                if(ref>=count(f)||(referenced&(1ULL<<ref)))return INVALID;
                referenced|=1ULL<<ref;
                r.id=idAt(f,ref);reserve(r.id);
                if(belongs(r.id,f))originals|=1u<<(r.id-firstPreset(f));
            }else{
                if(len>bytes||!check(p,len)||!hasMessage(p))return INVALID;
                r.data=p;r.length=len;p+=len;bytes-=len;
            }
        }
        for(unsigned i=0;i<n;i++){
            Row &r=rows[i];if(!r.data)continue;
            for(unsigned j=0;j<presets(f);j++){
                if(!(originals&(1u<<j))&&!strcmp(notepresets::groups[f-1][j].text,(const char*)r.data+1)){
                    originals|=1u<<j;r.id=firstPreset(f)+j;r.data=nullptr;break;
                }
            }
            if(!r.data)continue;
            if(reserved==UINT32_MAX)return FULL;
            unsigned slot=0;while(reserved&(1u<<slot))++slot;
            reserve(slot);r.id=slot;
#if !defined(FISH_8266_STORE)
            lengths[slot]=r.length;
#if defined(FISH_C3)
            // handle 返回前请求正文一直有效。避免为每个新条目再次分配点阵。
            staged[slot]=const_cast<uint8_t*>(r.data);
#else
            staged[slot]=copyRecord(r.data,r.length);
            if(!staged[slot])return NO_SAVE;
#endif
#endif
        }
        return ACCEPT;
    }
    remote::Reply prepare(const remote::Request &q){
        using namespace remote;
        const unsigned f=q.a;
        const bool remove=q.op==NOTE_REMOVE;
        next=book->library;next.initial=config;
        if(f>=groups||f>next.folders||(remove&&(f<presetGroups||f==next.folders)))return INVALID;
#if defined(CYBERBOX_S3)
        // NOTE_TEXT 的 0 字节标题保留作原子转组。只移动 ID，不重新点阵化或分配自编槽。
        if(!remove&&q.c==3&&q.body[5]==0){
            const unsigned i=q.body[6],to=q.body[7];
            if(f>=next.folders||to>=next.folders||to==f||i>=count(f))return INVALID;
            if(count(to)>=perGroup)return FULL;
            const unsigned from=next.offset[f]+i;
            const uint8_t id=next.id[from];
            const unsigned target=next.offset[to+1]-(to>f?1u:0u);
            if(from<target)memmove(next.id+from,next.id+from+1,target-from);
            else memmove(next.id+target+1,next.id+target,from-target);
            next.id[target]=id;
            for(unsigned j=1;j<=next.folders;j++)next.offset[j]+=int(j>to)-int(j>f);
            for(unsigned j=0;j<next.offset[next.folders];j++)reserve(next.id[j]);
            next.initial.cursor=0;next.initial.round=0;next.initial.epoch++;
            return valid(next)?ACCEPT:INVALID;
        }
#endif
        if(f==next.folders){
            next.offset[f+1]=next.offset[f];
            next.folders++;
#ifndef CYBERBOX_S3
            next.initial.mask|=1u<<f;
#endif
        }
        unsigned start=next.offset[f],end=next.offset[f+1],total=next.offset[next.folders],n=0;
        for(unsigned i=0;i<total;i++)if(i<start||i>=end)reserve(next.id[i]);
        if(!remove){
            Reply rc=lines(f,q.body+5,q.c,n);
            if(rc!=ACCEPT)return rc;
        }
        if(start+n+total-end>tracks)return FULL;
        memmove(next.id+start+n,next.id+end,total-end);
        for(unsigned i=0;i<n;i++)next.id[start+i]=rows[i].id;
        for(unsigned i=f+1;i<=next.folders;i++)next.offset[i]+=int(start+n)-int(end);
        if(remove){
            unsigned mask=manual(next.initial),low=(1u<<f)-1;
            next.initial.mask=(next.initial.mask&followBit)|(mask&low)|((mask>>1)&~low);
            unsigned left=--next.folders-f;
            memmove(next.names+f,next.names+f+1,left*sizeof(next.names[0]));
            memmove(next.offset+f+1,next.offset+f+2,left);
            memset(next.names[next.folders],0,sizeof(next.names[0]));
        }
        next.initial.cursor=0;next.initial.round=0;next.initial.epoch++;
        return valid(next)?ACCEPT:INVALID;
    }
    remote::Reply commit(){
        using namespace remote;
        // 旧版仅依赖每个插槽的最大序号，首次写入前先锁住旧快照。
        if(!catalogSaved){
            if(!saveIndex(book->library))return NO_SAVE;
            catalogSaved=true;
        }
#if defined(FISH_8266_STORE)
        // 请求正文由 HTTP 独立持有，行描述里已有指针和长度，不再保留第二份表。
        for(const auto &row:rows)if(row.data){
            unsigned i=row.id;
            int chosen=0,protect=book->custom[i]?int((next.bank>>i)&1):-1;
            if(!notestore::write(i,row.data,row.length,protect,&chosen))return NO_SAVE;
            yield();
#else
        for(unsigned i=0;i<capacity;i++)if(staged[i]){
            int chosen=0,protect=book->custom[i]?int((next.bank>>i)&1):-1;
            if(!notestore::write(i,staged[i],lengths[i],protect,&chosen))return NO_SAVE;
#if defined(FISH_C3)
            auto *view=notestore::view(i,chosen);
            if(!view||memcmp(view,staged[i],lengths[i]))return NO_SAVE;
            staged[i]=view;
#endif
#endif
            next.bank=(next.bank&~(1u<<i))|(uint32_t(chosen)<<i);
        }
        if(!saveIndex(next))return NO_SAVE;
        stop();
#if defined(FISH_8266_STORE)
        for(unsigned i=0;i<capacity;i++)if(!(reserved&(1u<<i)))book->custom[i]=0;
        for(const auto &row:rows)if(row.data)book->custom[row.id]=row.length;
#else
        for(unsigned i=0;i<capacity;i++)if(staged[i]||!(reserved&(1u<<i))){
#if !defined(FISH_C3)
            free(book->custom[i]);
#endif
            book->custom[i]=staged[i];staged[i]=nullptr;
        }
#endif
        book->library=next;config=next.initial;
        if(!++revision)++revision;
        rebuild();remaining=duration();dirty=false;settingsOK=true;
        return ACCEPT;
    }
};

#if defined(FISH_8266_STORE)
template<class Workspace> inline void begin(Preferences &prefs,bool hasNvs,Workspace &space){
    static_assert(sizeof(space)>=maxBytes&&sizeof(space)>=sizeof(Edit)&&
                  alignof(Workspace)>=alignof(Edit),"8266 shared workspace");
    scratchSpace=reinterpret_cast<uint8_t*>(&space);
    begin(prefs,hasNvs);
}
#endif
inline remote::Reply edit(const remote::Request &q){
    using namespace remote;
    if(!writable)return NOTE_READONLY;
    if(q.b!=revision)return NOTE_STALE;
#if defined(FISH_8266_STORE)
    void *mem=scratchSpace?scratchSpace:allocate(sizeof(Edit));
#else
    void *mem=allocate(sizeof(Edit));
#endif
    if(!mem)return NO_SAVE;
    Edit *transaction=new(mem)Edit{};
    Reply reply=transaction->prepare(q);
    if(reply==ACCEPT){
#if defined(FISH_8266_STORE)
        reply=transaction->commit();
#else
        if(xSemaphoreTake(libraryLock,pdMS_TO_TICKS(500))!=pdTRUE)reply=remote::BUSY;
        else{
            reply=transaction->commit();
            xSemaphoreGive(libraryLock);
        }
#endif
    }
    transaction->~Edit();
#if defined(FISH_8266_STORE)
    if(!scratchSpace)free(mem);
#else
    free(mem);
#endif
    return reply;
}
inline remote::Reply handle(const remote::Request &q){
    using namespace remote;
    if(!book)return NO_SAVE;
    switch(q.op){
        case NOTE_MASK:
            if(q.b!=revision)return NOTE_STALE;
            if(q.a>=(1u<<book->library.folders))return INVALID;
#if defined(CYBERBOX_S3)
            // 在一次版本检查、一次存档内退出跟随并采用明确的手选列表，允许零项。
            if(q.c>1)return INVALID;
            if(following()&&!q.c){
                config.mask=(config.mask&(followBit|themeBits))|(q.a&~themeBits);
                reselect();break;
            }
#endif
            config.mask=q.a;resetQueue();break;
#if defined(CYBERBOX_S3)
        case NOTE_FOLLOW:
            if(q.a>1)return INVALID;
            if(following()!=bool(q.a)){
                config.mask=manual(config)|(q.a?followBit:0u);
                reselect();
            }
            break;
#endif
        case NOTE_SHUFFLE:config.shuffle=q.a;resetQueue();break;
        case NOTE_MINUTES:config.minutes=q.a;remaining=duration();dirty=true;break;
        case NOTE_DIR:config.direction=q.a;dirty=true;break;
        case NOTE_AUTO:
#if defined(CYBERBOX_S3)
            if(q.a&&!config.enabled){
                if(!book->total)return NOTE_EMPTY;
                running=false;remaining=0; // 首条立即播，此后的间隔从上一条结束算起。
            }
#endif
            enable(q.a!=0);break;
        case NOTE_STOP:
#if defined(CYBERBOX_S3)
            if(config.enabled)enable(false);
#endif
            stop();break;
        case NOTE_PLAY:
            if(q.c!=revision)return NOTE_STALE;
            if(!play(q.a,q.b,millis(),false))return NOTE_EMPTY;
            running=false;break;
        case NOTE_RUN:case NOTE_STEP:
            if(!advance(millis(),false,q.op==NOTE_STEP&&!q.a))return NOTE_EMPTY;
            if(q.op==NOTE_RUN)running=true;
            break;
        case NOTE_TEXT:case NOTE_REMOVE:return edit(q);
        default:return INVALID;
    }
    return ACCEPT;
}
} // namespace notes
