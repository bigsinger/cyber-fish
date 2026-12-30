// run.py 插入联网状态机与 /network 处理函数，模拟路由器、NVS 与 Web 请求。
#include <cassert>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <string>
#include "access.h"

static uint32_t now=100,seed=0x003e;
static uint32_t millis(){return now;}
static uint32_t esp_random(){return seed;}
static struct {uint64_t getEfuseMac(){return 0xe90000000000ull;}} ESP;
static struct {operator bool(){return false;}void println(const char*){}} Serial;
struct Preferences {
    bool saved=false;
    uint16_t suffix=0;
    std::string home;
    bool begin(const char *name,bool){return !strcmp(name,"lagoonNet");}
    bool isKey(const char *key){return !strcmp(key,"apSuffix")?saved:!home.empty();}
    uint16_t getUShort(const char *key){assert(isKey(key));return suffix;}
    void putUShort(const char *key,uint16_t s){assert(!strcmp(key,"apSuffix")&&!saved);saved=true;suffix=s;}
    size_t getBytesLength(const char*){return home.size();}
    size_t getBytes(const char*,void *out,size_t n){assert(n==home.size());memcpy(out,home.data(),n);return n;}
    size_t putBytes(const char *key,const void *p,size_t n){assert(!strcmp(key,"home"));home.assign((const char*)p,n);return n;}
    void remove(const char *key){assert(!strcmp(key,"home"));home.clear();}
};
struct String:std::string {
    explicit String(const char *p):std::string(p){}
    void toCharArray(char *out,size_t n)const{assert(n>size());strcpy(out,c_str());}
};
struct IPAddress {
    uint32_t v=0;
    IPAddress()=default;
    IPAddress(uint32_t a,uint32_t b,uint32_t c,uint32_t d):v(a|(b<<8)|(c<<16)|(d<<24)){}
    uint8_t operator[](unsigned i)const{return uint8_t(v>>(8*i));}
    operator uint32_t()const{return v;}
    String toString()const{return String("192.168.1.9");}
};
enum {WIFI_STA=1,WIFI_AP_STA=3,WIFI_POWER_11dBm=11,WIFI_SCAN_RUNNING=-1,WL_CONNECTED=7,pdTRUE=1};
static struct Radio {
    int active=0,starts=0,attempts=0;
    IPAddress ip;
    bool fail=false;
    std::string name;
    void setHostname(const char*){}
    void persistent(bool){}
    void setAutoReconnect(bool){}
    void setSleep(bool){}
    bool setTxPower(int){return true;}
    bool mode(int n){active=n;return true;}
    int channel(){return 11;}
    bool softAP(const char *ap,const char *pw,int ch,int,int){
        assert(ch==(ip?channel():6));
        assert(active==WIFI_AP_STA&& !strcmp(pw,lagoon_ap::password));
        starts++;name=ap;return !fail;
    }
    bool softAPConfig(IPAddress,IPAddress,IPAddress){return true;}
    IPAddress softAPIP(){return IPAddress(192,168,4,1);}
    void disconnect(bool,bool){ip={};}
    void begin(const char*,const char*){attempts++;}
    int status(){return ip?WL_CONNECTED:0;}
    IPAddress localIP(){return ip;}
    void scanDelete(){}
    int scanNetworks(bool,bool,bool,int){return WIFI_SCAN_RUNNING;}
    int scanComplete(){return 3;}
    String SSID(int i){return String(i?"home":name.c_str());}
} WiFi;
static struct {
    bool up=false;
    bool begin(const char*){return up=true;}
    void end(){up=false;}
    void addService(const char*,const char*,int){}
} MDNS;
using QueueHandle_t=std::string*;
static std::string slot;
static QueueHandle_t xQueueCreate(int,size_t){return &slot;}
template<class T> bool xQueueReceive(QueueHandle_t q,T *p,int){
    if(q->empty())return false;
    assert(q->size()==sizeof(T));memcpy(p,q->data(),q->size());q->clear();return true;
}
template<class T> bool xQueueSend(QueueHandle_t q,const T *p,int){
    if(!q->empty())return false;
    q->assign((const char*)p,sizeof(*p));return true;
}
// INSERT_LAN

