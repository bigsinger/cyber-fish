#pragma once
#include "protocol.h"

namespace boxRadio {

// 播放列表的 URI 相对于最终响应的网址解析。沿用 Endpoint 的主机和端口限制，
// 不向子路径继承原来的查询串，也不允许 HTTPS 降到明文 HTTP。
inline bool resolveUrl(const char *base,const char *ref,char *out){
    Endpoint check;
    if(!base||!ref||!out||!*ref||strlen(ref)>urlMax||!check.parse(base))return false;
    const bool secure=check.tls;
    const char *host=base+(secure?8:7);
    const char *root=host+strcspn(host,"/?");
    const char *query=root+strcspn(root,"?");
    const char *keep=base;
    bool slash=false;
    if(!strncmp(ref,"//",2))keep=host-2;
    else if(*ref=='/')keep=root;
    else if(*ref=='?')keep=query;
    else if(ref[strcspn(ref,":/?")]==':'){
        if(strncasecmp(ref,"http://",7)&&strncasecmp(ref,"https://",8))return false;
    }else{
        keep=query;
        while(keep>root&&keep[-1]!='/')--keep;
        slash=keep==root;
    }

    // 在折叠 ../ 前，路径长度可能暂时超过单个 URL。允许调用者原地更新 base。
    char combined[2*urlMax+2];
    size_t prefix=size_t(keep-base);
    memcpy(combined,base,prefix);
    if(slash)combined[prefix++]='/';
    strcpy(combined+prefix,ref);
    char *authority=combined+(!strncasecmp(combined,"https://",8)?8:7);
    char *path=authority+strcspn(authority,"/?");
    char *src=path,*dst=path;
    while(*src=='/'){
        char *end=src+1+strcspn(src+1,"/?");
        if(src[1]=='.'&&(end==src+2||(end==src+3&&src[2]=='.'))){
            if(end==src+3)while(dst>path&&*--dst!='/'){}
            if(*end!='/')*dst++='/';
        }else{
            const size_t len=size_t(end-src);
            memmove(dst,src,len);
            dst+=len;
        }
        src=end;
    }
    if(dst!=src)memmove(dst,src,strlen(src)+1);
    if(!check.parse(combined)||(secure&&!check.tls))return false;
    strcpy(out,combined);
    return true;
}

enum class ListKind {Plain, Master, Media};

// parse 会改写文本。items 的 URI 指向传入缓冲区，使用期间需保留它。
// 普通列表取开头，直播窗口保留最近 64 段，主列表把独立音轨和低码率排在前面。
struct Playlist {
    ListKind kind;
    unsigned count,targetMs;
    bool ended;
    const char *error;
    struct Item {const char *uri; uint64_t seq; unsigned ms; bool discontinuity;};
    Item items[64];

private:
    bool fail(const char *message){error=message;return false;}
    static char *trim(char *s){
        while(*s==' '||*s=='\t')++s;
        size_t len=strlen(s);
        while(len&&(s[len-1]==' '||s[len-1]=='\t'))s[--len]=0;
        return s;
    }
    static bool sequence(const char *s,uint64_t &result){
        uint64_t value=0;
        if(!*s)return false;
        for(;*s;++s){
            unsigned digit=unsigned(*s-'0');
            if(digit>9||value>UINT64_MAX/10||
               (value==UINT64_MAX/10&&digit>UINT64_MAX%10))return false;
            value=value*10+digit;
        }
        result=value;
        return true;
    }
    static unsigned duration(char *s){
        s[strcspn(s,",")]=0;
        char *dot=strchr(s,'.');
        if(dot)*dot++=0;
        unsigned seconds,ms=0;
        if(!number(s,(UINT32_MAX-999)/1000,seconds))return 0;
        if(dot){
            unsigned place=100;
            for(;*dot;++dot){
                unsigned digit=unsigned(*dot-'0');
                if(digit>9)return 0;
                ms+=digit*place;place/=10;
            }
        }
        return seconds*1000+ms;
    }
    // 原地分割属性，保留 CODECS 和带签名 URI 引号内的逗号。
    struct Attr {
        bool audio,preferred,clear;
        unsigned bandwidth;
        char *uri,*codecs;
        bool parse(char *line){
            audio=preferred=clear=false;bandwidth=UINT32_MAX;
            uri=codecs=nullptr;
            while(*line){
                char *name=line;
                line+=strcspn(line,"=,");
                if(*line!='=')return false;
                *line++=0;name=trim(name);
                while(*line==' '||*line=='\t')++line;
                char *value=line;
                if(*line=='"'){
                    value=++line;
                    line=strchr(line,'"');
                    if(!line)return false;
                    *line++=0;
                    while(*line==' '||*line=='\t')++line;
                    if(*line&&*line!=',')return false;
                    if(*line)++line;
                }else{
                    line+=strcspn(line,",");
                    if(*line)*line++=0;
                    value=trim(value);
                }
                if(!strcmp(name,"URI"))uri=value;
                else if(!strcmp(name,"TYPE"))audio=!strcmp(value,"AUDIO");
                else if(!strcmp(name,"DEFAULT"))preferred=!strcmp(value,"YES");
                else if(!strcmp(name,"METHOD"))clear=!strcmp(value,"NONE");
                else if(!strcmp(name,"CODECS"))codecs=value;
                else if(!strcmp(name,"BANDWIDTH"))number(value,UINT32_MAX,bandwidth);
            }
            return true;
        }
        uint64_t rank()const{
            bool audioOnly=codecs&&!strchr(codecs,',')&&
                (!strncmp(codecs,"mp4a.",5)||!strcmp(codecs,"mp3"));
            return (uint64_t(audioOnly?2:3)<<32)|bandwidth;
        }
    };

