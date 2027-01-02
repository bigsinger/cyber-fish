#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#if defined(_MSC_VER)
#define strcasecmp _stricmp
#define strncasecmp _strnicmp
#else
#include <strings.h>
#endif

// HTTP 与 ICY 的解析不依赖网络栈。服务器可以在任意字节处分包。
namespace boxRadio {
constexpr unsigned legacySlots=20, nameMax=48, urlMax=320;
// 只用于读取 4.3.3 及更早版本的旧键。新目录不按固定槽位分配。
using StationKey=char[sizeof("radio99")];
inline bool stationKey(unsigned index,StationKey &key){
    static_assert(legacySlots<=100,"station key capacity");
    if(index>=legacySlots)return false;
    snprintf(key,sizeof(key),"radio%u",index);
    return true;
}
struct Station {char name[nameMax+1],url[urlMax+1];};

inline bool number(const char *s,unsigned limit,unsigned &out,unsigned base=10){
    unsigned n=0;
    if(!*s)return false;
    for(;*s;++s){
        unsigned k=*s>='0'&&*s<='9'?*s-'0':*s>='a'&&*s<='f'?*s-'a'+10:*s>='A'&&*s<='F'?*s-'A'+10:99;
        if(k>=base||k>limit||n>(limit-k)/base)return false;
        n=n*base+k;
    }
    out=n;
    return true;
}

struct Endpoint {
    char host[254],path[urlMax+2];
    unsigned port;
    bool tls;
    bool parse(const char *s){
        if(strlen(s)>urlMax)return false;
        for(const char *p=s;*p;++p)
            if(uint8_t(*p)<=32||uint8_t(*p)>=127||*p=='#'||*p=='\\')return false;
        tls=!strncasecmp(s,"https://",8);
        if(!tls&&strncasecmp(s,"http://",7))return false;
        s+=tls?8:7;
        unsigned n=strcspn(s,"/:?");
        if(!n||n>=sizeof(host))return false;
        for(unsigned i=0;i<n;++i){
            char c=s[i];
            if(!(c>='0'&&c<='9')&&!(c>='a'&&c<='z')&&!(c>='A'&&c<='Z')&&c!='.'&&c!='-')return false;
        }
        memcpy(host,s,n);host[n]=0;s+=n;
        port=tls?443:80;
        if(*s==':'){
            ++s;n=strcspn(s,"/?");
            if(!n||n>5)return false;
            char digits[6];memcpy(digits,s,n);digits[n]=0;
            if(!number(digits,65535,port)||!port)return false;
            s+=n;
        }
        snprintf(path,sizeof(path),"%s%s",*s=='/'?"":"/",s);
        return true;
    }
    bool redirect(const char *location){
        if(!*location)return false;
        bool wasSecure=tls;
        char dest[urlMax+1];
        int n;
        if(!strncmp(location,"//",2))n=snprintf(dest,sizeof(dest),"%s:%s",tls?"https":"http",location);
        else if(*location=='/')n=snprintf(dest,sizeof(dest),"%s://%s:%u%s",tls?"https":"http",host,port,location);
        else n=snprintf(dest,sizeof(dest),"%s",location);
        return n>0&&n<int(sizeof(dest))&&parse(dest)&&(!wasSecure||tls);
    }
    // 仅公网形式的标准 HTTP 主机可尝试同一主机的 TLS。局域网地址、私有查询、
    // 数字地址及自定义端口保持原样。HTTPS 与已生效的加密连接不允许回退。
    bool tlsCandidate()const{
        if(tls||port!=80||strchr(path,'?'))return false;
        const char *ext=strrchr(host,'.');
        if(!ext||ext==host||!ext[1])return false;
        for(const char *p=ext+1;*p;++p)
            if((*p<'a'||*p>'z')&&(*p<'A'||*p>'Z'))return false;
        return strcasecmp(ext,".local")&&strcasecmp(ext,".lan")&&strcasecmp(ext,".test")&&
               strcasecmp(ext,".arpa")&&strcasecmp(ext,".localhost")&&strcasecmp(ext,".internal")&&
               strcasecmp(ext,".home")&&strcasecmp(ext,".invalid")&&strcasecmp(ext,".example");
    }
    // 蜻蜓的公开直播端点使用普通 HTTP 分块，不需要 ICY 扩展或强制绕过中间缓存。
    // 仅调节请求和预缓冲，所有其他主机仍可直接播放。
    bool liveMP3()const{
        if(strncmp(path,"/live/",6)||port!=(tls?443u:80u))return false;
        if(strcasecmp(host,"lhttp.qtfm.cn")&&strcasecmp(host,"lhttp-hw.qtfm.cn")&&
           strcasecmp(host,"lhttp.qingting.fm"))return false;
        const char *p=path+6;
        if(*p<'0'||*p>'9')return false;
        while(*p>='0'&&*p<='9')++p;
        return *p=='/'&&strstr(p,".mp3")&&!strchr(p,'?');
    }
    int request(char *buf,size_t cap,bool simple=false)const{
        char suffix[8]={};
        if(port!=(tls?443u:80u))snprintf(suffix,sizeof(suffix),":%u",port);
        // 首连请求广播元数据，按 icy-metaint 在解析层剥离。重试也可使用精简 HTTP。
        if(simple||liveMP3()){
            int n=snprintf(buf,cap,"GET %s HTTP/1.1\r\nHost: %s%s\r\nUser-Agent: CyberBox/4.7\r\n"
                    "Accept: */*\r\nAccept-Encoding: identity\r\nConnection: close\r\n\r\n",path,host,suffix);
            return n>0&&size_t(n)<cap?n:0;
        }
        int n=snprintf(buf,cap,"GET %s HTTP/1.1\r\nHost: %s%s\r\nUser-Agent: CyberBox/4.7\r\n"
                       "Accept: */*\r\nAccept-Encoding: identity;q=1,*;q=0\r\nIcy-MetaData: 1\r\n"
                       "Cache-Control: no-cache, no-transform\r\nPragma: no-cache\r\n"
                       "Connection: keep-alive\r\n\r\n",path,host,suffix);
        return n>0&&size_t(n)<cap?n:0;
    }
};

struct HTTP {
    char line[768],location[urlMax+1];
    unsigned used,total,status,interval,nextMeta,metadata,chunk,left;
    enum Stage:uint8_t {Headers,Size,Data,CR,LF,End} stage;
    bool chunked,sized,redirect,unsupported,playlist,transport;
    const char *error;

