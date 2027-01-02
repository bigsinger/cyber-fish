#pragma once
// 主循环调用。用户的 alarm-v2 存档和音频互斥仍由声音宿主管理。
static CAL_API bool alarm(unsigned slot,uint32_t word,uint32_t rev,const char *name=nullptr,
                          const uint32_t *radio=nullptr,const char *speech=nullptr,unsigned days=0){
    using namespace boxSound;
    if(slot>=alarmPlan::limit||rev!=alarms.rev)return false;
    auto &old=alarms.rows[slot];
    auto &label=alarms.names[slot];
    if(name&&(!care::validName(name)||strlen(name)>=sizeof(label)))return false;
    if(word==alarmPlan::dismiss){
        if(!old.used||!replays.played[slot])return false;
        if(ringing==int(slot))stop(false);
        cancelAlarms(1u<<slot);
        return true;
    }
    const uint32_t key=word?(radio?*radio:alarms.radios[slot]):0;
    auto &text=alarms.speech[slot];
    const char *say=word?(speech?speech:text):"";
    if(strlen(say)>alarmPlan::speechLimit||!care::validName(say,alarmPlan::speechLimit)||(*say&&key))return false;
    alarmPlan::Entry e;
    if(word){
        e=alarmPlan::Entry::unpack(word);
        if(days>127||bool(days)!=(e.repeat==alarmPlan::Weekly))return false;
        if(!e.valid()||e.pack()!=word||(e.clip!=alarmPlan::silentClip&&!available(e.clip)))return false;
        if(old.used&&old.pack()==word&&key==alarms.radios[slot]&&alarms.days[slot]==days&&!strcmp(text,say)){
            // 只改备注不取消本轮响铃或延迟重响，不触碰一次性目标日期。
            if(!name||!strcmp(name,label))return true;
            memset(label,0,sizeof(label));strcpy(label,name);
            alarms.bump();clockDirty=true;changed();return true;
        }
        if(old.used&&e.enabled==old.enabled&&e.minute==old.minute&&e.repeat==old.repeat)e.day=old.day;
        else e.arm(localMinute());
    }else if(!old.used)return false;
    if(ringing==int(slot))stop(false);
    cancelAlarms(1u<<slot);
    if(!word||name){
        memset(label,0,sizeof(label));
        if(word)strcpy(label,name);
    }
    if(text!=say){memset(text,0,sizeof text);strcpy(text,say);}
    alarms.days[slot]=word?uint8_t(days):0;
    old=e;alarms.radios[slot]=key;alarms.bump();clockDirty=true;
    changed();return true;
}
#if defined(CYBERBOX_CALENDAR_STREAM) || defined(CYBERBOX_CALENDAR_SPEECH)
// 已选择电台的闹钟即使未另选铃声，也要能在离线时响起。绝不选用其他私人录音。
static bool backupTone(const alarmPlan::Entry &a,unsigned seconds){
    using namespace boxSound;
    if(!seconds)return false;
    if(a.clip!=alarmPlan::silentClip&&available(a.clip)&&start(a.clip,false,seconds))return true;
    for(unsigned i=0;i<Custom;++i){
        const unsigned id=(Woodbell+i)%Custom;
        if(available(id)&&start(id,false,seconds))return true;
    }
    return false;
}
#endif
static CAL_API bool tick(uint32_t now){
    using namespace boxSound;
#ifdef CYBERBOX_CALENDAR_STREAM
    auto &stream=calendarAudio::stream;
#endif
    const auto local=localMinute();
    const bool updated=calendar.update(local);
    const bool refreshed=advance(local);
    if(updated||refreshed){
        bool modified=false;
        unsigned due=calendar.due(alarms,modified);
        if(modified)clockDirty=true;
        if(due&&!quiet::state.blockAlarm){
#ifdef CYBERBOX_CALENDAR_STREAM
            // 新到点的闹钟接管正在收听的电台，含次日同一槽的首响。
            if(stream.active&&stream.alarm&&isRinging())stop();
#endif
            replays.begin(due);
            waiting|=due;
        }
    }
    unsigned dueAgain=0;
    if(quiet::state.blockAlarm){
        if(isRinging())stop();
        if(waiting||replays.scheduled)cancelAlarms((1u<<alarmPlan::limit)-1);
    }else{
        dueAgain=replays.due(now);
        waiting|=dueAgain;
    }
#ifdef CYBERBOX_CALENDAR_SPEECH
    auto &speech=calendarAudio::speech;
    if(speech.active&&speech.alarm){
        const int result=calendarAudio::speechPoll(now);
        if(result==1&&isRinging())return true;
        calendarAudio::cancelSpeech();
        if(isRinging()){
            const auto &a=alarms.rows[ringing];
            if(result==-1&&backupTone(a,a.seconds)){ringUntil=now+a.seconds*1000u;return true;}
            stop(result==-2);
        }
    }
#endif
#ifdef CYBERBOX_CALENDAR_STREAM
    if(stream.active&&stream.alarm){
        // 旧铃声的延迟重响不抢占直播，也不在用户停止后补响。
        if(dueAgain)cancelAlarms(dueAgain);
        const auto result=calendarAudio::poll(now);
        if(result==calendarAudio::Active&&isRinging())return true;
        calendarAudio::cancel();
        if(isRinging()){
            if(result==calendarAudio::Failed){
                // 断流后完整播放备用铃声，从此刻起算下一次重响，避免补响积压。
                const auto &a=alarms.rows[ringing];
                if(replays.played[ringing]<alarmPlan::maxRings){
                    replays.next[ringing]=now+alarmPlan::intervalMs;
                    replays.scheduled|=1u<<ringing;
                }
                if(backupTone(a,a.seconds)){ringUntil=now+a.seconds*1000u;return true;}
            }
            stop(result==calendarAudio::Dismissed);
        }
    }
#endif
    if(isRinging()){
        if(int32_t(now-ringUntil)<0){
            if(silentAlarm())return false; // 不占用扬声器，已有歌单继续运行。
            if(speakerDriver::playing())return true;
        }
        stop(false);
    }
    // 首响优先于重响。同一轮先响限时铃声，最后收听槽号最小的电台。
    while(waiting){
        unsigned slot=__builtin_ctz(waiting);
        auto rank=[](unsigned i){return 2u*replays.played[i]+(alarms.radios[i]?1u:0u);};
        for(unsigned i=slot+1;i<alarmPlan::limit;++i)
            if((waiting&(1u<<i))&&rank(i)<rank(slot))slot=i;
        waiting&=~(1u<<slot);
        const auto &a=alarms.rows[slot];
        const auto ref=alarms.radios[slot];
        const char *text=alarms.speech[slot];
        const bool silent=!ref&&!*text&&a.clip==alarmPlan::silentClip;
        if(!silent){running=false;plan.start=now;}
        bool ready=false;
#ifdef CYBERBOX_CALENDAR_STREAM
        calendarAudio::cancel();
#endif
#ifdef CYBERBOX_CALENDAR_SPEECH
        calendarAudio::cancelSpeech();
        if(*text){
            stopAudio();
            ready=calendarAudio::speak(text,true,slot,now)||backupTone(a,a.seconds);
        }else
#endif
#ifdef CYBERBOX_CALENDAR_STREAM
        if(ref){
            stopAudio();
            ready=calendarAudio::begin(ref,true,slot,a.seconds,now)||backupTone(a,a.seconds);
        }else
#endif
        ready=silent||start(a.clip,false,a.seconds);
        if(ready){
            replays.started(slot,now,(dueAgain&(1u<<slot))!=0);
            ringing=int(slot);ringUntil=now+a.seconds*1000u;
#ifdef CYBERBOX_CALENDAR_STREAM
            if(stream.active&&stream.alarm){
                replays.scheduled&=~(1u<<slot);
                if(waiting)cancelAlarms(waiting);
            }
#endif
            return !silent;
        }
        cancelAlarms(1u<<slot);
    }
    notify(now);
#ifdef CYBERBOX_CALENDAR_SPEECH
    if(speech.active)return true;
#endif
#ifdef CYBERBOX_CALENDAR_STREAM
    if(stream.active)return true;
#endif
    return false;
}