    static bool usable(const char *s){
        if(!s||!*s||strlen(s)>urlMax)return false;
        for(const char *p=s;*p;++p)
            if(uint8_t(*p)<=32||uint8_t(*p)>=127||*p=='<'||*p=='>'||*p=='\\'||*p=='#')return false;
        const char *host=nullptr;
        if(!strncmp(s,"//",2))host=s+2;
        else if(!strncasecmp(s,"http://",7))host=s+7;
        else if(!strncasecmp(s,"https://",8))host=s+8;
        else if(s[strcspn(s,":/?")]==':')return false;
        if(!host)return true;
        size_t n=strcspn(host,"/?");
        return n&&!memchr(host,'@',n);
    }
    static bool fragmentMP4(const char *s){
        size_t n=strcspn(s,"?");
        return n>=4&&(!strncasecmp(s+n-4,".m4s",4)||!strncasecmp(s+n-4,".mp4",4)||
                      !strncasecmp(s+n-4,".m4a",4));
    }
    void variant(const char *uri,uint64_t order){
        if(!usable(uri))return;
        // 同一个音轨可能同时由 EXT-X-MEDIA 和 STREAM-INF 引用。
        for(unsigned i=0;i<count;++i){
            if(strcmp(items[i].uri,uri))continue;
            if(items[i].seq<=order)return;
            if(i+1<count)memmove(items+i,items+i+1,(count-i-1)*sizeof(Item));
            --count;break;
        }
        unsigned pos=0;
        while(pos<count&&order>=items[pos].seq)++pos;
        if(pos==64)return;
        if(count<64)++count;
        if(pos+1<count)memmove(items+pos+1,items+pos,(count-pos-1)*sizeof(Item));
        items[pos]={uri,order,0,false};
    }
    void reverseRange(unsigned first,unsigned last){
        while(first<last&&first<--last){
            const Item save=items[first];
            items[first++]=items[last];items[last]=save;
        }
    }
public:
    bool parse(char *text){
        kind=ListKind::Plain;count=targetMs=0;ended=false;error=nullptr;
        if(!text)return fail("缺少播放列表");
        if(!strncmp(text,"\xef\xbb\xbf",3))text+=3;
        uint64_t next=0,order=0;
        unsigned ms=0,largest=0,start=0;
        bool pending=false,cut=false,gap=false,usedSeq=false,overflow=false,segment=false;
        bool hasHlsTag=false;
        while(*text){
            char *s=text;
            text+=strcspn(text,"\r\n");
            if(*text)*text++=0;
            s=trim(s);
            if(!*s)continue;
            if(*s=='#'){
                if(!strncmp(s,"#EXTINF:",8)){
                    ms=duration(trim(s+8));segment=true;
                    continue;
                }
                if(strncmp(s,"#EXT-X-",7))continue;
                hasHlsTag=true;
                char *tag=s+7,*value=strchr(tag,':');
                if(value){*value++=0;value=trim(value);}
                else value=tag+strlen(tag);
                if(!strcmp(tag,"KEY")||!strcmp(tag,"SESSION-KEY")){
                    Attr attrs;
                    if(!attrs.parse(value)||!attrs.clear)return fail("暂不支持加密 HLS");
                }else if(!strcmp(tag,"MAP"))return fail("暂不支持 fMP4 初始化片段");
                else if(!strcmp(tag,"BYTERANGE"))return fail("暂不支持 HLS 字节范围");
                else if(!strcmp(tag,"I-FRAMES-ONLY"))return fail("这个列表只有视频关键帧");
                else if(!strcmp(tag,"SKIP"))return fail("暂不支持增量 HLS 列表");
                else if(!strcmp(tag,"STREAM-INF")||!strcmp(tag,"MEDIA")){
                    if(kind==ListKind::Media||(kind==ListKind::Plain&&count))return fail("混合了主列表和媒体分片");
                    kind=ListKind::Master;
                    Attr attrs;
                    if(!attrs.parse(value))return fail("HLS 音轨参数无效");
                    if(*tag=='M'){
                        if(attrs.audio)variant(attrs.uri,attrs.preferred?0:1);
                    }else{
                        order=attrs.rank();pending=true;
                    }
                }else if(!strcmp(tag,"MEDIA-SEQUENCE")||!strcmp(tag,"TARGETDURATION")||
                         !strcmp(tag,"ENDLIST")||!strcmp(tag,"DISCONTINUITY")||
                         !strcmp(tag,"PLAYLIST-TYPE")||!strcmp(tag,"GAP")){
                    if(kind==ListKind::Master)return fail("混合了主列表和媒体分片");
                    if(kind==ListKind::Plain&&count)return fail("媒体标签出现在分片之后");
                    kind=ListKind::Media;
                    if(!strcmp(tag,"MEDIA-SEQUENCE")){
                        if(usedSeq||count||!sequence(value,next))return fail("HLS 分片序号无效");
                        usedSeq=true;
                    }else if(!strcmp(tag,"TARGETDURATION")){
                        if(!(targetMs=duration(value)))return fail("HLS 目标时长无效");
                    }else if(!strcmp(tag,"ENDLIST"))ended=true;
                    else if(!strcmp(tag,"DISCONTINUITY"))cut=true;
                    else if(!strcmp(tag,"GAP"))gap=true;
                }
                continue;
            }
            if(kind==ListKind::Master){
                if(pending)variant(s,order);
                pending=false;
            }else{
                if(kind==ListKind::Plain&&segment&&hasHlsTag&&ms)kind=ListKind::Media;
                if(!usable(s)){
                    if(kind==ListKind::Media)return fail("HLS 分片地址无效或过长");
                    continue;
                }
                if(overflow)return fail("HLS 分片序号溢出");
                if(kind==ListKind::Media&&(!segment||!ms))return fail("HLS 分片时长无效");
                if(kind==ListKind::Media&&fragmentMP4(s))return fail("暂不支持 fMP4 媒体分片");
                if(!gap){
                    unsigned slot;
                    if(count<64)slot=count++;
                    else if(kind==ListKind::Media){slot=start;start=(start+1)%64;}
                    else continue; // 普通列表只保留前 64 个地址，仍继续检查后续标签。
                    items[slot]={s,next,ms,cut};
                    if(ms>largest)largest=ms;
                }
                overflow=next==UINT64_MAX;
                ++next;
                cut=gap;gap=false;ms=0;segment=false;
            }
        }
        if(!count)return fail("播放列表没有可用音频");
        if(kind==ListKind::Master){
            for(unsigned i=0;i<count;++i)items[i].seq=i;
        }else if(kind==ListKind::Media){
            if(!targetMs)targetMs=largest?largest:6000;
            if(start){reverseRange(0,start);reverseRange(start,count);reverseRange(0,count);}
        }
        return true;
    }
};
} // namespace boxRadio