    void reset(){memset(this,0,sizeof(*this));}
    bool fail(const char *s){error=s;return false;}
    bool parseLine(){
        while(used&&(line[used-1]=='\r'||line[used-1]==' '||line[used-1]=='\t'))--used;
        line[used]=0;used=0;
        if(strchr(line,'\r'))return fail("响应行格式无效");
        if(stage==Size){
            char *extra=strchr(line,';');
            if(extra)*extra=0;
            if(!number(line,0x7fffffff,chunk,16))return fail("分块长度无效");
            stage=chunk?Data:End;
            return true;
        }
        if(!status){
            const char *p=!strncmp(line,"ICY ",4)?line+4:
                (!strncmp(line,"HTTP/1.0 ",9)||!strncmp(line,"HTTP/1.1 ",9))?line+9:nullptr;
            if(!p||strlen(p)<3||(p[3]&&p[3]!=' '))return fail("需要 HTTP 或 ICY 电台");
            char digits[]={p[0],p[1],p[2],0};
            if(!number(digits,599,status))return fail("响应状态无效");
            redirect=status==301||status==302||status==303||status==307||status==308;
            return status==200||redirect||fail("电台地址失效或服务器拒绝访问");
        }
        if(!*line){
            if(redirect){stage=End;return true;}
            if(unsupported)return fail("不支持网页或该流的编码，请用 MP3、AAC、M3U 或 M3U8");
            nextMeta=interval;
            stage=chunked?Size:(sized&&!left)?End:Data;
            return true;
        }
        char *value=strchr(line,':');
        if(!value)return true;
        *value++=0;
        while(*value==' '||*value=='\t')++value;
        if(redirect){
            if(!strcasecmp(line,"Location")){
                if(strlen(value)>urlMax)return fail("跳转地址过长");
                strcpy(location,value);
            }
        }else if(!strcasecmp(line,"icy-metaint")){
            if(!number(value,0x7fffffff,interval))return fail("电台元数据间隔无效");
        }else if(!strcasecmp(line,"Transfer-Encoding")){
            if(strcasecmp(value,"chunked"))return fail("不支持这种传输编码");
            chunked=true;
        }else if(!strcasecmp(line,"Content-Encoding")){
            if(strcasecmp(value,"identity"))unsupported=true;
        }else if(!strcasecmp(line,"Content-Length")){
            if(sized||!number(value,UINT32_MAX,left))return fail("音频长度无效");
            sized=true;
        }else if(!strcasecmp(line,"Content-Type")){
            value[strcspn(value,"; ")]=0;
            playlist=!strcasecmp(value,"application/vnd.apple.mpegurl")||!strcasecmp(value,"application/x-mpegurl")||
                     !strcasecmp(value,"application/mpegurl")||!strcasecmp(value,"audio/mpegurl")||
                     !strcasecmp(value,"audio/x-mpegurl")||!strcasecmp(value,"application/m3u8")||
                     !strcasecmp(value,"audio/m3u")||!strcasecmp(value,"audio/x-m3u");
            transport=!strcasecmp(value,"video/mp2t")||!strcasecmp(value,"audio/mp2t");
            if(!playlist&&!transport&&strcasecmp(value,"text/plain")&&strcasecmp(value,"audio/aac")&&
               strcasecmp(value,"audio/aacp")&&strcasecmp(value,"audio/x-aac")&&strcasecmp(value,"audio/adts")&&
               strcasecmp(value,"audio/mpeg")&&strcasecmp(value,"audio/mpeg3")&&
               strcasecmp(value,"audio/x-mpeg")&&strcasecmp(value,"audio/mp3")&&
               strcasecmp(value,"audio/x-mp3")&&strcasecmp(value,"application/octet-stream"))
                unsupported=true;
        }
        return true;
    }

