#pragma once

// CBP3 订阅快照和个人电台目录互不覆盖。调用方在一次读写过程中持有 StoreGuard，
// 发送 HTTP 响应前可释放该锁。text 的生命期由本对象管理，不依赖资源页继续存在。
namespace boxRadio {
constexpr unsigned feedLimit=262144;
struct FeedStore {
    char *text=nullptr;
    unsigned size=0;
    uint32_t stamp=0;
    bool backup=false;
    FeedStore()=default;
    FeedStore(const FeedStore&)=delete;
    FeedStore& operator=(const FeedStore&)=delete;
    ~FeedStore(){free(raw);}

    bool read(){
        auto *db=packages::db;
        if(loaded||!db||!db->ready)return false;
        unsigned bytes=0;
        for(uint8_t owner:db->disk.owner)if(owner==packages::subscriptionOwner)bytes+=packages::page;
        if(bytes){
            if(bytes>aligned(feedLimit))return false;
            auto *data=static_cast<char*>(ps_malloc(bytes+1));
            if(!data)return false;
            unsigned pos=0;
            for(unsigned p=0;p<packages::pages;++p)if(db->disk.owner[p]==packages::subscriptionOwner){
                if(!packages::readDisk((p+2)*packages::page,data+pos,packages::page)){
                    free(data);return false;
                }
                pos+=packages::page;
            }
            Header h;
            memcpy(&h,data,sizeof(h));
            if(h.tag!=magic||!h.n||h.n>feedLimit||h.source>1||aligned(h.n)!=bytes||
               h.crc!=checksum(h,data+sizeof(h))||memchr(data+sizeof(h),0,h.n)){
                free(data);return false;
            }
            adopt(data,h);
        }
        loaded=true;
        return true;
    }
    bool save(const char *data,unsigned n,uint32_t unixSecs,bool isBackup){
        if(!loaded||!data||!n||n>feedLimit||memchr(data,0,n))return false;
        // 时间和来源描述最近一次内容发生变化的同步。仅检查更新不触发擦写。
        if(size==n&&!memcmp(text,data,n))return true;
        auto *db=packages::db;
        unsigned bytes=aligned(n);
        if(!db||!db->ready||db->upload||db->freeBytes()<bytes)return false;
        auto *buf=static_cast<char*>(ps_malloc(bytes+1));
        if(!buf)return false;
        Header h{magic,n,unixSecs,isBackup?1u:0u,0};
        h.crc=checksum(h,data);
        memcpy(buf,&h,sizeof(h));
        memcpy(buf+sizeof(h),data,n);
        memset(buf+sizeof(h)+n,0xff,bytes-sizeof(h)-n);
        if(!replace(buf,bytes)){free(buf);return false;}
        adopt(buf,h);
        return true;
    }
    bool clear(){
        // 不依赖内容解码成功。缓存损坏或 PSRAM 紧张时也可按活动目录清理这一个归属。
        auto *db=packages::db;
        if(!db||!db->ready||db->upload)return false;
        for(uint8_t owner:db->disk.owner)if(owner==packages::subscriptionOwner){
            if(db->disk.api!=3||!replace(nullptr,0))return false;
            break;
        }
        free(raw);raw=text=nullptr;
        size=stamp=0;backup=false;loaded=true;
        return true;
    }

private:
    static constexpr uint32_t magic=0x31465352; // RSF1
    struct Header {uint32_t tag,n,when,source,crc;};
    static_assert(sizeof(Header)==20,"radio subscription header");
    char *raw=nullptr;
    bool loaded=false;
    static unsigned aligned(unsigned n){
        return (sizeof(Header)+n+packages::page-1)&~(packages::page-1);
    }
    static uint32_t checksum(const Header &h,const char *s){
        return packages::crc32(packages::crc32(0,&h,sizeof(h)-4),s,h.n);
    }
    void adopt(char *data,const Header &h){
        free(raw);raw=data;text=raw+sizeof(h);size=h.n;
        text[size]=0;stamp=h.when;backup=h.source!=0;
    }
    static bool replace(const char *data,unsigned bytes){
        auto *db=packages::db;
        // 迁移时先提交不含新数据的 CBP3 副本，保证两份活动目录均支持插件页。
        if(db->disk.api==2){
            db->next=db->disk;db->next.api=3;db->next.magic=packages::sharedSignature;
            if(!db->commit(true))return false;
        }
        db->next=db->disk;
        for(auto &v:db->next.owner)if(v==packages::subscriptionOwner)v=0;
        // 只从旧目录的空页分配。Store::write 会回读校验，全部成功才切换活动目录。
        unsigned at=0;
        for(unsigned p=0;p<packages::pages&&at<bytes;++p)if(!db->disk.owner[p]){
            if(!db->write(p+2,data+at,packages::page))return false;
            db->next.owner[p]=packages::subscriptionOwner;
            at+=packages::page;
        }
        return at==bytes&&db->commit(true);
    }
};
} // namespace boxRadio
