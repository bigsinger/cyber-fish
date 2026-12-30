#pragma once
// 生产者只做网络接收。I²S 任务独占已有的 minimp3 实例，渲染任务不读网络、不解码。
namespace boxRadio {
constexpr unsigned fifoBytes=128*1024;
enum Phase:unsigned {Idle,Connecting,Buffering,Playing,Retrying,Failed};
static std::atomic<unsigned> phase{Idle},readAt{0},writeAt{0},decoded{0},gaps{0},retries{0},rate{0},bitrate{0};
static std::atomic<bool> cancel{false},finished{false},dry{false},badFrame{false},running{false};
static std::atomic<const char*> fault{""};

struct Player {
    uint8_t fifo[fifoBytes];
    HTTP http;
    Endpoint url;
    char source[urlMax+1],request[768];
    uint8_t packet[4096];
    unsigned startBytes,hz,skipped,invalid;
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
    // 从直播流中途加入时先锁定两个连续帧，允许 ID3v2 前缀和 VBR。
    bool synchronize(){
        unsigned pos=readAt.load(),bytes=writeAt.load()-pos;
        while(bytes>=8){
            uint8_t header[4];boxMp3::Info f,g;
            copy(pos,header,4);
            unsigned n=boxMp3::frameSize(header,f);
            if(n>=4&&n<=boxMp3::capacity){
                if(bytes<n+4)break;
                copy(pos+n,header,4);
                if(boxMp3::frameSize(header,g)&&g.rate==f.rate){
                    hz=f.rate;
                    unsigned bps=(n*hz+f.samples/2)/f.samples;
                    startBytes=bps*3/4;
                    rate.store(hz);bitrate.store((bps+62)/125);
                    break;
                }
            }
            ++pos;--bytes;
            if(++skipped>65536){hardError="未识别到连续的 MP3 音频帧";return false;}
        }
        readAt.store(pos);
        return true;
    }
    int next(uint32_t at){
        auto &d=*boxMp3::work;
        if(!at){mp3dec_init(&d.dec);d.offset=d.available=invalid=0;starved=false;}
        if(d.offset==d.available){
            unsigned pos=readAt.load(),bytes=writeAt.load()-pos;
            if(starved&&bytes<startBytes&&!finished.load())return 0;
            boxMp3::Info f={};
            unsigned n=0;
            if(bytes>=4){copy(pos,d.frame,4);n=boxMp3::frameSize(d.frame,f);}
            if(bytes<4||n>bytes){
                if(finished.load())dry.store(true);
                else if(!starved){starved=true;gaps.fetch_add(1);phase.store(Buffering);}
                return 0;
            }
            if(n<4||n>boxMp3::capacity||f.rate!=hz){badFrame.store(true);return 0;}
            copy(pos,d.frame,n);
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
    bool push(const uint8_t *p,unsigned n){
        if(halted()||badFrame.load())return false;
        if(!hz)phase.store(Buffering);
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
        if(!hz&&!synchronize())return false;
        if(live){
            if(speakerDriver::detail::snapshot().data!=token()){hardError="扬声器输出已结束";return false;}
        }else if(hz&&end+n-readAt.load()>=startBytes&&!begin())return false;
        return true;
    }

    bool receive(esp_transport_handle_t net){
        if(url.tls)esp_transport_ssl_crt_bundle_attach(net,esp_crt_bundle_attach);
        if(esp_transport_connect(net,url.host,int(url.port),5000)<0||halted())return false;
        int length=url.request(request,sizeof(request));
        if(!length||esp_transport_write(net,request,length,2500)!=length)return false;
        uint32_t last=millis(),start=last;
        while(http.stage!=HTTP::End&&!halted()&&!badFrame.load()){
            if(live&&speakerDriver::detail::snapshot().data!=token()){
                hardError="扬声器输出失败，请稍后重试";return false;
            }
            int n=esp_transport_read(net,reinterpret_cast<char*>(packet),sizeof(packet),250);
            if(n<0||millis()-last>9000||(!live&&millis()-start>18000))return false;
            if(!n)continue;
            last=millis();
            if(!http.feed(packet,unsigned(n),[this](const uint8_t *p,unsigned k){return push(p,k);})){
                if(http.error)hardError=http.error;
                return false;
            }
        }
        return !halted()&&!badFrame.load();
    }
    bool stream(){
        readAt.store(0);writeAt.store(0);badFrame.store(false);dry.store(false);finished.store(false);
        hz=skipped=0;live=false;
        if(!url.parse(source)){hardError="电台地址格式无效";return false;}
        for(unsigned redirect=0;redirect<=3&&!halted();++redirect){
            http.reset();
            esp_transport_handle_t net=url.tls?esp_transport_ssl_init():esp_transport_tcp_init();
            if(!net){hardError="网络缓冲区分配失败";return false;}
            bool ok=receive(net);
            esp_transport_destroy(net);
            if(!ok)return false;
            if(!http.redirect){
                if(!hz){hardError="该地址没有可播放的 MP3 音频";return false;}
                if(!live&&!begin())return false;
                return true;
            }
            if(!url.redirect(http.location))break;
        }
        hardError="跳转过多或地址无效，不允许 HTTPS 降级";
        return false;
    }
    void run(){
        hardError=nullptr;
        for(unsigned failures=0;!halted();){
            phase.store(Connecting);
            uint32_t before=millis();
            bool complete=stream();
            if(live){
                finished.store(true);
                while(!dry.load()&&!badFrame.load()&&!halted()&&speakerDriver::detail::snapshot().data==token())
                    vTaskDelay(pdMS_TO_TICKS(10));
                // 即使 HTTP 切到另一台，也须等 I²S 任务结束最后的淡出才能复用或回收环形缓冲。
                bool interrupted=halted();
                if(!interrupted){release();++version;}
                while(!speakerDriver::releasedFile(token()))vTaskDelay(1);
                if(interrupted)break;
            }
            if(halted())break;
            if(complete&&!badFrame.load())break;
            if(hardError)break;
            if(millis()-before>=30000&&live)failures=0;
            if(failures>=4){
                hardError=badFrame.load()?"MP3 流中途损坏或采样率改变":"电台连接失败，请检查地址和网络";
                break;
            }
            phase.store(Retrying);retries.fetch_add(1);
            uint32_t next=millis()+(1000u<<failures++);
            while(!halted()&&int32_t(next-millis())>0)vTaskDelay(pdMS_TO_TICKS(50));
        }
        if(hardError&&!halted()){fault.store(hardError);phase.store(Failed);}
        else phase.store(Idle);
    }
};
} // namespace boxRadio
