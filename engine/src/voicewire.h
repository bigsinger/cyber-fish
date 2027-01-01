#pragma once
// 小智 v1 全双向 WebSocket 通道。一个音频任务持有会话，所有网络及编解码工作
// 在独立任务中完成。接收和发送的单位都是单声道 16 kHz int16_t 采样点。
#include <Arduino.h>
#include <atomic>
#include <new>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <esp_transport_ssl.h>
#include <esp_transport_tcp.h>
#include <esp_transport_ws.h>
#include <impl/esp_opus_enc.h>
#include <impl/esp_opus_dec.h>
#include <cJSON.h>
#include "voiceecho.h"

// Arduino 同名头文件声明的是另一套证书包。这里使用 SDK 编入的根证书集。
extern "C" esp_err_t esp_crt_bundle_attach(void *);

namespace voicewire {
using Transcript = void (*)(const char *);
namespace wire {
enum Phase : uint32_t { Idle, Connecting, Ready, Listening, Waiting, Speaking, Done, Failed };
static std::atomic<uint32_t> phase{Idle};
static std::atomic<const char *> fault{""};
static std::atomic<bool> busy{false};
static std::atomic<unsigned> stackFree{0},underruns{0},maxDecodeUs{0};
static bool fail(const char *why) {
    fault.store(why);
    phase.store(Failed);
    return false;
}
static bool ascii(const char *s, size_t limit) {
    if (!s) return false;
    for (size_t i=0; s[i]; ++i)
        if (i>=limit || (uint8_t)s[i]<33 || (uint8_t)s[i]>126) return false;
    return true;
}
static bool ident(const char *s, size_t limit) {
    if (!ascii(s,limit)) return false;
    for (; *s; ++s) if (!isalnum((unsigned char)*s) && !strchr("._-",*s)) return false;
    return true;
}
// 仅接受十进制 IPv4，规避 DNS 重绑定及八进制歧义。
static bool localIPv4(const char *p) {
    unsigned octet[4];
    for (unsigned i=0; i<4; ++i) {
        if (!isdigit(*p) || (*p=='0' && isdigit(p[1]))) return false;
        unsigned v=0;
        do {v=10*v+(*p++-'0'); if (v>255) return false;} while (isdigit(*p));
        octet[i]=v;
        if (i<3 && *p++!='.') return false;
    }
    return !*p && (octet[0]==10 || (octet[0]==172 && octet[1]>=16 && octet[1]<=31)
                 || (octet[0]==192 && octet[1]==168));
}
struct Endpoint {
    bool tls=false;
    int port=0;
    char host[128]{}, path[241]{};
    bool parse(const char *url) {
        if (!ascii(url,240) || strpbrk(url,"#\\@")) return false;
        tls=!strncmp(url,"wss://",6);
        if (!tls && strncmp(url,"ws://",5)) return false;
        const char *begin=url+(tls?6:5), *p=begin;
        while (*p && *p!=':' && *p!='/') {
            if (!isalnum(*p) && *p!='.' && *p!='-') return false;
            ++p;
        }
        if (p==begin || size_t(p-begin)>=sizeof(host)) return false;
        memcpy(host,begin,p-begin);
        host[p-begin]=0;
        if (!tls && !localIPv4(host)) return false;
        port=tls?443:80;
        if (*p==':') {
            ++p; port=0;
            while (isdigit(*p)) {
                port=port*10+(*p++-'0');
                if (port>65535) return false;
            }
            if (!port || (*p && *p!='/')) return false;
        }
        strcpy(path,*p?p:"/");
        return true;
    }
};

// 每个方向各一个单写单读环，索引单调递增。容量为 2 的幂，溢出后仍可正确取模。
template<unsigned N> struct Samples {
    static_assert((N&(N-1))==0,"ring size");
    std::atomic<unsigned> head{0}, tail{0};
    int16_t data[N];
    unsigned count() const {return head.load()-tail.load();}
    unsigned writable() const {return N-count();}
    bool push(const int16_t *pcm,unsigned n) {
        unsigned h=head.load();
        if (n>N-(h-tail.load())) return false;
        unsigned start=h&(N-1), first=n<N-start?n:N-start;
        memcpy(data+start,pcm,first*2);
        if (n>first) memcpy(data,pcm+first,(n-first)*2);
        head.store(h+n);
        return true;
    }
    unsigned pop(int16_t *pcm,unsigned n) {
        unsigned t=tail.load(), available=head.load()-t;
        if (n>available) n=available;
        unsigned start=t&(N-1),first=n<N-start?n:N-start;
        memcpy(pcm,data+start,first*2);
        if (n>first) memcpy(pcm+first,data,(n-first)*2);
        tail.store(t+n);
        return n;
    }
};

constexpr unsigned frame=960, rxCapacity=65536, maxFrame=1920;
struct Buffers {
#ifdef CYBERBOX_PLUGIN_METER
    services::meter::Charge buffersMemory{0,0,sizeof(Buffers)};
#endif
    Samples<16384> mic;
    Samples<rxCapacity> speaker;
    // 每 8 个采样一个标记，跟随 PCM 同时入队出队。网络的分句时间早于实际发声。
    uint8_t guarded[rxCapacity/8]{};
    alignas(4) int16_t pcm[maxFrame];
    alignas(4) char packet[8193];
    char headers[544], heard[384], speech[241]{};
    Endpoint ep;
};
struct Session {
#ifdef CYBERBOX_PLUGIN_METER
    services::meter::Charge sessionMemory{0,sizeof(Session)};
#endif
    // 会话控制放在内部 RAM，大块音频和网络缓冲区按需在 PSRAM 分配。
    std::atomic<unsigned> refs{2};
    std::atomic<bool> again{false},goodbye{false};
    std::atomic<bool> cancel{false}, notifyAbort{false}, wakeAbort{false}, finish{false}, eof{false}, transcript{false};
    Buffers *b=nullptr;
    Transcript handler=nullptr;
    bool automatic=false, startedPlayback=false, officialSpeech=false;
    esp_transport_handle_t net=nullptr, ws=nullptr;
    void *enc=nullptr, *dec=nullptr;
    char id[97]{};
    bool sentStart=false, connected=false;
    voiceEcho::Phrase phrase;
    bool guardSentence=false, protect=false, low=false;
    uint32_t lastEvent=0, lastPing=0;
    void release() {
        if (refs.fetch_sub(1)!=1) return;
        if (b) {
            // 尤其不要让令牌和上次识别结果留在随后重用的堆内存中。
            memset(b->headers,0,sizeof(b->headers));
            memset(b->heard,0,sizeof(b->heard));
            memset(b->speech,0,sizeof(b->speech));
            b->~Buffers();
            heap_caps_free(b);
        }
        this->~Session();
        heap_caps_free(this);
        busy.store(false);
    }
    bool writeFrame(unsigned op, char *p, int n) {
        // IDF 4.4 的 WS 发送函数就地加掩码和还原，传入的内存必须可写。
        auto code=static_cast<ws_transport_opcodes_t>(op|WS_TRANSPORT_OPCODES_FIN);
        return esp_transport_ws_send_raw(ws,code,p,n,900)==n;
    }
    bool control(const char *fields) {
        int n=snprintf(b->packet,sizeof(b->packet),
            "{\"session_id\":\"%s\",%s}",id,fields);
        return n>0 && n<int(sizeof(b->packet)) && writeFrame(WS_TRANSPORT_OPCODES_TEXT,b->packet,n);
    }
    bool connect() {
        net=b->ep.tls?esp_transport_ssl_init():esp_transport_tcp_init();
        if (!net) return fail("语音网络内存不足");
        if (b->ep.tls) esp_transport_ssl_crt_bundle_attach(net,esp_crt_bundle_attach);
        ws=esp_transport_ws_init(net);
        if (!ws) return fail("语音连接内存不足");
        esp_transport_ws_config_t config={};
        config.ws_path=b->ep.path;
        config.headers=b->headers;
        config.user_agent="CyberBox/1";
        if (esp_transport_ws_set_config(ws,&config)!=ESP_OK) return fail("语音请求头过长");
        if (esp_transport_connect(ws,b->ep.host,b->ep.port,6500)<0)
            return fail(b->ep.tls?"WSS 连接失败，请检查时间、证书和授权":"局域网语音服务连接失败");
        if (cancel.load()) return false;
        connected=true;
        strcpy(b->packet,"{\"type\":\"hello\",\"version\":1,\"transport\":\"websocket\","
                         "\"audio_params\":{\"format\":\"opus\",\"sample_rate\":16000,"
                         "\"channels\":1,\"frame_duration\":60}}");
        lastEvent=lastPing=millis();
        return writeFrame(WS_TRANSPORT_OPCODES_TEXT,b->packet,strlen(b->packet)) || fail("语音握手发送失败");
    }
    bool up() {
        if (!enc) {
            esp_opus_enc_config_t cfg={};
            cfg.sample_rate=16000; cfg.channel=1; cfg.bits_per_sample=16;
            cfg.bitrate=20000; cfg.complexity=0;
            cfg.frame_duration=ESP_OPUS_ENC_FRAME_DURATION_60_MS;
            cfg.application_mode=ESP_OPUS_ENC_APPLICATION_VOIP;
            cfg.enable_vbr=true;
            if (esp_opus_enc_open(&cfg,sizeof(cfg),&enc)!=ESP_AUDIO_ERR_OK) return fail("Opus 编码器启动失败");
        }
        unsigned n=b->mic.pop(b->pcm,frame);
        if (n<frame) memset(b->pcm+n,0,(frame-n)*2);
        esp_audio_enc_in_frame_t in={};
        esp_audio_enc_out_frame_t out={};
        in.buffer=(uint8_t*)b->pcm; in.len=frame*2;
        out.buffer=(uint8_t*)b->packet; out.len=sizeof(b->packet)-1;
        if (esp_opus_enc_process(enc,&in,&out)!=ESP_AUDIO_ERR_OK || !out.encoded_bytes || out.encoded_bytes>out.len)
            return fail("Opus 编码失败");
        if (cancel.load()) return false;
        return writeFrame(WS_TRANSPORT_OPCODES_BINARY,b->packet,out.encoded_bytes)||fail("上传语音失败");
    }
    bool down(unsigned n) {
        if (!sentStart || !n) return true;
        phase.store(Speaking);
        if (!dec) {
            // 下行 Opus 一帧 60 ms。解码优先于回声消除和唤醒推理，低于屏幕和音频 DMA。
            vTaskPrioritySet(nullptr,tskIDLE_PRIORITY+5);
            if (enc) {esp_opus_enc_close(enc); enc=nullptr;}
            // Opus 可直接解码到 16 kHz。服务端以 24/48 kHz 合成时也无需另做重采样。
            esp_opus_dec_cfg_t cfg={};
            cfg.sample_rate=16000; cfg.channel=1;
            cfg.frame_duration=ESP_OPUS_DEC_FRAME_DURATION_120_MS;
            if (esp_opus_dec_open(&cfg,sizeof(cfg),&dec)!=ESP_AUDIO_ERR_OK) return fail("Opus 解码器启动失败");
        }
        esp_audio_dec_in_raw_t in={};
        esp_audio_dec_out_frame_t out={};
        esp_audio_dec_info_t info={};
        in.buffer=(uint8_t*)b->packet; in.len=n;
        out.buffer=(uint8_t*)b->pcm; out.len=sizeof(b->pcm);
        const uint32_t start=micros();
        if (esp_opus_dec_decode(dec,&in,&out,&info)!=ESP_AUDIO_ERR_OK || !out.decoded_size ||
            out.decoded_size>sizeof(b->pcm) || (out.decoded_size&1)) return fail("语音回包无法解码");
        const unsigned cost=micros()-start;
        if(cost>maxDecodeUs.load())maxDecodeUs.store(cost);
        const unsigned samples=out.decoded_size/2;
        if(samples%8)return fail("语音帧长度异常");
        const unsigned startBlock=b->speaker.head.load()/8;
        for(unsigned i=0;i<samples/8;++i)b->guarded[(startBlock+i)%(rxCapacity/8)]=guardSentence;
        return b->speaker.push(b->pcm,samples)||fail("语音回放缓冲区已满");
    }
    static const char *stringField(cJSON *root,const char *name) {
        cJSON *item=cJSON_GetObjectItemCaseSensitive(root,name);
        return cJSON_IsString(item)&&item->valuestring ? item->valuestring:"";
    }
    bool message(cJSON *root) {
        if (!cJSON_IsObject(root)) return fail("语音控制消息格式错误");
        const char *kind=stringField(root,"type");
        if (!strcmp(kind,"error")||(!strcmp(kind,"alert")&&
               !strcmp(stringField(root,"status"),"ERROR")))
            return fail("语音服务未接受请求，请检查绑定和服务配置");
        if (!strcmp(kind,"hello")) {
            const char *sid=stringField(root,"session_id");
            auto *params=cJSON_GetObjectItemCaseSensitive(root,"audio_params");
            auto *v=cJSON_GetObjectItemCaseSensitive(root,"version");
            const char *format=stringField(params,"format");
            if (phase.load()!=Connecting || strcmp(stringField(root,"transport"),"websocket") ||
                (v && (!cJSON_IsNumber(v)||v->valueint!=1)) ||
                (*format && strcmp(format,"opus")) || !ident(sid,sizeof(id)-1))
                return fail("需要小智 WebSocket v1 和 Opus");
            strcpy(id,sid);
            phase.store(Ready);
            return true;
        }
        if (!sentStart) return true;
        const char *sid=stringField(root,"session_id");
        if (*id && *sid && strcmp(sid,id)) return true;
        if (!strcmp(kind,"stt")) {
            if (b->speech[0]) return true; // 朗读请求永不向玩法分发转写文本。
            const char *text=stringField(root,"text");
            if (*text && strlen(text)<sizeof(b->heard) && !transcript.load()) {
                strcpy(b->heard,text);
                transcript.store(true);
            }
            if (automatic && phase.load()==Listening) phase.store(Waiting);
        } else if (!strcmp(kind,"tts")) {
            const char *s=stringField(root,"state");
            if (!strcmp(s,"start")||!strcmp(s,"sentence_start")){
                // 某些服务不发字幕。没有字幕时仍按本地唤醒词与回声消除判断。
                guardSentence=phrase.feed(stringField(root,"text"));
                phase.store(Speaking);
            }
            if (!strcmp(s,"stop")) eof.store(true);
        } else if (!strcmp(kind,"goodbye")) {goodbye.store(true);eof.store(true);}
        return true;
    }
    bool readMessage() {
        // poll 使用短超时。确定有帧后给同一帧的剩余 TCP 分片独立的读取时限。
        int r=esp_transport_read(ws,b->packet,sizeof(b->packet)-1,1000);
        if (r<0) return fail("语音服务已断开");
        if (!r) return true;
        unsigned expected=esp_transport_ws_get_read_payload_len(ws);
        auto op=esp_transport_ws_get_read_opcode(ws);
        if (expected>=sizeof(b->packet)||expected<(unsigned)r) return fail("语音回包长度异常");
        while ((unsigned)r<expected && !cancel.load()) {
            int n=esp_transport_read(ws,b->packet+r,expected-r,1000);
            if (n<=0) return fail("语音回包不完整");
            r+=n;
        }
        if (cancel.load()) return false;
        if(op==WS_TRANSPORT_OPCODES_BINARY||op==WS_TRANSPORT_OPCODES_TEXT)lastEvent=millis();
        if (op==WS_TRANSPORT_OPCODES_BINARY) return down(r);
        if (op!=WS_TRANSPORT_OPCODES_TEXT) return true;
        b->packet[r]=0;
        // 用平浅对象传输控制信息，避免恶意深层嵌套耗尽任务栈。
        unsigned depth=0; bool quoted=false;
        for (int i=0;i<r;++i) {
            char c=b->packet[i];
            if (quoted && c=='\\') {++i;continue;}
            if (c=='"') quoted=!quoted;
            if (!quoted && (c=='['||c=='{') && ++depth>12) return fail("语音控制消息嵌套过深");
            if (!quoted && (c==']'||c=='}') && depth) --depth;
        }
        auto *root=cJSON_Parse(b->packet);
        bool ok=message(root);
        cJSON_Delete(root);
        return ok;
    }
    bool synthesize() {
        // 官方 detect 只允许固定唤醒词。任意文字只给用户选择的自定义 TTS 服务。
        const char *prompt=officialSpeech?"你好小智":b->speech;
        cJSON *msg=cJSON_CreateObject();
        bool ok=msg && cJSON_AddStringToObject(msg,"session_id",id)
            && cJSON_AddStringToObject(msg,"type",officialSpeech?"listen":"tts")
            && cJSON_AddStringToObject(msg,"state",officialSpeech?"detect":"synthesize")
            && cJSON_AddStringToObject(msg,"text",prompt)
            && cJSON_PrintPreallocated(msg,b->packet,sizeof(b->packet),0);
        cJSON_Delete(msg);
        if (cancel.load()) return false;
        if (!ok || !writeFrame(WS_TRANSPORT_OPCODES_TEXT,b->packet,strlen(b->packet)))
            return fail("语音朗读请求失败");
        sentStart=true;
        lastEvent=millis();
        return true;
    }
    bool outgoing() {
        if (!sentStart) {
            if (!control(automatic?"\"type\":\"listen\",\"state\":\"start\",\"mode\":\"auto\"":
                                   "\"type\":\"listen\",\"state\":\"start\",\"mode\":\"manual\""))
                return fail("语音监听请求失败");
            sentStart=true;
            lastEvent=millis();
        }
        bool flush=finish.load();
        unsigned available=b->mic.count();
        if (available>=frame || (flush&&available)) return up();
        if (flush) {
            if (!control("\"type\":\"listen\",\"state\":\"stop\"")) return fail("语音结束请求失败");
            phase.store(Waiting);
            lastEvent=millis();
        }
        return true;
    }
    void run() {
        if (!connect()) return;
        while (!cancel.load() && phase.load()!=Failed) {
            if(eof.load()){
                if(goodbye.load())return;
                // 已收到 tts.stop。等扬声器彻底播完再重用本次会话，不能踩掉尾包。
                if(!again.exchange(false)){delay(6);continue;}
                if(enc){esp_opus_enc_close(enc);enc=nullptr;}
                if(dec){esp_opus_dec_close(dec);dec=nullptr;}
                vTaskPrioritySet(nullptr,tskIDLE_PRIORITY+2);
                b->mic.tail.store(b->mic.head.load());
                b->speaker.tail.store(b->speaker.head.load());
                memset(b->heard,0,sizeof b->heard);
                memset(b->speech,0,sizeof b->speech);
                sentStart=false;officialSpeech=false;automatic=false;
                guardSentence=false;phrase.matched=0;
                finish.store(false);transcript.store(false);
                lastEvent=millis();eof.store(false);
                phase.store(Ready);
                continue;
            }
            auto mode=phase.load();
            if (mode==Waiting && !sentStart && !synthesize()) return;
            if (mode==Listening && !outgoing()) return;
            // 让 TCP 窗口自然产生背压，不丢弃长回复的中间片段。
            if (b->speaker.count()>rxCapacity-maxFrame) {delay(8);continue;}
            uint32_t now=millis();
            if (now-lastEvent>(phase.load()==Connecting?7500u:phase.load()==Waiting?10000u:45000u)) {fail("语音服务响应超时");return;}
            if (now-lastPing>12000) {
                if (!writeFrame(WS_TRANSPORT_OPCODES_PING,nullptr,0)) {fail("语音连接已中断");return;}
                lastPing=now;
            }
            int wait=b->mic.count()>=frame && phase.load()==Listening?0:6;
            int poll=esp_transport_poll_read(ws,wait);
            if (poll<0) {fail("语音连接已断开");return;}
            if (poll && !readMessage()) return;
            // 追发首句和一次收到多帧时，套接字可能持续可读，给同核空闲任务留时隙。
            if (poll || !wait) vTaskDelay(1);
        }
    }
    static void task(void *arg) {
#ifdef CYBERBOX_PLUGIN_METER
        // 网络处理借用宿主音频线程，只归属这次会话的 CPU，不重复计算常驻的线程栈。
        services::meter::Scope wireMeter(0);
#endif
        Session *s=(Session*)arg;
        if(!s->cancel.load())s->run();
        stackFree.store(uxTaskGetStackHighWaterMark(nullptr));
        if (s->ws) {
            if (s->sentStart && s->notifyAbort.load())
                s->control(s->wakeAbort.load()?"\"type\":\"abort\",\"reason\":\"wake_word_detected\"":"\"type\":\"abort\"");
            if (s->connected) s->writeFrame(WS_TRANSPORT_OPCODES_CLOSE,nullptr,0);
            esp_transport_destroy(s->ws);
        }
        if (s->net) esp_transport_destroy(s->net);
        if (s->enc) esp_opus_enc_close(s->enc);
        if (s->dec) esp_opus_dec_close(s->dec);
        if (s->cancel.load()) {phase.store(Idle);fault.store("");}
        s->release();
    }
};
static Session *session=nullptr; // 仅供音频任务持有和操作。
} // namespace wire

static const char *state() {
    static const char *const names[]={"idle","connecting","ready","listening","waiting","speaking","done","error"};
    return names[wire::phase.load()];
}
static const char *error() {return wire::fault.load();}
static bool validUrl(const char *url) {wire::Endpoint ep;return ep.parse(url);}
static bool ready() {return wire::phase.load()==wire::Ready;}
static bool speaking() {return wire::phase.load()==wire::Speaking;}
// tts.start 只表示服务准备合成。在真正收到音频前不启动功放和双工检测。
static bool buffered(){
    const auto *s=wire::session;
    return s&&(s->eof.load()||s->b->speaker.count()>=wire::frame*18);
}
static bool start(const char *url,const char *token,Transcript onText,const char *clientId=nullptr) {
    using namespace wire;
    if (session) return false;
    if (busy.load()) return fail("上次语音连接正在退出");
    phase.store(Connecting); fault.store("");underruns.store(0);maxDecodeUs.store(0);
    Endpoint ep;
    if (!ep.parse(url)) return fail("请设置 WSS 或局域网 IPv4 的 ws 地址");
    if (!token) token="";
    if (!strncmp(token,"Bearer ",7)) token+=7;
    if (*token && !ep.tls) return fail("令牌只能用于 WSS 加密连接");
    if (!ascii(token,320) || (clientId&&!ident(clientId,64))) return fail("语音授权或客户端编号格式不正确");
    auto *raw=heap_caps_malloc(sizeof(Session),MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    if (!raw) return fail("语音任务内存不足");
    auto *s=new(raw) Session;
    auto *mem=heap_caps_malloc(sizeof(Buffers),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if (!mem) {
        s->~Session();heap_caps_free(s);
        return fail("语音缓冲内存不足");
    }
    s->b=new(mem) Buffers;
    s->b->ep=ep; s->handler=onText;
    uint8_t mac[6]={};
    esp_read_mac(mac,ESP_MAC_WIFI_STA);
    char device[18], defId[37];
    snprintf(device,sizeof(device),"%02x:%02x:%02x:%02x:%02x:%02x",mac[0],mac[1],mac[2],mac[3],mac[4],mac[5]);
    snprintf(defId,sizeof(defId),"63796265-7262-4f78-8000-%02x%02x%02x%02x%02x%02x",mac[0],mac[1],mac[2],mac[3],mac[4],mac[5]);
    int n=snprintf(s->b->headers,sizeof(s->b->headers),
        "Protocol-Version: 1\r\nDevice-Id: %s\r\nClient-Id: %s\r\n%s%s%s",
        device,(clientId&&*clientId)?clientId:defId,*token?"Authorization: Bearer ":"",token,*token?"\r\n":"");
    busy.store(true);
    if (n<0 || n>=int(sizeof(s->b->headers)) ||
        !speakerDriver::queueNetwork(Session::task,s)) {
        s->refs.store(1);s->release();
        return fail("无法启动语音任务");
    }
    session=s;
    return true;
}
static bool listen(bool automatic=false) {
    using namespace wire;
    if (!session || !ready()) return false;
    session->automatic=automatic;
    phase.store(Listening);
    return true;
}
// 文本与采音两种入口互斥。朗读会话从 Ready 直接进入 Waiting，不启动上传。
static bool speak(const char *text,bool official) {
    using namespace wire;
    if (!session || !ready()) return false;
    if (!text || !*text || strlen(text)>240) return fail("朗读文本须在 1 至 240 字节之间");
    strcpy(session->b->speech,official?"你好小智":text);
    session->officialSpeech=official;
    phase.store(Waiting);
    return true;
}
static size_t writable() {
    using namespace wire;
    return session && phase.load()==Listening && !session->finish.load()
        ? session->b->mic.writable() : 0;
}
static bool send(const int16_t *pcm,size_t n) {
    using namespace wire;
    if (!session || phase.load()==Failed || (!pcm&&n)) return false;
    if (!n || phase.load()!=Listening || session->finish.load()) return true;
    return session->b->mic.push(pcm,n)||fail("语音上传积压，请检查网络");
}
static bool finish() {
    if (!wire::session || wire::phase.load()==wire::Failed) return false;
    wire::session->finish.store(true);
    return true;
}
static int receive(int16_t *dst,size_t capacity) {
    using namespace wire;
    auto *s=session;
    if (!s || phase.load()==Failed) return 0;
    // 主题切换可能等渲染线程。只允许在启动和释放功放时交付转写。
    if (!dst&&s->transcript.load()) {
        if (s->handler) s->handler(s->b->heard);
        if (session!=s) return 0;
        s->transcript.store(false);
    }
    if (!dst || !capacity) return 0;
    // Opus 一帧 60 ms，功放一块 8 ms。避免在帧的 4 ms 尾巴处插入静音。
    bool final=s->eof.load();
    unsigned have=s->b->speaker.count();
    // 已开始播放才借用少量 DMA 余量，避免仅缺几毫秒就退回半秒重缓冲。
    // 不在常规送音路径等待，遇到网络停顿最多等两次 2 ms。
    if(s->startedPlayback&&!final&&have<capacity){
        for(int i=0;i<2&&!final&&have<capacity&&phase.load()!=Failed;++i){
            delay(2);final=s->eof.load();have=s->b->speaker.count();
        }
    }
    s->low=!final&&have<(s->low?12u:6u)*frame;
    s->protect=false;
    if (!final && ((!s->startedPlayback && have<frame*9) || have<capacity)) {
        if (s->startedPlayback) {s->startedPlayback=false;underruns.fetch_add(1);}
        return 0;
    }
    s->startedPlayback=true;
    const unsigned begin=s->b->speaker.tail.load()/8;
    const unsigned n=have<capacity?have:unsigned(capacity);
    for(unsigned i=0;i<n/8;++i){
        if(s->b->guarded[(begin+i)%(rxCapacity/8)]){s->protect=true;break;}
    }
    return s->b->speaker.pop(dst,n);
}
static bool protectPlayback(){return wire::session&&wire::session->protect;}
static bool bufferLow(){return wire::session&&wire::session->low;}
static bool done(bool dispatch=true) {
    using namespace wire;
    if (!session || !session->eof.load() || session->b->speaker.count()) return false;
    if(dispatch)receive(nullptr,0);
    if (!session || phase.load()==Failed) return false;
    phase.store(Done);
    return true;
}
static void close() {
    using namespace wire;
    auto *s=session;
    if (!s) {phase.store(Idle);fault.store("");return;}
    session=nullptr;
    s->cancel.store(true);
    phase.store(Idle); fault.store("");
    s->release();
}
// 语音工作线程只在回放结束后调用。保留 WebSocket 与 session_id，使追问共享上下文。
// 对方主动结束或无法及时恢复时释放旧通道，下一句通过正常握手重新连接。
static bool continueTalk(){
    using namespace wire;
    auto *s=session;
    if(!s||!s->eof.load()||s->goodbye.load()||s->b->speaker.count()||phase.load()==Failed)return false;
    s->startedPlayback=s->protect=s->low=false;
    s->again.store(true);
    for(int i=0;i<32;++i){
        if(ready())return true;
        if(phase.load()==Failed)break;
        delay(4);
    }
    return false;
}
static void abort(bool wake=false) {
    if (wire::session) {
        wire::session->wakeAbort.store(wake);
        wire::session->notifyAbort.store(true);
    }
    close();
}
} // namespace voicewire
