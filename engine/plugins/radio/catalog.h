#pragma once
// 与玩法、点缀及插件共享空闲资源页。所有磁盘操作都由 StoreGuard 串行化。
// 启动时不分配空间。首次写入从旧 NVS 导入，之后连空目录也有头，删除的台不会复活。
namespace boxRadio {
constexpr uint32_t bookMagic=0x314c4252, pinBit=0x80000000u;
struct BookHeader {uint32_t magic,used,count,crc;};
struct Record {
    uint32_t flags,hits;
    uint16_t names,urls;
    unsigned id()const{return flags&~pinBit;}
    bool pinned()const{return flags&pinBit;}
    const char *name()const{return reinterpret_cast<const char*>(this+1);}
    const char *url()const{return name()+names;}
    // 电台编号可复用。另带地址指纹，避免删台后闹钟误播复用该编号的新台。
    uint32_t reference()const{
        uint32_t key=packages::crc32(id(),url(),urls-1);
        return key?key:1;
    }
    unsigned length()const{return (sizeof(Record)+names+urls+3u)&~3u;}
};
static_assert(sizeof(BookHeader)==16&&sizeof(Record)==12,"radio catalog");
static std::atomic<unsigned> bookRevision{1};
static std::atomic<bool> countError{false};
constexpr unsigned blockSize=packages::page;
inline unsigned diskSize(unsigned used){return (used+256+blockSize-1)&~(blockSize-1);}
struct Book {
    uint8_t *raw=nullptr;
    Record **list=nullptr;
    unsigned count=0,cursor=0,total=0;
    // 复用原有播放日志，不另写 NVS。整理目录时用高位标记仅表示顺序，不重复计次。
    static constexpr unsigned history=8;
    uint32_t heard[history]={};
    void remember(const Record &row){
        auto ref=row.reference();
        unsigned i=0;
        while(i+1<history&&heard[i]&&heard[i]!=ref)++i;
        for(;i>0;--i)heard[i]=heard[i-1];
        heard[0]=ref;
    }
    int recent()const{
        for(auto ref:heard){
            if(!ref)break;
            int i=resolve(ref);
            if(i>=0)return i;
        }
        return -1;
    }
    Book()=default;
    Book(const Book&)=delete;
    ~Book(){free(raw);free(list);}
    bool init(unsigned n){
        // 多一项用于新增和编辑，数据缓冲按实际长度建立。
        list=static_cast<Record**>(ps_calloc(n+1,sizeof(Record*)));
        return list!=nullptr;
    }
    int resolve(uint32_t ref)const{
        int match=-1;
        for(unsigned i=0;i<count;++i)if(list[i]->reference()==ref){
            if(match!=-1)return -1; // 指纹有歧义时走本地铃声。
            match=int(i);
        }
        return match;
    }
    int find(unsigned id)const{
        for(unsigned i=0;i<count;i++)if(list[i]->id()==id)return int(i);
        return -1;
    }
    static Record *fill(uint8_t *where,unsigned id,const char *name,const char *url){
        auto *p=new(where)Record{id,0,uint16_t(strlen(name)+1),uint16_t(strlen(url)+1)};
        memcpy(p+1,name,p->names);
        memcpy(reinterpret_cast<char*>(p+1)+p->names,url,p->urls);
        return p;
    }
    bool legacy(){
        if(!init(legacySlots))return false;
        raw=static_cast<uint8_t*>(ps_calloc(legacySlots,sizeof(Record)+rowMax+4));
        if(!raw)return false;
        auto *next=raw;
        for(unsigned i=0;i<legacySlots;i++){
            char name[rowMax];const char *url=load(i,name);
            if(!*url)continue;
            auto *v=fill(next,i,name,url);
            list[count++]=v;next+=v->length();
        }
        return true;
    }
    bool read(){
        auto *db=packages::db;
        if(!db||!db->ready)return false;
        for(unsigned p=0;p<packages::pages;p++)if(db->disk.owner[p]==packages::stationOwner){
            total+=blockSize;
        }
        if(!total)return legacy();
        raw=static_cast<uint8_t*>(ps_malloc(total));
        if(!raw)return false;
        unsigned at=0;
        for(unsigned p=0;p<packages::pages;p++)if(db->disk.owner[p]==packages::stationOwner){
            if(!packages::readDisk((p+2)*blockSize,raw+at,blockSize))return false;
            at+=blockSize;
        }
        const auto &h=*reinterpret_cast<const BookHeader*>(raw);
        if(h.magic!=bookMagic||h.used<sizeof(h)||h.used>total-256||(h.used&7)||diskSize(h.used)!=total||
           h.count>(h.used-sizeof(h))/sizeof(Record)||h.crc!=packages::crc32(0,raw+sizeof(h),h.used-sizeof(h))||!init(h.count))return false;
        at=sizeof(h);
        unsigned high=0;
        for(;count<h.count;count++){
            if(h.used-at<sizeof(Record))return false;
            auto *v=reinterpret_cast<Record*>(raw+at);
            if(v->names<2||v->names>nameMax+1||v->urls<2||v->urls>urlMax+1||v->length()>h.used-at||
               strnlen(v->name(),v->names)!=v->names-1u||strnlen(v->url(),v->urls)!=v->urls-1u||
               !validName(v->name())||(count&&v->pinned()&&!list[count-1]->pinned()))return false;
            // 编号由空位分配，任何合法编号都不会大于整片资源区能容纳的最少字节记录数。
            if(v->id()>=packages::pages*blockSize/16)return false;
            if(v->id()>high)high=v->id();
            list[count]=v;at+=v->length();
        }
        if(((at+7u)&~7u)!=h.used)return false;
        auto *seen=static_cast<uint8_t*>(ps_calloc(1+high/8,1));
        if(!seen)return false;
        for(unsigned i=0;i<count;i++){
            unsigned id=list[i]->id(),bit=1u<<(id%8);
            if(seen[id/8]&bit){free(seen);return false;}
            seen[id/8]|=bit;
        }
        free(seen);
        // 尾部 8 字节一笔。未写完的记录只占位置，不加次数。
        cursor=h.used;
        for(at=h.used;at<total;at+=8){
            auto *log=reinterpret_cast<const uint32_t*>(raw+at);
            if(log[0]==UINT32_MAX&&log[1]==UINT32_MAX)continue;
            cursor=at+8;
            if(log[0]!=~log[1])continue;
            int i=find(log[0]&~pinBit);
            if(i<0)continue;
            if(!(log[0]&pinBit)&&list[i]->hits!=UINT32_MAX)++list[i]->hits;
            if(list[i]->hits)remember(*list[i]);
        }
        return true;
    }
    bool save(){
        auto *db=packages::db;
        if(!db||!db->ready||db->upload)return false;
        unsigned at=sizeof(BookHeader);
        for(unsigned i=0;i<count;i++)at+=list[i]->length();
        const unsigned used=(at+7u)&~7u,bytes=diskSize(used);
        if(db->freeBytes()<bytes)return false;
        auto *buf=static_cast<uint8_t*>(ps_malloc(bytes));
        if(!buf)return false;
        memset(buf,0xff,bytes);at=sizeof(BookHeader);
        for(unsigned i=0;i<count;i++){
            const auto *v=list[i];
            memcpy(buf+at,v,sizeof(Record)+v->names+v->urls);
            at+=v->length();
        }
        new(buf)BookHeader{bookMagic,used,count,packages::crc32(0,buf+sizeof(BookHeader),used-sizeof(BookHeader))};
        // 目录提交本身已经回读整页。旧版读取器跳过高位编号，旧日志则直接恢复播放顺序。
        static_assert(history*8<=256,"station order must fit the journal reserve");
        unsigned log=used;
        for(int j=history-1;j>=0;--j)if(heard[j]){
            int i=resolve(heard[j]);
            if(i<0)continue; // 移除或地址改变后旧引用失效，不能指向复用编号的台。
            const unsigned mark=list[i]->id()|pinBit;
            const uint32_t pair[]={mark,~mark};
            memcpy(buf+log,pair,sizeof pair);log+=sizeof pair;
        }
        bool ok=true;
        if(db->disk.api==2){
            db->next=db->disk;db->next.api=3;db->next.magic=packages::sharedSignature;
            ok=db->commit(true);
        }
        db->next=db->disk;
        for(auto &v:db->next.owner)if(v==packages::stationOwner)v=0;
        // 新页全部写入、回读成功后才切换目录，不覆盖当前版本，不更改玩法 serial。
        at=0;
        for(unsigned p=0;ok&&p<packages::pages&&at<bytes;p++)if(!db->disk.owner[p]){
            ok=db->write(p+2,buf+at,blockSize);
            db->next.owner[p]=packages::stationOwner;at+=blockSize;
        }
        free(buf);
        if(!ok||at!=bytes||!db->commit(true))return false;
        bookRevision.fetch_add(1);return true;
    }
    bool hit(unsigned id,const char *source){
        int i=find(id);
        if(i<0||strcmp(list[i]->url(),source))return true;
        if(list[i]->hits==UINT32_MAX&&heard[0]==list[i]->reference())return true;
        if(!total||cursor==total){
            if(list[i]->hits!=UINT32_MAX)++list[i]->hits;
            remember(*list[i]);return save();
        }
        // 一次收听只追加一次，不在解码回调、渲染循环或重连路径擦写目录。
        const uint32_t entry[]={id,~id};
        uint32_t check[2];
        unsigned off=UINT32_MAX;
        const esp_partition_t *part=nullptr;
        // 资源页可以不连续，按目录顺序定位日志，不依赖物理相邻。
        unsigned n=cursor/blockSize;
        for(unsigned p=0;p<packages::pages;p++)if(packages::db->disk.owner[p]==packages::stationOwner){
            if(!n){off=(p+2)*blockSize+cursor%blockSize;break;}
            --n;
        }
        const unsigned addr=off;
        if(off==UINT32_MAX||!packages::storage(off,sizeof(entry),part)||esp_partition_write(part,off,entry,sizeof(entry))!=ESP_OK||
           !packages::readDisk(addr,check,sizeof(check))||memcmp(entry,check,sizeof(check)))return false;
        bookRevision.fetch_add(1);return true;
    }
    void move(int from,int to){
        Record *row=list[from];
        if(from<to)memmove(list+from,list+from+1,(to-from)*sizeof(*list));
        else if(from>to)memmove(list+to+1,list+to,(from-to)*sizeof(*list));
        list[to]=row;
    }
    void pin(int from,bool on){
        if(list[from]->pinned()==on)return;
        list[from]->flags^=pinBit;
        int to=on?0:from;
        if(!on)while(unsigned(to+1)<count&&list[to+1]->pinned())++to;
        move(from,to);
    }
};
} // namespace boxRadio
