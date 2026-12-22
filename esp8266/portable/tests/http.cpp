// 与 http.py 通过标准输入输出交换字节。模拟 SDK 与 NOR，实际运行生产 HTTP 和控制逻辑。
#define FISH_STORAGE_HOST 1
#define FISH_C3 1
#define FISH_8266 1
#define PROGMEM
#define F(x) x
#define PSTR(x) x
#define vsnprintf_P vsnprintf
#include <algorithm>
#include <cassert>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#define strcasecmp _stricmp
#define strncasecmp _strnicmp
#endif

using PGM_P=const char*;
static uint32_t nowMs=12345;
static uint32_t millis(){return nowMs;}
static void delay(unsigned n){nowMs+=n;}
static void yield(){}
static void configTime(int,int,const char*,const char*,const char*){}
static constexpr uint32_t FS_PHYS_ADDR=0x300000,FS_PHYS_SIZE=0xfa000;
struct Model {
    std::vector<uint8_t> bytes=std::vector<uint8_t>(0x50000,255);
    uint32_t heap=32000;
    uint32_t getFreeHeap(){return heap;}
    uint32_t random(){return 123456;}
    uint32_t getFlashChipSize(){return 0x400000;}
    uint32_t getFlashChipRealSize(){return 0x400000;}
    uint8_t *at(uint32_t p,size_t n){
        assert(p>=0x320000&&p<0x370000&&n<=0x370000-p&&!((p|n)&3));
        return bytes.data()+(p-0x320000);
    }
    bool flashRead(unsigned p,uint32_t *dst,size_t n){memcpy(dst,at(p,n),n);return true;}
    bool flashWrite(unsigned p,const uint32_t *src,size_t n){
        auto *out=at(p,n);
        for(size_t i=0;i<n;i++)out[i]&=reinterpret_cast<const uint8_t*>(src)[i];
        return true;
    }
    bool flashEraseSector(unsigned sector){memset(at(4096*sector,4096),255,4096);return true;}
} ESP;

#include "persist8266.h"
#include "motion.h"

struct IPAddress {
    uint8_t ip[4];
    IPAddress(uint8_t a,uint8_t b,uint8_t c,uint8_t d):ip{a,b,c,d}{}
    uint8_t operator[](int i)const{return ip[i];}
    operator uint32_t()const{uint32_t n;memcpy(&n,ip,4);return n;}
    std::string toString()const{
        char buf[16];snprintf(buf,sizeof buf,"%u.%u.%u.%u",ip[0],ip[1],ip[2],ip[3]);
        return buf;
    }
};
struct String:std::string {
    using std::string::string;
    void toCharArray(char *out,size_t n){snprintf(out,n,"%s",c_str());}
};
enum {WIFI_AP_STA,WIFI_NONE_SLEEP,WL_CONNECTED,WIFI_SCAN_RUNNING=-1};
struct Radio {
    void persistent(bool){}
    void hostname(const char*){}
    void setAutoReconnect(bool){}
    void setSleepMode(int){}
    bool mode(int){return true;}
    bool softAP(const char*,const char*,int,int,int){return true;}
    bool softAPConfig(IPAddress,IPAddress,IPAddress){return true;}
    IPAddress softAPIP(){return {192,168,4,1};}
    IPAddress localIP(){return {192,168,2,15};}
    void scanDelete(){}
    int scanNetworks(bool,bool){return WIFI_SCAN_RUNNING;}
    int scanComplete(){return 2;}
    String SSID(int){return "Test \"A\"\\B";}
    void disconnect(bool,bool){}
    void begin(const char*,const char*){}
    int status(){return WL_CONNECTED;}
} WiFi;
struct Dns {
    void update(){}
    bool begin(const char*){return true;}
    void addService(const char*,const char*,int){}
} MDNS;
struct GFXcanvas1 {
    GFXcanvas1(int,int){}
    bool getBuffer(){return false;}
    void fillScreen(int){}
    void setTextColor(int){}
    void setCursor(int,int){}
    void print(const char*){}
    bool getPixel(int,int){return false;}
};
#include "network.h"
#include "control.h"
#include "notemanager.h"
#include "weather8266.h"

