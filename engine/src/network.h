#pragma once
#if defined(FISH_8266)
#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>
#else
#include <WiFi.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <lwip/sockets.h>
#include <esp_http_server.h>
#endif
#include "access.h"

// Station and setup network share one radio. Never wait for DHCP in setup()
// or while the animation owns a frame. Credentials cross the queue once.
namespace lan {
#if defined(FISH_8266)
static const char hostname[]="lagoon-8266";
static const char localName[]="lagoon-8266.local";
#elif defined(FISH_C3)
static const char hostname[]="lagoon-c3";
static const char localName[]="lagoon-c3.local";
#else
static const char hostname[]="lagoon-ab4c";
static const char localName[]="lagoon-ab4c.local";
#endif
static const IPAddress ap(192,168,4,1);
struct Profile { char ssid[33],key[65]; };
struct Network { uint32_t ip; int phase; };
enum Phase { IDLE, JOINING, READY, RETRY, CONFLICT, VOLATILE_ONLY };
static Network current={0,IDLE};
static Profile profile={};
static Preferences store;
#ifdef FISH_8266
static bool pending=false;
static Profile queued;
inline bool request(const Profile &p){
    if(pending)return false;
    queued=p;pending=true;return true;
}
#else
static QueueHandle_t changes;
#endif
static bool storage=false,dirty=false,mdns=false,joining=false;
static uint32_t nextTry,checkAt,deadline,showUntil;
static char label[16];
static char pin[7];
static bool locked=false,scanning=false;
static uint32_t pinUntil=0;
static char nearby[12][33];
static int nearbyCount=0;
static int scanStatus=0;
static void reveal(){
    if(locked)pinUntil=millis()+12000;
    if(current.ip)showUntil=millis()+(locked?24000:12000);
}

static bool valid(const Profile &p){
    size_t n=strnlen(p.ssid,sizeof(p.ssid)),k=strnlen(p.key,sizeof(p.key));
    if(!n||n>32||k<8||k>64||!strcmp(p.ssid,lagoon_ap::name))return false;
    if(k==64)for(size_t i=0;i<k;i++)if(!isxdigit((unsigned char)p.key[i]))return false;
    return true;
}
static bool begin(){
    snprintf(pin,sizeof(pin),"%06u",unsigned(esp_random()%1000000));
    reveal();
#if defined(FISH_8266)
    WiFi.persistent(false);
    WiFi.hostname(hostname);
#else
    changes=xQueueCreate(1,sizeof(Profile));
    if(!changes)return false;
    WiFi.persistent(false);
    WiFi.setHostname(hostname);
#endif
    WiFi.setAutoReconnect(false); // explicit bounded attempts below
    if(!WiFi.mode(WIFI_AP_STA) ||
       !WiFi.softAP(lagoon_ap::name,lagoon_ap::password,6,0,4) ||
       !WiFi.softAPConfig(ap,ap,IPAddress(255,255,255,0)) || WiFi.softAPIP()!=ap)return false;
    // 桌面鱼缸外接电源。缩短小包等待时间，避免错过连续位置更新。
    // 持续预览和同时联网时曾记录过欠压复位。保留硬件保护，限制无线发射峰值。
    // 此设置同时作用于直连热点和家庭网络，不改变路由器或其他设备。
#ifdef FISH_8266
    WiFi.setSleepMode(WIFI_NONE_SLEEP);
#else
    if(!WiFi.setTxPower(WIFI_POWER_11dBm)&&Serial)Serial.println("WiFi power setting unavailable");
    WiFi.setSleep(false);
#endif
    storage=store.begin("lagoonNet",false);
    if(storage && store.getBytesLength("home")==sizeof(profile) &&
       store.getBytes("home",&profile,sizeof(profile))==sizeof(profile) && valid(profile)){
        current.phase=JOINING;
        nextTry=millis()+500;
    }else profile=Profile{};
    return true;
}
static void tick(){
    uint32_t now=millis();
#ifdef FISH_8266
    if(mdns)MDNS.update();
    if(pending){
        Profile in=queued;queued={};pending=false;
#else
    if(!changes)return;
    Profile in;
    if(xQueueReceive(changes,&in,0)==pdTRUE){
#endif
        if(!in.ssid[0] && in.key[0]=='s'){
            if(!joining && !scanning){
                WiFi.scanDelete();
#ifdef FISH_8266
                scanning=WiFi.scanNetworks(true,false)==WIFI_SCAN_RUNNING;
#else
                scanning=WiFi.scanNetworks(true,false,false,160)==WIFI_SCAN_RUNNING;
#endif
                scanStatus=scanning?1:3;
            }else if(!scanning)scanStatus=3;
            return;
        }
        WiFi.disconnect(false,false);
        if(!in.ssid[0]){
            if(storage && store.isKey("home"))store.remove("home");
            current={0,IDLE};profile={};dirty=joining=false;return;
        }
        profile=in;in=Profile{};dirty=true;joining=false;
        current={0,JOINING};nextTry=now+500;checkAt=now;
    }
    if(scanning){
        int n=WiFi.scanComplete();
        if(n==WIFI_SCAN_RUNNING)return;
        nearbyCount=0;
        for(int i=0;i<n&&nearbyCount<12;i++){
            String name=WiFi.SSID(i);
            if(!name.length()||name.length()>32||name==lagoon_ap::name)continue;
            bool duplicate=false;
            for(int j=0;j<nearbyCount;j++)if(name==nearby[j])duplicate=true;
            if(!duplicate)name.toCharArray(nearby[nearbyCount++],33);
        }
        scanStatus=n<0?3:2;scanning=false;
        WiFi.scanDelete();
    }
    if(!profile.ssid[0] || int32_t(now-checkAt)<0)return;
    checkAt=now+250;
    if(!joining && !current.ip){
        if(current.phase==CONFLICT||int32_t(now-nextTry)<0)return;
        joining=true;deadline=now+19500;
        if(current.phase!=RETRY)current.phase=JOINING;
        WiFi.begin(profile.ssid,profile.key);
        return;
    }
    IPAddress ip=WiFi.localIP();
    if(WiFi.status()==WL_CONNECTED && uint32_t(ip)){
        if(current.ip==uint32_t(ip))return;
        if(ip[0]==ap[0]&&ip[1]==ap[1]&&ip[2]==ap[2]){
            current={0,CONFLICT};joining=false;
            WiFi.disconnect(false,false);
            return;
        }
        joining=false;
        current={uint32_t(ip),READY};
        if(dirty){
            if(!storage || store.putBytes("home",&profile,sizeof(profile))!=sizeof(profile))
                current.phase=VOLATILE_ONLY;
            dirty=false;
        }
        if(!mdns && MDNS.begin(hostname)){
            mdns=true;MDNS.addService("http","tcp",80);
        }
        snprintf(label,sizeof(label),"%s",ip.toString().c_str());
        showUntil=now+(pinUntil?24000:12000);
        return;
    }
    if(current.ip){
        current={0,JOINING};joining=false;nextTry=now+1200;
    }else if(joining && int32_t(now-deadline)>=0){
        WiFi.disconnect(false,false);
        joining=false;current.phase=RETRY;nextTry=now+30000;
    }
}
#ifndef FISH_8266
// IDF can return an IPv4 socket or an IPv4-mapped IPv6 socket.
static uint32_t socketIp(httpd_req_t *r,bool peer){
    int fd=httpd_req_to_sockfd(r);
    sockaddr_storage address={};socklen_t len=sizeof(address);
    sockaddr *p=(sockaddr*)&address;
    if((peer?getpeername(fd,p,&len):getsockname(fd,p,&len))!=0)return 0;
    if(p->sa_family==AF_INET)return ((sockaddr_in*)p)->sin_addr.s_addr;
#if LWIP_IPV6
    if(p->sa_family==AF_INET6){
        const uint8_t *b=((sockaddr_in6*)p)->sin6_addr.s6_addr;
        if(b[10]==255 && b[11]==255){uint32_t ip;memcpy(&ip,b+12,4);return ip;}
    }
#endif
    return 0;
}
static bool setupLink(httpd_req_t *r){
    if(socketIp(r,false)!=uint32_t(ap))return false;
    IPAddress peer(socketIp(r,true));
    return peer[0]==ap[0] && peer[1]==ap[1] && peer[2]==ap[2];
}
static bool localRequest(httpd_req_t *r){
    char marker[8],host[48],origin[64];
    if(httpd_req_get_hdr_value_str(r,"X-Lagoon",marker,sizeof(marker))!=ESP_OK ||
       strcmp(marker,"1") || httpd_req_get_hdr_value_str(r,"Host",host,sizeof(host))!=ESP_OK)return false;
    if(httpd_req_get_hdr_value_len(r,"Origin") &&
       (httpd_req_get_hdr_value_str(r,"Origin",origin,sizeof(origin))!=ESP_OK ||
       strncasecmp(origin,"http://",7) || strcasecmp(origin+7,host)))return false;
    char *port=strchr(host,':');
    if(port){if(strcmp(port,":80"))return false;*port=0;}
    uint32_t local=socketIp(r,false);
    return local && (!strcmp(host,IPAddress(local).toString().c_str()) ||
                     !strcasecmp(host,localName));
}
#endif
// Small transient LAN address on the TFT, rendered in the same back buffer.
static void overlay(){
    if(pinUntil && int32_t(millis()-pinUntil)>=0)pinUntil=0;
    if(showUntil && int32_t(millis()-showUntil)>=0)showUntil=0;
    bool code=locked && pinUntil;
    if(!code && (!current.ip||!showUntil))return;
    char prompt[16];snprintf(prompt,sizeof(prompt),"PIN %s",pin);
    const char *text=code?prompt:label;
    static GFXcanvas1 glyphs(96,8);
    if(!glyphs.getBuffer())return;
    glyphs.fillScreen(0);glyphs.setTextColor(1);glyphs.setCursor(0,0);glyphs.print(text);
    int width=strlen(text)*6, left=(W-width*2)/2;
    for(int y=0;y<26;y++)for(int x=-12;x<width*2+12;x++){
        if((y==0||y==25) && (x<-9||x>=width*2+9))continue;
        bool lit=x>=0&&x<2*width&&y>=6&&y<22&&glyphs.getPixel(x/2,(y-6)/2);
        blend(left+x,205+y,lit?0xf7ff:0x0126,lit?255:224);
    }
}
} // namespace lan