// 屏幕闹钟显示设定的时间，重响时仍能认出是哪一条。沿用渲染线程与黑屏策略。
static bool drawSilentAlarm(uint16_t *pixels){
    using namespace boxSound;
    if(!silentAlarm())return false;
    const unsigned t=alarms.rows[ringing].minute;
    static constexpr uint16_t digits[]={0x7b6f,0x2c97,0x73e7,0x73cf,0x5bc9,0x79cf,0x79ef,0x7249,0x7bef,0x7bcf};
    const unsigned text[]={t/600,t/60%10,t%60/10,t%10};
    const uint16_t gold=0xfdc0;
    for(int y=0;y<29;++y)for(int x=0;x<92;++x){
        const int dx=x-15,dy=y-14,r=dx*dx+dy*dy;
        const bool hand=(!dx&&dy>=-5&&dy<=0)||(!dy&&dx>=0&&dx<=4);
        const bool dial=(r>=50&&r<81)||hand||(y<=7&&r>=100&&r<=144&&dx*dx>=25);
        const bool colon=x>=56&&x<59&&((y>=10&&y<=12)||(y>=16&&y<=18));
        pixels[(12+y)*240+74+x]=dial||colon||y==0?gold:0x08c6;
    }
    for(int i=0;i<4;++i){
        const int x0=31+i*12+(i>=2?8:0);
        for(int y=0;y<15;++y)for(int x=0;x<9;++x)
            if(digits[text[i]]&(1u<<(14-y/3*3-x/3)))pixels[(19+y)*240+74+x0+x]=0xffff;
    }
    return true;
}