static Preferences prefs;
static int rotation=2;
static unsigned panelFps10=187;
static uint32_t lastFrameAt=12345;
namespace remote { static bool saved; }
#include "tankstore.h"
#include "actions.h"
#include "layoutsave.h"
union alignas(8) Workspace {
    uint16_t pixels[W*frameRows];
    motion::Sample motion;
    char json[1024];
};
static Workspace scratch;
static_assert(frameRows==8&&sizeof(scratch)<=4096,"8266 workspace");

struct Wire {
    std::string input,output;
    size_t consumed=0;
    bool open=true,hotspot=false;
    int windows=0;
};
struct WiFiClient {
    Wire *wire=nullptr;
    bool connected(){return wire&&wire->open;}
    void setTimeout(int){}
    void stop(int){if(wire)wire->open=false;}
    IPAddress localIP(){return wire->hotspot?WiFi.softAPIP():WiFi.localIP();}
    IPAddress remoteIP(){return wire->hotspot?IPAddress(192,168,4,7):IPAddress(192,168,2,9);}
    size_t available(){return wire->input.size()-wire->consumed;}
    int read(){return available()?uint8_t(wire->input[wire->consumed++]):-1;}
    size_t readBytes(uint8_t *dst,size_t n){
        size_t got=std::min(n,available());
        memcpy(dst,wire->input.data()+wire->consumed,got);wire->consumed+=got;return got;
    }
    int availableForWrite(){return (++wire->windows%5)?643:0;} // 强制分块，间歇背压
    size_t write(const uint8_t *p,size_t n){
        assert(connected());wire->output.append(reinterpret_cast<const char*>(p),n);return n;
    }
    size_t write_P(PGM_P p,size_t n){
        assert(n<=643);return write(reinterpret_cast<const uint8_t*>(p),n);
    }
    void print(const char *s){wire->output+=s;}
    void printf_P(PGM_P fmt,...){
        char buf[1024];
        va_list a;va_start(a,fmt);
        int n=vsnprintf(buf,sizeof buf,fmt,a);va_end(a);
        assert(n>=0&&size_t(n)<sizeof buf);
        wire->output.append(buf,n);
    }
};
struct WiFiServer {
    Wire *waiting=nullptr;
    explicit WiFiServer(int port){assert(port==80);}
    void begin(){}
    void setNoDelay(bool){}
    bool hasClient(){return waiting!=nullptr;}
    WiFiClient accept(){WiFiClient c{waiting};waiting=nullptr;return c;}
};
#include "http8266.h"

int main(){
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    hasNvs=prefs.begin("lagoon",false);assert(hasNvs);
    weather::load(prefs);
    notes::begin(prefs,hasNvs,scratch);
    remote::saved=loadTank();assert(remote::saved&&notes::writable);
    pond::init(nullptr,ESP.random(),nullptr);
    assert(lan::begin());web::begin();
    // Python 向每条请求附带模拟接口、时钟增量与可用堆，正文可包含任意二进制数据。
    uint32_t args[4];
    while(fread(args,sizeof args,1,stdin)){
        assert(args[0]>0&&args[0]<65536);
        Wire wire;
        wire.input.resize(args[0]);
        assert(fread(&wire.input[0],1,args[0],stdin)==args[0]);
        wire.hotspot=bool(args[1]);delay(args[2]);ESP.heap=args[3];
        lan::tick();weather::tick(false);persistLayout(millis());
        web::server.waiting=&wire;
        web::tick();
        assert(!web::server.hasClient());
        for(auto &p:web::peers)if(p.client.wire==&wire){
            for(int i=0;p.remaining&&i<2048;i++)web::pump();
            assert(!p.remaining);p.drop();p.client.wire=nullptr;
        }
        uint32_t n=uint32_t(wire.output.size());
        assert(n&&fwrite(&n,4,1,stdout)==1&&fwrite(wire.output.data(),1,n,stdout)==n);
        fflush(stdout);
    }
    free(notes::book);
}
