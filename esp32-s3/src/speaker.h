#pragma once
#include "sounddata.h"
#include "soundplan.h"
#include "quiet.h"
#include "speakerdriver.h"
#include "soundstore.h"
#include "soundsynth.h"
#include "powerstatus.h"

namespace boxSound {
// 9 号槽重新用于木鱼与寺钟。旧档先移除退役曲目，上传与合成音编号不动。
enum Clip {Firework,Party,Bubbles,Hen,Cat,Dog,Meteor,Christmas,Birthday,Woodbell,Candle,Custom};
static_assert(soundArt::count==Woodbell+4,"check sound IDs");
constexpr unsigned count=Custom+boxFiles::slots, presets=(1u<<Custom)-1;
// 三种环境短音只配合互动，避开既有歌单和 20 份私有音频的编号。
enum SceneClip {Birds=count,Grill,Express,SceneEnd};
using Program=Plan<count>;
static Program plan;
static int track=-1,lastKey=-1;
static uint32_t keys,hidden;
static bool timed=false,running=false;
static Order<count> order;
static boxChime::ScoreBuffer score;
constexpr char key[]="speaker-v1",extraKey[]="alarm-v1";
struct Alarm {
    unsigned minute=420,seconds=30,clip=Candle;
    bool enabled=false,ringing=false;
    uint32_t until=0;
    int32_t last=-1;
    int32_t localMinute()const{
        time_t now=time(nullptr);
        return now<1577836800?-1:int32_t(now/60)+widgets::config.offset;
    }
    void reset(){last=localMinute();}
    bool due(){
        int32_t now=localMinute();
        if(!enabled||now<0||now==last||unsigned(now%1440)!=minute)return false;
        last=now;return true;
    }
};
static Alarm alarm;
// 盒子开机后按小块准备生日曲。由渲染线程独占进度，限时完成，不阻塞触控及网络。
inline void prepareScores(){
#ifdef ESP_PLATFORM
    if(!plan.enabled&&!alarm.enabled)return;
    static bool done=false;
    if(done||(hidden&(1u<<Candle)))return;
    constexpr unsigned id=Candle;
    auto &c=score;
    if(!c.pcm){
        c.pcm=static_cast<int16_t*>(ps_malloc(boxChime::size(id)*sizeof(int16_t)));
        if(!c.pcm){done=true;return;} // 内存不足时仍可边播边算。
    }
    uint32_t t=uint32_t(esp_timer_get_time());
    do{
        c.append(id,128);
        if(c.ready(id)){done=true;break;}
    }while(uint32_t(esp_timer_get_time())-t<800);
#endif
}
inline unsigned visible(){return (presets&~hidden)|(boxFiles::ready?boxFiles::present<<Custom:0u);}
inline bool exists(unsigned i){return i<count&&(visible()&(1u<<i));}
inline void clean(){
    plan.mask&=visible();
    if(!plan.mask)plan.timer=false;
    if(!exists(alarm.clip)){
        alarm.enabled=false;
        alarm.clip=exists(Candle)?Candle:(visible()?unsigned(__builtin_ctz(visible())):Candle);
    }
}
inline uint64_t extra(){
    return (1ull<<38)|hidden|(uint64_t(boxPower::enabled)<<11)|(uint64_t(alarm.enabled)<<12)|
        (uint64_t(alarm.minute)<<13)|(uint64_t(alarm.seconds)<<24)|(uint64_t(alarm.clip)<<33);
}
inline void restore(Preferences &store,bool valid){
    if(!boxFiles::mount())Serial.println("Sound library unavailable");
    plan.mask=presets;
    if(valid){
        plan.restore(store.getULong64(key,plan.pack()),millis());
        uint64_t v=store.getULong64(extraKey,extra());
        unsigned minute=(v>>13)&2047,seconds=(v>>24)&511,id=(v>>33)&31;
        if(!(v>>39)&&minute<1440&&seconds&&seconds<=300&&id<count){
            hidden=v&presets;boxPower::enabled=(v>>11)&1;
            alarm.enabled=(v>>12)&1;alarm.minute=minute;alarm.seconds=seconds;alarm.clip=id;
            if(!(v&(1ull<<38))){
                plan.mask&=~(1u<<Woodbell);hidden&=~(1u<<Woodbell);
                if(id==Woodbell){alarm.enabled=false;alarm.clip=Candle;}
            }
        }
    }
    clean();
    if(plan.enabled&&!speakerDriver::enable())plan.update(Enable,0,millis());
}
inline bool persist(Preferences &store){
    const uint64_t v=plan.pack(),a=extra();
    return (store.getULong64(key,0)==v||store.putULong64(key,v)==sizeof(v))&&
           (store.getULong64(extraKey,0)==a||store.putULong64(extraKey,a)==sizeof(a));
}
// 预置 WAV 直接读取对齐的有符号样本，上传库仍兼容旧版的 G.711 码字。
inline int presetSample(const uint8_t *p,uint32_t i){
    return reinterpret_cast<const int16_t*>(p)[i];
}
inline int customSample(const uint8_t *p,uint32_t i){
    const auto &e=*reinterpret_cast<const boxFiles::Entry*>(p);
    unsigned k=e.list[i/boxFiles::page];
    if(k>=boxFiles::pages)return 0;
    return speakerDriver::detail::decode(boxFiles::block(k)[i%boxFiles::page]);
}
inline bool start(unsigned id,bool byTimer,bool ring=false){
    if(ring?quiet::state.blockAlarm:quiet::state.mute)return false;
    const bool scene=id>=count&&id<SceneEnd&&!ring;
    if((!scene&&!exists(id))||(!ring&&(!plan.enabled||alarm.ringing)))return false;
    if(ring&&!speakerDriver::enable())return false;
    unsigned duration=ring?alarm.seconds*16000u:0;
    const uint8_t *samples;
    uint32_t frames;
    speakerDriver::Reader reader=nullptr;
    if(id<=Woodbell||scene){
        const auto &clip=soundArt::clips[scene?Woodbell+1+(id-count):id];
        samples=reinterpret_cast<const uint8_t*>(soundArt::data+clip.offset);
        frames=clip.frames;reader=presetSample;
    }else if(id==Candle){
        static const uint8_t song=Candle;
        frames=boxChime::size(id);
        if(auto pcm=score.ready(id)){
            samples=reinterpret_cast<const uint8_t*>(pcm);reader=presetSample;
        }else{
            samples=&song;reader=boxChime::sample;
        }
    }else{
        const auto &e=boxFiles::entry(id-Custom);
        samples=reinterpret_cast<const uint8_t*>(&e);frames=e.bytes;reader=customSample;
    }
    if(!speakerDriver::play(samples,frames,plan.volume,reader,duration))return false;
    track=id;timed=byTimer;
    return true;
}
inline void stop(){
    if(alarm.ringing||running||speakerDriver::playing())plan.start=millis();
    running=false;
    alarm.ringing=false;track=-1;timed=false;
    if(plan.enabled)speakerDriver::stop();else speakerDriver::disable();
}
inline bool press(unsigned pin){
    lastKey=pin;keys++;
    if(!alarm.ringing&&!running&&!speakerDriver::playing())return false;
    stop();return true;
}
inline void resetOrder(int anchor=-1){
    order.reset(plan,plan.shuffle?esp_random():0,anchor);
}
inline bool step(bool forward){
    if(!plan.enabled||!plan.mask||alarm.ringing)return false;
    if(order.mask!=plan.mask||order.shuffle!=plan.shuffle)resetOrder(track);
    int id=order.step(forward);
    if(id<0||!start(id,false)){running=false;return false;}
    plan.start=millis();
    return true;
}
inline bool command(unsigned op,unsigned value){
    if(op==16){
        if(value>1||alarm.ringing)return false;
        if(!value){stop();return true;}
        if(!plan.enabled||!plan.mask)return false;
        resetOrder();
        running=step(true);
        return running;
    }
    if(op==17)return value<=1&&step(value!=0);
    if(op==Play){
        if(!start(value,false))return false;
        if(running)plan.start=millis();
        running=false;resetOrder(track);
        return true;
    }
    if(op==Stop){if(value)return false;stop();return true;}
    if(op>=9){
        switch(op){
        case 9:
            if(!exists(value)||value==alarm.clip)return false;
            if(track==int(value))stop();
            if(value<Custom)hidden|=1u<<value;
            else if(!boxFiles::removeFile(value-Custom))return false;
            clean();resetOrder(track);
            if(!plan.mask&&running)stop();
            break;
        case 10:
            if(value>=Custom)return false;
            hidden&=~(1u<<value);break;
        case 11:if(value>1)return false;boxPower::enabled=value;break;
        case 12:
            if(value>1||(value&&!exists(alarm.clip)))return false;
            if(!value&&alarm.ringing)stop();
            if(value&&!alarm.enabled)alarm.reset();
            alarm.enabled=value;break;
        case 13:
            if(value>=1440)return false;
            if(value!=alarm.minute){alarm.minute=value;alarm.reset();}
            break;
        case 14:if(!value||value>300)return false;alarm.seconds=value;break;
        case 15:if(!exists(value))return false;alarm.clip=value;break;
        default:return false;
        }
        changed();return true;
    }
    if(op==Volume){
        if(!value||value>100)return false;
        plan.volume=value;speakerDriver::setVolume(value);changed();return true;
    }
    if(op==Mask&&(value&~visible()))return false;
    Program next=plan;
    if(!next.update(op,value,millis()))return false;
    if(op==Enable){
        if(value&&!speakerDriver::enable())return false;
        if(!value&&!alarm.ringing){speakerDriver::disable();track=-1;timed=running=false;}
    }
    const bool reset=next.mask!=plan.mask||next.shuffle!=plan.shuffle;
    if(plan.timer&&!next.timer&&timed){speakerDriver::stop();timed=false;}
    if(next.pack()!=plan.pack())changed();
    plan=next;
    if(reset){
        resetOrder(track);
        if(running){
            if(!plan.mask)stop();
            else if(order.cursor<0)step(true);
        }else if(timed&&order.cursor<0)stop();
    }
    return true;
}
inline void tick(uint32_t now){
    prepareScores();
    // 已到点的闹钟一律消费本分钟。免打扰结束时不补响。
    if((alarm.ringing&&quiet::state.blockAlarm)||
       (!alarm.ringing&&quiet::state.mute&&(running||speakerDriver::playing())))stop();
    if(alarm.due()&&!quiet::state.blockAlarm){
        running=false;
        alarm.ringing=start(alarm.clip,false,true);
        alarm.until=now+alarm.seconds*1000u;
        plan.start=now;
    }
    if(alarm.ringing){
        if(!speakerDriver::playing()||int32_t(now-alarm.until)>=0)stop();
        return;
    }
    if(quiet::state.mute){plan.start=now;return;}
    if(running){
        if(!speakerDriver::playing()){
            if(speakerDriver::failed()||!step(true))running=false;
        }
        return;
    }
    if(!plan.enabled||!plan.timer||plan.wait(now)||speakerDriver::playing())return;
    int id=plan.next(now,plan.shuffle?esp_random():0);
    if(id>=0)start(id,true);
}
inline void event(unsigned id){
    if(plan.linked&&!running&&!speakerDriver::playing())start(id,false);
}

// 仅响应用户成功触发的动作。后台自动换景、自动烟花等不能触发连续外放。
inline void game(unsigned op,unsigned action){
    if(!plan.linked)return;
    if(op==14){event(Firework);return;}
    if(op!=6&&op!=7)return;
    if(op==7 && boxgame::flashAt==boxgame::t() && boxgame::lit>=0){
        if(unsigned(boxgame::lit)>=boxgame::firstCake&&boxgame::lit<9)event(Party);
        else if(boxgame::lit>=9&&boxgame::lit<12)event(Bubbles);
        else if(boxgame::lit>=18&&boxgame::lit<21)event(Birds);
        else if(boxgame::lit>=9)event(Meteor);
        else if(boxgame::lit==0)event(Christmas);
        return;
    }
    if(boxgame::data.mode==boxgame::Farm){
        // 播种、浇水、施肥、收获、唤鸡、晴雨、蝴蝶、丰收节。点地块时也按实际动作配音。
        constexpr uint8_t farm[]={Hen,Bubbles,Meteor,Meteor,Hen,Bubbles,Hen,Firework};
        if(action<sizeof(farm))event(farm[action]);
        return;
    }
    if(boxgame::data.mode==boxgame::City){
        event(action==4||action==5?unsigned(Express):action>=6?Bubbles:Meteor);return;
    }
    if(boxgame::data.mode==boxgame::Pets){
        const unsigned set=boxgame::data.game[boxgame::Pets].mask;
        if((set&0x3fc0u)&&(!(set&63u)||action==3||action==5))event(Dog);
        else event((set&63u)?Cat:(set&(1u<<14))?unsigned(Birds):Meteor);
        return;
    }
    constexpr unsigned clips[]={Bubbles,Firework,Hen,Cat,Birds,Meteor,Grill,Meteor,Woodbell};
    if(boxgame::data.mode<sizeof(clips)/sizeof(clips[0]))event(clips[boxgame::data.mode]);
}

struct Status {
    uint32_t wait,mask,hidden,available,total,free,keys;
    int16_t mv;
    int8_t level,lastKey,playing;
    uint16_t minutes;
    uint8_t volume;
    bool enabled,timer,shuffle,linked,error,power,synced,running;
    uint8_t scoreReady;
    Alarm clock;
    struct CustomStatus {char name[64];unsigned bytes;} user[boxFiles::slots];
};
inline void capture(Status &s){
    s.wait=plan.wait(millis());s.mask=plan.mask;s.minutes=plan.minutes;s.volume=plan.volume;
    s.scoreReady=score.ready(Candle)?1:0;
    s.running=running;s.enabled=plan.enabled;s.timer=plan.timer;s.shuffle=plan.shuffle;s.linked=plan.linked;
    s.playing=speakerDriver::playing()?track:-1;s.error=speakerDriver::failed();
    s.clock=alarm;s.synced=alarm.localMinute()>=0;
    s.power=boxPower::enabled;s.level=boxPower::percent();s.mv=boxPower::millivolts();
    s.lastKey=lastKey;s.keys=keys;s.hidden=hidden;s.available=visible();
    s.total=boxFiles::ready?boxFiles::pages*boxFiles::page:0;
    s.free=boxFiles::available();
    for(unsigned i=0;i<boxFiles::slots;i++)if(exists(Custom+i)){
        const auto &e=boxFiles::entry(i);
        memcpy(s.user[i].name,e.name,64);s.user[i].bytes=e.bytes;
    }
}
template<class Json> void json(Json &j,const Status &s){
    j.append("\"sound\":{\"enabled\":%d,\"timer\":%d,\"minutes\":%u,\"volume\":%u,\"mask\":%u,"
             "\"shuffle\":%d,\"linked\":%d,\"playing\":%d,\"wait\":%u,\"error\":%d,",
             s.enabled,s.timer,unsigned(s.minutes),unsigned(s.volume),unsigned(s.mask),
             s.shuffle,s.linked,int(s.playing),unsigned(s.wait),s.error);
    j.append("\"running\":%d,",s.running);
#ifdef ESP_PLATFORM
    j.append("\"maxBlockUs\":%u,\"scoreReady\":%u,",unsigned(speakerDriver::detail::maxInterval),unsigned(s.scoreReady));
#endif
    j.append("\"hidden\":%u,\"free\":%u,\"total\":%u,\"lastKey\":%d,\"keys\":%u,",
             unsigned(s.hidden),unsigned(s.free),unsigned(s.total),s.lastKey,unsigned(s.keys));
    j.append("\"power\":{\"enabled\":%d,\"percent\":%d,\"mv\":%d},",s.power,s.level,s.mv);
    const auto &a=s.clock;
    j.append("\"alarm\":{\"enabled\":%d,\"minute\":%u,\"seconds\":%u,\"clip\":%u,\"ringing\":%d,\"synced\":%d},",
             a.enabled,a.minute,a.seconds,a.clip,a.ringing,s.synced);
    unsigned len=Custom;
    for(unsigned i=Custom;i<count;i++)if(s.available&(1u<<i))len=i+1;
    j.append("\"names\":[");
    for(unsigned i=0;i<len;i++){
        if(i)j.append(",");
        if(i<=Woodbell)j.string(soundArt::clips[i].name);
        else if(i<Custom)j.string(i==Candle?"生日快乐":"");
        else j.string((s.available&(1u<<i))?s.user[i-Custom].name:"");
    }
    j.append("],\"bytes\":[");
    for(unsigned i=0;i<len;i++){
        unsigned size=i<=Woodbell?soundArt::clips[i].frames*sizeof(int16_t):
            (i>=Custom&&(s.available&(1u<<i)))?s.user[i-Custom].bytes:0;
        j.append("%s%u",i?",":"",size);
    }
    j.append("]},");
}
} // namespace boxSound
