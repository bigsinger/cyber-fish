#pragma once
#include <atomic>
#include "voicemic.h"
#include "voicewake.h"
#include "voicecommands.h"
#include "voicebadge.h"

#include "voicebarge.h"
#include "asr/mn.h"
#include "asr/words.h"
#include "asr/front.h"

// 单任务独占收音与识别，命令只在渲染线程执行。无网络和录音存储。
namespace boxVoice {
enum Phase : unsigned {Idle,Test,Loading,Listening};
enum Command : unsigned {None,Check,Talk,Auto,Selftest};
struct Config {
    uint32_t magic=0x31525341;
    uint16_t idle=60;
    uint8_t enabled=1,wake=1,control=1,follow=6,barge=1;
    char theme[32]={};
};
static constexpr unsigned workerStack=22528;
static constexpr char key[]="asr-local";
static Config cfg;
static char heard[32],lastText[32],selfInput[32],selfText[32];
static std::atomic<unsigned> recognized{0},switched{0},calls{0},stamp{0},minStack{0};
static std::atomic<unsigned> confidence{0},commands{0},invalid{0},listenUntil{0},selfMs{0},selfDone{0},selfConfidence{0};
static std::atomic<bool> muted{false},alarm{false},stop{false},cancel{false};
static std::atomic<bool> detecting{false},standby{false},configured{false};
static SemaphoreHandle_t guard;
struct Lock {
    Lock(){xSemaphoreTake(guard,portMAX_DELAY);}
    ~Lock(){xSemaphoreGive(guard);}
};
static std::atomic<unsigned> state{Idle},pending{None},wakes{0},level{0},peak{0};
static uint32_t changedAt,missedAt;
static bool wasSwitch;
static std::atomic<bool> powerOff{false},radioLive{false};
static uint8_t lastVolume=25;
static bool applyVoice(const voiceintent::Action &action);
static unsigned remaining(){
    const auto end=listenUntil.load();
    int ms=int32_t(end-millis());
    return end&&ms>0?unsigned(ms+999)/1000:0;
}
static std::atomic<const char*> issue{""};
static volatile uint8_t gain;
static bool running=false,dirty=false;

static bool active(){return state.load()!=Idle||pending.load()!=None;}
static bool gated(){return !services::voice()||powerOff.load()||alarm.load()||muted.load();}
static void meter(const int16_t *samples,unsigned size=voiceMic::samples){
    unsigned hi=0;
    for(unsigned i=0;i<size;i++)hi=max(hi,unsigned(abs(int(samples[i]))));
    // 对数标尺，只有数字电平会暴露给控制台。
    unsigned bar=hi<2?0:unsigned(100.f*log2f(float(hi))/15);
    level.store(bar);if(bar>peak.load())peak.store(bar);
}
enum Route : unsigned {Waiting,Pending,Applying,Changed,Rejected,Tuned};
static std::atomic<unsigned> route{Waiting};
static void transcript(const char *text){
    if(cancel.load()||!text||!*text)return;
    {
        Lock lock;
        strcpy(lastText,text);recognized.fetch_add(1);
        if(!cfg.control||!cfg.enabled||cancel.load()||strlen(text)>=sizeof heard)return;
        strcpy(heard,text);
        route.store(Pending);
    }
    // 正常只需要等待一个渲染帧。不持有配置锁，超时则撤销尚未领取的请求。
    for(unsigned i=0;i<150&&route.load()==Pending;++i)delay(4);
    unsigned expected=Pending;
    if(route.compare_exchange_strong(expected,Waiting)){
        Lock lock;memset(heard,0,sizeof heard);
    }
    while(route.load()==Applying)delay(4);
}
static void interrupt(){
    cancel.store(true);
    stop.store(true);
}
static bool interrupted(){return cancel.load()||gated();}
static const char *fail(const char *reason){issue.store(reason);return reason;}
static void levelTest(){
    state.store(Test);
    if(!voiceMic::begin()){fail("麦克风未启动");return;}
    const uint32_t start=millis();
    int16_t samples[voiceMic::samples];
    for(int i=0;services::voice()&&!cancel.load()&&!alarm.load()&&millis()-start<8000;++i){
        if(!voiceMic::read(samples)){fail("麦克风读取失败");break;}
        if(i>=5)meter(samples);
    }
}

// 在锁内快照规则，不持锁调用电台、解析拼音或加载模型。目录变化时重建互动词表。
using List=asrWords::List;
static bool dictionary(List &list){
    struct Snapshot {voiceintent::Book book;voiceintent::Catalog catalog;};
    auto *raw=ps_malloc(sizeof(Snapshot));
    if(!raw)return false;
    std::unique_ptr<Snapshot,decltype(&free)> s(new(raw) Snapshot,free);
    unsigned rev;
    {
        Lock lock;
        if(!voicecommands::book||!voicecommands::catalog)return false;
        s->book=*voicecommands::book;s->catalog=*voicecommands::catalog;
        rev=voicecommands::revision;
    }
    char stations[12][34]={};
    unsigned n=stationLink::names(stations,12);
    list.build(s->book,s->catalog,stations,n,rev);
    commands.store(list.count);
    return list.count!=0;
}
struct Recognizer {
    List *list=nullptr;
    int used=0;
    bool ready(){
        if(!list){
            auto *mem=ps_malloc(sizeof(List));
            if(!mem){fail("指令词表内存不足");return false;}
            list=new(mem)List;
        }else{
            Lock lock;
            if(voicecommands::revision==list->revision){mn::reset();return true;}
        }
        if(!dictionary(*list)){fail("未能生成离线指令表");return false;}
        if(!mn::available()){fail("请先安装离线中文模型");return false;}
        auto before=ESP.getFreePsram();
        if(!mn::init()||!mn::samples()||mn::samples()>1024){
            fail("中文模型启动失败，请检查资源包和剩余内存");return false;
        }
        mn::clear();
        for(unsigned i=0;i<list->count;i++){
            if(!mn::add(i+1,list->items[i].py)){
                fail("离线指令注册失败");return false;
            }
        }
        const bool ok=mn::update();
        invalid.store(mn::invalid());
        if(!ok){fail("模型无法加载词表");return false;}
        auto after=ESP.getFreePsram();
        if(!used){
            used=sizeof(List)+int(before>after?before-after:0);
            services::meter::psram(0,used);
        }
        return true;
    }
    const char *result(int id)const{
        return list&&id>0&&unsigned(id)<=list->count?list->items[id-1].text:nullptr;
    }
    ~Recognizer(){
        mn::end();free(list);
        if(used)services::meter::psram(0,-used);
    }
};
// 只借用可选 TTS 提供者的同步 ABI。样本不交给喇叭、麦克风或指令执行器。
// TTS 临时区释放并离开服务栅栏后，才开始加载识别模型。
static uint32_t lastYield;
static int checkpoint(){
    if(!services::enabled(3)||interrupted())return 0;
    if(millis()-lastYield>=25){lastYield=millis();vTaskDelay(1);}
    return 1;
}
struct Sample {
    int16_t *pcm=nullptr;
    unsigned count=0,rate=0;
    ~Sample(){free(pcm);}
    bool generate(){
        unsigned zero=0;
        if(!services::enabled(3)||!services::tasks[3].compare_exchange_strong(zero,1u))return false;
        if(checkpoint()){
            const auto &p=*reinterpret_cast<const TtsProvider*>(0x3c000000u+servicebank::address(3));
            const TtsHost host={CB_TTS_TAG,checkpoint,expf,logf,sinf,sqrtf};
            const auto limit=p.maxSamples;
            rate=p.rate;
            void *mem=ps_malloc(p.scratchBytes);
            pcm=(int16_t*)ps_malloc(limit*sizeof(*pcm));
            if(mem&&pcm&&checkpoint()){
                const int n=p.render(&host,selfInput,mem,p.scratchBytes,pcm,limit);
                if(n>0&&unsigned(n)<=limit&&checkpoint())count=n;
            }
            free(mem);
        }
        services::tasks[3].fetch_sub(1);
        if(count){
            void *q=heap_caps_realloc(pcm,count*sizeof(*pcm),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
            if(q)pcm=(int16_t*)q;
        }
        return count&&rate;
    }
    int16_t at(unsigned k)const{
        if(k<6400)return 0;
        const unsigned t=(k-6400)*rate,i=t/16000,f=t%16000;
        if(i+1>=count)return 0;
        return int16_t((pcm[i]*int(16000-f)+pcm[i+1]*int(f))/16000);
    }
};
static std::atomic<unsigned> readyMs{0},skipMs{0},endWaitMs{0},lastFeedMs{0},selfTailMs{0},selfSpeechMs{0},selfWorkMs{0};
static void selfTest(){
    Sample sample;
    if(!sample.generate()){fail("自检需先启动空闲的 TTS 服务并留足内存");return;}
    Recognizer rec;
    unsigned prepare=millis();
    if(interrupted()||!rec.ready())return;
    readyMs.store(millis()-prepare);
    alignas(16) int16_t frame[1024];
    const unsigned n=mn::samples(),length=6400+uint64_t(sample.count)*16000/sample.rate+19200;
    // 扫描仅用于确定合成音的尾点和测量。识别器按真实时间逐帧取数，不能提前看未来帧。
    unsigned end=0,first=0,seek=0;
    asrFront::Lead lead;
    bool spoken=false;
    for(unsigned pos=0;pos<length&&!interrupted();pos+=asrFront::unit){
        for(unsigned k=0;k<asrFront::unit;k++)frame[k]=sample.at(pos+k);
        asrFront::Power p(frame);
        if(p.audible())end=pos+asrFront::unit;
        if(!spoken&&lead.open(p)){
            first=pos;spoken=true;seek=asrFront::Lead::skip(pos,n);
        }
        if((pos/320)%32==31)vTaskDelay(1);
    }
    int id=0;unsigned score=0,work=0;
    const unsigned start=millis();
    for(unsigned pos=seek;!id&&pos<length&&!interrupted();pos+=n){
        const unsigned available=max(first+asrFront::unit,pos+n)/16;
        while(!interrupted()&&millis()-start<available)vTaskDelay(1);
        if(interrupted())break;
        for(unsigned k=0;k<n;k++)frame[k]=sample.at(pos+k);
        unsigned t=micros();
        id=mn::feed(frame,n,score);
        work+=unsigned(micros()-t);
        if(!id)vTaskDelay(1);
    }
    const unsigned elapsed=millis()-start;
    Lock lock;
    selfMs.store(elapsed);selfConfidence.store(score);selfWorkMs.store(work/1000);
    selfSpeechMs.store(end>first?(end-first)/16:0);
    selfTailMs.store(elapsed>end/16?elapsed-end/16:0);
    if(const char *text=rec.result(id))strcpy(selfText,text);
    else fail(id== -2?"识别模型自检异常":"合成样本未匹配，请改用词表里的短句");
}
// 只在一句指令期间运行。收音按固定 20 ms 节拍，推理偶发耗时较长也不挤掉 I²S DMA。
// 单生产者、单消费者。只在内存中保存未消费的样本，退出即清零、释放。
static std::atomic<unsigned> fifoPeak{0},overruns{0},mnAudioMs{0},mnRunMs{0};
struct Capture {
    static constexpr unsigned unit=voiceMic::samples,capacity=unit*300,stackBytes=4096;
    int16_t *ring=nullptr;
    std::atomic<unsigned> published{0},taken{0},until{0};
    std::atomic<bool> quit{false},done{true},failed{false};
    bool held=false;
    static void pump(void *arg){
        auto &q=*static_cast<Capture*>(arg);
        services::meter::Scope cost(0,stackBytes);
        unsigned pos=0;
        for(;;){
            if(q.quit.load()||interrupted()||(q.held&&stop.load()))break;
            const unsigned end=q.until.load();
            if(end&&int32_t(millis()-end)>=0)break;
            if(pos-q.taken.load()+unit>capacity){
                q.failed.store(true);overruns.fetch_add(1);break;
            }
            int16_t *p=q.ring+pos%capacity;
            if(!voiceMic::read(p,unit)){q.failed.store(true);break;}
            meter(p,unit);
            pos+=unit;
            q.published.store(pos);
            const unsigned lag=(pos-q.taken.load())/16;
            if(lag>fifoPeak.load())fifoPeak.store(lag);
        }
        cost.leave();
        q.done.store(true);
        services::departed(0);
    }
    bool begin(bool press){
        held=press;
        ring=(int16_t*)ps_malloc(capacity*sizeof(*ring));
        if(!ring){fail("收音缓冲内存不足");return false;}
        services::meter::psram(0,capacity*2);
        if(!voiceMic::begin()){fail("麦克风未启动");return false;}
        // 忽略驱动重装后的直流瞬态。初始化识别模型时就可以开始收音。
        for(int k=0;k<4;k++)if(!voiceMic::read(ring)){fail("麦克风读取失败");return false;}
        fifoPeak.store(0);mnAudioMs.store(0);mnRunMs.store(0);
        done.store(false);
        services::tasks[0].fetch_add(1);
        if(xTaskCreatePinnedToCore(pump,"mn-mic",stackBytes,this,5,nullptr,0)!=pdPASS){
            services::tasks[0].fetch_sub(1);done.store(true);
            fail("收音任务内存不足");return false;
        }
        return true;
    }
    // 采集任务保持原有数据发布顺序。查找起声时只放弃确认过的前导，始终给轻声保留回看窗口。
    bool seek(unsigned frame){
        asrFront::Lead lead;
        unsigned pos=0;
        while(!interrupted()){
            const bool finished=done.load();
            if(published.load()-pos<unit){
                if(finished)return false;
                vTaskDelay(1);continue;
            }
            asrFront::Power block(ring+pos%capacity);
            if(lead.open(block)){
                const unsigned cut=asrFront::Lead::skip(pos,frame);
                taken.store(cut);skipMs.store(cut/16);
                return true;
            }
            pos+=unit;
            // 极轻声的兜底窗口。连续无声时只扫描电平，不持续调用模型。
            if(pos>16000) taken.store(pos-16000);
            if((pos/unit)%32==0)vTaskDelay(1);
        }
        return false;
    }
    unsigned read(int16_t *out,unsigned need){
        const unsigned pos=taken.load();
        while(!done.load()&&published.load()-pos<need&&!interrupted())vTaskDelay(1);
        const unsigned n=min(need,published.load()-pos);
        const unsigned first=min(n,capacity-pos%capacity);
        memcpy(out,ring+pos%capacity,first*2);
        if(first<n)memcpy(out+first,ring,(n-first)*2);
        taken.store(pos+n);
        return n;
    }
    void close(){
        quit.store(true);
        while(!done.load())vTaskDelay(1);
        voiceMic::end();
        if(ring){
            volatile int16_t *p=ring;
            for(unsigned i=0;i<min(capacity,published.load()+unit);i++)p[i]=0;
            free(ring);ring=nullptr;
            services::meter::psram(0,-int(capacity*2));
        }
    }
    ~Capture(){if(ring)close();}
};
// 一次唤醒只驻留一个命令模型。按键释放后送入少量静音，完成尾端判断。
static void session(unsigned op,const Config &c){
    Recognizer rec;
    alignas(16) int16_t buf[1024];
    unsigned seconds=op==Talk?15:6;
    bool held=op==Talk;
    while(seconds&&!interrupted()){
        state.store(Loading);
        const unsigned prepare=millis();
        Capture input;
        if(!input.begin(held)||interrupted()||!rec.ready()||interrupted())break;
        const unsigned n=mn::samples(),deadline=millis()+1000*seconds;
        input.until.store(deadline);
        readyMs.store(millis()-prepare);skipMs.store(0);endWaitMs.store(0);
        listenUntil.store(held?0:deadline);state.store(Listening);
        if(!input.seek(n)){if(input.failed.load())fail("收音中断，请重试");listenUntil.store(0);break;}
        unsigned score=0,tail=0,audio=0;
        uint64_t work=0;
        int id=0;
        // 收满后停止采集。已有样本允许处理到尾，避免按键松开截断最后几个字。
        while(!interrupted()&&int32_t(millis()-deadline)<4000){
            const unsigned got=input.read(buf,n);
            if(input.failed.load()){fail("收音中断，请重试");break;}
            if(got<n){
                if(tail>=9600)break;
                memset(buf+got,0,(n-got)*sizeof(*buf));tail+=n-got;
                if(held||!remaining()){state.store(Loading);listenUntil.store(0);}
            }
            if(interrupted())break;
            const unsigned start=micros();
            id=mn::feed(buf,n,score);
            work+=unsigned(micros()-start);audio+=n;
            lastFeedMs.store((millis()-prepare));
            mnAudioMs.store(audio/16);mnRunMs.store(unsigned(work/1000));
            if(id== -1){mn::reset();id=0;}
            if(id)break;
            vTaskDelay(1);
        }
        const unsigned elapsed=millis()-prepare,through=80+skipMs.load()+audio/16;
        endWaitMs.store(elapsed>through?elapsed-through:0);
        input.close();listenUntil.store(0);
        if(interrupted())break;
        const char *text=rec.result(id);
        if(!text){
            if(id== -2)fail("离线识别异常");
            break;
        }
        state.store(Loading);
        confidence.store(score);route.store(Waiting);
        transcript(text);
        if(route.load()==Tuned||!c.control||interrupted())break;
        held=false;seconds=c.follow;
    }
}
static void endWake(){
    detecting.store(false);
    voiceMic::end();voiceBarge::end();voicewake::end();
}
static void worker(void *){
    services::meter::Scope workerMeter(0,workerStack);
    int16_t buf[voiceMic::samples];
    unsigned warmed=0;
    bool armed=false,playback=false;
    for(;;){
        Config c;
        unsigned op;
        {
            Lock lock;
            c=cfg;op=pending.exchange(None);
            if(op)state.store(op==Check?Test:Loading);
        }
        if(op){
            endWake();armed=false;warmed=0;
            if(op==Selftest){
                if(!interrupted())selfTest();
                selfDone.fetch_add(1);
            }else if(op==Check&&services::voice())levelTest();
            else if(c.enabled&&!interrupted())session(op,c);
            voiceMic::end();
            minStack.store(uxTaskGetStackHighWaterMark(nullptr));
            listenUntil.store(0);level.store(0);
            stamp.store(millis());state.store(Idle);
            continue;
        }
        if(!c.enabled||!c.wake||gated()||!mn::available()){
            endWake();
            Lock lock;
            if(!pending.load()){running=false;break;}
            armed=false;warmed=0;
            continue;
        }
        const bool radio=radioLive.load();
        if((armed&&playback!=radio)||(radio&&!c.barge)||(!radio&&speakerDriver::playing())){
            if(armed)endWake();
            armed=false;warmed=0;delay(60);continue;
        }
        if(!armed){
            playback=radio;
            if(!voicewake::begin(radio)||!voiceMic::begin()||(radio&&!voiceBarge::begin())){
                endWake();fail(radio?"回声消除资源不足，可长按 BOOT":"本地唤醒未就绪，可长按 BOOT");
                delay(350);continue;
            }
            armed=true;
        }
        if(!(radio?voiceMic::read(voiceBarge::monitor->mic,voiceBarge::frame,true):voiceMic::read(buf))){
            fail("未取得麦克风数据");endWake();armed=false;warmed=0;delay(250);continue;
        }
        if(warmed<6){warmed++;continue;}
        detecting.store(true);
        if(radio?voiceBarge::monitor->process():voicewake::feed(buf,voiceMic::samples)){
            endWake();armed=false;warmed=0;
            Lock lock;
            if(pending.load()||!cfg.enabled||!cfg.wake||gated())continue;
            wakes.fetch_add(1);stamp.store(millis());
            cancel.store(false);stop.store(false);issue.store("");level.store(0);peak.store(0);
            pending.store(Auto);calls.fetch_add(1);
        }
        vTaskDelay(1);
    }
    workerMeter.leave();
    services::departed(0);
}
static bool launch(){
    if(running)return true;
    services::tasks[0].fetch_add(1);
    running=xTaskCreatePinnedToCore(worker,"asr",workerStack,nullptr,3,nullptr,0)==pdPASS;
    if(!running){
        services::tasks[0].fetch_sub(1);
        fail("语音任务内存不足");
    }
    return running;
}
static bool request(Command op,const char *sample=nullptr){
    if(!guard)return false;
    Lock lock;
    if(!services::voice()||powerOff.load()||active()||alarm.load()||(op!=Check&&muted.load()))return false;
    if(op==Talk&&!cfg.enabled)return false;
    if(op!=Check&&!mn::available()){fail("请安装中文模型");return false;}
    if(op==Selftest){
        if(!sample||!*sample||strlen(sample)>=sizeof selfInput)return false;
        strcpy(selfInput,sample);selfText[0]=0;selfMs.store(0);selfConfidence.store(0);
    }
    if(!launch())return false;
    cancel.store(false);stop.store(false);issue.store("");level.store(0);peak.store(0);
    stamp.store(millis());if(op==Talk)calls.fetch_add(1);
    pending.store(op);
    return true;
}
static __attribute__((noinline,noclone)) void init(Preferences &store,bool valid){
    if(!guard)guard=xSemaphoreCreateMutex();
    if(!guard||!valid){fail("语音存储不可用");return;}
    if(!voicecommands::init(store)){fail("语音映射表不可用");return;}
    Config saved;
    cfg=Config{};
    if(store.getBytesLength(key)==sizeof(saved)&&store.getBytes(key,&saved,sizeof saved)==sizeof saved&&
        saved.magic==cfg.magic&&saved.idle>=10&&saved.idle<=3600&&saved.control<=1&&saved.barge<=1&&
        saved.enabled<=1&&saved.wake<=1&&!saved.theme[31]&&
        (saved.follow==0||saved.follow==3||saved.follow==6||saved.follow==10||saved.follow==15))cfg=saved;
    configured.store(cfg.enabled);
    cancel.store(false);issue.store("");stamp.store(millis());dirty=true;
}
static char prior[32];
static uint32_t lastAction;
static unsigned findTheme(const char *id){
    unsigned match=packages::none;
    for(unsigned i=0;i<packages::slots;i++)if(packages::has(i)){
        const auto &item=packages::db->items[i];
        if(!strcmp(id,item.id)){
            if(match!=packages::none)return packages::none;
            match=i;
        }
    }
    return match;
}
static void touched(){
    lastAction=millis();
    if(!standby.exchange(false))return;
    unsigned slot=findTheme(prior);
    if(packages::has(slot)&&!boxgame::activate(slot))fail("原玩法暂时无法恢复");
    prior[0]=0;
}
static bool keyDown(){
    touched();
    if(powerOff.exchange(false))return true;
    if(!active())return false;
    interrupt();
    return true;
}
static __attribute__((noinline,noclone)) void tick(uint32_t now,bool sleep,bool){
    if(!guard)return;
    gain=boxSound::plan.volume;
    if(gain)lastVolume=gain;
    muted.store(sleep||quiet::state.mute);
    alarm.store(boxSound::audibleAlarm()||speechBridge::metric(0)!=0);
    if(gated()&&active())interrupt();
    bool speaking=active()&&state.load()!=Test;
    if(!boxSound::dialogue&&speaking&&!alarm.load())boxSound::stopAudio();
    boxSound::dialogue=speaking;
    char phrase[sizeof heard],theme[32];phrase[0]=0;
    uint32_t idle=0;
    {
        Lock lock;
        if(cfg.wake&&cfg.enabled&&!gated()&&!running&&mn::available())launch();
        if(heard[0]){
            unsigned expected=Pending;
            if(route.compare_exchange_strong(expected,Applying)){
                if(cfg.enabled&&cfg.control&&!gated()&&!cancel.load()&&!(packages::db&&packages::db->upload))
                    strcpy(phrase,heard);
                else route.store(Waiting);
            }
            memset(heard,0,sizeof heard);
        }
        strcpy(theme,cfg.theme);idle=uint32_t(cfg.idle)*1000;
        if(dirty){lastAction=now;dirty=false;}
    }
    if(!lastAction||powerOff.load())lastAction=now;
    if(packages::db&&packages::db->upload){if(*phrase)route.store(Waiting);return;}
    static uint32_t previous=0;
    uint32_t action=stamp.load();
    if(action!=previous||active()||*phrase){
        previous=action;
        if(!sleep)touched();
        else lastAction=now;
    }
    voicecommands::sync<Lock>();
    if(*phrase){
        voiceintent::Action command;
        {Lock lock;command=voicecommands::resolve(phrase);}
        // 原有明确命令优先。目录访问不得在语音互斥锁内执行。
        const int radio=command.kind==voiceintent::Ignore&&!interrupted()?
            stationLink::command(phrase,nullptr,0):-1;
        if(radio>=0){
            wasSwitch=false;
            if(radio){changedAt=millis();missedAt=0;}
            else{missedAt=millis();changedAt=0;fail("电台未选中，请先收听一次或说完整台名");}
            route.store(radio==1?Tuned:radio==2?Changed:Rejected);
        }else if(command.kind!=voiceintent::Ignore&&!interrupted()){
            if(applyVoice(command)){
                wasSwitch=command.kind==voiceintent::Theme;
                if(wasSwitch){
                    switched.fetch_add(1);
                    // 唤醒后的下一轮要使用新玩法的互动名，先发布词表版本再交还工作线程。
                    voicecommands::sync<Lock>();
                }
                changedAt=millis();missedAt=0;
                route.store(Changed);
            }else{
                missedAt=millis();changedAt=0;
                route.store(Rejected);
            }
        }else{
            if(strstr(phrase,"打开")||strstr(phrase,"切换")||strstr(phrase,"换到"))missedAt=now;
            route.store(Waiting);
        }
        memset(phrase,0,sizeof phrase);
    }
    if(standby.load()&&!theme[0])touched();
    if(!theme[0]||sleep||active()||alarm.load()||standby.load()||int32_t(now-lastAction)<int32_t(idle))return;
    lastAction=now;
    unsigned i=findTheme(theme);
    const auto *current=packages::meta();
    if(!current||!packages::has(i))return;
    strcpy(prior,current->id);
    unsigned original=packages::selected;
    if(boxgame::activate(i)){
        // 保存的启动选择仍是进入待机前的玩法。
        if(packages::settings)packages::settings->selected=original;
        standby.store(true);
    }
}
static __attribute__((noinline,noclone)) void overlay(uint16_t *pixels){
    const unsigned s=state.load(),now=millis();
    unsigned label=0;
    const unsigned seconds=remaining();
    if(changedAt&&now-changedAt<1050)label=wasSwitch?6:10;
    else if(seconds)label=0;
    else if(missedAt&&now-missedAt<2000)label=route.load()==Rejected?8:9;
    else if(s==Listening)label=0;
    else if(s==Test)label=7;
    else if(s==Loading)label=1;
    else if(*issue.load()&&now-stamp.load()<2400)label=5;
    else return;
    // 观察窗上缘容易被壳体遮挡。将带底的中文提示移到上方三分之一处。
    const auto *word=voicebadge::words[label];
    const uint16_t ink=label==0||label==6?0x37fa:label==5||label==8||label==9?0xfc8b:label==2||label==3?0xfec3:0x7dff;
    const int r=word[0]*12+30,cx=120,cy=70;
    for(int dy=-22;dy<=22;dy++){
        int d=22-abs(dy),w=r-(d<2?7-d*3:d<5?5-d:0);
        auto *at=pixels+240*(cy+dy)+cx;
        for(int dx=-w;dx<=w;dx++)at[dx]=d<2||abs(dx)>w-3?ink:0x0864;
    }
    for(int i=0;i<word[0];i++){
        const auto *g=voicebadge::glyph[word[i+1]];
        for(int y=0;y<24;y++){
            auto *at=pixels+(cy-12+y)*240+cx-r+45+i*24;
            uint32_t bits=g[y];
            for(int x=0;bits;bits>>=1,x++)if(bits&1)at[x]=0xffff;
        }
    }
    if(seconds){
        // 连续指令时显示剩余秒数。
        static const uint16_t digits[]={0x7b6f,0x2492,0x73e7,0x73cf,0x5bc9,0x79cf,0x79ef,0x7249,0x7bef,0x7bcf};
        for(int k=seconds>=10?1:0;k>=0;--k){
            unsigned d=k?seconds/10:seconds%10;
            int dx=cx-r+(seconds>=10?23-k*14:16);
            for(int j=0;j<15;j++)if(digits[d]&(1u<<(14-j)))
                for(int y=0;y<4;y++)for(int x=0;x<4;x++)
                    pixels[(cy-10+j/3*4+y)*240+dx+j%3*4+x]=ink;
        }
        return;
    }
    for(int i=0;i<5;i++){
        int power=label==0?int(level.load())/9:4;
        int h=3+(i==2?4:i==1||i==3?2:0)+(power+int(now/85)+i*2)%7;
        for(int dy=-h;dy<=h;dy++)for(int dx=0;dx<4;dx++)
            pixels[(cy+dy)*240+cx-r+10+6*i+dx]=ink;
    }
}
} // namespace boxVoice
