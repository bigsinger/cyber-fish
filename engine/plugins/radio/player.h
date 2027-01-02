#pragma once
#include "streamaudio.h"
// 网络任务校准帧边界；I²S 任务独占所选解码器，渲染不参与网络、解码。
namespace boxRadio {
constexpr unsigned fifoBytes=512*1024,initialMs=4800;
static std::atomic<unsigned> rate{0},readySamples{0},targetMs{initialMs},resyncs{0},wireBytes{0},worstWait{0},lastStatus{0};
static std::atomic<const char*> lastDrop{""};
static std::atomic<unsigned> stalls{0},duplicates{0},tlsTries{0},transitMs{0};
static std::atomic<bool> secure{false};
static unsigned bufferedMs(){
    unsigned hz=rate.load();
    return hz?unsigned(uint64_t(readySamples.load())*1000/hz):0;
}
enum Phase:unsigned {Idle,Connecting,Buffering,Playing,Retrying,Failed,Offline};
static std::atomic<bool> onlineLink{true};
static std::atomic<unsigned> attempt{0},attemptBytes{0},attemptStatus{0},connectMs{0},waitMs{0},recoveries{0};
// 只统计当前连接，不记录频道、地址或音频。便于分清建连、等首字节与数据供给不足。
static std::atomic<unsigned> firstByteMs{0},inputMs{0},readCount{0},inputSpanMs{0};
static std::atomic<int> netErr{0},tlsError{0};
static void clearAttempt(){
    attemptBytes.store(0);attemptStatus.store(0);connectMs.store(0);waitMs.store(0);
    firstByteMs.store(0);inputMs.store(0);readCount.store(0);inputSpanMs.store(0);
    netErr.store(0);tlsError.store(0);
}
static std::atomic<unsigned> phase{Idle},readAt{0},writeAt{0},decoded{0},gaps{0},retries{0},bitrate{0};
static std::atomic<bool> cancel{false},finished{false},dry{false},badFrame{false},running{false};
static std::atomic<const char*> fault{""};

#ifdef ESP_PLATFORM
// TLS 库一次握手调用内部仍有长时间的计算。只在这段时间与 CPU0 空闲任务
// 同优先级分时，退出时恢复网络任务原优先级。播放器、Wi-Fi 和面板调度不变。
static std::atomic<TaskHandle_t> handshakeTask{nullptr};
struct HandshakeScope {
    const UBaseType_t previous;
    HandshakeScope():previous(uxTaskPriorityGet(nullptr)){
        handshakeTask.store(xTaskGetCurrentTaskHandle());
        vTaskPrioritySet(nullptr,tskIDLE_PRIORITY);
    }
    ~HandshakeScope(){
        handshakeTask.store(nullptr);
        vTaskPrioritySet(nullptr,previous);
    }
};
#endif

#include "continuity.h"

struct Player {
#ifdef ESP_PLATFORM
    unsigned stationId;
    bool counted=false;
    void track(){
        if(!counted&&decoded.load())counted=recordPlay(stationId,source);
    }
#endif
    uint8_t fifo[fifoBytes];
    HTTP http;
    Endpoint url;
    char source[urlMax+1],request[768];
    uint8_t packet[4096];
    uint8_t carry[sizeof(packet)+2*maxCompressed+8];
    uint8_t compressed[maxCompressed];
    radioaac::Decoder aac;
    Encoding codec=Encoding::Unknown;
    unsigned used,hz,skipped,invalid,received;
    uint64_t delivered=0;
    // 保存最近帧在 FIFO 内的偏移，不复制 PCM。256 帧即使按最大帧长也小于 FIFO。
    static constexpr unsigned tail=256;
    static_assert(tail*boxMp3::capacity<fifoBytes,"radio history");
    unsigned recent[tail],cursor,count,repeat;
    bool locked,matchTail,stalled,probeAllowed,cdn,shortPrefix;
    uint32_t version,startedAt;
    bool live,starved;
    const char *hardError;
    bool recovered,allowRetry=true;
    Delivery flow;
    // 首播只数连续、已校验的帧。网络任务在领取声道前锁定策略，重连不会改写。
    static constexpr unsigned quickStartMs=2400;
    bool quick=false;
    // 只有解码任务使用这两个计数。按真实解码时长判断是否连续平稳。
    unsigned steadySamples=0,refillStep=0;
    void underrun(){
        if(!quick){
            unsigned goal=targetMs.load()+1400;
            reserveMs(goal<18000?goal:18000);
            return;
        }
        if(steadySamples>=30*hz)refillStep=0;
        steadySamples=0;
        targetMs.store(refillStep==0?3600u:refillStep==1?5200u:7600u);
        if(refillStep<2)++refillStep;
    }

