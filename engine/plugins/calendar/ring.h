#pragma once
// 主循环调用。用户的 alarm-v2 存档和音频互斥仍由声音宿主管理。
static CAL_API bool alarm(unsigned slot,uint32_t word,uint32_t rev){
    using namespace boxSound;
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
static CAL_API bool tick(uint32_t now){
    using namespace boxSound;
    const auto local=localMinute();
    const bool updated=calendar.update(local);
    const bool refreshed=advance(local);
    if(updated||refreshed){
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
        if(speakerDriver::playing()&&int32_t(now-ringUntil)<0)return true;
        stop(false);
    }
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
            return true;
        }
        cancelAlarms(1u<<slot);
    }
    notify(now);
    return false;
}
