#pragma once
#include "pixels.h"
#include "notepresets.h"
#include <string.h>
#if defined(FISH_8266_STORE)
#include "notestore.h"
#endif

// 顺序、洗牌及定时均由板子维护。浏览器只提交分类及文字的点阵。
namespace notes {
constexpr uint32_t period=300000;
constexpr unsigned capacity=32,limit=64,baseGroups=6;
constexpr unsigned presetGroups=1+sizeof(notepresets::groups)/sizeof(notepresets::groups[0]);
constexpr unsigned groups=presetGroups+6; // 保留六个可由用户添加的分类
#if defined(CYBERBOX_S3)
using Mask=uint32_t;
constexpr uint8_t format=4;
constexpr unsigned maxPresets=24,themeEnd=presetGroups-1;
static_assert(presetGroups==16,"six common, nine themes and one independent quotes folder");
#else
using Mask=uint16_t;
constexpr uint8_t format=2;
constexpr unsigned maxPresets=8;
static_assert(presetGroups==baseGroups,"lite note catalog");
#endif
constexpr unsigned maxBytes=1+4*limit+1+limit*51, titleBytes=16*4;
constexpr unsigned tracks=capacity+notepresets::offsets[presetGroups],perGroup=capacity+maxPresets;
static_assert(perGroup<=64&&maxPresets<=32,"note edit mask capacity");
static_assert(groups<32&&groups<=8*sizeof(Mask)&&tracks<256,"note index capacity");
constexpr unsigned maxPacket=6+titleBytes+perGroup*(maxBytes+2);
static_assert(sizeof(noteart::Glyph)==51&&maxBytes==3522,"note wire format");

// 原 tips1；读取一次即可保留插槽顺序、旧轮播位置和开关。
struct Legacy {
    uint8_t version,enabled,folder,direction,next[baseGroups],order[capacity];
};
// 更换分类内容时才重写目录。播放进度以独立的小记录保存，epoch 绑定目录。
struct Config {
    uint32_t epoch,seed,round;
    Mask mask;
    uint8_t version,enabled,direction,shuffle,minutes,cursor;
};
// S3 在 32 位勾选字段的保留位记录跟随开关。低位仍是手选列表，切换玩法不改写它。
#if defined(CYBERBOX_S3)
constexpr Mask followBit=1u<<31,themeBits=(1u<<themeEnd)-(1u<<baseGroups);
static unsigned theme=baseGroups;
#else
constexpr Mask followBit=0;
#endif
inline Mask manual(const Config &c){return c.mask&~followBit;}
struct Catalog {
    Config initial;
    uint32_t bank;
    uint8_t folders,offset[groups+1],id[tracks];
    char names[groups][titleBytes+1];
};
struct Book {
    Catalog library;
#if defined(FISH_8266_STORE)
    uint16_t custom[capacity]; // 仅存已验证的长度，正文和点阵按需读。
#else
    uint8_t *custom[capacity];
#endif
    uint8_t playlist[tracks],total;
    noteart::Glyph glyphs[limit];
    noteart::Card card;
};
struct Status {
    uint32_t revision;
    uint16_t wait;
    Mask mask;
    uint8_t enabled,folder,direction,count,next,shuffle,minutes;
    int8_t playing,index,heading;
    bool writable,running;
#if defined(CYBERBOX_S3)
    bool follow;
    Mask effective;
#endif
};
static Book *book=nullptr;
static Config config={};
static bool writable=false,automaticCard=false,dirty=false,running=false;
static int playing=-1,indexNow=-1,heading=-1;
static uint32_t revision=1,remaining=period,last=0,started=0,randomState=1;
inline Config defaults(){
    Config c={};c.version=format;c.mask=4;c.direction=4;c.minutes=5;c.seed=1;
    return c;
}
inline bool interval(unsigned n){
#if defined(CYBERBOX_S3)
    return n<=255; // 配置和各主题均以 uint8_t 保存整数分钟。
#else
    return n==1||n==5||n==10||n==15||n==30;
#endif
}
inline bool valid(const Config& c){
    return c.version==format&&c.enabled<=1&&c.shuffle<=1&&c.direction<=4&&
           manual(c)<(1u<<groups)&&interval(c.minutes)&&c.cursor<tracks;
}
inline uint32_t duration(){return uint32_t(config.minutes)*60000;}

// 逐个检查 Unicode 标量值，拒绝超长编码、代理区、控制字符、空白行及截断。
inline unsigned chars(const uint8_t *raw,size_t len){
    unsigned count=0;
    bool content=false;
    for(size_t i=0;i<len;){
        uint32_t ch=raw[i++];unsigned tails=0;
        if(ch>=128){
            if(ch<194||ch>244)return 0;
            tails=ch<224?1:ch<240?2:3;
            ch&=(0x3fU>>tails);
            for(unsigned j=0;j<tails;j++){
                if(i>=len||(raw[i]&192)!=128)return 0;
                ch=(ch<<6)|(raw[i++]&63);
            }
            if((tails==2&&ch<2048)||(tails==3&&ch<65536)||ch>0x10ffff||(ch>=0xd800&&ch<=0xdfff))return 0;
        }
        if(ch<32||(ch>=127&&ch<160))return 0;
        if(ch!=32&&ch!=0x3000&&ch!=160)content=true;
        ++count;
    }
    return content?count:0;
}
// 仅对新提交的正文要求可见内容，避免旧库因历史转义字符串而无法加载。
// 在 check 校验 UTF-8 和零终止符后调用。
inline bool hasMessage(const uint8_t *raw){
    const char *p=reinterpret_cast<const char*>(raw+1);
    while(*p){
        if(p[0]=='\\'&&p[1]=='n'){p+=2;continue;}
        if(!(noteart::detail::flags(noteart::detail::codepoint(p))&noteart::detail::Space)){
            return true;
        }
    }
    return false;
}
inline bool check(const uint8_t *raw,size_t len){
    if(!raw||len<54||len>maxBytes)return false;
    unsigned n=raw[0];
    if(!n||n>limit||len<2+n*52||len>2+n*55)return false;
    size_t end=len-n*51-1;
    if(raw[end]||chars(raw+1,end-1)!=n)return false;
    bool ink=false;
    for(size_t i=end+1;i<len;i+=51){
        if(!raw[i]||raw[i]>20)return false;
        for(unsigned j=0;j<400;j++)if(raw[i+1+j/8]&(128u>>(j%8))){
            if(j%20>=raw[i])return false;
            ink=true;
        }
    }
    return ink;
}
// 预置正文的编号连续。目录决定展示顺序，增删用户条目不影响预置编号。
inline unsigned firstPreset(unsigned f){return capacity+notepresets::offsets[f];}
inline unsigned presets(unsigned f){return f<presetGroups?firstPreset(f+1)-firstPreset(f):0;}
inline bool belongs(unsigned id,unsigned f){
    return f<presetGroups&&id>=firstPreset(f)&&id<firstPreset(f+1);
}
// 归组是目录信息。转入其他提示组后，原文和点阵仍按预置 ID 读取。
inline unsigned sourceFolder(unsigned f,unsigned id){
#if defined(CYBERBOX_S3)
    if(!belongs(id,f)){
        for(unsigned k=1;k<presetGroups;k++)if(belongs(id,k))return k;
    }
#endif
    return f;
}
inline unsigned count(unsigned f){
    if(!book||f>=book->library.folders)return 0;
    return book->library.offset[f+1]-book->library.offset[f];
}
inline uint8_t idAt(unsigned f,unsigned i){
    return book->library.id[book->library.offset[f]+i];
}
inline const char *text(unsigned f,unsigned i){
    unsigned id=idAt(f,i);
    if(id>=capacity)f=sourceFolder(f,id);
#if defined(FISH_8266_STORE)
    if(id<capacity)return notestore::message(id,(book->library.bank>>id)&1,book->custom[id]);
    return notepresets::groups[f-1][id-firstPreset(f)].text;
#else
    return id<capacity?reinterpret_cast<const char*>(book->custom[id]+1):
           notepresets::groups[f-1][id-firstPreset(f)].text;
#endif
}
inline uint32_t rand32(uint32_t &state){
    state^=state<<13;state^=state>>17;state^=state<<5;
    return state;
}
inline void stop(){playing=indexNow=heading=-1;automaticCard=running=false;}

#if defined(CYBERBOX_S3)
inline bool following(){return config.mask&followBit;}
inline Mask effective(){
    return following()?(manual(config)&~themeBits)|(1u<<theme):manual(config);
}
#endif

// 队列中只存目录的偏移。种子 + 轮次能复现本轮和上一轮，手动回退也不会丢顺序。
inline void sequence(uint8_t *queue,uint32_t round){
    unsigned n=0;
    auto &l=book->library;
    auto add=[&](unsigned f){
        for(unsigned i=l.offset[f];i<l.offset[f+1];i++)queue[n++]=i;
    };
    Mask selected=manual(config);
#if defined(CYBERBOX_S3)
    if(following()){
        add(theme);
        selected&=~themeBits;
    }
#endif
    for(unsigned f=0;f<l.folders;f++)if(selected&(1u<<f))add(f);
    book->total=n;
    if(!config.shuffle||n<2)return;
    uint32_t seed=config.seed+0x9e3779b9u*(n==2?0:round);
    if(!seed)seed=1;
    for(unsigned i=n;i>1;--i){
        unsigned j=rand32(seed)%i;
        uint8_t tmp=queue[j];queue[j]=queue[i-1];queue[i-1]=tmp;
    }
}
inline void rebuild(){
    if(!book)return;
    auto *q=book->playlist;
    sequence(q,config.round);
    // 避免上一轮最后一条紧接着在下一轮开头出现。仅换前两项，末项仍可复现。
    if(config.shuffle&&book->total>2){
        uint8_t prev[tracks];sequence(prev,config.round-1);
        if(prev[book->total-1]==q[0]){uint8_t t=q[1];q[1]=q[0];q[0]=t;}
    }
    if(config.cursor>=book->total)config.cursor=0;
}
inline void resetQueue(){
    stop();config.cursor=0;config.round=0;config.seed=rand32(randomState);
    remaining=duration();rebuild();dirty=true;
}
#if defined(CYBERBOX_S3)
// 跟随变更不重置倒计时，保留连续播放状态。新玩法从自己的列表开始，空组退回通用列表。
inline void reselect(){
    bool resume=running;
    stop();config.cursor=0;++config.round;
    rebuild();running=resume&&book&&book->total;if(running)remaining=0;dirty=true;
}
inline void setMode(unsigned mode){
    if(mode>=themeEnd-baseGroups||theme==baseGroups+mode)return;
    theme=baseGroups+mode;
    if(book&&following())reselect();
}
#endif
inline void nextItem(uint8_t& f,uint8_t& i){
    f=i=0;
    if(!book||!book->total)return;
    const auto &l=book->library;
    unsigned pos=book->playlist[config.cursor];
    while(l.offset[f+1]<=pos)++f;
    i=pos-l.offset[f];
}
inline void init(Book *memory,const Config& c,uint32_t seed,uint32_t now){
    book=memory;config=valid(c)?c:defaults();
    revision=randomState=seed?seed:1;
    remaining=duration();last=now;dirty=writable=false;stop();
    if(!book)return;
    constexpr const char *labels[]={"我的留言","爱人表白","为自己加油","英语单词","生活关怀","晚安好梦"};
    auto &l=book->library;
    l.initial=config;l.folders=presetGroups;
    for(unsigned f=0;f<presetGroups;++f){
#if defined(CYBERBOX_S3)
        const char *label=f<baseGroups?labels[f]:notepresets::themes[f-baseGroups];
#else
        const char *label=labels[f];
#endif
        memcpy(l.names[f],label,strlen(label)+1);
        l.offset[f+1]=l.offset[f]+presets(f);
    }
    for(unsigned i=0;i<tracks-capacity;i++)l.id[i]=capacity+i;
    rebuild();
}
inline void enable(bool enabled){
    config.enabled=enabled;dirty=true;
    if(!enabled&&automaticCard)stop();
}
inline bool play(unsigned f,unsigned i,uint32_t now,bool automatic){
    if(i>=count(f))return false;
    int n;
    const char *msg=text(f,i);
    unsigned id=idAt(f,i);
    if(id>=capacity){
        const unsigned src=sourceFolder(f,id);
        auto &p=notepresets::groups[src-1][id-firstPreset(src)];
        n=fishrom::read8(&p.count);
        for(int j=0;j<n;j++){
            const auto *g=&notepresets::alphabet[fishrom::aligned16(p.glyphs+j)];
            fishrom::copy(book->glyphs+j,g,sizeof(*g));
        }
    }else{
#if defined(FISH_8266_STORE)
        n=chars(reinterpret_cast<const uint8_t*>(msg),strlen(msg));
        if(n<=0||unsigned(n)>limit||!notestore::loadGlyphs(id,(book->library.bank>>id)&1,book->custom[id],n,book->glyphs)){
            stop();return false;
        }
#else
        n=book->custom[id][0];
        memcpy(book->glyphs,msg+strlen(msg)+1,n*sizeof(noteart::Glyph));
#endif
    }
    heading=config.direction==4?int(rand32(randomState)&3u):config.direction;
    playing=f;indexNow=i;started=now;automaticCard=automatic;
    unsigned icon=f;
#if defined(CYBERBOX_S3)
    // 复用六种卡片图标。传到预览端的也是图标索引，播放目录仍用完整分类号。
    constexpr uint8_t ornaments[]={3,2,4,5,4,2,1,3,5,2};
    static_assert(sizeof(ornaments)==presetGroups-baseGroups,"all S3 folders have icons");
    if(f>=baseGroups&&f<presetGroups)icon=ornaments[f-baseGroups];
#endif
    noteart::prepare(book->card,msg,book->glyphs,n,icon,heading);
    return true;
}
inline bool advance(uint32_t now,bool automatic,bool previous=false){
    if(!book||!book->total)return false;
    // cursor 指向待播项。回到当前项的前一条，需先退两格。
    if(previous)for(int k=0;k<2;k++){
        if(!config.cursor){--config.round;rebuild();config.cursor=book->total;}
        --config.cursor;
    }
    uint8_t f,i;nextItem(f,i);
    if(!play(f,i,now,automatic))return false;
    if(++config.cursor==book->total){config.cursor=0;++config.round;rebuild();}
    // 每几秒的连续试看不写 NVS。仅保存自动轮播进度及用户明确修改的设置。
    if(automatic&&config.minutes)dirty=true; // 零间隔不按每条写闪存。
    remaining=duration();
    return true;
}
inline void tick(uint32_t now,bool autoEvents){
    const uint32_t dt=now-last;last=now;
#if defined(CYBERBOX_S3)
    // 手动轮播与自动轮播使用同一间隔。从上一条最后一页结束后才开始计时。
    (void)autoEvents;
    if(playing>=0||(!running&&!config.enabled)||!book||!book->total)return;
    remaining=dt<remaining?remaining-dt:0;
    if(!remaining&&!advance(now,!running))stop();
#else
    if(running){
        if(playing<0&&!advance(now,false))stop();
        return;
    }
    if(!autoEvents||!config.enabled||!book||!book->total){
        if(automaticCard)stop();
        return;
    }
    remaining=dt<remaining?remaining-dt:0;
    if(!remaining&&playing<0)advance(now,true);
#endif
}
inline void POND_FAST draw(){
    if(playing>=0&&!noteart::draw(book->card,last-started)){
        if(noteart::nextPage(book->card)){started=last;return;}
        playing=indexNow=heading=-1;automaticCard=false;
#if defined(CYBERBOX_S3)
        remaining=duration();
#endif
    }
}
inline Status status(){
    uint8_t f,i;nextItem(f,i);
    return {revision,uint16_t((remaining+999)/1000),manual(config),config.enabled,f,config.direction,
            uint8_t(book?book->total:0),i,config.shuffle,config.minutes,int8_t(playing),int8_t(indexNow),int8_t(heading),writable,running
#if defined(CYBERBOX_S3)
            ,following(),effective()
#endif
    };
}
} // namespace notes
