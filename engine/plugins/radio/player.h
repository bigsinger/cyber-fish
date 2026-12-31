#pragma once
// 生产者收包并校准帧边界。I²S 任务独占已有的 minimp3 实例，渲染任务不读网络、不解码。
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
static std::atomic<int> netErr{0},tlsError{0};
static void clearAttempt(){
    attemptBytes.store(0);attemptStatus.store(0);connectMs.store(0);waitMs.store(0);
    netErr.store(0);tlsError.store(0);
}
static std::atomic<unsigned> phase{Idle},readAt{0},writeAt{0},decoded{0},gaps{0},retries{0},bitrate{0};
static std::atomic<bool> cancel{false},finished{false},dry{false},badFrame{false},running{false};
static std::atomic<const char*> fault{""};

struct Player {
    uint8_t fifo[fifoBytes];
    HTTP http;
    Endpoint url;
    char source[urlMax+1],request[768];
    uint8_t packet[4096];
    uint8_t carry[sizeof(packet)+2*boxMp3::capacity+8];
    unsigned used,hz,skipped,invalid,received;
    // 保存最近帧在 FIFO 内的偏移，不复制 PCM。256 帧即使按最大帧长也小于 FIFO。
    static constexpr unsigned tail=256;
    static_assert(tail*boxMp3::capacity<fifoBytes,"radio history");
    unsigned recent[tail],cursor,count,repeat;
    bool locked,matchTail,stalled,probeAllowed;
    uint32_t version,startedAt;
    bool live,starved;
    const char *hardError;
    bool recovered;
#ifdef BOX_RADIO_PIPE
    unsigned relay;
#endif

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
    unsigned threshold()const{return hz*targetMs.load()/1000;}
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
                    unsigned goal=targetMs.load()+1400;
                    targetMs.store(goal<9000?goal:9000);
                }
                return 0;
            }
            if(starved&&!end&&available<threshold())return 0;
            unsigned pos=readAt.load();
            boxMp3::Info f={};
            copy(pos,d.frame,4);
            unsigned n=boxMp3::frameSize(d.frame,f);
            if(n<4||n>boxMp3::capacity||f.rate!=hz){badFrame.store(true);return 0;}
            copy(pos,d.frame,n);
            readySamples.fetch_sub(f.samples);
            readAt.store(pos+n);
            mp3dec_frame_info_t info={};
            int count=mp3dec_decode_frame(&d.dec,d.frame,int(n),d.pcm,&info);
            if(count!=int(f.samples)||info.frame_bytes!=int(n)||info.frame_offset||
               info.hz!=int(hz)||info.layer!=3||(info.channels!=1&&info.channels!=2)){
                // 直播首帧可能缺少 bit reservoir，跳过并给解码器少量恢复机会。
                if(++invalid>8)badFrame.store(true);
                return 0;
            }
            invalid=0;d.channels=unsigned(info.channels);d.offset=0;d.available=unsigned(count);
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
        received+=samples;
        unsigned ready=readySamples.fetch_add(samples)+samples;
        if(!live&&ready>=threshold()&&!begin())return false;
        if(live&&!recovered&&retries.load()){
            recovered=true;recoveries.fetch_add(1);
        }
        return true;
    }
    bool push(const uint8_t *p,unsigned n){
        if(halted()||badFrame.load())return false;
        if(!live)phase.store(Buffering);
        if(n>sizeof(carry)-used){hardError="音频分包过大";return false;}
        memcpy(carry+used,p,n);used+=n;
        unsigned pos=0;
        while(used-pos>=4){
            const uint8_t *head=carry+pos;
            boxMp3::Info f={},g={};
            unsigned bytes=boxMp3::frameSize(head,f);
            bool valid=bytes>=4&&bytes<=boxMp3::capacity;
            if(valid){
                if(used-pos<bytes+(locked?0u:4u))break;
                if(!locked)valid=boxMp3::frameSize(head+bytes,g)&&g.rate==f.rate;
            }
            if(!valid){
                locked=false;++pos;
                if(++skipped>65536){hardError="未识别到连续的 MP3 音频帧";return false;}
                continue;
            }
            if(matchTail){
                unsigned second=boxMp3::frameSize(head+bytes,g);
                if(used-pos<bytes+second)break;
                comparePrefix(head,bytes,second);
            }
            if(!hz){
                hz=f.rate;rate.store(hz);
                bitrate.store(((bytes*hz+f.samples/2)/f.samples+62)/125);
            }else if(hz!=f.rate){hardError="MP3 流中途改变采样率";return false;}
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
    bool receive(esp_transport_handle_t net){
        if(url.tls)esp_transport_ssl_crt_bundle_attach(net,esp_crt_bundle_attach);
        uint32_t dial=millis();
        int result=esp_transport_connect(net,url.host,int(url.port),url.tls?8000:5500);
        connectMs.store(millis()-dial);
        if(result<0||halted()){lastDrop.store("connect");return false;}
        secure.store(url.tls);
        int length=url.request(request,sizeof(request),!(retries.load()&1));
        if(!length){hardError="电台请求过长";return false;}
        for(int sent=0;sent<length;){
            int n=esp_transport_write(net,request+sent,length-sent,2500);
            if(n<=0||n>length-sent){lastDrop.store("request");return false;}
            sent+=n;
            if(halted())return false;
        }
        uint32_t last=millis(),start=last;
        while(http.stage!=HTTP::End&&!halted()&&!badFrame.load()){
            if(live&&speakerDriver::detail::snapshot().data!=token()){
                hardError="扬声器输出失败，请稍后重试";return false;
            }
            if(!onlineLink.load()){lastDrop.store("offline");return false;}
            int n=esp_transport_read(net,reinterpret_cast<char*>(packet),sizeof(packet),250);
            transitMs.store(millis()-startedAt);
            unsigned wait=millis()-last;
            if(wait>worstWait.load())worstWait.store(wait);
            if(n<=0){
                waitMs.store(wait);
                // 起播前允许慢首批补齐。播放中则在缓存耗尽前开始重连。
                bool broadcast=!http.sized||http.chunked;
                unsigned limit=!broadcast?9000:!live?8000:bufferedMs()<1600?4200:7000;
                if(!n&&wait<limit)continue;
                stalled=!n&&http.status==200&&(!http.sized||http.chunked);
                if(stalled)stalls.fetch_add(1);
                lastDrop.store(n<0?"disconnect":"timeout");
                if(http.sized&&!http.chunked&&http.left)hardError="音频文件传输中断";
                return false;
            }
            waitMs.store(0);attemptBytes.fetch_add(unsigned(n));
            wireBytes.fetch_add(unsigned(n));
            bool ok=http.feed(packet,unsigned(n),[this](const uint8_t *p,unsigned k){return push(p,k);});
            if(http.status){lastStatus.store(http.status);attemptStatus.store(http.status);}
            if(!ok){
                if(http.error)hardError=http.error;
                return false;
            }
            // 环形缓冲满时的生产者等待不算网络抖动。
            last=millis();
            if(!live&&last-start>20000){
                if(http.sized&&!http.chunked)hardError="音频文件传输过慢";
                else if(http.status==200){stalled=true;stalls.fetch_add(1);}
                lastDrop.store("slow");return false;
            }
        }
        return !halted()&&!badFrame.load();
    }
    void beginAttempt(){
        used=skipped=received=repeat=0;locked=stalled=recovered=false;matchTail=count>=2;
        attempt.fetch_add(1);clearAttempt();secure.store(false);
    }
    void dropPrefix(bool slow){
        if(live)return;
        if(slow)targetMs.store(6900);
        hz=cursor=count=0;
        readAt.store(0);writeAt.store(0);readySamples.store(0);
    }
    bool stream(bool tryTls){
        beginAttempt();
        if(!url.parse(source)){hardError="电台地址格式无效";return false;}
        if(tryTls){url.tls=true;url.port=443;}
        probeAllowed=url.tlsCandidate();
        for(unsigned redirect=0;redirect<=3&&!halted();++redirect){
            http.reset();
            esp_transport_handle_t net=url.tls?esp_transport_ssl_init():esp_transport_tcp_init();
            if(!net){hardError="网络缓冲区分配失败";return false;}
            bool ok=receive(net);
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
            if(!http.redirect){
                if(!received){hardError="该地址没有可播放的 MP3 音频";return false;}
                if(!live&&!begin())return false;
                return true;
            }
            probeAllowed=false;
            if(!url.redirect(http.location))break;
        }
        hardError="跳转过多或地址无效，不允许 HTTPS 降级";
        return false;
    }
#ifdef BOX_RADIO_PIPE
    void fromBrowser(){
        beginAttempt();
        auto mem=ps_malloc(sizeof(Feed));
        if(!mem){hardError="转送缓冲空间不足";return;}
        auto *pipe=new(mem) Feed(relay);
        publishFeed(pipe);
        uint32_t last=millis();
        while(!halted()&&!badFrame.load()){
            if(live&&speakerDriver::detail::snapshot().data!=token()){
                hardError="扬声器输出失败，请稍后重试";break;
            }
            const auto *block=pipe->front();
            const unsigned wait=millis()-last;
            transitMs.store(millis()-startedAt);
            if(!block){
                waitMs.store(wait);
                if(wait>=18000){
                    stalls.fetch_add(1);lastDrop.store("browser");
                    hardError="浏览器转送已中断，请保持网页打开再播放";break;
                }
                vTaskDelay(pdMS_TO_TICKS(15));continue;
            }
            if(block->reset){
                retries.fetch_add(1);dropPrefix(true);beginAttempt();
            }
            if(!block->length){
                if(!received)hardError="未收到有效 MP3 音频";
                else if(!live)begin();
                break;
            }
            if(wait>worstWait.load())worstWait.store(wait);
            waitMs.store(0);
            attemptBytes.fetch_add(block->length);wireBytes.fetch_add(block->length);
            bool ok=true;
            for(unsigned at=0;at<block->length;){
                unsigned n=block->length-at;
                if(n>sizeof(packet))n=sizeof(packet);
                if(!push(block->bytes+at,n)){ok=false;break;}
                at+=n;
            }
            pipe->pop();
            if(!ok)break;
            last=millis();
        }
        publishFeed(nullptr);
        pipe->~Feed();
        free(pipe);
    }
#endif
    void run(){
        hardError=nullptr;hz=cursor=count=0;live=false;
        attempt.store(0);recoveries.store(0);clearAttempt();
        bool tlsRoute=false,testing=false;
        startedAt=millis();
        stalls.store(0);duplicates.store(0);tlsTries.store(0);transitMs.store(0);secure.store(false);
        readAt.store(0);writeAt.store(0);badFrame.store(false);dry.store(false);finished.store(false);
        readySamples.store(0);targetMs.store(initialMs);resyncs.store(0);wireBytes.store(0);
        worstWait.store(0);lastStatus.store(0);lastDrop.store("");
#ifdef BOX_RADIO_PIPE
        if(relay)fromBrowser();
        else
#endif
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
            if(stream(tlsRoute)||halted()||badFrame.load())break;
            if(testing){
                // 仅在原地址为 HTTP 且曾卡住时尝试同主机 HTTPS 一次。证书由系统校验。
                // 试连未得到音频时恢复用户输入的原地址。已生效的 TLS 绝不回退。
                if(!received){tlsRoute=false;hardError=nullptr;}
                testing=false;
            }
            if(hardError)break;
            unsigned span=millis()-before;
            unsigned media=hz?unsigned(uint64_t(received)*1000/hz):0;
            // 任何未起播的直播中断都丢弃首段，包括 EOF 和 TLS 断开。
            // 已开播才保留完整帧和历史窗口。不能拿不连续的前缀拼成一次起播。
            dropPrefix(stalled);
            if(stalled&&probeAllowed&&!tlsTries.load()){
                tlsRoute=testing=true;
                tlsTries.fetch_add(1);
            }
            // 慢源每次吐一小段也会重试耗尽，不以收到几个帧为由永远重连。
            if(!onlineLink.load())continue;
            if(live&&decoded.load()&&media>=6000&&media>=span-span/5)failures=0;
            if(failures>=6||(!live&&millis()-startedAt>=55000)){
                hardError=stalls.load()?"电台数据不足，无法连续播放。可尝试浏览器转送":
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
        if(badFrame.load())hardError="MP3 流中途损坏";
        if(hardError&&!halted()){fault.store(hardError);phase.store(Failed);}
        else phase.store(Idle);
    }
};
} // namespace boxRadio
