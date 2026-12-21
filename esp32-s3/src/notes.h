#pragma once
#include "notepresets.h"
#include <string.h>

// 轮播时间来自毫秒时钟，与模拟帧率、钓鱼时长和浏览器连接无关。
namespace notes {
constexpr uint32_t period=300000;
constexpr unsigned capacity=32,limit=64,groups=6;
constexpr unsigned maxBytes=1+4*limit+1+limit*51;
static_assert(sizeof(noteart::Glyph)==51&&maxBytes==3522,"note wire format");

struct Entry {
    uint8_t raw[maxBytes];
    const char *text() const{return reinterpret_cast<const char*>(raw+1);}
};
struct Config {
    uint8_t version,enabled,folder,direction;
    uint8_t next[groups],order[capacity];
};
struct Book {
    Entry custom[capacity];
    noteart::Glyph glyphs[limit];
    noteart::Card card;
};
struct Status {
    uint32_t revision;
    uint16_t wait;
    uint8_t enabled,folder,direction,count,next;
    int8_t playing,index,heading;
    bool writable;
};
static Book *book=nullptr;
static Config config={};
static bool writable=false,automaticCard=false,dirty=false;
static unsigned size=0;
static int playing=-1,indexNow=-1,heading=-1;
static uint32_t revision=1,remaining=period,last=0,started=0,randomState=1;
inline Config defaults(){
    Config c={};c.version=1;c.folder=2;c.direction=4;
    for(unsigned i=0;i<capacity;i++)c.order[i]=i;
    return c;
}
inline bool valid(const Config& c){
    if(c.version!=1||c.enabled>1||c.folder>=groups||c.direction>4)return false;
    uint32_t used=0;
    for(uint8_t slot:c.order){
        if(slot>=capacity||(used&(1u<<slot)))return false;
        used|=1u<<slot;
    }
    for(unsigned f=0;f<groups;f++)if(c.next[f]>=(f?8:capacity))return false;
    return true;
}
// Record = scalar count, UTF-8 text and NUL, followed by one packed glyph per scalar.
inline bool check(const uint8_t *raw,size_t len){
    if(!raw||len<54||len>maxBytes)return false;
    unsigned n=raw[0];
    if(!n||n>limit||len<2+n*52||len>2+n*55)return false;
    size_t end=len-n*51-1;
    if(raw[end])return false;
    unsigned chars=0;
    bool content=false,ink=false;
    for(size_t i=1;i<end;){
        uint32_t ch=raw[i++];unsigned tails=0;
        if(ch>=128){
            if(ch<194||ch>244)return false;
            tails=ch<224?1:ch<240?2:3;
            ch&=(0x3fU>>tails);
            for(unsigned j=0;j<tails;j++){
                if(i>=end||(raw[i]&192)!=128)return false;
                ch=(ch<<6)|(raw[i++]&63);
            }
            if((tails==2&&ch<2048)||(tails==3&&ch<65536)||ch>0x10ffff||(ch>=0xd800&&ch<=0xdfff))return false;
        }
        if(ch<32||(ch>=127&&ch<160))return false;
        if(ch!=32&&ch!=0x3000&&ch!=160)content=true;
        ++chars;
    }
    for(size_t i=end+1;i<len;i+=51){
        if(!raw[i]||raw[i]>20)return false;
        for(unsigned j=0;j<400;j++)if(raw[i+1+j/8]&(128u>>(j%8))){
            if(j%20>=raw[i])return false;
            ink=true;
        }
    }
    return content&&ink&&chars==n;
}
inline unsigned count(unsigned folder){return folder?8:size;}
inline const char *text(unsigned folder,unsigned index){
    return folder?notepresets::groups[folder-1][index].text:book->custom[config.order[index]].text();
}
inline void stop(){playing=indexNow=heading=-1;automaticCard=false;}
inline void init(Book *memory,const Config& c,uint32_t seed,uint32_t now){
    book=memory;config=valid(c)?c:defaults();
    revision=randomState=seed?seed:1;size=0;
    remaining=period;last=now;dirty=writable=false;stop();
}
inline void reconcile(){
    if(!book)return;
    uint8_t sorted[capacity];size=0;
    for(auto slot:config.order)if(book->custom[slot].raw[0])sorted[size++]=slot;
    unsigned free=size;
    for(auto slot:config.order)if(!book->custom[slot].raw[0])sorted[free++]=slot;
    memcpy(config.order,sorted,capacity);
    if(config.next[0]>=size)config.next[0]=0;
}
inline void libraryChanged(){
    if(playing==0)stop();
    if(!++revision)++revision;
    dirty=true;
}
inline void update(unsigned index,const uint8_t *data,size_t len){
    bool add=index==capacity;
    unsigned slot=config.order[add?size:index];
    Entry &entry=book->custom[slot];
    memset(entry.raw,0,sizeof(entry.raw));
    if(len)memcpy(entry.raw,data,len);
    if(!len&&index<config.next[0])--config.next[0];
    reconcile();libraryChanged();
    if(!size&&!config.folder)remaining=period;
}
inline void move(unsigned from,unsigned to){
    auto &o=config.order;
    uint8_t id=o[from];
    if(from<to)memmove(o+from,o+from+1,to-from);
    if(to<from)memmove(o+to+1,o+to,from-to);
    o[to]=id;config.next[0]=0;libraryChanged();
}
inline void enable(bool enabled){
    config.enabled=enabled;dirty=true;
    if(!enabled&&automaticCard)stop();
}
inline void choose(unsigned folder){
    if(folder>=groups||config.folder==folder)return;
    config.folder=folder;remaining=period;dirty=true;
    if(automaticCard)stop();
}
inline bool play(unsigned folder,unsigned index,uint32_t now,bool automatic){
    if(!book||folder>=groups||index>=count(folder))return false;
    int n;
    const char *msg=text(folder,index);
    if(folder){
        auto &p=notepresets::groups[folder-1][index];
        n=p.count;
        for(int j=0;j<n;j++)book->glyphs[j]=notepresets::alphabet[p.glyphs[j]];
    }else{
        n=book->custom[config.order[index]].raw[0];
        memcpy(book->glyphs,msg+strlen(msg)+1,n*sizeof(noteart::Glyph));
    }
    randomState^=randomState<<13;randomState^=randomState>>17;randomState^=randomState<<5;
    heading=config.direction==4?int(randomState&3u):config.direction;
    playing=folder;indexNow=index;started=now;automaticCard=automatic;
    noteart::prepare(book->card,msg,book->glyphs,n,folder,heading);
    return true;
}
inline void tick(uint32_t now,bool autoEvents){
    const uint32_t dt=now-last;last=now;
    unsigned f=config.folder,total=count(f);
    if(!autoEvents||!config.enabled||!total){
        if(automaticCard)stop();
        return;
    }
    remaining=dt<remaining?remaining-dt:0;
    if(!remaining&&playing<0){
        if(play(f,config.next[f],now,true)){
            config.next[f]=(config.next[f]+1)%total;
            dirty=true;
        }
        remaining=period;
    }
}
inline void draw(){
    if(playing>=0&&!noteart::draw(book->card,last-started))stop();
}
inline Status status(){
    return {revision,uint16_t((remaining+999)/1000),config.enabled,config.folder,config.direction,
            uint8_t(count(config.folder)),config.next[config.folder],int8_t(playing),int8_t(indexNow),int8_t(heading),writable};
}
} // namespace notes