struct httpd_req_t {const char *body;bool direct,allowed,local;};
namespace lan {
static bool localRequest(httpd_req_t *r){return r->local;}
static bool setupLink(httpd_req_t *r){return r->direct&&apActive;}
}
using esp_err_t=int;
struct State {lan::Network network;int scan;};
static struct {struct {State state;}http;} workspace,*work=&workspace;
static bool catalogBusy(){return false;}
static bool permitted(httpd_req_t *r){return r->allowed;}
static int fail(httpd_req_t*,const char *status,const char*){return std::atoi(status);}
static bool readBody(httpd_req_t *r,char *p,size_t n){assert(strlen(r->body)<n);strcpy(p,r->body);return true;}
static int snapshots,ACCEPT=200;
static bool xQueuePeek(int,State*,int){return true;}
static int json(httpd_req_t*,State&,int result){return result;}
// INSERT_CONFIGURE

static void post(const char *body,bool direct=false,int result=200,bool allowed=true,bool local=true){
    httpd_req_t req={body,direct,allowed,local};
    assert(configure(&req)==result);lan::tick();
}
static void waitMs(uint32_t ms){now+=ms;lan::tick();}
static void connect(){
    WiFi.ip=IPAddress(192,168,1,9);waitMs(250);
    assert(lan::current.ip==WiFi.ip&&MDNS.up);
}
int main(){
    using namespace lan;
    assert(begin()&&apActive&&WiFi.name=="CyberBox/E93E");
    assert(!strcmp(localName,"lagoon-e93e.local"));
    seed=0;identity();assert(WiFi.name==apName);
    post("scan",true);waitMs(250);assert(nearbyCount==1&&!strcmp(nearby[0],"home"));
    post("CyberBox/E93E\nabcdefgh",true,400);
    post("home\nabcdefgh",true);waitMs(500);connect();
    assert(store.home.size()==sizeof(Profile));
    waitMs(7999);assert(apActive);waitMs(1);assert(!apActive&&WiFi.active==WIFI_STA);

    // 模拟重启，路由器可用时不广播热点。局域网只允许开启临时热点，不能读取或修改网络。
    now=100;WiFi=Radio{};current={};profile={};checkAt=0;stopDiscovery();
    assert(begin()&&!apActive&&WiFi.active==WIFI_STA);
    waitMs(500);connect();waitMs(60000);assert(!apActive&&!WiFi.starts);
    post("offline",false,403);post("scan",false,403);post("home\n12345678",false,403);
    post("setup",false,401,false);post("setup",false,403,true,false);assert(!apActive);
    post("setup");assert(apActive&&current.ip&&MDNS.up);
    waitMs(299999);assert(apActive);waitMs(1);assert(!apActive&&current.ip&&MDNS.up);

    // 短时断网直接恢复，超时与恢复重连跨越 millis() 回卷。
    WiFi.ip={};waitMs(250);assert(!MDNS.up);waitMs(1200);connect();
    assert(!apActive);
    now=UINT32_MAX-1000;checkAt=now;WiFi.ip={};tick();
    waitMs(1200);waitMs(19250);assert(!apActive);
    WiFi.fail=true;waitMs(250);assert(current.phase==RETRY&&!apActive&&WiFi.active==WIFI_STA);
    WiFi.fail=false;waitMs(5000);assert(apActive);
    waitMs(25000);connect();waitMs(8000);assert(!apActive);
    post("setup");post("offline",true);
    assert(apActive&&!current.ip&&!MDNS.up&&store.home.empty()&&store.saved);
    waitMs(300001);assert(apActive);
    post("home\nabcdefgh",true);waitMs(500);
    WiFi.ip=IPAddress(192,168,4,6);waitMs(250);assert(current.phase==CONFLICT&&apActive);
    // 已保存网络在启动时不可用：整个首次尝试期间不发热点，超时后允许重配。
    now=100;WiFi=Radio{};current={};profile={};checkAt=showUntil=0;wantAP=apActive=false;
    Profile home={"home","abcdefgh"};store.putBytes("home",&home,sizeof(home));store.saved=false;seed=0xe90b;
    assert(begin()&&std::string(apName)=="CyberBox/000B");
    reveal();assert(!showUntil);
    waitMs(500);waitMs(19250);assert(!apActive&&WiFi.starts==0);
    waitMs(250);assert(apActive&&current.phase==RETRY);
    puts("Wi-Fi: stable suffix, STA-only boot, pairing, setup access, reconnect and rollover OK");
}
