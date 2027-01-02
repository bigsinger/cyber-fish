#pragma once
// 服务启停统一在主循环执行。HTTP 只提交意图，避免和 Lua、按键或播放并发拆卸。
namespace services {
static bool calendarTick(uint32_t now){
    Tick timing(2);
    return boxCalendar::tick(now);
}
// 解码器由主循环准备。停止电台时仍可能有本地 MP3、闹铃或正在淡出的最后一块。
// 只有网络生产者和 I²S 读者都交回所有权，才能拆下共享工作区。空闲电台无需预分配。
static void reclaimDecoder(){
    if(!boxMp3::work||boxRadio::running.load()||boxRadio::pending.load())return;
    using namespace speakerDriver::detail;
    boxMp3::Decoder *old=nullptr;
    portENTER_CRITICAL(&mux);
    if(!current.data&&!reading){old=boxMp3::work;boxMp3::work=nullptr;}
    portEXIT_CRITICAL(&mux);
    if(old)free(old);
}
static void set(unsigned id,bool value){
    if(!mapped[id]||!bank.installed(id)||!hasNvs||enabled(id)==value)return;
    meter::Scope switching(id);
    if(value)meter::reset(id);
    if(id==3){
        if(value&&(tasks[3].load()||!speechBridge::valid()))return;
        on[3].store(value);
        if(!value)speechBridge::cancel();
        return;
    }
    if(id==2){
        bool ok=boxCalendar::init(value);
        if(ok){
            const int bytes=sizeof(boxCalendar::Table);
            meter::psram(id,value?bytes:-bytes);
            on[id].store(value);
        }
        return;
    }
    if(id==1){
        if(value&&!boxRadio::idle())return;
        boxRadio::init(prefs,value);
        on[1].store(value);
        return;
    }
    if(value){
        if(closing)return;
        boxVoice::init(prefs,true);
        if(!boxVoice::guard||!speakerDriver::detail::line||!voicecommands::book||!voicecommands::catalog)return;
        meter::psram(id,sizeof(*voicecommands::book)+sizeof(*voicecommands::catalog));
        scene3::voiceSay=boxVoice::say;
        scene3::voiceReady=boxVoice::canSay;
        on[0].store(true);
    }else{
        on[0].store(false);
        scene3::voiceSay=nullptr;
        scene3::voiceReady=nullptr;
        boxVoice::interrupt();
        boxVoice::touched();
        boxVoice::powerOff.store(false);
        boxSound::dialogue=false;
        closing=true;
    }
}
static void begin(){
    if(available)for(unsigned i=0;i<servicebank::slots;i++)if(bank.autostart(i))set(i,true);
}
static void poll(){
    meter::poll(millis());
    reclaimDecoder();
    if(closing&&!tasks[0].load()&&speakerDriver::networkStopped()){
        bool done=false;
        {
            boxVoice::Lock lock;
            if(!boxVoice::running){
                meter::psram(0,-int(sizeof(*voicecommands::book)+sizeof(*voicecommands::catalog)));
                free(voicecommands::book);voicecommands::book=nullptr;
                free(voicecommands::catalog);voicecommands::catalog=nullptr;
                done=true;
            }
        }
        if(done)closing.store(false);
    }
    int cmd=change.load();
    if(cmd){
        unsigned id=unsigned(abs(cmd)-1);
        set(id,cmd>0);
        change.store(0);
    }
}
}
