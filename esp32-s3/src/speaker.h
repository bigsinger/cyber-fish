#pragma once
#include "sounddata.h"
#include "soundplan.h"
#include "speakerdriver.h"

namespace boxSound {
using Program=Plan<soundArt::count>;
static Program plan;
static int track=-1;
static bool timed=false;
constexpr char key[]="speaker-v1";
enum Clip { Firework, Party, Bubbles, Hen, Cat, Dog, Meteor, Christmas, Birthday };
static_assert(soundArt::count==Birthday+1,"check sound event IDs");

inline void restore(Preferences &store,bool valid){
    if(valid)plan.restore(store.getULong64(key,plan.pack()),millis());
    if(plan.enabled&&!speakerDriver::enable())plan.update(Enable,0,millis());
}

inline bool persist(Preferences &store){
    uint64_t v=plan.pack();
    return store.getULong64(key,Program().pack())==v || store.putULong64(key,v)==sizeof(v);
}

inline bool start(unsigned id,bool byTimer){
    if(!plan.enabled||id>=soundArt::count)return false;
    const auto &clip=soundArt::clips[id];
    if(!speakerDriver::play(soundArt::data+clip.offset,clip.bytes,plan.volume))return false;
    track=id;timed=byTimer;
    return true;
}

// 试听可打断上一条。定时等待空闲，互动只在空闲时响应，不打断已有语音。
inline bool command(unsigned op,unsigned value){
    if(op==Play)return start(value,false);
    if(op==Stop){
        if(value)return false;
        speakerDriver::stop();track=-1;
        return true;
    }
    Program next=plan;
    if(!next.update(op,value,millis()))return false;
    if(op==Enable){
        if(value&&!speakerDriver::enable())return false;
        if(!value){speakerDriver::disable();track=-1;}
    }
    if(op==Volume)speakerDriver::setVolume(value);
    if((op==Timer||op==Mask) && plan.timer && !next.timer && timed) speakerDriver::stop();
    if(next.pack()!=plan.pack())changed();
    plan=next;
    return true;
}

inline void tick(uint32_t now){
    if(!plan.enabled||!plan.timer||plan.wait(now)||speakerDriver::playing())return;
    int id=plan.next(now,plan.shuffle?esp_random():0);
    if(id>=0)start(id,true);
}

inline void event(unsigned id){
    if(plan.linked&&!speakerDriver::playing())start(id,false);
}

// 仅响应用户成功触发的动作。后台自动换景、自动烟花等不能触发连续外放。
inline void game(unsigned op){
    if(!plan.linked)return;
    if(op==14){event(Firework);return;}
    if(op!=6&&op!=7)return;
    if(op==7 && boxgame::flashAt==boxgame::t() && boxgame::lit>=0){
        if(unsigned(boxgame::lit)>=boxgame::firstCake)event(Party);
        else if(boxgame::lit==0)event(Christmas);
        return;
    }
    constexpr unsigned clips[]={Bubbles,Firework,Hen,Cat,Dog,Meteor};
    if(boxgame::data.mode<sizeof(clips)/sizeof(clips[0]))event(clips[boxgame::data.mode]);
}

struct Status {
    uint32_t wait;
    uint16_t minutes,mask;
    uint8_t volume;
    int8_t playing;
    bool enabled,timer,shuffle,linked,error;
};
inline Status status(){
    return {plan.wait(millis()),plan.minutes,plan.mask,plan.volume,
            int8_t(speakerDriver::playing()?track:-1),plan.enabled,plan.timer,
            plan.shuffle,plan.linked,speakerDriver::failed()};
}
template<class Json> void json(Json &j,const Status &s){
    j.append("\"sound\":{\"enabled\":%d,\"timer\":%d,\"minutes\":%u,\"volume\":%u,\"mask\":%u,"
             "\"shuffle\":%d,\"linked\":%d,\"playing\":%d,\"wait\":%u,\"error\":%d,\"names\":[",
             s.enabled,s.timer,unsigned(s.minutes),unsigned(s.volume),unsigned(s.mask),
             s.shuffle,s.linked,int(s.playing),unsigned(s.wait),s.error);
    for(unsigned i=0;i<soundArt::count;i++){
        if(i)j.append(",");
        j.string(soundArt::clips[i].name);
    }
    j.append("]},");
}
} // namespace boxSound
