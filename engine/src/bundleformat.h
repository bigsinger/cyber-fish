#pragma once
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#ifdef CYBER_SCENE_LUA
#include "scenelua.h"
#endif

// S3 原生资源包 v2。流内偏移始终相对于 ZIP 起点，不向文件系统展开用户路径。
namespace packages {
constexpr unsigned page=4096,limit=1024*1024,slots=16,undo=slots,none=255;
constexpr unsigned first=0x1a0000/page, pages=first+0x160000/page-2;
// 2.0 的目录预留区全部为零。使用其中的 104 字节，不移动任何已安装的主题页。
constexpr unsigned decorFirst=30,decorCount=2,decorSize=64*64*2;
// 用户上传图始终占 30、31，内置群组接在后面。CBP2 目录大小和校验位置不变。
constexpr unsigned flockFirst=decorFirst+decorCount,flockCount=8;
constexpr unsigned cloudFirst=flockFirst+flockCount,cloudCount=4;
constexpr bool isPicture(unsigned id){return id>=decorFirst&&id<flockFirst;}
constexpr bool isFlock(unsigned id){return id>=flockFirst&&id<flockFirst+flockCount;}
constexpr bool isCloud(unsigned id){return id>=cloudFirst&&id<cloudFirst+cloudCount;}
struct Picture {char name[46];uint8_t checksum[4];};
struct Directory {
    uint32_t magic,api,serial,bytes[slots+1],crc[slots+1];
    uint8_t owner[pages];
    Picture picture[decorCount];
    uint8_t removed[4],hiddenFlocks,hiddenClouds;
    uint32_t check;
};
static_assert(sizeof(Directory)==1024,"CBP2 catalog");
constexpr uint32_t signature=0x32504243;
constexpr const char *ids[]={"aquarium","fireworks","farm","pets","grassland","space","market","city","faith"};
constexpr uint8_t count[]={0,0,0,6,3,0,3,4,10};
constexpr uint8_t bits[]={24,15,6,18,6,0,12,8,6};
struct File {uint32_t pos,bytes;};
inline uint16_t u16(const uint8_t *p){return p[0]|(p[1]<<8);}
inline uint32_t u32(const uint8_t *p){return u16(p)|(uint32_t(u16(p+2))<<16);}
inline uint64_t hiddenDecor(const Directory &d){
    return u32(d.removed)|(uint64_t(d.hiddenFlocks)<<flockFirst)|
           (uint64_t(d.hiddenClouds&15u)<<cloudFirst);
}
inline bool valid(const Directory &d){
    if(d.magic!=signature||d.api!=2||crc32(0,&d,sizeof(d)-4)!=d.check)return false;
    unsigned n[slots+1+decorCount]={};
    for(uint8_t v:d.owner){
        if(v>slots+1+decorCount)return false;
        if(v)++n[v-1];
    }
    for(unsigned i=0;i<=slots;++i)
        if(d.bytes[i]>limit||n[i]!=(d.bytes[i]+page-1)/page)return false;
    for(unsigned i=0;i<decorCount;i++)
        if(n[slots+1+i]!=(d.picture[i].name[0]?decorSize/page:0))return false;
    return !(u32(d.removed)>>decorFirst);
}
// 仅接受短、扁平的 UTF-8 清单。无递归、转义、可执行代码或外部路径。
struct Reader {
    const uint8_t *p,*end;
    void ws(){while(p<end&&(*p==' '||*p=='\n'||*p=='\r'||*p=='\t'))++p;}
    bool take(char c){ws();if(p==end||*p!=c)return false;++p;return true;}
    bool str(char *out,unsigned size){
        if(!take('"'))return false;
        const auto *begin=p;
        while(p<end&&*p!='"'){
            if(*p<32||*p=='\\'||*p=='<'||*p=='>'||*p==127)return false;
            if(*p<128){++p;continue;}
            unsigned lead=*p++,n=lead<224?1:lead<240?2:3;
            if(lead<194||lead>244||unsigned(end-p)<n||(lead==224&&*p<160)||
               (lead==237&&*p>=160)||(lead==240&&*p<144)||(lead==244&&*p>=144))return false;
            while(n--)if((*p++&192)!=128)return false;
        }
        const unsigned len=p-begin;
        if(p==end||!len||len>=size)return false;
        memcpy(out,begin,len);out[len]=0;++p;return true;
    }
    bool number(uint32_t &v){
        ws();v=0;auto *start=p;
        while(p<end&&*p>='0'&&*p<='9'){
            if(p-start>=8)return false;
            v=v*10+*p++-'0';
        }
        return p!=start&&(p-start==1||*start!='0');
    }
};
#include "sceneformat.h"
struct Meta {
    char id[32],name[46],version[16];
    uint8_t mode,api;
    SceneInfo scene;
    File policy;
    uint16_t autoMs;
    uint8_t spread,autoBits,taps[8];
    uint32_t elements,artCrc[10];
    uint16_t duration[8];
    File image[10],sound,prop;
};
inline unsigned imageCount(const Meta &m){return m.mode==sceneMode?m.scene.backgrounds:count[m.mode];}
inline bool pictureName(const char *name){
    auto len=strnlen(name,46);
    if(!len||len>=46)return false;
    uint8_t quote[47]={'"'};
    memcpy(quote+1,name,len);quote[len+1]='"';
    Reader r{quote,quote+len+2};
    char dst[46];
    return r.str(dst,sizeof(dst))&&r.p==r.end;
}
inline bool manifest(const uint8_t *p,unsigned size,Meta &m){
    if(size>1024)return false;
    Reader r{p,p+size};
    const char *keys[]={"id","name","version","renderer","api","width","height","elements","durations"};
    unsigned flags=0;
    if(!r.take('{'))return false;
    for(unsigned i=0;i<9;++i){
        char k[18],s[54];uint32_t v;
        if((i&&!r.take(','))||!r.str(k,sizeof(k))||!r.take(':'))return false;
        unsigned j=0;while(j<9&&strcmp(k,keys[j]))++j;
        if(j==9||(flags&(1u<<j)))return false;
        flags|=1u<<j;
        if(j==0){
            if(!r.str(m.id,sizeof(m.id))||m.id[0]<'a'||m.id[0]>'z')return false;
            for(auto a=m.id;*a;++a)
                if(!((*a>='a'&&*a<='z')||(*a>='0'&&*a<='9')||*a=='-'||*a=='.'))return false;
        }else if(j==1){if(!r.str(m.name,sizeof(m.name)))return false;}
        else if(j==2){
            if(!r.str(m.version,sizeof(m.version)))return false;
            int dots=0;bool digit=false;
            for(auto a=m.version;*a;++a){
                if(*a=='.'&&digit){++dots;digit=false;}
                else if(*a>='0'&&*a<='9')digit=true;
                else return false;
            }
            if(!digit||dots!=2)return false;
        }else if(j==3){
            if(!r.str(s,sizeof(s)))return false;
            while(m.mode<sceneMode&&strcmp(ids[m.mode],s))++m.mode;
            if(m.mode==sceneMode&&strcmp(s,"scene"))return false;
        }else if(j==8){
            if(!r.str(s,sizeof(s)))return false;
            auto *a=reinterpret_cast<const uint8_t*>(s);Reader times{a,a+strlen(s)};
            for(unsigned n=0;n<8;++n){
                if((n&&!times.take(','))||!times.number(v)||v<500||v>60000)return false;
                m.duration[n]=v;
            }
            if(times.p!=times.end)return false;
        }else{
            if(!r.number(v))return false;
            if(j==7)m.elements=v;
            else if(j==4){if(v!=2&&v!=3)return false;m.api=v;}
            else if(v!=240u)return false;
        }
    }
    if(!r.take('}'))return false;
    r.ws();
    if(m.mode==sceneMode)return r.p==r.end&&m.api==3&&strncmp(m.id,"cyber.",6)&&m.elements<=65535;
    return r.p==r.end&&m.elements<(1u<<bits[m.mode])&&
        (strncmp(m.id,"cyber.",6)!=0||!strcmp(m.id+6,ids[m.mode]));
}
inline bool wave(const uint8_t *p,unsigned n){
    return n>=3244&&n<=320044&&!(n&1)&&!memcmp(p,"RIFF",4)&&u32(p+4)==n-8&&
        !memcmp(p+8,"WAVEfmt ",8)&&u32(p+16)==16&&u16(p+20)==1&&u16(p+22)==1&&
        u32(p+24)==16000&&u32(p+28)==32000&&u16(p+32)==2&&u16(p+34)==16&&
        !memcmp(p+36,"data",4)&&u32(p+40)==n-44;
}
inline bool parse(const uint8_t *z,unsigned length,Meta &m,bool verifyImages){
    if(!z||length<100||length>limit)return false;
    m={};
    const unsigned tail=length-22;
    const uint8_t *e=z+tail;
    unsigned entries=u16(e+10),pos=u32(e+16),local=0;
    if(u32(e)!=0x06054b50||u32(e+4)||u16(e+20)||entries!=u16(e+8)||!entries||entries>14||
       pos>tail||u32(e+12)!=tail-pos)return false;
    const unsigned stop=pos;
    bool have=false;
    for(unsigned i=0;i<entries;++i){
        if(tail-pos<46||stop-local<30)return false;
        const auto *c=z+pos,*h=z+local;
        unsigned n=u16(c+28),len=u32(c+20);
        // ZIP_STORED，禁用描述符、加密、ZIP64、重复条目及跳过本地记录。
        if(u32(c)!=0x02014b50||u32(h)!=0x04034b50||u16(c+8)||u16(c+10)||u32(c+42)!=local||
           u16(c+30)||u16(c+32)||u16(c+34)||u16(h+28)||u32(c+24)!=len||
           n>26||n==0||n>tail-pos-46||n>stop-local-30||memcmp(c+8,h+6,22)||
           memcmp(c+46,h+30,n)||memchr(c+46,0,n))return false;
        char k[27];memcpy(k,c+46,n);k[n]=0;
        local+=30+n;pos+=46+n;
        if(!len||len>stop-local||crc32(0,z+local,len)!=u32(c+16))return false;
        File f{local,len};
        if(!strcmp(k,"manifest.json")){
            if(have||!manifest(z+local,len,m))return false;
            have=true;
        }else if(!strcmp(k,"policy.bin")){
            const uint8_t *v=z+local;
            if(m.policy.bytes||len!=464||memcmp(v,"PLY3",4))return false;
            m.autoMs=u16(v+4);m.spread=v[6];m.autoBits=v[7];
            if(m.autoMs<500||m.autoMs>60000||m.spread>60)return false;
            for(unsigned j=0;j<8;j++){
                m.taps[j]=v[j+8];
                if(m.taps[j]>7&&m.taps[j]!=255)return false;
            }
            for(unsigned j=0;j<9;j++)if(!label(v+16+j*32))return false;
            if(!label(v+304,160))return false;
            m.policy=f;
        }else if(!strcmp(k,"scene.bin")){
            if(m.scene.program.bytes||!sceneDefinition(z+local,len,m.scene))return false;
            m.scene.program=f;
        }else if(!strcmp(k,"atlas.rgbz")){
            if(m.scene.atlas.bytes||len>524800||(verifyImages&&!validImage(z+local,len,524288)))return false;
            m.scene.atlas=f;
        }else if(!strcmp(k,"main.lua")){
#ifdef CYBER_SCENE_LUA
            if(m.scene.script.bytes||len>8192||memchr(z+local,0,len)||z[local]==27)return false;
            m.scene.script=f;
#else
            return false;
#endif
        }else if(!strcmp(k,"effect.wav")){
            if(m.sound.bytes||!wave(z+local,len))return false;
            m.sound={local+44,len-44};
        }else{
            const bool prop=!strcmp(k,"element.rgbz");
            if(!prop&&(n!=13||memcmp(k,"scenes/",7)||k[7]<'0'||k[7]>'9'||strcmp(k+8,".rgbz")))return false;
            auto &dest=prop?m.prop:m.image[k[7]-'0'];
            if(dest.bytes||len>(prop?9000u:116000u))return false;
            if(verifyImages&&!validImage(z+local,len,prop?8192:115200))return false;
            if(!prop)m.artCrc[k[7]-'0']=u32(c+16);
            dest=f;
        }
        local+=len;
    }
    if(!have||pos!=tail||local!=stop)return false;
    if(bool(m.policy.bytes)!=(m.api==3&&m.mode!=sceneMode))return false;
    const auto &v=m.scene;
    if(m.mode==sceneMode){
        if(!v.program.bytes||!v.atlas.bytes||m.elements>>v.elements)return false;
#ifdef CYBER_SCENE_LUA
        if(verifyImages&&v.script.bytes&&!scene3::checkScript(z+v.script.pos,v.script.bytes))return false;
#endif
    }else if(v.program.bytes||v.atlas.bytes||v.script.bytes)return false;
    for(unsigned i=0;i<10;++i)if(bool(m.image[i].bytes)!=(i<imageCount(m)))return false;
    return true;
}
} // namespace packages
