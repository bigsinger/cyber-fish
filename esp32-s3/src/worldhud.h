#pragma once
#include "noteart.h"
#include "batteryart.h"
#include <stddef.h>

// 可选的 HUD1 尾部。没有组件时长度为零。只同步当前可见的字形和时间，
// 不传指针、留言库、时区设置或原始电压。两端都按小端、4 字节边界访问。
namespace worldhud {
struct Packet {
    uint32_t magic;
    int32_t clock;
    uint32_t elapsed,duration;
    int16_t date;
    int8_t weekday,percent;
    uint8_t mask,pos[3],battery,charging,rows,width,height,category,direction,count;
    noteart::Line lines[7];
    uint8_t pad[3];
    noteart::Glyph ink[64];
    unsigned bytes()const{return (offsetof(Packet,ink)+count*sizeof(noteart::Glyph)+3)&~3u;}
};
constexpr unsigned head=offsetof(Packet,ink);
constexpr uint32_t tag=0x31445548;
static_assert(head==56&&sizeof(Packet)==3320,"HUD1 size");
#if defined(WORLDLIVE)
static Packet packet;
static int age;
static bool enabled;
extern "C" __attribute__((export_name("hudAddress"))) void *address(){return &packet;}
extern "C" __attribute__((export_name("hudSet"))) int accept(unsigned size){
    enabled=false;age=0;
    if(!size)return 1;
    const auto &q=packet;
    if(size<head||size>sizeof(Packet)||q.magic!=tag||q.bytes()!=size||q.count>64||
       q.rows>7||q.category>=6||q.direction>3||(q.mask&~5)||q.battery>6||
       q.percent< -1||q.percent>100||q.weekday< -1||q.weekday>6||
       q.clock< -1||q.clock>=86400||q.date< -1||q.date>1231)return 0;
    for(unsigned i=0;i<3;i++)if(q.pos[i]>5)return 0;
    if(q.rows){
        if(!q.duration||q.width>240||q.height>180)return 0;
        for(unsigned i=0;i<q.rows;i++)if(q.lines[i].first>q.lines[i].limit||q.lines[i].limit>q.count)return 0;
        for(unsigned i=0;i<q.count;i++)if(q.ink[i].width>20)return 0;
    }
    enabled=true;return 1;
}
extern "C" __attribute__((export_name("hudTime"))) void step(int dt){age=dt<0?0:dt>1500?1500:dt;}
inline void draw(){
    if(!enabled)return;
    const auto &q=packet;
    if(q.rows){
        noteart::Card c={};
        c.glyphs=q.ink;c.rows=q.rows;c.width=q.width;c.height=q.height;
        c.category=q.category;c.direction=q.direction;c.durationMs=q.duration;
        memcpy(c.lines,q.lines,sizeof c.lines);
        noteart::draw(c,q.elapsed+age);
    }
    if(q.mask&1)widgetart::draw(0,q.pos[0],q.clock,0);
    if(q.mask&4)widgetart::draw(2,q.pos[2],q.date,q.weekday);
    if(q.battery)batteryart::draw(q.battery-1,q.percent,q.charging!=0);
}
#elif defined(CYBERBOX_S3)
// 快照和 HTTP 工作区分开。仅在复制时持锁，绝不在锁内收发网络数据。
static SemaphoreHandle_t lock;
static Packet *latest;
static uint8_t *scratch;
static unsigned capacity,bytes;
static int mode=-1;
inline void begin(char *buffer,size_t length){
    scratch=(uint8_t*)buffer;capacity=length;
    latest=(Packet*)ps_calloc(1,sizeof(Packet));
    if(latest)lock=xSemaphoreCreateMutex();
}
inline void capture(int current){
    if(!lock||!xSemaphoreTake(lock,0))return;
    mode=current;
    int pos=-1;
#ifdef CYBERBOX_SPEAKER
    if(boxPower::enabled)pos=boxPower::position();
#endif
    bool card=notes::playing>=0&&notes::book&&notes::book->card.rows;
    bytes=0;
    if((widgets::config.mask&5)||card||pos>=0){
        auto &q=*latest;
        memset(&q,0,head);
        q.magic=tag;q.mask=widgets::config.mask&5;
        memcpy(q.pos,widgets::config.pos,sizeof q.pos);
        q.clock=int(ascii::timeOfDay);q.date=widgets::date;q.weekday=widgets::weekday;
#ifdef CYBERBOX_SPEAKER
        if(pos>=0){q.battery=pos+1;q.percent=boxPower::percent();q.charging=boxPower::charging();}
#endif
        if(card){
            const auto &c=notes::book->card;
            q.rows=c.rows;q.width=c.width;q.height=c.height;q.category=c.category;q.direction=c.direction;
            q.elapsed=notes::last-notes::started;q.duration=c.durationMs;
            memcpy(q.lines,c.lines,q.rows*sizeof(noteart::Line));
            // 多页提示只同步当前页，原始字形下标可能从上一页之后开始。
            const unsigned first=q.lines[0].first;
            for(unsigned i=0;i<q.rows;i++){
                q.lines[i].first-=first;q.lines[i].limit-=first;
            }
            q.count=q.lines[q.rows-1].limit;
            unsigned n=q.count*sizeof(noteart::Glyph);
            memcpy(q.ink,c.glyphs+first,n);
            memset((uint8_t*)&q+head+n,0,q.bytes()-head-n);
        }
        bytes=q.bytes();
    }
    xSemaphoreGive(lock);
}
inline esp_err_t reply(httpd_req_t *r,uint16_t *body,unsigned n,int current){
    if(!lock||!xSemaphoreTake(lock,pdMS_TO_TICKS(30)))return httpd_resp_send(r,"",0);
    unsigned extra=bytes;
    if(current!=mode||boxdelta::headroom+n+extra>capacity){
        xSemaphoreGive(lock);return httpd_resp_send(r,"",0);
    }
    auto *dst=scratch+boxdelta::headroom;
    if(extra)memcpy(dst+n,latest,extra);
    xSemaphoreGive(lock);
    if(!extra)return boxdelta::reply(r,body,n);
    memmove(dst,body,n);
    return boxdelta::reply(r,(uint16_t*)dst,n+extra);
}
#endif
} // namespace worldhud