    template<class Write>bool submit(const uint8_t *p,unsigned n,Write writeAudio){
        // 先解传输分块，再计数 ICY。元数据长度字节和元数据都不能送给解码器。
        if(!interval)return writeAudio(p,n);
        while(n){
            if(metadata){
                unsigned count=metadata<n?metadata:n;
                p+=count;n-=count;metadata-=count;
            }else if(!nextMeta){
                metadata=unsigned(*p++)*16;--n;nextMeta=interval;
            }else{
                unsigned count=nextMeta<n?nextMeta:n;
                if(!writeAudio(p,count))return false;
                p+=count;n-=count;nextMeta-=count;
            }
        }
        return true;
    }
    template<class Write>bool feed(const uint8_t *p,unsigned n,Write writeAudio){
        while(n&&stage!=End){
            if(stage==Data){
                unsigned count=chunked&&chunk<n?chunk:(!chunked&&sized&&left<n)?left:n;
                if(!submit(p,count,writeAudio))return false;
                p+=count;n-=count;
                if(chunked){if(!(chunk-=count))stage=CR;}
                else if(sized&&!(left-=count))stage=End;
                continue;
            }
            char c=char(*p++);--n;
            if(stage==CR||stage==LF){
                if(c!=(stage==CR?'\r':'\n'))return fail("分块边界无效");
                stage=stage==CR?LF:Size;
            }else{
                if(stage==Headers&&++total>12288)return fail("响应头过长");
                if(c=='\n'){if(!parseLine())return false;}
                else if(!c||used+1>=sizeof(line))return fail("响应头无效或字段过长");
                else line[used++]=c;
            }
        }
        return true;
    }
};
} // namespace boxRadio
