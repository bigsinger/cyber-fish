#pragma once
// CBP3 的独立分类目录。提交前只写空闲页，成功后一次切换；不占 NVS、音频和插件槽。
namespace classes {
constexpr uint32_t magic=0x31474354;  // TCG1
constexpr unsigned limit=49152;
struct Header { uint32_t tag,size,version,crc; };
static_assert(sizeof(Header)==16,"category header");
struct PageSet {
    char *buf=nullptr;
    unsigned bytes=0;
    ~PageSet(){free(buf);}
    bool create(unsigned n){
        bytes=(sizeof(Header)+n+packages::page-1)&~(packages::page-1);
        buf=(char*)ps_malloc(bytes+1);
        if(buf)memset(buf,0xff,bytes);
        return buf!=nullptr;
    }
    Header &header(){return *reinterpret_cast<Header*>(buf);}
    char *data(){return buf+sizeof(Header);}
    unsigned rev(){return buf?header().version:0;}
    bool read(){
        auto *db=packages::db;
        if(!db||!db->ready)return false;
        unsigned size=0;
        for(uint8_t v:db->disk.owner)if(v==packages::classOwner)size+=packages::page;
        if(!size)return true;
        if(size>limit+packages::page||!create(size-sizeof(Header)))return false;
        unsigned offset=0;
        for(unsigned p=0;p<packages::pages;p++)if(db->disk.owner[p]==packages::classOwner){
            if(!packages::readDisk((p+2)*packages::page,buf+offset,packages::page))return false;
            offset+=packages::page;
        }
        auto h=header();
        if(h.tag!=magic||!h.size||h.size>limit||!h.version||h.size+sizeof(Header)>bytes||
           h.size+sizeof(Header)<=bytes-packages::page||h.crc!=packages::crc32(h.version,data(),h.size))return false;
        data()[h.size]=0;
        return true;
    }
    bool commit(const char *json,unsigned size,unsigned current){
        auto *db=packages::db;
        if(!size||size>limit||!db||!db->ready||db->upload||db->freeBytes()<(size+sizeof(Header))||!create(size))return false;
        unsigned version=current==UINT32_MAX?1:current+1;
        new(buf)Header{magic,size,version,packages::crc32(version,json,size)};
        memcpy(data(),json,size);
        if(db->disk.api==2){
            db->next=db->disk;db->next.api=3;db->next.magic=packages::sharedSignature;
            if(!db->commit(true))return false;
        }
        db->next=db->disk;
        for(auto &v:db->next.owner)if(v==packages::classOwner)v=0;
        unsigned at=0;
        for(unsigned p=0;p<packages::pages&&at<bytes;p++)if(!db->disk.owner[p]){
            if(!db->write(p+2,buf+at,packages::page))return false;
            db->next.owner[p]=packages::classOwner;at+=packages::page;
        }
        return at==bytes&&db->commit(true);
    }
};
}
