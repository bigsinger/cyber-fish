#pragma once
// 生产者收包并校准帧边界。I²S 任务独占已有的 minimp3 实例，渲染任务不读网络、不解码。
namespace boxRadio {
constexpr unsigned fifoBytes=512*1024,initialMs=4800;
static std::atomic<unsigned> rate{0},readySamples{0},targetMs{initialMs},resyncs{0},wireBytes{0},worstWait{0},lastStatus{0};
static std::atomic<const char*> lastDrop{""};
static unsigned bufferedMs(){
    unsigned hz=rate.load();
    return hz?unsigned(uint64_t(readySamples.load())*1000/hz):0;
}
enum Phase:unsigned {Idle,Connecting,Buffering,Playing,Retrying,Failed};
static std::atomic<unsigned> phase{Idle},readAt{0},writeAt{0},decoded{0},gaps{0},retries{0},bitrate{0};
static std::atomic<bool> cancel{false},finished{false},dry{false},badFrame{false},running{false};
static std::atomic<const char*> fault{""};

struct Player {
    uint8_t fifo[fifoBytes];
    HTTP http;
    Endpoint url;
    char source[urlMax+1],request[768];
    uint8_t packet[4096];
    uint8_t carry[sizeof(packet)+boxMp3::capacity+8];
    unsigned used,hz,skipped,invalid,received;
    bool locked;
    uint32_t version;
    bool live,starved;
    const char *hardError;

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
    static void release(){
        using namespace speakerDriver::detail;
        portENTER_CRITICAL(&mux);
        if(current.data&&current.read==sample){++current.version;current.data=nullptr;error=false;}
        portEXIT_CRITICAL(&mux);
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
        writeAt.store(end+n);
        received+=samples;
        unsigned ready=readySamples.fetch_add(samples)+samples;
        return live||ready<threshold()||begin();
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
            if(!hz){
                hz=f.rate;rate.store(hz);
                bitrate.store(((bytes*hz+f.samples/2)/f.samples+62)/125);
            }else if(hz!=f.rate){hardError="MP3 流中途改变采样率";return false;}
            if(skipped&&received)resyncs.fetch_add(1);
            skipped=0;locked=true;
            if(!enqueue(head,bytes,f.samples))return false;
            pos+=bytes;
        }
        used-=pos;
        if(used&&pos)memmove(carry,carry+pos,used);
        return true;
    }
    bool receive(esp_transport_handle_t net){
        if(url.tls)esp_transport_ssl_crt_bundle_attach(net,esp_crt_bundle_attach);
        if(esp_transport_connect(net,url.host,int(url.port),5000)<0||halted()){
            lastDrop.store("connect");return false;
        }
        int length=url.request(request,sizeof(request));
        if(!length||esp_transport_write(net,request,length,2500)!=length){
            lastDrop.store("request");return false;
        }
        uint32_t last=millis(),start=last;
        while(http.stage!=HTTP::End&&!halted()&&!badFrame.load()){
            if(live&&speakerDriver::detail::snapshot().data!=token()){
                hardError="扬声器输出失败，请稍后重试";return false;
            }
            int n=esp_transport_read(net,reinterpret_cast<char*>(packet),sizeof(packet),250);
            unsigned wait=millis()-last;
            if(wait>worstWait.load())worstWait.store(wait);
            if(n<=0){
                unsigned limit=(!http.sized&&live&&bufferedMs()<1600)?4200:9000;
                if(!n&&wait<limit)continue;
                lastDrop.store(n<0?"disconnect":"timeout");
                if(http.sized&&!http.chunked&&http.left)hardError="音频文件传输中断";
                return false;
            }
            wireBytes.fetch_add(unsigned(n));
            bool ok=http.feed(packet,unsigned(n),[this](const uint8_t *p,unsigned k){return push(p,k);});
            if(http.status)lastStatus.store(http.status);
            if(!ok){
                if(http.error)hardError=http.error;
                return false;
            }
            // 环形缓冲满时的生产者等待不算网络抖动。
            last=millis();
            if(!live&&last-start>24000){lastDrop.store("slow");return false;}
        }
        return !halted()&&!badFrame.load();
    }
    bool stream(){
        used=skipped=received=0;locked=false;
        if(!url.parse(source)){hardError="电台地址格式无效";return false;}
        for(unsigned redirect=0;redirect<=3&&!halted();++redirect){
            http.reset();
            esp_transport_handle_t net=url.tls?esp_transport_ssl_init():esp_transport_tcp_init();
            if(!net){hardError="网络缓冲区分配失败";return false;}
            bool ok=receive(net);
            esp_transport_destroy(net);
            if(!ok)return false;
            if(!http.redirect){
                if(!received){hardError="该地址没有可播放的 MP3 音频";return false;}
                if(!live&&!begin())return false;
                return true;
            }
            if(!url.redirect(http.location))break;
        }
        hardError="跳转过多或地址无效，不允许 HTTPS 降级";
        return false;
    }
    void run(){
        hardError=nullptr;hz=0;live=false;
        readAt.store(0);writeAt.store(0);badFrame.store(false);dry.store(false);finished.store(false);
        readySamples.store(0);targetMs.store(initialMs);resyncs.store(0);wireBytes.store(0);
        worstWait.store(0);lastStatus.store(0);lastDrop.store("");
        for(unsigned failures=0;!halted();){
            if(!live)phase.store(Connecting);
            if(stream()||halted()||hardError||badFrame.load())break;
            // 直播重连与解码并行，不撤销 I²S，也不从头播放定长文件。
            if(hz&&received>=hz*2)failures=0;
            if(failures>=6){hardError="电台连接失败，请检查地址和网络";break;}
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
            if(!halted()){release();++version;}
            // 即使用户切台也等待 I²S 最后的淡出，避免访问已释放的缓冲区。
            while(!speakerDriver::releasedFile(token()))vTaskDelay(1);
        }
        readySamples.store(0);
        if(badFrame.load())hardError="MP3 流中途损坏";
        if(hardError&&!halted()){fault.store(hardError);phase.store(Failed);}
        else phase.store(Idle);
    }
};
} // namespace boxRadio
