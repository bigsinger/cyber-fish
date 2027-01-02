#pragma once
#include <atomic>
#include "voicemic.h"
#include "voicewake.h"
#include "voicecommands.h"
#include "voicebadge.h"
#include "voicediscovery.h"
#include <mbedtls/platform.h>
#include "voicebarge.h"

// 网络线程只保留有界的音频队列。语音工作线程独占收音、唤醒和会话，
// 只有原来的渲染线程能切换玩法。配置和识别文本跨核交接，不保存录音。
namespace boxVoice {
enum Phase : unsigned {Idle,Test,Connecting,Listening,Thinking,Speaking};
enum Command : unsigned {None,Check,Pair,Talk,Auto,Say,Sample};
struct Config {
    uint32_t magic=0x31584256;
    uint16_t idle=60;
    uint8_t enabled=0,wake=0,control=1,official=1;
    char theme[32]={},url[241]={},token[257]={};
    uint8_t say=0,follow=6,version=0x39,noBarge=0;
    bool barge() const {return !noBarge;}
};
static constexpr unsigned workerStack=14336,setupStack=10240;
static constexpr char key[]="voice-v1";
static Config cfg;
static char uuid[37],code[20],heard[384],speech[241];
static SemaphoreHandle_t guard;
struct Lock {
    Lock(){xSemaphoreTake(guard,portMAX_DELAY);}
    ~Lock(){xSemaphoreGive(guard);}
};
static std::atomic<unsigned> state{Idle},pending{None},wakes{0},level{0},peak{0};
static std::atomic<unsigned> interruptions{0};
static uint32_t changedAt,missedAt;
static bool wasSwitch;
static std::atomic<bool> powerOff{false},radioLive{false};
static uint8_t lastVolume=25;
static bool applyVoice(const voiceintent::Action &action);
static std::atomic<unsigned> listenUntil{0},turns{0},reused{0};
static unsigned remaining(){
    const auto end=listenUntil.load();
    int ms=int32_t(end-millis());
    return end&&ms>0?unsigned(ms+999)/1000:0;
}
static bool answered;
static std::atomic<unsigned> recognized{0},switched{0};
static std::atomic<unsigned> tx{0},rx{0},calls{0},stamp{0},lastWake{0},minStack{0};
static std::atomic<bool> muted{false},alarm{false},stop{false},cancel{false},pairing{false};
static std::atomic<bool> paired{false},detecting{false},online{false},standby{false},configured{false};
static std::atomic<const char*> issue{""};
static volatile uint8_t gain;
static bool running=false,dirty=false;

static bool active(){return state.load()!=Idle||pending.load()!=None;}
static bool gated(){return !services::voice()||powerOff.load()||alarm.load()||muted.load();}
static void meter(const int16_t *samples){
    unsigned hi=0;
    for(int i=0;i<voiceMic::samples;i++)hi=max(hi,unsigned(abs(int(samples[i]))));
    // 对数标尺，只有数字电平会暴露给控制台。
    unsigned bar=hi<2?0:unsigned(100.f*log2f(float(hi))/15);
    level.store(bar);if(bar>peak.load())peak.store(bar);
}
// 音频任务只提交转写，渲染任务独占玩法切换。收到执行结果前先缓住云端回放。
enum Route : unsigned {Chat,Pending,Applying,Changed,Rejected,Tuned};
static std::atomic<unsigned> route{Chat};
static bool localResult(){return route.load()>=Changed;}
static void transcript(const char *text){
    if(cancel.load()||!text||!*text||localResult())return;
    {
        Lock lock;
        recognized.fetch_add(1);
        if(!cfg.control||!cfg.enabled||cancel.load()||strlen(text)>=sizeof heard)return;
        strcpy(heard,text);
        route.store(Pending);
    }
    // 正常只需要等待一个渲染帧。不持有配置锁，超时则撤销尚未领取的请求。
    for(unsigned i=0;i<150&&route.load()==Pending;++i)delay(4);
    unsigned expected=Pending;
    if(route.compare_exchange_strong(expected,Chat)){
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
static int pull(int16_t *out,unsigned count){
    if(interrupted()||voiceBarge::listening()||*voicewire::error()||voicewire::done(false))return -1;
    int n=voicewire::receive(out,count);
    voiceBarge::playback(voicewire::protectPlayback(),voicewire::bufferLow());
    if(localResult())return -1;
    if(n>0)rx.fetch_add(n);
    return n;
}
static void levelTest(){
    state.store(Test);
    if(!voiceMic::begin()){fail("麦克风未启动");return;}
    const uint32_t start=millis();
    int16_t samples[voiceMic::samples];
    for(int i=0;!cancel.load()&&!alarm.load()&&millis()-start<8000;++i){
        if(!voiceMic::read(samples)){fail("麦克风读取失败");break;}
        if(i>=5)meter(samples);
    }
}
static voicediscovery::Result endpoint;
static uint32_t fetched;
// 回放期只做本地唤醒判断，唤醒后使用新的采音缓冲，不移交任何播放期的录音。
static bool wakeAgain=false;
static void session(Command op,const Config &c,bool follow=false){
    answered=false;
    route.store(Chat);
    const bool replacing=wakeAgain;
    wakeAgain=false;
    auto confirm=[&](){
        voiceMic::end();level.store(0);
        // 控制结果由画面反馈。取消该轮云端回答，避免助手误报自己不能切换。
        voicewire::abort();
        rx.store(0);
        // 点播成功立即释放语音会话，不在接话窗口录入刚开播的节目。
        if(route.load()!=Tuned&&!interrupted()&&!*issue.load())answered=true;
    };
    const bool check=op==Pair,readOnly=op==Say||op==Sample;
    const bool automatic=op==Auto;
    const bool endpointHere=automatic&&(c.official||follow);
    state.store(Connecting);
    if(!online.load()){fail("请先连接家庭网络");return;}
    // 为了不漏掉按键后的第一句话，在握手时继续本地取样。缓存只在本次会话有效。
    uint32_t start=millis();
    bool ready=false,finished=false;
    constexpr unsigned frame=voiceMic::samples,limit=frame*600;
    struct Temp {
        int16_t *pcm=nullptr;
        unsigned used=0;
        ~Temp(){if(pcm){memset(pcm,0,voiceMic::samples*600*2);free(pcm);}}
    } buf;
    if(!check&&!readOnly){
        buf.pcm=(int16_t*)ps_malloc(limit*2);
        if(!buf.pcm||!voiceMic::begin()){fail("无法启动语音采集");return;}
        state.store(Listening);
    }
#ifdef CYBERBOX_PLUGIN_METER
    services::meter::Charge pcmMemory(0,0,buf.pcm?limit*2:0);
#endif
    unsigned pos=0,reads=0;
    int16_t block[frame];
    // 唤醒后先在本机判断是否有后续语句。官方服务用和按键相同的起止消息，
    // 只有唤醒词时只发送固定唤醒请求，环境底噪留在本机。
    unsigned hot=0,quietFrames=0,energyFloor=600,voicePeak=0;
    bool voiced=false;
    auto observe=[&](){
        meter(block);
        if(!endpointHere)return;
        unsigned sum=0,top=0;
        for(int16_t x:block){unsigned a=abs(int(x));sum+=a;top=max(top,a);}
        unsigned mean=sum/frame;
        energyFloor=min(energyFloor,mean);
        // I²S 重新上电的最初几百毫秒有尖峰。接话起点须持续超过环境声，
        // 开始说话后恢复较低的保持门限，避免轻声的后半句被截断。
        if(reads<(follow?18u:21u))return;
        const bool opening=follow&&!voiced;
        const auto threshold=max(opening?550u:follow?340u:215u,max(energyFloor*2+35,voicePeak/6));
        const bool loud=mean>threshold&&top>(opening?2400u:950u);
        ++quietFrames;
        if(loud){
            hot=min(6u,hot+1);
            if(hot>=(opening?5u:3u)){
                voiced=true;
                voicePeak=max(voicePeak,min(9000u,mean));
                quietFrames=0;
            }
        }else if(hot)--hot;
        if((voiced&&quietFrames>=47&&reads>115)||(!follow&&!voiced&&reads>=155))stop.store(true);
    };
    // 接话窗口仅在本地判断人声，最多保留半秒的前导音。静默不发送 listen 或音频。
    // 等待时间不占用这一句的说话时长，取消、静音、黑屏和闹钟可以中断等待。
    if(follow){
        state.store(Listening);
        const unsigned window=1000u*(replacing?max(6u,unsigned(c.follow)):unsigned(c.follow));
        listenUntil.store(start+window);
        while(!interrupted()&&!stop.load()&&!voiced&&millis()-start<window){
            if(!voiceMic::read(block)){fail("麦克风采集失败");return;}
            if(++reads<4)continue;
            observe();
            if(buf.used>=frame*48){
                memmove(buf.pcm,buf.pcm+buf.used-frame*24,frame*24*2);
                buf.used=frame*24;
            }
            memcpy(buf.pcm+buf.used,block,sizeof block);buf.used+=frame;
        }
        listenUntil.store(0);
        if(interrupted()||stop.load()||!voiced)return;
        start=millis();reads=24;rx.store(0);tx.store(0);
        calls.fetch_add(1);
        if(buf.used>frame*24){
            memmove(buf.pcm,buf.pcm+buf.used-frame*24,frame*24*2);
            buf.used=frame*24;
        }
    }
    // 上次回复结束后已重置音频队列。服务主动断开时，按本机的正常身份重连。
    const bool resume=follow&&!replacing&&voicewire::ready();
    if(follow&&!resume){
        voicewire::close();
        for(int i=0;i<50&&voicewire::wire::busy.load()&&!interrupted();i++)delay(5);
    }
    const char *url=c.url,*token=c.token;
    if(c.official&&!resume){
        if(check||!paired.load()||millis()-fetched>900000u){
            paired.store(false);
            // 首次 HTTPS 配置与收音并行。松键即停止采音，等待授权期间只保存在内存。
            bool resolved=false;
            if(check||readOnly)resolved=voicediscovery::fetch(uuid,endpoint);
            else{
                std::atomic<int> result{0};
                auto discover=[](void *arg){
                    services::tasks[0].fetch_add(1);
#ifdef CYBERBOX_PLUGIN_METER
                    services::meter::Scope setupMeter(0,setupStack);
#endif
                    auto *out=(std::atomic<int>*)arg;
                    const int value=voicediscovery::fetch(uuid,endpoint)?1:-1;
                    out->store(value);
#ifdef CYBERBOX_PLUGIN_METER
                    setupMeter.leave();
#endif
                    services::departed(0);
                };
                if(xTaskCreatePinnedToCore(discover,"voice-setup",setupStack,&result,2,nullptr,0)!=pdPASS){
                    fail("语音配置内存不足");return;
                }
                bool failed=false;
                while(!result.load()){
                    if(stop.load()||interrupted()||failed||buf.used>=limit||millis()-start>=12000){
                        voiceMic::end();delay(8);continue;
                    }
                    if(!voiceMic::read(block)){failed=true;continue;}
                    if(++reads<4)continue;
                    observe();
                    if(stop.load())state.store(Thinking);
                    memcpy(buf.pcm+buf.used,block,sizeof block);buf.used+=frame;
                }
                if(interrupted())return;
                if(failed){fail("配置期间未取得麦克风数据");return;}
                if(buf.used>=limit){fail("语音配置超时，请重试");return;}
                resolved=result.load()==1;
            }
            if(!resolved){fail(voicediscovery::error());return;}
            {Lock lock;strcpy(code,endpoint.code);}
            if(*endpoint.code){fail("请在小智控制台绑定本机，再检查配对");return;}
            fetched=millis();
        }
        url=endpoint.url;token=endpoint.token;
    }
    if(interrupted())return;
    if(!resume&&!voicewire::start(url,token,readOnly?nullptr:transcript,uuid)){fail(voicewire::error());return;}
    while(!interrupted()){
        if(*voicewire::error()){paired.store(false);fail(voicewire::error());return;}
        if(ready)voicewire::receive(nullptr,0);
        if(localResult()){confirm();return;}
        if(voicewire::done()){
            if(localResult()){confirm();return;}
            if(!check&&!rx.load())fail("服务未返回语音，请检查绑定状态");
            break;
        }
        if(!ready&&voicewire::ready()&&(!endpointHere||voiced||stop.load()||millis()-start>=4000)){
            if(c.official)paired.store(true);
            if(check)break;
            if(readOnly||(endpointHere&&!voiced)){
                if(endpointHere){voiceMic::end();level.store(0);}
                if(!voicewire::speak(endpointHere?"你好小智":speech,c.official)){fail("无法提交播报请求");return;}
                ready=finished=true;state.store(Thinking);continue;
            }
            if(!voicewire::listen(automatic&&!endpointHere)){fail("语音服务未就绪");return;}
            ready=true;
            state.store(Listening);
        }
        if(!check&&voicewire::speaking()){
            voiceMic::end();
            level.store(0);
            if(!voicewire::buffered()){state.store(Thinking);delay(6);continue;}
            const bool detect=c.barge()&&op!=Say;
            state.store(Speaking);
            // 网络试听只做本地诊断，不触发新的语音上传。
            if(detect)voiceBarge::begin(readOnly);
            bool ok=speakerDriver::liveOutput(pull,&gain,voiceBarge::reference);
            const bool wake=voiceBarge::finish();
            voiceMic::end();
            if(ok&&!wake&&!interrupted())voicewire::receive(nullptr,0);
            if(!ok)fail("扬声器忙或回放失败");
            if(wake&&ok&&!readOnly&&!interrupted()&&!localResult()){
                // 官方的唤醒词中止消息。关闭旧流，清除已经预取的回答。
                voicewire::abort(true);
                interruptions.fetch_add(1);
                wakeAgain=true;
                return;
            }
            if(localResult()){confirm();return;}
            if(*voicewire::error())fail(voicewire::error());
            if(!readOnly&&!interrupted()&&!*issue.load()&&rx.load()){
                answered=true;
                turns.fetch_add(1);
                if(resume)reused.fetch_add(1);
            }
            break;
        }
        auto ms=millis()-start;
        if(!ready&&ms>12500){paired.store(false);fail("连接语音服务超时");return;}
        // 配对与纯文本在等待网络握手时也不能落到采音分支。
        if(check||readOnly){delay(8);continue;}
        if(!finished&&!strcmp(voicewire::state(),"waiting")){
            voiceMic::end();finished=true;state.store(Thinking);
        }
        if(finished){delay(8);continue;}
        const bool ending=stop.load()||ms>=(automatic?12000u:30000u);
        if(!ending){
            if(!voiceMic::read(block)){fail("麦克风采集失败");return;}
            if(interrupted())return;
            if(++reads<4)continue;
            observe();
            if(buf.used==limit&&pos){
                memmove(buf.pcm,buf.pcm+pos,(buf.used-pos)*2);
                buf.used-=pos;pos=0;
            }
            if(buf.used>=limit){fail("语音连接过慢，请重试");return;}
            memcpy(buf.pcm+buf.used,block,sizeof block);buf.used+=frame;
        }else{
            voiceMic::end();level.store(0);state.store(Thinking);
            if(!buf.used&&!tx.load()){fail("请按住再说话");return;}
        }
        // 最多提前约半秒，给 Wi-Fi 与 Opus 工作线程留出余量。
        while(ready&&pos<buf.used&&!interrupted()&&voicewire::writable()>=frame){
            if(!voicewire::send(buf.pcm+pos,frame)){fail(voicewire::error());return;}
            pos+=frame;tx.fetch_add(frame);
        }
        if(pos==buf.used)pos=buf.used=0;
        if(ending&&ready&&pos==buf.used){
            if(!voicewire::finish()){fail("语音发送失败");return;}
            finished=true;state.store(Thinking);
        }
        if(ending)delay(6);
    }
}
static void worker(void*){
    services::tasks[0].fetch_add(1);
#ifdef CYBERBOX_PLUGIN_METER
    services::meter::Scope workerMeter(0,workerStack);
#endif
    bool listening=false;
    int16_t buf[voiceMic::samples];
    unsigned warmed=0;
    for(;;){
        Config c;
        unsigned op;
        {
            Lock lock;
            c=cfg;op=pending.exchange(None);
            if(op)state.store(op==Check?Test:Connecting);
        }
        if(op){
            if(listening){voicewake::end();listening=false;}
            detecting.store(false);
            voiceMic::end();
            if(op==Check){levelTest();voiceMic::end();}
            else {
                bool follow=false;
                for(;;){
                    session(follow?Auto:Command(op),c,follow);
                    listenUntil.store(0);
                    if(wakeAgain&&!interrupted()&&!*issue.load()){
                        stop.store(false);follow=true;continue;
                    }
                    wakeAgain=false;
                    voiceMic::end();level.store(0);
                    if(!answered||!c.follow||interrupted()||*issue.load())break;
                    // 仅实际对话或已处理的控制指令提供接话窗口。
                    if(!voicewire::continueTalk())voicewire::close();
                    stop.store(false);
                    for(unsigned i=0;i<15&&!interrupted();++i)delay(15);
                    if(interrupted())break;
                    follow=true;
                }
                if(interrupted()||*issue.load())voicewire::abort();
                else voicewire::close();
            }
            if(op==Say||op==Sample)memset(speech,0,sizeof speech);
            level.store(0);
            stamp.store(millis());minStack.store(uxTaskGetStackHighWaterMark(nullptr));
            pairing.store(false);
            state.store(Idle);
            warmed=0;
            continue;
        }
        if(!c.enabled||!c.wake||gated()){
            detecting.store(false);voiceMic::end();
            if(listening){voicewake::end();listening=false;}
            Lock lock;
            if(pending.load()||(cfg.enabled&&cfg.wake&&!gated()))continue;
            running=false;
            break;
        }
        // 只有用户同时允许本地唤醒和打断时，普通电台收听中才响应唤醒词。
        if((speakerDriver::playing()&&!(radioLive.load()&&c.barge()))||millis()-stamp.load()<600){
            if(listening){voicewake::end();listening=false;}
            warmed=0;detecting.store(false);voiceMic::end();delay(45);continue;
        }
        if(!listening){
            listening=voicewake::begin();
            if(!listening){fail("本地唤醒模型不可用，仍可用按键");delay(350);continue;}
        }
        if(!voiceMic::begin()||!voiceMic::read(buf)){
            fail("未取得麦克风数据");detecting.store(false);
            voiceMic::end();delay(250);continue;
        }
        if(warmed<6){warmed++;continue;}
        detecting.store(true);
        if(voicewake::feed(buf,voiceMic::samples)){
            voicewake::end();listening=false;detecting.store(false);
            warmed=0;voiceMic::end();
            Lock lock;
            if(pending.load()||!cfg.enabled||!cfg.wake||gated())continue;
            lastWake.store(millis());wakes.fetch_add(1);stamp.store(millis());
            if(online.load()&&(cfg.official||cfg.url[0])){
                cancel.store(false);stop.store(false);issue.store("");tx.store(0);rx.store(0);
                pending.store(Auto);calls.fetch_add(1);
            }else fail("已本地唤醒，尚未连接语音服务");
        }
        // 避免推理超时积压时饿死同核空闲任务。
        delay(1);
    }
#ifdef CYBERBOX_PLUGIN_METER
    workerMeter.leave();
#endif
    services::departed(0);
}
static bool launch(){
    // 持锁调用。未使用时不占任务栈和 I²S DMA。
    if(running)return true;
    running=xTaskCreatePinnedToCore(worker,"voice",workerStack,nullptr,3,nullptr,0)==pdPASS;
    if(!running)fail("语音任务内存不足");
    return running;
}
// Lua 仅投递一条有限长度的文本，不能指定地址、令牌、音量或麦克风操作。
// 不让脚本等待持锁的设置保存，也不排队补播已经过时的互动。
static bool enqueueText(const char *p,size_t n,bool manual){
    if(!guard||!n||n>240||!p||!gain||gated()||active()||(!manual&&standby.load())||
       speakerDriver::playing()||xSemaphoreTake(guard,0)!=pdTRUE)return false;
    static uint32_t last;
    auto now=millis();
    bool canRead=online.load()&&(manual||!cfg.official);
    bool ok=canRead&&cfg.enabled&&(manual||cfg.say)&&(cfg.official||*cfg.url)&&(!last||now-last>=5000)
        &&!active()&&!gated()&&launch();
    if(ok){
        memcpy(speech,p,n);speech[n]=0;
        cancel.store(false);stop.store(false);issue.store("");tx.store(0);rx.store(0);
        pending.store(manual?Sample:Say);stamp.store(now);last=now;
    }
    xSemaphoreGive(guard);
    return ok;
}
static bool canSay(){
    if(!guard||xSemaphoreTake(guard,0)!=pdTRUE)return false;
    bool ok=cfg.enabled&&!cfg.official&&cfg.say&&cfg.url[0]&&online.load();
    xSemaphoreGive(guard);return ok;
}
static bool say(const char *p,size_t n){return enqueueText(p,n,false);}
static bool sample(bool scripted=false){
    static const char example[]="你好，这里是赛博盒子。";
    return enqueueText(example,sizeof example-1,!scripted);
}
static bool request(Command op){
    if(!guard)return false;
    Lock lock;
    if(powerOff.load()||active()||alarm.load()||(op!=Check&&muted.load()))return false;
    if(op==Talk&&(!cfg.enabled||(!cfg.official&&!cfg.url[0])))return false;
    if(op==Pair&&(!cfg.enabled||!cfg.official||!uuid[0]))return false;
    if(!launch())return false;
    cancel.store(false);stop.store(false);issue.store("");level.store(0);peak.store(0);
    tx.store(0);rx.store(0);stamp.store(millis());
    pairing.store(op==Pair);
    if(op==Pair)code[0]=0;
    if(op==Talk)calls.fetch_add(1);
    pending.store(op);
    return true;
}
static __attribute__((noinline,noclone)) void init(Preferences &store,bool valid){
    if(!guard)guard=xSemaphoreCreateMutex();

    if(!guard||!speakerDriver::detail::line||!valid){fail("语音存储不可用");return;}
    if(!voicecommands::init(store))fail("语音映射表不可用");
    Config saved;
    const size_t len=store.getBytesLength(key);
    if((len==sizeof(saved)||len==offsetof(Config,say))&&store.getBytes(key,&saved,len)==len
        &&saved.magic==cfg.magic&&saved.idle>=10&&saved.idle<=3600&&saved.official<=1&&saved.control<=1&&
        saved.enabled<=1&&saved.wake<=1&&saved.say<=1&&!saved.url[240]&&!saved.token[256]&&!saved.theme[31])cfg=saved;
    // NVS 读字符串返回值包含结尾的 NUL，putString 的返回值不含。
    if(store.getString("voice-uuid",uuid,sizeof uuid)!=sizeof uuid||strlen(uuid)!=36)uuid[0]=0;
    // v1 记录末尾三字节原为对齐填充，老记录默认给 6 秒接话时间。
    if((cfg.version!=0x36&&cfg.version!=0x37&&cfg.version!=0x38&&cfg.version!=0x39)||!(cfg.follow==0||cfg.follow==3||cfg.follow==6||cfg.follow==10||cfg.follow==15)){
        cfg.follow=6;
    }
    // 保留旧版打断开关和接话时长，忽略 0x38 中的回答音量字段。
    cfg.noBarge=cfg.version==0x38?(cfg.noBarge&1):
        uint8_t((cfg.version==0x37||cfg.version==0x39)&&cfg.noBarge==1);
    cfg.version=0x39;
    configured.store(cfg.enabled);
    stamp.store(millis());
}
// 只在第一次明确启用或配对时为本机生成独立标识，不复用其他设备的凭据。
static bool identity(Preferences &store){
    if(uuid[0])return true;
    uint8_t b[16];esp_fill_random(b,sizeof b);
    b[6]=0x40|(b[6]&15);b[8]=0x80|(b[8]&63);
    snprintf(uuid,sizeof uuid,"%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
        b[0],b[1],b[2],b[3],b[4],b[5],b[6],b[7],b[8],b[9],b[10],b[11],b[12],b[13],b[14],b[15]);
    if(store.putString("voice-uuid",uuid)==36)return true;
    uuid[0]=0;return false;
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
static __attribute__((noinline,noclone)) void tick(uint32_t now,bool sleep,bool wifi){
    if(!guard)return;
    gain=boxSound::plan.volume;
    if(gain)lastVolume=gain;
    online.store(wifi);
    muted.store(sleep||quiet::state.mute);
    alarm.store(boxSound::audibleAlarm()||speechBridge::busy());
    if(gated()&&active())interrupt();
    bool speaking=active()&&state.load()!=Test;
    if(!boxSound::dialogue&&speaking&&!alarm.load())boxSound::stopAudio();
    boxSound::dialogue=speaking;
    char phrase[sizeof heard],theme[32];phrase[0]=0;
    uint32_t idle=0;
    {
        Lock lock;
        if(cfg.wake&&cfg.enabled&&!gated()&&!running)launch();
        if(heard[0]){
            unsigned expected=Pending;
            if(route.compare_exchange_strong(expected,Applying)){
                if(cfg.enabled&&cfg.control&&!gated()&&!cancel.load()&&!(packages::db&&packages::db->upload))
                    strcpy(phrase,heard);
                else route.store(Chat);
            }
            memset(heard,0,sizeof heard);
        }
        strcpy(theme,cfg.theme);idle=uint32_t(cfg.idle)*1000;
        if(dirty){lastAction=now;dirty=false;}
    }
    if(!lastAction||powerOff.load())lastAction=now;
    if(packages::db&&packages::db->upload){if(*phrase)route.store(Chat);return;}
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
                if(wasSwitch)switched.fetch_add(1);
                changedAt=millis();missedAt=0;
                route.store(Changed);
            }else{
                missedAt=millis();changedAt=0;
                route.store(Rejected);
            }
        }else{
            if(strstr(phrase,"打开")||strstr(phrase,"切换")||strstr(phrase,"换到"))missedAt=now;
            route.store(Chat);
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
    else if(s==Thinking)label=1;
    else if(s==Speaking)label=2;
    else if(s==Connecting)label=4;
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
        // 接话时把声波换成一至两位的亮色秒数，真正开始收音后恢复声波。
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
