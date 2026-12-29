#pragma once
#include "packedart.h"
#include "webdata.h"
#include "viewerdata.h"
#include <new>
#ifdef CYBER_PORTABLE_BANK
#include "portablehttp.h"
#endif

// 限定请求头、正文和连接数。单循环处理变更，静态文件在发送窗口有空位时续传。
namespace web {
constexpr unsigned batch=6144;
static WiFiServer server(80);
struct Peer {
    WiFiClient client;
    const uint8_t *asset=nullptr;
    size_t remaining=0;
    uint32_t last=0;
    void drop(){
        client.stop(10);asset=nullptr;remaining=0;
    }
    bool send(const void *p,size_t n){
        if(client.write(static_cast<const uint8_t*>(p),n)!=n){drop();return false;}
        return true;
    }
    void pump(){
        if(!remaining)return;
        if(!client.connected()||millis()-last>5000){drop();return;}
        int available=client.availableForWrite();
        if(available<=0)return;
        size_t n=std::min(remaining,size_t(std::min(available,2920)));
        if(client.write_P((PGM_P)asset,n)!=n){drop();return;}
        remaining-=n;asset+=n;last=millis();
    }
};
static Peer peers[3];
inline void pump(){for(auto &p:peers)p.pump();}

struct Request {
    Peer &peer;
    char path[96]={},host[50]={},origin[64]={},pin[8]={};
    bool post=false,tag=false,close=false,headerSent=false;
    uint32_t length=0;
    bool present=false;
    explicit Request(Peer &p):peer(p){}
    bool read(void *dst,size_t bytes){
        return peer.client.readBytes((uint8_t*)dst,bytes)==bytes;
    }
    bool parse(){
        auto &c=peer.client;
        char *line=scratch.json;
        unsigned i=0,total=0;
        uint32_t start=millis();
        for(;;i++){
            unsigned n=0;
            for(;;){
                if(++total>6144||n>=sizeof(scratch.json)-1)return false;
                int ch=c.read();
                while(ch<0){
                    if(!c.connected()||millis()-start>1200)return false;
                    delay(1);ch=c.read();
                }
                if(ch=='\n')break;
                if(!ch)return false;
                line[n++]=char(ch);
            }
            if(!n||line[--n]!='\r')return false;
            line[n]=0;
            if(strchr(line,'\r'))return false;
            if(!i){
                post=!strncmp(line,"POST ",5);
                if(!post&&strncmp(line,"GET ",4))return false;
                char *uri=line+(post?5:4),*end=strchr(uri,' ');
                if(!end||uri[0]!='/'||strcmp(end," HTTP/1.1")||end-uri>=int(sizeof(path)))return false;
                *end=0;strcpy(path,uri);
            }else if(!n)return host[0]&&(post?present&&length:!length);
            else{
                char *v=strchr(line,':');
                if(!v)return false;
                *v++=0;while(*v==' '||*v=='\t')++v;
                if(!strcasecmp(line,"Content-Length")){
                    if(present||!*v)return false;
                    present=true;
                    while(*v){
                        if(!isdigit((unsigned char)*v)||length>100000)return false;
                        length=length*10+(*v++-'0');
                    }
                }else if(!strcasecmp(line,"Transfer-Encoding"))return false;
                else if(!strcasecmp(line,"Host")){
                    if(host[0]||strlen(v)>=sizeof(host))return false;
                    strcpy(host,v);
                }else if(!strcasecmp(line,"Origin")){
                    if(origin[0]||strlen(v)>=sizeof(origin))return false;
                    strcpy(origin,v);
                }else if(!strcasecmp(line,"X-Lagoon"))tag=!strcmp(v,"1");
                else if(!strcasecmp(line,"X-Pin")){
                    if(strlen(v)>=sizeof(pin))return false;
                    strcpy(pin,v);
                }else if(!strcasecmp(line,"Connection"))close=!strcasecmp(v,"close");
            }
        }
    }
    bool allowed(){
        if(post&&!tag)return false;
        if(origin[0]&&(strncasecmp(origin,"http://",7)||strcasecmp(origin+7,host)))return false;
        char *port=strchr(host,':');
        if(port){if(strcmp(port,":80"))return false;*port=0;}
        return !strcasecmp(host,lan::localName)||peer.client.localIP().toString()==host;
    }
    bool setup(){
        IPAddress other=peer.client.remoteIP();
        return peer.client.localIP()==lan::ap&&other[0]==192&&other[1]==168&&other[2]==4;
    }
    bool permitted(){
        if(!lan::locked)return true;
        static unsigned attempts=0;
        static uint32_t until=0;
        if(!pin[0]||(until&&int32_t(millis()-until)<0))return false;
        until=0;
        if(!strcmp(pin,lan::pin)){attempts=0;return true;}
        if(++attempts>=5){attempts=0;until=millis()+30000;}
        return false;
    }
    void fail(const char *status){
        if(!headerSent)peer.client.printf_P(PSTR("HTTP/1.1 %s\r\nConnection: close\r\nCache-Control: no-store\r\nContent-Length: 0\r\n\r\n"),status);
        peer.drop();
    }
    void head(size_t bytes,const char *type="application/octet-stream",bool zip=false,bool page=false,bool cache=false){
        headerSent=true;
        auto &c=peer.client;
        c.printf_P(PSTR("HTTP/1.1 200 OK\r\nContent-Type: %s\r\nConnection: %s\r\nCache-Control: %s\r\nX-Content-Type-Options: nosniff\r\n"),
            type,close?"close":"keep-alive",cache?"private, max-age=604800, immutable":"no-store");
        if(zip)c.print(F("Content-Encoding: gzip\r\n"));
        if(page)c.print(F("X-Frame-Options: DENY\r\nContent-Security-Policy: default-src 'self'; connect-src 'self'; style-src 'unsafe-inline'; script-src 'unsafe-inline' 'wasm-unsafe-eval'; img-src 'self' data:; base-uri 'none'; frame-ancestors 'none'; form-action 'self'\r\n"));
        if(bytes)c.printf_P(PSTR("Content-Length: %u\r\n\r\n"),unsigned(bytes));
        else c.print(F("Transfer-Encoding: chunked\r\n\r\n"));
    }
};

// 小块传输 JSON。输出长分类时也不在堆上拼完整个响应。
struct Json {
    Peer &peer;
    size_t used=0;
    bool ok=true;
    explicit Json(Request &r):peer(r.peer){r.head(0,"application/json; charset=utf-8");}
    void flush(){
        if(!used||!ok)return;
        peer.client.printf_P(PSTR("%x\r\n"),unsigned(used));
        ok=peer.send(scratch.json,used)&&peer.send("\r\n",2);
        used=0;
    }
    void finish(){flush();if(ok)peer.send("0\r\n\r\n",5);}
    void add(PGM_P fmt,...){
        if(!ok)return;
        if(used>sizeof(scratch.json)-448)flush();
        va_list args;va_start(args,fmt);
        int len=vsnprintf_P(scratch.json+used,sizeof(scratch.json)-used,fmt,args);
        va_end(args);
        if(len<0||size_t(len)>=sizeof(scratch.json)-used){ok=false;peer.drop();return;}
        used+=len;
    }
    void put(char ch){
        if(used>=sizeof(scratch.json))flush();
        if(ok)scratch.json[used++]=ch;
    }
    void string(const char *s){
        put('"');
        for(;s&&*s;s++){
            if(*s=='"'||*s=='\\')put('\\');
            put(uint8_t(*s)<32?' ':*s);
        }
        put('"');
    }
    void pets(const care::Pet *list,int total){
        put('[');
        for(int i=0;i<total;i++){
            auto &p=list[i];
            if(i)put(',');
            add(PSTR("[%u,%u,%u,%u,%u,%u,%u,"),unsigned(p.id),p.species,p.color,p.level,p.xp,care::goal(p.level),p.hunger);
            string(p.name);put(']');
        }
        put(']');
    }
};

inline void state(Request &r,remote::Reply result){
    using namespace pond;
    const auto &p=care::data;
    Json j(r);
    j.add(PSTR("{\"esp8266\":1,\"weatherAvailable\":0,\"c3\":1,\"noteUpload\":%u,\"build\":\"%s\",\"live\":1,\"dma\":0,\"fps10\":%u,\"reply\":%d,"),
        batch,::live::build,panelFps10,int(result));
#ifdef CYBER_PORTABLE_BANK
    portablehttp::status(j);
#endif
    j.add(PSTR("\"scene\":%d,\"style\":%d,\"activity\":%d,\"automatic\":%s,\"visiting\":%s,\"demo\":%d,\"tankLimit\":%d,\"boxLimit\":%d,"),
        scene,style,int(action),autoPlay?"true":"false",school.count?"true":"false",int(ceilf(showcase)),care::tankLimit,care::boxLimit);
    const auto a=notes::status();
    j.add(PSTR("\"notes\":{\"rev\":%u,\"wait\":%u,\"enabled\":%d,\"folder\":%d,\"direction\":%d,\"count\":%d,\"next\":%d,\"playing\":%d,\"index\":%d,\"heading\":%d,\"writable\":%d,\"mask\":%u,\"shuffle\":%d,\"minutes\":%d,\"running\":%d},"),
        unsigned(a.revision),unsigned(a.wait),a.enabled,a.folder,a.direction,a.count,a.next,a.playing,a.index,a.heading,a.writable,unsigned(a.mask),a.shuffle,a.minutes,a.running);
    j.add(PSTR("\"sceneMinutes\":%u,\"styleMinutes\":%u,\"styleCycle\":%d,"),
        unsigned(rotationPlan.sceneMinutes),unsigned(rotationPlan.styleMinutes),rotationPlan.styles);
    const auto &c=widgets::config;
    j.add(PSTR("\"widgetMask\":%d,\"positions\":[%d,%d,%d],\"weather\":{\"status\":0,\"code\":-1,\"temp\":0,\"age\":-1,\"lat\":0,\"lon\":0,\"place\":\"\""),
        c.mask,c.pos[0],c.pos[1],c.pos[2]);
    j.add(PSTR("},\"design\":%d,\"clock\":%d,\"cycle\":%d,\"whale\":%d,\"sleep\":%d,\"shake\":%d,\"synced\":%d,"),
        ascii::design,widgets::on(widgets::Clock),ascii::cycle,ascii::whale>=0,ascii::sleep>0,ascii::shake>0,ascii::timeOfDay>=0);
    const auto &net=lan::current;
    j.add(PSTR("\"setup\":%s,\"net\":%d,\"ip\":\"%s\",\"oxygen\":%d,\"air\":%d,\"meeting\":%d,\"angle\":%d,\"mirror\":%d,\"brightness\":%d,\"locked\":%d,\"saved\":%d,\"assets\":1,\"scan\":%d,\"nearby\":["),
        r.setup()?"true":"false",net.phase,net.ip?lan::label:"",p.oxygen,p.aerator,pair.type,(rotation+2)%4,mirror,brightness,lan::locked,remote::saved,lan::scanStatus);
    if(r.setup())for(int i=0;i<lan::nearbyCount;i++){if(i)j.put(',');j.string(lan::nearby[i]);}
    j.add(PSTR("],\"tank\":"));j.pets(p.tank,p.count);
    j.add(PSTR(",\"box\":"));j.pets(p.box,p.stored);j.put('}');
    j.finish();
}
inline void catalog(Request &r){
    if(!notes::book)return r.fail("503 Service Unavailable");
    auto &l=notes::book->library;
    Json j(r);
    j.add(PSTR("{\"rev\":%u,\"names\":["),unsigned(notes::revision));
    for(unsigned f=0;f<l.folders;f++){
        if(f)j.put(',');
        j.string(l.names[f]);
    }
    unsigned used=0;
    const char *keys[]={"lists","custom","defaults"};
    for(unsigned k=0;k<3;k++){
        j.add(PSTR("],\"%s\":["),keys[k]);
        for(unsigned f=0;f<l.folders;f++){
            if(f)j.put(',');
            j.put('[');
            unsigned total=k==2?notes::presets(f):notes::count(f);
            for(unsigned i=0;i<total;i++){
                if(i)j.put(',');
                if(!k)j.string(notes::text(f,i));
                else if(k==2)j.string(notepresets::groups[f-1][i].text);
                else{
                    bool custom=notes::idAt(f,i)<notes::capacity;
                    if(custom)++used;
                    j.put(custom?'1':'0');
                }
            }
            j.put(']');
        }
    }
    j.add(PSTR("],\"used\":%u}"),used);j.finish();
}

static bool configure(char *s){
    lan::Profile profile={};
    if(!strcmp(s,"scan"))profile.key[0]='s';
    else if(strcmp(s,"offline")){
        char *p=strchr(s,'\n');
        if(!p||p-s>32||strlen(p+1)>64||strchr(p+1,'\n'))return false;
        *p=0;strcpy(profile.ssid,s);strcpy(profile.key,p+1);
        if(!lan::valid(profile))return false;
    }
    if(!lan::request(profile))return false;
    lan::tick();
    return true;
}
static void post(Request &r){
#ifdef CYBER_PORTABLE_BANK
    const bool undo=!strcmp(r.path,"/bundle/rollback");
    if(undo||!strcmp(r.path,"/bundle")){
        const uint32_t start=millis();
        auto read=[&](uint8_t *dst,unsigned n){
            yield();
            return millis()-start<=45000&&r.read(dst,n);
        };
        auto commit=[](bool back){
            auto &s=portableplay::store;
            return back?s.rollback():s.finish();
        };
        const char *error=portablehttp::receive(undo,r.length,scratch.json,read,commit);
        if(error)return r.fail(error);
        return state(r,remote::ACCEPT);
    }
#endif
    remote::Request q={};
    if(!strcmp(r.path,"/notes")){
        if(r.length<7||r.length>batch)return r.fail("413 Payload Too Large");
        if(ESP.getFreeHeap()<r.length+8192)return r.fail("503 Service Unavailable");
        q.body=static_cast<uint8_t*>(malloc(r.length));
        if(!q.body)return r.fail("503 Service Unavailable");
        if(!r.read(q.body,r.length)||unsigned(q.body[0])-128>=notes::groups){
            free(q.body);return r.fail("400 Bad Request");
        }
        q.op=remote::NOTE_TEXT;q.a=q.body[0]-128;
        memcpy(&q.b,q.body+1,4);q.c=r.length-5;
    }else{
        char body[100];
        if(r.length>=sizeof(body)||!r.read(body,r.length)||memchr(body,0,r.length)||memchr(body,'\r',r.length))
            return r.fail("400 Bad Request");
        body[r.length]=0;
        if(!strcmp(r.path,"/network")){
            if(!r.setup())return r.fail("403 Forbidden");
            if(!configure(body))return r.fail("400 Bad Request");
            return state(r,remote::ACCEPT);
        }
        if(strcmp(r.path,"/control"))return r.fail("404 Not Found");
        if(!remote::parse(body,q))return r.fail("400 Bad Request");
        if(q.op==remote::PLACE||q.op==remote::FORGET_PLACE||(q.op==remote::WIDGET&&q.a==widgets::Reserved))
            return r.fail("400 Bad Request");
    }
    auto result=applyControl(q);
    free(q.body);
    state(r,result);
}

static void photo(Request &r,int id,bool thumb){
    if(id>=0&&(!pond::supportsScene(id)||pond::isAscii(id)))return r.fail("404 Not Found");
    r.head(thumb?7200:W*H*2);
    for(int y=0;y<H;y+=frameRows){
        auto *p=scratch.pixels;
        if(id<0){frameTop=y;pond::frame(p,0);} // 截图不叠加配网信息
        else if(!pond::readRows(id,y,frameRows,p))return r.peer.drop();
        int used=0;
        if(thumb){
            for(int j=2;j<frameRows;j+=4)
                for(int x=2;x<W;x+=4)p[used++]=p[j*W+x];
        }else used=frameRows*W;
        if(!r.peer.send(p,used*2))return;
        yield();
    }
}

static void route(Request &r){
    if(!r.parse())return r.fail("400 Bad Request");
    if(!r.allowed())return r.fail("403 Forbidden");
    char *query=strchr(r.path,'?');
    if(query)*query++=0;
    if(!r.post){
        for(auto &file:webdata::files){
            if(strcmp(file.url,r.path))continue;
            bool html=file.url[1]==0;
            r.head(file.size,file.mime,html,html,!html&&query);
            r.peer.asset=file.data;r.peer.remaining=file.size;
            return;
        }
    }
    if(!r.permitted())return r.fail("401 Unauthorized");
    if(r.post)return post(r);
    if(!strcmp(r.path,"/state"))return state(r,remote::ACCEPT);
    if(!strcmp(r.path,"/notes"))return catalog(r);
    if(!strcmp(r.path,"/motion")){
        auto *sample=new(&scratch.motion)motion::Sample;
        size_t n=motion::capture(*sample,lastFrameAt);
        r.head(n);r.peer.send(sample,n);return;
    }
    if(!strcmp(r.path,"/screen"))return photo(r,-1,false);
    if(!strcmp(r.path,"/plate")&&query&&!strncmp(query,"id=",3)&&isdigit((unsigned char)query[3])){
        char *end;
        auto id=strtol(query+3,&end,10);
        if((*end&&*end!='&')||id<0||id>=pond::sceneCount)return r.fail("400 Bad Request");
        return photo(r,int(id),strstr(end,"&thumb=1")!=nullptr);
    }
    const bool viewer=!strcmp(r.path,"/viewer");
    if(viewer||!strcmp(r.path,"/sprites")){
        const bool cache=!lan::locked&&query&&!strncmp(query,"v=",2)&&!strcmp(query+2,live::build);
        r.peer.asset=viewer?live::module:packedArt::bytes;
        r.peer.remaining=viewer?sizeof(live::module):packedArt::baseBytes+packedArt::extraBytes;
        r.head(r.peer.remaining,viewer?"application/wasm":"application/octet-stream",viewer,false,cache);
        return;
    }
    r.fail("404 Not Found");
}
static void begin(){server.begin();server.setNoDelay(true);}
static void tick(){
    uint32_t now=millis();
    for(auto &p:peers){
        if(!p.client.connected()||(!p.remaining&&now-p.last>2000&&!p.client.available())){
            p.drop();
            if(!server.hasClient())continue;
            p.client=server.accept();p.client.setTimeout(1200);p.last=now;
        }
        if(p.remaining){p.pump();continue;}
        if(!p.client.available())continue;
        Request r(p);
        route(r);
        p.last=millis();
        if(r.close&&!p.remaining)p.drop();
    }
}
} // namespace web
