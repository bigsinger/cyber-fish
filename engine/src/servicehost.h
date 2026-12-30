#pragma once
// 服务启停统一在主循环执行。HTTP 只提交意图，避免和 Lua、按键或播放并发拆卸。
namespace services {
static bool closing=false;
static void set(unsigned id,bool value){
    if(!mapped[id]||!hasNvs||enabled(id)==value)return;
    if(id==1){
        if(value&&!boxRadio::idle())return;
        boxRadio::init(prefs,value);
        on[1].store(value);
        return;
    }
    if(value){
        if(closing)return;
        boxVoice::init(prefs,true);
        if(!boxVoice::guard||!speakerDriver::detail::line)return;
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
    if(available)for(unsigned i=0;i<2;i++)if(bank.autostart(i))set(i,true);
}
static void poll(){
    uint32_t at=restartAt.load();
    if(at&&int32_t(millis()-at)>=0){
        if(hasNvs)boxgame::savePackages(prefs,millis(),true);
        ESP.restart();
    }
    if(closing){
        boxVoice::Lock lock;
        if(!boxVoice::running){
            free(voicecommands::book);voicecommands::book=nullptr;
            free(voicecommands::catalog);voicecommands::catalog=nullptr;
            closing=false;
        }
    }
    int cmd=change.load();
    if(cmd){
        unsigned id=unsigned(abs(cmd)-1);
        set(id,cmd>0);
        change.store(0);
    }
}
}
