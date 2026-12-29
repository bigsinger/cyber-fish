#pragma once
#include "swim.h"
#include <stddef.h>

// 只传绘制要用的字段，不传指针、随机数、家庭网络、经纬度、宠物名或仓库。
// 两端均为小端。保留旧协议的前九个位置，S3 其余位姿和末尾的字形均按需发送。
namespace motion {
struct Swimmer {
    uint32_t id;
    float x,y,length,yaw,pitch,phase,bite,reaction;
    uint8_t kind,color,hunger,reserved;
};
struct Pellet {float x,y,delay;};
struct Sample {
    uint8_t scene,style,count,version;
    uint32_t stamp;
    int32_t action,biting,design,sleepy;
    float seconds,showcase,airTail,whale,shake,sleep;
    float actionTime,reelT,hookX,hookY,castX,topY;
    float drawX,drawY,resultX,resultTime;
    uint8_t mirror,brightness,aerator,flags;
    int32_t timeOfDay,date,weekday,reservedInfo[2]; // 保持已发布的 v1 位置包偏移
    uint8_t mask,pos[3];
    Swimmer fish[care::tankLimit];
    Pellet food[12];
    pond::Burst wake[10];
    float schoolX,schoolY,schoolPhase,schoolLength;
    int32_t schoolKind,schoolDir,schoolCount;
    int32_t meeting;
    float age,pairX,pairY;
    uint32_t elapsed,duration;
    uint8_t glyphCount,rows,width,height,category,direction;
    noteart::Line lines[7];
    noteart::Glyph ink[64];
    size_t bytes()const{return offsetof(Sample,ink)+glyphCount*sizeof(noteart::Glyph);}
#ifdef CARE_ELEMENTS
    size_t gap()const{return (care::tankLimit-(count>9?count:9))*sizeof(Swimmer);}
    // 9 个或更少的包与 v1 逐字节兼容。24 个满选时无字形包 1419 字节。
    size_t pack(){
        auto *tail=reinterpret_cast<uint8_t*>(this)+offsetof(Sample,food);
        const size_t length=bytes(),skip=gap();
        if(skip)memmove(tail-skip,tail,length-offsetof(Sample,food));
        return length-skip;
    }
    bool unpack(const Sample &wire,unsigned &length){
        if(length<4||length>sizeof(Sample)||wire.count>care::tankLimit)return false;
        const size_t skip=wire.gap();
        if(length+skip<offsetof(Sample,ink)||length+skip>sizeof(Sample))return false;
        const size_t first=offsetof(Sample,food)-skip;
        // 保留输入区的原始数据，供截图或更改预览分辨率后重新绘制。
        memcpy(this,&wire,first);
        memcpy(reinterpret_cast<uint8_t*>(this)+offsetof(Sample,food),
               reinterpret_cast<const uint8_t*>(&wire)+first,length-first);
        length+=skip;
        return true;
    }
#endif
};
constexpr int header=offsetof(Sample,ink);
static_assert(sizeof(Swimmer)==40 && sizeof(pond::Burst)==12 &&
              header-(care::tankLimit-9)*sizeof(Swimmer)<1024,"motion packet");
inline size_t capture(Sample& d,uint32_t now){
    using namespace pond;
    memset(&d,0,header);
    d.scene=scene;d.style=style;d.count=care::data.count;d.version=1;d.stamp=now;
    d.action=action;d.biting=biting;d.design=ascii::design;d.sleepy=ascii::sleepy;
    d.seconds=seconds;d.showcase=showcase;d.airTail=airTail;
    d.whale=ascii::whale;d.shake=ascii::shake;d.sleep=ascii::sleep;
    d.actionTime=actionTime;d.reelT=reelT;d.hookX=hookX;d.hookY=hookY;d.castX=castX;d.topY=topY;
    d.drawX=fight.drawX;d.drawY=fight.drawY;d.resultX=fight.resultX;d.resultTime=fight.resultTime;
    d.mirror=mirror;d.brightness=brightness;d.aerator=care::data.aerator;
    d.flags=(fight.land?1:0)|(fight.resolved?2:0)|(school.near?4:0);
    d.timeOfDay=int(ascii::timeOfDay);d.date=widgets::date;d.weekday=widgets::weekday;
    d.reservedInfo[1]=-1; // 旧版预览协议的未采样占位
    d.mask=widgets::config.mask&widgets::available;memcpy(d.pos,widgets::config.pos,3);
    for(int i=0;i<d.count;++i){
        const auto &b=group[i];
        const auto &p=care::data.tank[i];
        d.fish[i]={b.id,b.x,b.y,b.length,b.yaw,b.pitch,b.phase,b.bite,b.reaction,
                   uint8_t(b.kind),uint8_t(p.color),uint8_t(p.hunger),0};
    }
#ifndef FISH_C3
    // 复用前九个槽位中的保留字节，每 8 条占 1 字节。
    for(int i=0;i<d.count;++i)if(group[i].turningLeft)
        d.fish[2+i/8].reserved|=uint8_t(1u<<(i%8));
#endif
    // 前两个保留字节携带特效剩余时间，单位 25 ms，与缸中数量无关。
    d.fish[0].reserved=effectTick(heartsLeft);
    d.fish[1].reserved=effectTick(treasureLeft);
    for(unsigned i=0;i<12;++i){
        const auto &p=food[i];
        d.food[i]={p.x,p.y,p.active?p.delay:-1.f};
    }
    memcpy(d.wake,wake,sizeof(wake));
    d.schoolX=school.x;d.schoolY=school.y;d.schoolPhase=school.phase;d.schoolLength=school.length;
    d.schoolKind=school.kind;d.schoolDir=school.dir;d.schoolCount=school.count;
    d.meeting=pair.type;d.age=pair.age;d.pairX=pair.x;d.pairY=pair.y;
    if(notes::playing>=0&&notes::book->card.rows){
        const auto &c=notes::book->card;
        d.elapsed=notes::last-notes::started;d.duration=c.durationMs;
        d.rows=c.rows;d.width=c.width;d.height=c.height;d.category=c.category;d.direction=c.direction;
        memcpy(d.lines,c.lines,sizeof(d.lines));
        d.glyphCount=c.lines[c.rows-1].limit;
        memcpy(d.ink,c.glyphs,d.glyphCount*sizeof(noteart::Glyph));
    }
#ifdef CARE_ELEMENTS
    return d.pack();
#else
    return d.bytes();
#endif
}
} // namespace motion
