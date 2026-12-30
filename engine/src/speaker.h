#pragma once
#include "sounddata.h"
#include "soundplan.h"
#include "quiet.h"
#include "alarmplan.h"
#include "speakerdriver.h"
#include "soundstore.h"
#include "mp3stream.h"
#include "soundsynth.h"
#include "powerstatus.h"

namespace boxSound {
// 9 号槽重新用于木鱼与寺钟。旧档先移除退役曲目，上传与合成音编号不动。
enum Clip {Firework,Party,Bubbles,Hen,Cat,Dog,Meteor,Christmas,Birthday,Woodbell,Candle,Custom};
static_assert(soundArt::count==Woodbell+4,"check sound IDs");
constexpr unsigned count=Custom+boxFiles::slots, presets=(1u<<Custom)-1;
// 追加三种环境音，保留原有歌单和 20 份私有音频的编号。
enum SceneClip {Birds=count,Grill,Express,SceneEnd};
using Program=Plan<count>;
static Program plan;
static int track=-1,lastKey=-1;
static uint32_t keys,hidden;
static bool timed=false,running=false,preview=false;
#ifdef CYBERBOX_VOICE
static bool dialogue=false;
#endif
static Order<count> order,eventOrder;
static uint8_t sceneHidden;
inline unsigned sceneAvailable(){return 7u&~sceneHidden;}
static boxChime::ScoreBuffer score;
constexpr char key[]="speaker-v1",extraKey[]="alarm-v1";
constexpr char alarmKey[]="alarm-v2";
static alarmPlan::Book alarms;
static alarmPlan::Calendar calendar;
static alarmPlan::Replays replays;
static int ringing=-1;
static uint32_t ringUntil=0;
static unsigned waiting=0;
static bool clockDirty=false;
static int32_t localMinute(){
    const time_t now=time(nullptr);
    return now<1577836800?-1:int32_t(now/60)+widgets::config.offset;
}
inline bool isRinging(){return ringing>=0;}
inline bool saveAlarms(Preferences &store){
    if(!clockDirty)return true;
    if(store.putBytes(alarmKey,&alarms,sizeof(alarms))!=sizeof(alarms))return false;
    clockDirty=false;
    return true;
}
// 盒子开机后按小块准备生日曲。由渲染线程独占进度，限时完成，不阻塞触控及网络。
inline void prepareScores(){
#ifdef ESP_PLATFORM
    if(!plan.enabled&&!alarms.enabled())return;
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
    plan.layers&=sceneAvailable()|8u;
    if(!plan.playlist())plan.timer=false;
    for(auto &e:alarms.rows)if(e.used&&!exists(e.clip)){
        e.enabled=0;e.day=-1;
        e.clip=exists(Candle)?unsigned(Candle):(visible()?unsigned(__builtin_ctz(visible())):unsigned(Candle));
        clockDirty=true;
    }
}
inline uint64_t extra(){
    // 旧键继续保存电量开关和隐藏曲目，并保留首个槽位的兼容信息。
    const auto &a=alarms.rows[0];
    return (1ull<<38)|(uint64_t(sceneHidden)<<39)|hidden|(uint64_t(boxPower::enabled)<<11)|(uint64_t(a.used&&a.enabled)<<12)|
        (uint64_t(a.minute)<<13)|(uint64_t(a.seconds)<<24)|(uint64_t(a.clip)<<33);
}
inline void restore(Preferences &store,bool valid){
    if(!boxFiles::mount())Serial.println("Sound library unavailable");
    sceneHidden=0;plan.layers=0;plan.mask=presets;
    alarms=alarmPlan::Book{};calendar=alarmPlan::Calendar{};
    replays=alarmPlan::Replays{};
    ringing=-1;waiting=0;clockDirty=false;
    if(valid){
        plan.restore(store.getULong64(key,plan.pack()),millis());
        uint64_t v=store.getULong64(extraKey,0);
        unsigned minute=(v>>13)&2047,seconds=(v>>24)&511,id=(v>>33)&31;
        if(!(v>>42)&&minute<1440&&seconds&&seconds<=300&&id<count){
            sceneHidden=(v>>39)&7;
            hidden=v&presets;boxPower::enabled=(v>>11)&1;
            // 已经设过的旧闹钟仍按每天响，出厂未启用的 07:00 不占用列表。
            auto &a=alarms.rows[0];
            a.enabled=(v>>12)&1;a.minute=minute;a.seconds=seconds;a.clip=id;
            a.used=a.enabled||minute!=420||seconds!=30||id!=Candle;
            if(a.used)a.repeat=alarmPlan::Daily;
            if(!(v&(1ull<<38))){
                plan.mask&=~(1u<<Woodbell);hidden&=~(1u<<Woodbell);
                if(id==Woodbell){a.enabled=0;a.clip=Candle;}
            }
        }
        alarmPlan::Book saved;
        if(store.getBytesLength(alarmKey)==sizeof(saved)&&
           store.getBytes(alarmKey,&saved,sizeof(saved))==sizeof(saved)&&saved.valid())alarms=saved;
        else clockDirty=alarms.rows[0].used;
    }
    clean();
    if(plan.enabled&&!speakerDriver::enable())plan.update(Enable,0,millis());
}
inline bool persist(Preferences &store){
    const uint64_t v=plan.pack(),a=extra();
    return saveAlarms(store)&&
           (store.getULong64(key,0)==v||store.putULong64(key,v)==sizeof(v))&&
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
inline bool start(unsigned id,bool byTimer,unsigned ringSeconds=0,bool audition=false){
    const bool ring=ringSeconds!=0;
#ifdef CYBERBOX_VOICE
    if(!ring&&dialogue)return false;
#endif
    if(ring?quiet::state.blockAlarm:quiet::state.mute)return false;
#ifdef CYBER_NATIVE_PACKS
    if(id==SceneEnd&&!ring){
        if((!plan.enabled&&!audition)||isRinging()||!packages::playLocal(byTimer))return false;
        preview=false;return true;
    }
#endif
    const bool scene=id>=count&&id<SceneEnd&&!ring&&(sceneAvailable()&(1u<<(id-count)));
    if((!scene&&!exists(id))||(!ring&&((!plan.enabled&&!audition)||isRinging())))return false;
    if(ring&&!speakerDriver::enable())return false;
    unsigned duration=ringSeconds*16000u,nativeRate=0;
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
        samples=reinterpret_cast<const uint8_t*>(&e);
        if(boxFiles::isMp3(e)){
            boxMp3::Info info;
            if(!boxMp3::inspect(nullptr,&e,e.bytes,info)||!boxMp3::prepare())return false;
            frames=info.samples;nativeRate=info.rate;reader=boxMp3::sample;
            duration=ringSeconds*nativeRate;
        }else{frames=e.bytes;reader=customSample;}
    }
    if(!speakerDriver::play(samples,frames,plan.volume,reader,duration,nativeRate))return false;
    track=id;timed=byTimer;preview=false;
    return true;
}
inline void cancelAlarms(unsigned mask){
    waiting&=~mask;
    replays.cancel(mask);
}
inline void stop(bool cancelQueue=true){
    if(isRinging()){
        if(cancelQueue)cancelAlarms(replays.group[ringing]);
        else if(replays.played[ringing]>=alarmPlan::maxRings)cancelAlarms(1u<<ringing);
    }
    if(isRinging()||running||speakerDriver::playing())plan.start=millis();
    running=false;
    ringing=-1;track=-1;timed=preview=false;
    if(plan.enabled)speakerDriver::stop();else speakerDriver::disable();
}
inline bool press(unsigned pin){
    lastKey=pin;keys++;
    if(!isRinging()&&!running&&!speakerDriver::playing()){
        // 间歇时也可按键取消最近一轮。正在试听普通音频时，按键只停试听。
        const unsigned mask=replays.nearestGroup(millis());
        if(!mask)return false;
        cancelAlarms(mask);return true;
    }
    if(timed&&plan.timer&&!plan.minutes){plan.timer=false;changed();}
    stop();return true;
}
inline void resetOrder(int anchor=-1){
    order.reset(plan,plan.shuffle?esp_random():0,anchor);
    eventOrder.reset(plan,plan.shuffle?esp_random():0);
}
inline bool step(bool forward){
    if(!plan.enabled||!plan.playlist()||isRinging())return false;
    if(order.mask!=plan.playlist()||order.shuffle!=plan.shuffle)resetOrder(track);
    int id=order.step(forward);
    if(id<0||!start(id,false)){running=false;return false;}
    plan.start=millis();
    return true;
}
inline bool alarmCommand(unsigned slot,uint32_t word,uint32_t rev){
    if(slot>=alarmPlan::limit||rev!=alarms.rev)return false;
    auto &old=alarms.rows[slot];
    if(word==alarmPlan::dismiss){
        if(!old.used||!replays.played[slot])return false;
        if(ringing==int(slot))stop(false);
        cancelAlarms(1u<<slot);
        return true;
    }
    alarmPlan::Entry e;
    if(word){
        e=alarmPlan::Entry::unpack(word);
        if(!e.valid()||e.pack()!=word||!exists(e.clip))return false;
        if(old.used&&old.pack()==word)return true;
        if(old.used&&e.enabled==old.enabled&&e.minute==old.minute&&e.repeat==old.repeat)e.day=old.day;
        else e.arm(localMinute());
    }else if(!old.used)return false;
    if(ringing==int(slot))stop(false);
    cancelAlarms(1u<<slot);
    old=e;alarms.bump();clockDirty=true;
    changed();return true;
}
inline void changeList(){
    resetOrder(track);
    if(running){
        if(!plan.playlist())stop();
        else if(track>=0&&order.cursor<0)step(true);
    }else if(timed&&order.cursor<0)stop();
}
inline void setLayers(unsigned value){
    if(plan.layers==value)return;
    plan.layers=value;
    if(!plan.playlist())plan.timer=false;
    changeList();changed();
}
inline void localSelection(bool on){setLayers((plan.layers&7u)|(on?8u:0u));}
// 试播与歌单分离，不修改引用、轮播、游标、音量或闹钟。结束后只释放临时启用的输出。
inline void endPreview(){
    preview=false;track=-1;timed=false;
    if(!plan.enabled)speakerDriver::disable();
}
inline bool command(unsigned op,unsigned value){
    if(op==19||op==20){
        if(value>SceneEnd||isRinging())return false;
        if(op==20){
            if(preview&&track==int(value)){speakerDriver::stop();endPreview();}
            return true;
        }
        if(!plan.volume||quiet::state.mute)return false;
#ifdef CYBERBOX_VOICE
        if(dialogue)return false;
#endif
        if(!plan.enabled&&!speakerDriver::enable())return false;
        if(preview){speakerDriver::stop();track=-1;preview=false;}
        const bool ok=start(value,false,0,true);
        if(ok)preview=true;
        else if(!plan.enabled)speakerDriver::disable();
        return ok;
    }
    if(op==18){
        if(value&~sceneAvailable())return false;
        setLayers((plan.layers&8u)|value);return true;
    }
    if(op==16){
        if(value>1||isRinging())return false;
        if(!value){stop();return true;}
        if(!plan.enabled||!plan.playlist())return false;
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
    if(op==Stop){
        if(value)return false;
        if(!isRinging()&&plan.timer){plan.timer=false;changed();}
        // 网页的停止命令可能刚好在响铃结束后到达。
        if(!isRinging()&&!running&&!speakerDriver::playing()&&replays.scheduled)
            cancelAlarms(replays.nearestGroup(millis()));
        stop();return true;
    }
    if(op>=9){
        switch(op){
        case 9:
            if(value>=count){
                if(value>=SceneEnd||!(sceneAvailable()&(1u<<(value-count))))return false;
                if(track==int(value))stop();
                sceneHidden|=1u<<(value-count);
                setLayers(plan.layers&(sceneAvailable()|8u));break;
            }
            if(!exists(value)||alarms.uses(value))return false;
            if(track==int(value))stop();
            if(value<Custom)hidden|=1u<<value;
            else if(!speakerDriver::releasedFile(reinterpret_cast<const uint8_t*>(&boxFiles::entry(value-Custom)))||
                    !boxFiles::removeFile(value-Custom))return false;
            clean();resetOrder(track);
            if(!plan.playlist()&&running)stop();
            break;
        case 10:
            if(value>=count&&value<SceneEnd){sceneHidden&=~(1u<<(value-count));break;}
            if(value>=Custom)return false;
            hidden&=~(1u<<value);break;
        case 11:if(value>1)return false;boxPower::enabled=value;break;
        // 旧版控制台只修改原闹钟所在的第一格。
        case 12:case 13:case 14:case 15:{
            auto e=alarms.rows[0];
            if(op==12){if(value>1)return false;e.enabled=value;}
            if(op==13){if(value>=1440)return false;e.minute=value;}
            if(op==14){if(!value||value>300)return false;e.seconds=value;}
            if(op==15){if(!exists(value))return false;e.clip=value;}
            return alarmCommand(0,e.pack(),alarms.rev);
        }
        default:return false;
        }
        changed();return true;
    }
    if(op==Mask&&(value&~visible()))return false;
    Program next=plan;
    if(!next.update(op,value,millis()))return false;
    // 音量属于全局。0% 保留播放位置、闹钟和定时规则，仅将两种输出通路的增益降为零。
    if(op==Volume&&next.volume!=plan.volume)speakerDriver::setVolume(next.volume);
    if(op==Enable){
        if(value&&!speakerDriver::enable())return false;
        if(!value&&!isRinging()){speakerDriver::disable();track=-1;timed=running=preview=false;}
    }
    if(op==Timer&&next.timer&&!plan.timer){
        next.start=millis()-next.minutes*60000u; // 首次开启立即开始。
        resetOrder();
    }
    const bool reset=next.mask!=plan.mask||next.shuffle!=plan.shuffle;
    if(plan.timer&&!next.timer&&timed){speakerDriver::stop();timed=false;}
    if(next.pack()!=plan.pack())changed();
    plan=next;
    if(reset)changeList();
    return true;
}
// 上传只修改全局音库。各玩法独立引用，不改变任何播放列表。
inline int uploadStep(){return boxFiles::step();}
inline void tick(uint32_t now){
    prepareScores();
    if(calendar.update(localMinute())){
        bool modified=false;
        unsigned due=calendar.due(alarms,modified);
        if(modified)clockDirty=true;
        if(due&&!quiet::state.blockAlarm){
            replays.begin(due);
            waiting|=due;
        }
    }
    unsigned dueAgain=0;
    if(quiet::state.blockAlarm){
        if(isRinging())stop(false);
        if(waiting||replays.scheduled)cancelAlarms((1u<<alarmPlan::limit)-1);
    }else{
        dueAgain=replays.due(now);
        waiting|=dueAgain;
    }
    if(isRinging()){
        if(speakerDriver::playing()&&int32_t(now-ringUntil)<0)return;
        stop(false);
    }
    if(quiet::state.mute&&(running||speakerDriver::playing()))stop(false);
    // 首响优先于重响。同一分钟的闹钟按槽号依次播放，按停止会取消同一轮。
    while(waiting){
        unsigned slot=__builtin_ctz(waiting);
        for(unsigned i=slot+1;i<alarmPlan::limit&&replays.played[slot];++i)
            if((waiting&(1u<<i))&&replays.played[i]<replays.played[slot])slot=i;
        waiting&=~(1u<<slot);
        const auto &a=alarms.rows[slot];
        running=false;plan.start=now;
        if(start(a.clip,false,a.seconds)){
            replays.started(slot,now,(dueAgain&(1u<<slot))!=0);
            ringing=int(slot);ringUntil=now+a.seconds*1000u;
            return;
        }
        cancelAlarms(1u<<slot);
    }
    if(quiet::state.mute){plan.start=now;return;}
#ifdef CYBERBOX_VOICE
    // 对话暂时独占输出设备，不能把让出喇叭误认为零间隔歌单播放失败。
    if(dialogue)return;
#endif
    // 以 DMA 播放完成为起点计算间隔。0 分钟时，同一轮主循环即可续播。
    if(speakerDriver::playing())return;
    if(preview)endPreview();
    if(track>=0){
        track=-1;timed=false;plan.start=now;
        if(speakerDriver::failed()){running=false;return;}
    }
    if(!plan.enabled||(!running&&!plan.timer)||plan.wait(now,running))return;
    if(running){
        if(!step(true))running=false;
    }else{
        // 与手动轮播共用顺序及洗牌游标，上一条/下一条与当前实际播放同步。
        if(order.mask!=plan.playlist()||order.shuffle!=plan.shuffle)resetOrder(plan.last);
        const int id=order.step(true);
        if(id>=0&&start(id,true))plan.last=id;
        else if(!plan.minutes){plan.timer=false;changed();} // 损坏音频不得逐帧重试
        plan.start=now;
    }
}

// 仅供成功的人为互动调用。自动效果与控制台轮播都不会调用这里。
inline void manualEvent(){
#ifdef CYBERBOX_VOICE
    if(dialogue)return;
#endif
    if(!plan.enabled||!plan.linked||!plan.playlist()||running||isRinging()||
       quiet::state.mute||speakerDriver::playing())return;
    const int id=eventOrder.step(true);
    if(id>=0)start(unsigned(id),false);
}

struct Status {
    uint32_t wait,mask,hidden,available,total,free,keys,mp3;
    int16_t mv;
    int8_t level,lastKey,playing;
    uint16_t minutes;
    uint8_t volume;
    bool enabled,timer,shuffle,linked,error,power,synced,running,preview;
    uint8_t scoreReady,sceneMask,sceneHidden;
    alarmPlan::Book clocks;
    uint8_t played[alarmPlan::limit],retryMinutes[alarmPlan::limit];
    int16_t year;
    int8_t active;
    struct CustomStatus {char name[64];unsigned bytes;} user[boxFiles::slots];
};
inline void capture(Status &s){
    s.sceneMask=plan.layers&7;s.sceneHidden=sceneHidden;
    s.wait=plan.wait(millis(),running);s.mask=plan.mask;s.minutes=plan.minutes;s.volume=plan.volume;
    s.scoreReady=score.ready(Candle)?1:0;
    s.running=running;s.enabled=plan.enabled;s.timer=plan.timer;s.shuffle=plan.shuffle;s.linked=plan.linked;
    s.playing=speakerDriver::playing()?track:-1;s.preview=preview&&s.playing>=0;s.error=speakerDriver::failed();
    s.clocks=alarms;s.synced=localMinute()>=0;s.year=calendar.year;s.active=ringing;
    const uint32_t now=millis();
    for(unsigned i=0;i<alarmPlan::limit;++i){
        s.played[i]=replays.played[i];s.retryMinutes[i]=replays.minutes(i,now);
    }
    s.power=boxPower::enabled;s.level=boxPower::percent();s.mv=boxPower::millivolts();
    s.lastKey=lastKey;s.keys=keys;s.hidden=hidden;s.available=visible();
    s.total=boxFiles::ready?boxFiles::pages*boxFiles::page:0;
    s.free=boxFiles::available();s.mp3=0;
    for(unsigned i=0;i<boxFiles::slots;i++)if(exists(Custom+i)){
        const auto &e=boxFiles::entry(i);
        if(boxFiles::isMp3(e))s.mp3|=1u<<(Custom+i);
        memcpy(s.user[i].name,e.name,64);s.user[i].bytes=e.bytes;
    }
}
template<class Json> void json(Json &j,const Status &s){
    j.append("\"sound\":{\"enabled\":%d,\"timer\":%d,\"minutes\":%u,\"volume\":%u,\"mask\":%u,"
             "\"shuffle\":%d,\"linked\":%d,\"playing\":%d,\"wait\":%u,\"error\":%d,",
             s.enabled,s.timer,unsigned(s.minutes),unsigned(s.volume),unsigned(s.mask),
             s.shuffle,s.linked,int(s.playing),unsigned(s.wait),s.error);
    j.append("\"preview\":%d,",s.preview);
    j.append("\"running\":%d,\"mp3\":%u,\"mp3Frames\":%u,\"mp3Rate\":%u,",
             s.running,unsigned(s.mp3),unsigned(boxMp3::decodedFrames),unsigned(boxMp3::decodedRate));
#ifdef ESP_PLATFORM
    j.append("\"maxBlockUs\":%u,\"scoreReady\":%u,",unsigned(speakerDriver::detail::maxInterval),unsigned(s.scoreReady));
#endif
    j.append("\"hidden\":%u,\"free\":%u,\"total\":%u,\"lastKey\":%d,\"keys\":%u,",
             unsigned(s.hidden),unsigned(s.free),unsigned(s.total),s.lastKey,unsigned(s.keys));
    j.append("\"power\":{\"enabled\":%d,\"percent\":%d,\"mv\":%d},",s.power,s.level,s.mv);
    const auto &a=s.clocks.rows[0];
    j.append("\"alarm\":{\"enabled\":%d,\"minute\":%u,\"seconds\":%u,\"clip\":%u,\"ringing\":%d,\"synced\":%d,"
             "\"active\":%d,\"limit\":%u,\"rev\":%u,\"year\":%d,\"firstYear\":%d,\"lastYear\":%d},\"alarms\":[",
             int(s.clocks.enabled()),unsigned(a.minute),unsigned(a.seconds),unsigned(a.clip),s.active>=0,s.synced,
             int(s.active),alarmPlan::limit,unsigned(s.clocks.rev),int(s.year),workdays::firstYear,workdays::lastYear);
    bool comma=false;
    for(unsigned i=0;i<alarmPlan::limit;i++){
        const auto &e=s.clocks.rows[i];
        if(!e.used)continue;
        j.append("%s{\"id\":%u,\"minute\":%u,\"repeat\":%u,\"seconds\":%u,\"clip\":%u,\"enabled\":%u",
                 comma?",":"",i,unsigned(e.minute),unsigned(e.repeat),unsigned(e.seconds),unsigned(e.clip),unsigned(e.enabled));
        if(s.played[i])j.append(",\"played\":%u,\"retryMinutes\":%u",unsigned(s.played[i]),unsigned(s.retryMinutes[i]));
        j.append("}");
        comma=true;
    }
    j.append("],");
    j.append("\"sceneMask\":%u,\"sceneHidden\":%u,",unsigned(s.sceneMask),unsigned(s.sceneHidden));
    constexpr unsigned len=SceneEnd;
    j.append("\"names\":[");
    for(unsigned i=0;i<len;i++){
        if(i)j.append(",");
        if(i<=Woodbell)j.string(soundArt::clips[i].name);
        else if(i<Custom)j.string(i==Candle?"生日快乐":"");
        else if(i>=count)j.string(soundArt::clips[Woodbell+1+i-count].name);
        else j.string((s.available&(1u<<i))?s.user[i-Custom].name:"");
    }
    j.append("],\"bytes\":[");
    for(unsigned i=0;i<len;i++){
        unsigned size=i<=Woodbell?soundArt::clips[i].frames*sizeof(int16_t):
            i>=count?soundArt::clips[Woodbell+1+i-count].frames*sizeof(int16_t):
            (i>=Custom&&(s.available&(1u<<i)))?s.user[i-Custom].bytes:0;
        j.append("%s%u",i?",":"",size);
    }
    j.append("]},");
}
} // namespace boxSound