    const uint8_t *token()const{return reinterpret_cast<const uint8_t*>(this);}
    bool halted()const{
        return cancel.load()||speakerDriver::detail::snapshot().version!=version;
    }
    void copy(unsigned at,uint8_t *out,unsigned n)const{
        unsigned offset=at&(fifoBytes-1),first=fifoBytes-offset;
        if(first>n)first=n;
        memcpy(out,fifo+offset,first);
        if(n>first)memcpy(out+first,fifo,n-first);
    }
    // 以实际样本数计时。VBR 或很小的首帧不会造成提前开播。
    // 先到时间目标或字节高水位均可开播。320 kbps 时 512 KiB 装不下 18 秒。
    bool primed(unsigned samples)const{
        return samples>=hz*targetMs.load()/1000||writeAt.load()-readAt.load()>=fifoBytes*3/4;
    }
    static void reserveMs(unsigned ms){
        unsigned old=targetMs.load();
        while(old<ms&&!targetMs.compare_exchange_weak(old,ms)){}
    }
    bool broadcast()const{return !http.sized||http.chunked;}
    unsigned waitLimit(unsigned wait)const{
        if(!broadcast())return 9000;
        if(!live&&cdn&&inputMs.load()<5000)return received?8500:6000;
        if(!received)return 8000;
        if(!live)return 22000;
        // 有余量时保留原连接，避免重连丢掉直播片段。剩余不足时给重连留时间。
        const unsigned left=bufferedMs();
        if(left>6500)return 22000;
        if(wait+left>=(quick?8000u:12000u)||targetMs.load()>=12000)return 15500;
        return wait+left<1600?4500:7000;
    }
    int next(uint32_t at){
        auto &d=*boxMp3::work;
        if(!at){mp3dec_init(&d.dec);d.offset=d.available=invalid=0;starved=false;}
        if(d.offset==d.available){
            bool end=finished.load();
            unsigned available=readySamples.load();
            if(!available){
                if(end)dry.store(true);
                else if(!starved){
                    starved=true;gaps.fetch_add(1);phase.store(Buffering);
                    underrun();
                }
                return 0;
            }
            if(starved&&!end&&!primed(available))return 0;
            unsigned pos=readAt.load();
            boxMp3::Info f={};
            Encoding enc=Encoding::Unknown;
            copy(pos,compressed,7);
            const unsigned n=frameBytes(compressed,7,f,enc);
            if(!n||f.rate!=hz||enc!=codec||n>writeAt.load()-pos||f.samples>available){badFrame.store(true);return 0;}
            copy(pos,compressed,n);
            readySamples.fetch_sub(f.samples);
            readAt.store(pos+n);
            int got=0;
            if(enc==Encoding::Aac){
                unsigned outRate=0;
                got=aac.decode(compressed,n,d.pcm,sizeof(d.pcm)/sizeof(*d.pcm),outRate);
                if(outRate!=hz)got=-1;
                d.channels=1;
            }else{
                mp3dec_frame_info_t info={};
                got=mp3dec_decode_frame(&d.dec,compressed,int(n),d.pcm,&info);
                if(info.frame_bytes!=int(n)||info.frame_offset||info.hz!=int(hz)||info.layer!=3||
                   (info.channels!=1&&info.channels!=2))got=-1;
                d.channels=unsigned(info.channels);
            }
            if(got!=int(f.samples)){
                // 开头可能缺少参考帧，给解码器少量恢复机会。
                if(++invalid>8)badFrame.store(true);
                return 0;
            }
            invalid=0;d.offset=0;d.available=unsigned(got);
            if(quick&&steadySamples<30*hz)steadySamples+=f.samples;
            decoded.fetch_add(1);
            if(starved||phase.load()!=Playing){starved=false;phase.store(Playing);}
        }
        unsigned i=d.offset++*d.channels;
        return d.channels==1?d.pcm[i]:(int(d.pcm[i])+int(d.pcm[i+1]))/2;
    }
    static int sample(const uint8_t *p,uint32_t at){
        return reinterpret_cast<Player*>(const_cast<uint8_t*>(p))->next(at);
    }
    bool begin(){
        // 原子地领取空闲声道。连接期间若闹钟或语音已抢占，不能再盖掉它。
        using namespace speakerDriver::detail;
        portENTER_CRITICAL(&mux);
        if(cancel.load()||!enabled||current.data||current.version!=version){
            portEXIT_CRITICAL(&mux);return false;
        }
        current={token(),UINT32_MAX,++version,boxSound::plan.volume,sample,UINT32_MAX,hz};
        error=false;
        portEXIT_CRITICAL(&mux);
        xTaskNotifyGive(task);
        live=true;return true;
    }
    static bool release(){
        using namespace speakerDriver::detail;
        portENTER_CRITICAL(&mux);
        const bool ours=current.data&&current.read==sample;
        if(ours){++current.version;current.data=nullptr;error=false;}
        portEXIT_CRITICAL(&mux);
        return ours;
    }
    // 直播服务有时会在重连后补发一段旧节目。只比较相邻的两帧且内容须有变化，
    // 然后逐帧核对，避免把长静音或格式相同的不同帧误当重播。仅网络任务访问。
    bool same(unsigned back,const uint8_t *frame,unsigned size)const{
        unsigned pos=recent[(cursor-back)&(tail-1)];
        unsigned end=back==1?writeAt.load():recent[(cursor-back+1)&(tail-1)];
        if(end-pos!=size)return false;
        unsigned offset=pos&(fifoBytes-1),first=fifoBytes-offset;
        if(first>size)first=size;
        return !memcmp(fifo+offset,frame,first)&&(first==size||!memcmp(fifo,frame+first,size-first));
    }
    void comparePrefix(const uint8_t *head,unsigned bytes,unsigned second){
        matchTail=false;
        if(bytes==second&&!memcmp(head,head+bytes,bytes))return;
        for(unsigned i=2;i<=count;++i){
            if(same(i,head,bytes)&&same(i-1,head+bytes,second)){repeat=i;return;}
        }
    }
    // 网络任务只发布完整帧。断线时丢弃未收完的半帧，已入队的音频继续播放。
    bool enqueue(const uint8_t *p,unsigned n,unsigned samples){
        unsigned end=writeAt.load();
        while(end-readAt.load()+n>fifoBytes){
            if(halted()||badFrame.load()||speakerDriver::detail::snapshot().data!=token())return false;
            vTaskDelay(pdMS_TO_TICKS(10));
        }
        unsigned offset=end&(fifoBytes-1),first=fifoBytes-offset;
        if(first>n)first=n;
        memcpy(fifo+offset,p,first);
        if(n>first)memcpy(fifo,p+first,n-first);
        recent[cursor++&(tail-1)]=end;
        if(count<tail)++count;
        writeAt.store(end+n);
        received+=samples;delivered+=samples;
        unsigned ready=readySamples.fetch_add(samples)+samples;
        if(!live&&primed(ready)&&!begin())return false;
        if(live&&!recovered&&retries.load()){
            recovered=true;recoveries.fetch_add(1);
            unsigned retry=Retrying;
            phase.compare_exchange_strong(retry,Buffering);
        }
        return true;
    }
    bool push(const uint8_t *p,unsigned n){
        if(halted()||badFrame.load())return false;
        if(!live)phase.store(Buffering);
        if(n>sizeof(carry)-used){hardError="音频分包过大";return false;}
        memcpy(carry+used,p,n);used+=n;
        unsigned pos=0;
        while(used-pos>=7){
            const uint8_t *head=carry+pos;
            boxMp3::Info f={},g={};
            Encoding enc=Encoding::Unknown,check=Encoding::Unknown;
            unsigned bytes=frameBytes(head,used-pos,f,enc),second=0;
            bool valid=bytes>0;
            if(valid){
                if(used-pos<bytes)break;
                if(!locked||matchTail){
                    if(used-pos<bytes+7)break;
                    second=frameBytes(head+bytes,used-pos-bytes,g,check);
                    valid=second&&check==enc&&g.rate==f.rate;
                }
            }
            if(!valid){
                locked=false;++pos;
                if(++skipped>65536){hardError="未找到连续的 MP3 或 AAC-LC 帧";return false;}
                continue;
            }
            if(matchTail){
                if(used-pos<bytes+second)break;
                comparePrefix(head,bytes,second);
            }
            if(!hz){
                if(enc==Encoding::Aac&&!aac.begin()){hardError="AAC 解码器内存不足";return false;}
                codec=enc;codecName.store(enc==Encoding::Aac?"AAC":"MP3");
                accountBuffers();
                hz=f.rate;rate.store(hz);
                bitrate.store(((bytes*hz+f.samples/2)/f.samples+62)/125);
            }else if(hz!=f.rate||enc!=codec){hardError="电台中途改变格式或采样率";return false;}
            if(skipped&&received)resyncs.fetch_add(1);
            skipped=0;locked=true;
            if(repeat&&same(repeat,head,bytes)){
                --repeat;duplicates.fetch_add(1);
            }else{
                repeat=0;
                if(!enqueue(head,bytes,f.samples))return false;
            }
            pos+=bytes;
        }
        used-=pos;
        if(used&&pos)memmove(carry,carry+pos,used);
        return true;
    }
    // IDF 同步 TLS 的套接字超时可能在握手的多个阶段分别生效。首轮 TCP
    // 允许等待 5.5 秒，随后每次握手未就绪都让出 CPU，累计 18 秒放弃本次连接。
    bool connectSource(esp_transport_handle_t net,uint32_t dial,const std::atomic<bool> *abort=nullptr)const{
        if(!url.tls)return esp_transport_connect(net,url.host,int(url.port),abort?2500:5500)==0;
#ifdef ESP_PLATFORM
        HandshakeScope scope;
#endif
        esp_transport_ssl_crt_bundle_attach(net,esp_crt_bundle_attach);
        const unsigned timeout=cdn?10500u:18000u;
        while(!halted()&&onlineLink.load()&&(!abort||!abort->load())&&millis()-dial<timeout){
            const int progress=esp_transport_connect_async(net,url.host,int(url.port),abort?2500:5500);
            if(progress<0||millis()-dial>=timeout)return false;
            if(progress==1)return true;
            vTaskDelay(pdMS_TO_TICKS(10));
        }
        return false;
    }
    bool pendingTls(int n)const{
        return url.tls&&(n==ESP_TLS_ERR_SSL_WANT_READ||n==ESP_TLS_ERR_SSL_WANT_WRITE);
    }
    bool writeRequest(esp_transport_handle_t net,const char *request,int length,const std::atomic<bool> *abort=nullptr)const{
        const uint32_t writing=millis();
        for(int sent=0;sent<length;){
            if(halted()||!onlineLink.load()||(abort&&abort->load()))return false;
            const unsigned spent=millis()-writing;
            if(spent>=2500)return false;
            const unsigned remaining=2500-spent;
            int n=esp_transport_write(net,request+sent,length-sent,
                                      url.tls&&remaining>250?250:remaining);
            // 非阻塞 TLS 重试沿用原指针及长度。
            if(pendingTls(n)||(url.tls&&!n)){vTaskDelay(pdMS_TO_TICKS(10));continue;}
            if(n<=0||n>length-sent)return false;
            sent+=n;
        }
        return !halted();
    }
#include "standby.h"
#include "hls.h"
    bool receive(esp_transport_handle_t &net){
        const uint32_t dial=millis();
        cdn=url.liveMP3();
        attemptTls.store(url.tls);
        bool connected=connectSource(net,dial);
        connectMs.store(millis()-dial);
        if(!connected||halted()){lastDrop.store("connect");return false;}
        secure.store(url.tls);
        // 自动升级 TLS 时沿用首连请求。同一协议再次尝试时才切换 HTTP 头。
        const unsigned pass=retries.load()-tlsTries.load();
        int length=url.request(request,sizeof(request),bool(pass&1));
        if(!length){hardError="电台请求过长";return false;}
        if(!writeRequest(net,request,length)){lastDrop.store("request");return false;}
        uint32_t last=millis(),start=last,first=0;
        while(http.stage!=HTTP::End&&!halted()&&!badFrame.load()){
#ifdef ESP_PLATFORM
            track();
#endif
            if(live&&!piece&&broadcast()){
                flow.observe(millis(),received,hz,writeAt.load()-readAt.load()>=fifoBytes*3/4);
                if(quick&&cdn&&http.status==200&&manageSpare(net,first,last,false))continue;
                if(hardError||halted())return false;
            }
            if(live&&speakerDriver::detail::snapshot().data!=token()){
                hardError="扬声器输出失败，请稍后重试";return false;
            }
            if(!onlineLink.load()){lastDrop.store("offline");return false;}
            int n=esp_transport_read(net,reinterpret_cast<char*>(packet),sizeof(packet),250);
            // 收到的部分 TLS 记录还不能解密成音频。保留记录，并沿用等包预算。
            if(pendingTls(n)){vTaskDelay(pdMS_TO_TICKS(10));n=0;}
            transitMs.store(millis()-startedAt);
            const uint32_t now=millis();
            unsigned wait=now-last;
            if(wait>worstWait.load())worstWait.store(wait);
            if(readCount.load())inputSpanMs.store(now-first);
            // 直连若数秒只有零星帧，提前放弃这一条慢连接。正常的短抖动和已开播的流不受影响。
            if(cdn&&!live&&received&&n==0&&wait>=2100&&now-first>9500&&inputMs.load()<(now-first)/2){
                stalled=true;stalls.fetch_add(1);lastDrop.store("slow");return false;
            }
            if(!piece&&!quick&&broadcast()&&received&&wait>=8000&&n>=0&&(!live||n>0))reserveMs(18000);
            if(n<=0){
                waitMs.store(wait);
                if(!n&&wait<waitLimit(wait))continue;
                if(spare&&manageSpare(net,first,last,true))continue;
                stalled=!n&&http.status==200&&(!http.sized||http.chunked);
                if(stalled)stalls.fetch_add(1);
                lastDrop.store(n<0?"disconnect":"timeout");
                if(n<0&&http.stage==HTTP::Data&&!http.sized&&!http.chunked&&(piece||manifest))return true;
                if(!piece&&!manifest&&http.sized&&!http.chunked&&http.left)hardError="音频文件传输中断";
                return false;
            }
            if(!readCount.fetch_add(1)){first=now;firstByteMs.store(now-start);}
            waitMs.store(0);attemptBytes.fetch_add(unsigned(n));
            wireBytes.fetch_add(unsigned(n));
            bool ok=http.feed(packet,unsigned(n),[this,first](const uint8_t *p,unsigned k){
                return ingest(p,k,first);
            });
            if(hz)inputMs.store(unsigned(uint64_t(received)*1000/hz));
            if(http.status){lastStatus.store(http.status);attemptStatus.store(http.status);}
            if(!ok){
                // 同一直播 CDN 可能瞬时返回无流或上游错误。只给一次额外机会，避免循环重试。
                if(((cdn&&allowRetry)||piece||reload)&&(http.status==404||http.status==408||
                   http.status==502||http.status==503||http.status==504)){
                    lastDrop.store("upstream");return false;
                }
                if(http.error)hardError=http.error;
                return false;
            }
            // 环形缓冲满时的生产者等待不算网络抖动。
            last=millis();
            if(!live&&last-start>(broadcast()&&received?50000u:20000u)){
                if(!piece&&!manifest&&http.sized&&!http.chunked)hardError="音频文件传输过慢";
                else if(http.status==200){stalled=true;stalls.fetch_add(1);}
                lastDrop.store("slow");return false;
            }
        }
        return !halted()&&!badFrame.load();
    }
    void beginAttempt(){
        used=skipped=received=repeat=0;locked=stalled=recovered=false;matchTail=count>=2;
        flow.reset();
        attempt.fetch_add(1);clearAttempt();secure.store(false);
    }
    void dropPrefix(bool slow){
        if(live)return;
        if(received)shortPrefix=true;
        if(quick)targetMs.store(initialMs);
        else if(slow)targetMs.store(6900);
        quick=false;
        hz=cursor=count=0;
        readAt.store(0);writeAt.store(0);readySamples.store(0);
    }
    bool fetch(const char *link,bool upgrade=false){
        strcpy(effective,link);
        if(!url.parse(effective)){hardError="电台地址格式无效";return false;}
        probeAllowed=!piece&&!lists&&url.tlsCandidate();
        if(upgrade){url.tls=true;url.port=443;}
        manifest=false;classified=false;prefixSize=0;
        for(unsigned redirect=0;redirect<=3&&!halted();++redirect){
            http.reset();
            esp_transport_handle_t net=url.tls?esp_transport_ssl_init():esp_transport_tcp_init();
            if(!net){hardError="网络缓冲区分配失败";return false;}
            bool ok=receive(net);
            disposeSpare();
#ifdef ESP_PLATFORM
            if(!ok&&!halted()){
                netErr.store(esp_transport_get_errno(net));
                auto *h=esp_transport_get_error_handle(net);
                if(h&&url.tls){
                    int reason=0,flags=0;
                    int e=esp_tls_get_and_clear_last_error(h,&reason,&flags);
                    tlsError.store(e?e:reason);
                }
            }
#endif
            esp_transport_destroy(net);
            if(!ok)return false;
            if(!http.redirect)return finishBody();
            probeAllowed=false;
            bool secureOnly=url.tls;
            if(!resolveUrl(effective,http.location,effective)||!url.parse(effective)||(secureOnly&&!url.tls))break;
        }
        hardError="跳转过多或地址无效，不允许 HTTPS 降级";
        return false;
    }
    void run(){
        clearFormat();
        hardError=nullptr;hz=cursor=count=0;live=shortPrefix=cdn=false;
        handoffs.store(0);probes.store(0);standby.store(false);flow.reset();
        attempt.store(0);recoveries.store(0);clearAttempt();
        bool tlsRoute=false,testing=false,healthy=false;
        startedAt=millis();
        stalls.store(0);duplicates.store(0);tlsTries.store(0);transitMs.store(0);secure.store(false);
        readAt.store(0);writeAt.store(0);badFrame.store(false);dry.store(false);finished.store(false);
        readySamples.store(0);targetMs.store(initialMs);resyncs.store(0);wireBytes.store(0);
        worstWait.store(0);lastStatus.store(0);lastDrop.store("");
        for(unsigned failures=0;!halted();){
            if(!onlineLink.load()){
                uint32_t lost=millis();
                while(!onlineLink.load()&&!halted()&&millis()-lost<30000u){
                    phase.store(Offline);vTaskDelay(pdMS_TO_TICKS(100));
                }
                if(halted())break;
                if(!onlineLink.load()){hardError="家庭网络尚未恢复，请联网后重新播放";break;}
            }
            if(!live)phase.store(Connecting);
            uint32_t before=millis();
            allowRetry=failures==0||healthy;
            if(stream(tlsRoute)||halted()||badFrame.load())break;
            if(testing){
                // 仅在原地址为 HTTP 且曾卡住时尝试同主机 HTTPS 一次。证书由系统校验。
                // 之前 HTTP 成功播放不代表这次自动试连成功。自动试连没有可用音频时
                // 重试用户原始 HTTP。显式 HTTPS、跳转和已接管的加密连接不降级。
                if(probeAllowed&&(!live||!delivered)){tlsRoute=false;hardError=nullptr;}
                testing=false;
            }
            if(hardError)break;
            unsigned span=millis()-before;
            // 交接会重置单个 socket 的统计。衡量连续失败预算时需计入前后所有有效帧。
            uint64_t media=hz?delivered*1000/hz:0;
            // 任何未起播的直播中断都丢弃首段，包括 EOF 和 TLS 断开。
            // 已开播才保留完整帧和历史窗口。不能拿不连续的前缀拼成一次起播。
            dropPrefix(stalled);
            if(stalled&&probeAllowed&&!tlsTries.load()&&(!cdn||retries.load()>=1)){
                tlsRoute=testing=true;
                tlsTries.fetch_add(1);
            }
            // 慢源每次吐一小段也会重试耗尽，不以收到几个帧为由永远重连。
            if(!onlineLink.load())continue;
            healthy=live&&decoded.load()&&media>=6000&&media>=span-span/5;
            if(healthy)failures=0;
            if(failures>=6||(!live&&millis()-startedAt>=100000)){
                hardError=stalls.load()?"电台供给不足，请稍后再试或更换同一电台的线路":
                                        "未能持续连接电台，请检查网络和地址";
                break;
            }
            if(!live||!readySamples.load())phase.store(Retrying);
            retries.fetch_add(1);
            uint32_t wait=150u<<failures++;
            uint32_t next=millis()+(wait<3000?wait:3000);
            while(!halted()&&int32_t(next-millis())>0)vTaskDelay(pdMS_TO_TICKS(25));
        }
        if(live){
            finished.store(true);
            while(!dry.load()&&!badFrame.load()&&!halted()&&speakerDriver::detail::snapshot().data==token())
                vTaskDelay(pdMS_TO_TICKS(10));
            if(!halted()){
                if(release())++version;
                else if(speakerDriver::failed())hardError="扬声器输出失败，请稍后重试";
            }
            // 即使用户切台也等待 I²S 最后的淡出，避免访问已释放的缓冲区。
            while(!speakerDriver::releasedFile(token()))vTaskDelay(1);
        }
        transitMs.store(millis()-startedAt);
        readySamples.store(0);
        freeBuffers();
        if(badFrame.load())hardError="音频帧解码失败，请检查编码格式";
        if(hardError&&!halted()){fault.store(hardError);phase.store(Failed);}
        else phase.store(Idle);
    }
};
} // namespace boxRadio
