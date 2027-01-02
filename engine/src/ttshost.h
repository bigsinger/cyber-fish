#pragma once
// 专用提供者只接触 UTF-8、工作内存与 PCM，不能留住宿主或任务的指针。
// 所有插件入口都在工作线程执行。写入新包前与普通原生插件共用退出栅栏。
namespace speechBridge {
static constexpr unsigned slot=3,stack=16384;
static const TtsProvider &provider=*reinterpret_cast<const TtsProvider*>(0x3c000000u+servicebank::address(slot));
static bool valid(){
    if(!services::bank.installed(slot))return false;
    const auto entry=(uintptr_t)provider.render;
    constexpr auto base=0x42000000u+servicebank::address(slot);
    return provider.magic==CB_TTS_TAG&&provider.rate>=8000&&provider.rate<=32000&&
        provider.scratchBytes<=3*1024*1024&&provider.maxSamples>0&&provider.maxSamples<=480000&&
        entry>=base+64&&entry<base+services::bank.size(slot);
}
static bool available(){return services::enabled(slot);}
static bool busy(){return services::tasks[slot].load()!=0;}
static std::atomic<int> result{0}; // 1 正在合成或播放
static std::atomic<unsigned> duration{0},samples{0},peak{0},runs{0},phase{0},lastYield{0};
static std::atomic<bool> interrupted{false};
static char text[181];
static bool ringing;
static std::atomic<unsigned> gain{0};
static int poll(){return result.load();}
static unsigned metric(unsigned k){
    return k==0?phase.load():k==1?duration.load():k==2?samples.load():k==3?peak.load():runs.load();
}
static int checkpoint(){
    if(interrupted.load()||!available())return 0;
    unsigned now=millis();
    if(now-lastYield.load()>=30){lastYield=now;vTaskDelay(1);}
    return 1;
}
static int sample(const uint8_t *buf,uint32_t at){
    return reinterpret_cast<const int16_t*>(buf)[at];
}
static void worker(void *){
    services::meter::Scope usage(slot,stack);
    const TtsHost host={CB_TTS_TAG,checkpoint,expf,logf,sinf,sqrtf};
    const uint32_t start=millis();
    const unsigned len=provider.scratchBytes,limit=provider.maxSamples;
    unsigned status=0;
    int16_t *pcm=(int16_t*)ps_malloc(limit*2);
    void *mem=ps_malloc(len);
    const unsigned allocated=(pcm?limit*2:0)+(mem?len:0);
    services::meter::psram(slot,allocated);
    int n=0;
    lastYield=start;
    if(mem&&pcm&&checkpoint())n=provider.render(&host,text,mem,len,pcm,limit);
    duration=millis()-start;
    if(mem){free(mem);services::meter::psram(slot,-(int)len);}
    if(n>0&&unsigned(n)<=limit&&checkpoint()){
        unsigned top=0;
        for(int i=0;i<n;i++){unsigned v=abs((int)pcm[i]);if(v>top)top=v;}
        peak=top;samples=n;
        auto *data=(const uint8_t*)pcm;
        if(top>0&&checkpoint()&&!speakerDriver::playing()&&
           speakerDriver::play(data,n,gain.load(),sample,n,provider.rate)){
            phase=2;
            while(speakerDriver::detail::snapshot().data==data){
                if(interrupted.load()||!available()){speakerDriver::stop();break;}
                vTaskDelay(pdMS_TO_TICKS(10));
            }
            // 停止后 DMA 可能还在淡出，读者放开前绝不释放。
            while(!speakerDriver::releasedFile(data))vTaskDelay(1);
            if(!speakerDriver::failed())status=1;
        }
    }
    if(pcm){free(pcm);services::meter::psram(slot,-int(limit*2));}
    phase=0;
    result=interrupted.load()?-2:status?0:-1;
    runs.fetch_add(1);
    usage.leave();
    services::departed(slot);
}
static void cancel(){if(busy())interrupted=true;}
static bool request(const char *input,bool alarm){
    if(!available()||busy()||!input||!*input||strlen(input)>180||
       (alarm?quiet::state.blockAlarm:quiet::state.mute)||boxVoice::powerOff.load())return false;
    if(!alarm&&(boxSound::isRinging()||boxSound::running||speakerDriver::playing()||
       (services::radio()&&boxRadio::busy())||(services::voice()&&boxVoice::active())))return false;
    if(alarm&&services::radio()&&boxRadio::busy())boxRadio::stop();
    if(!speakerDriver::enable())return false;
    strcpy(text,input);ringing=alarm;gain=boxSound::plan.volume;
    interrupted=false;result=1;phase=1;duration=0;samples=0;peak=0;
    services::tasks[slot].fetch_add(1);
    if(xTaskCreatePinnedToCore(worker,"cb-tts",stack,nullptr,1,nullptr,0)==pdPASS)return true;
    services::tasks[slot].fetch_sub(1);result=-1;phase=0;return false;
}
static void pump(){
    if(busy()){
        if((ringing?quiet::state.blockAlarm:quiet::state.mute)||boxVoice::powerOff.load()||
           (!ringing&&boxSound::isRinging()))cancel();
        gain=boxSound::plan.volume;
    }
    if(mail.load()==2){
        int rc=0;
        if(!strcmp(inbox,"stop")){
            if(ringing&&busy()&&boxSound::isRinging())boxSound::stop();
            cancel();rc=1;
        }else if(!strncmp(inbox,"say\n",4))rc=request(inbox+4,false)?1:-1;
        reply.store(rc);mail.store(3);
    }
}
}
