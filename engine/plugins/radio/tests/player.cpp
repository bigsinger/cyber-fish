// 虚拟时钟模拟 HTTP、ICY、短时断网、I²S 消费及闹铃抢占。无网络，无真实录音。
// 使用固件原装 minimp3 解码合成静音帧，既核对音频帧总数，也检查是否发生欠载。
#undef NDEBUG
#include <assert.h>
#include <atomic>
#include <memory>
#include <string>
#include <vector>
#include <stdlib.h>
#include "../protocol.h"
#include "speakerdriver.h"
static int i2s_write(int,const void*,size_t,size_t*,int){assert(false);return -1;}
namespace notes {inline bool chars(const uint8_t*,unsigned){return true;}}
namespace boxgame {struct Archive {unsigned size;};static Archive *art;}
#define ESP_OK PARTITION_OK
#include "mp3stream.h"
#undef ESP_OK

namespace boxSound {static struct {uint8_t volume;} plan={0};}
static unsigned elapsed,samples,offset,failures,openSockets;
static unsigned sampleRemainder,connected,firstOutput,holdCount,paceBytes,headerBytes;
static unsigned delayMs=3600;
static unsigned prefixBytes,resumeMs;
static unsigned pausedLinks,httpsConnections,certChecks,partialWrites;
static bool usingTls,rejectUpgrade;
static const char *address="http://localhost/test.mp3";
static bool interrupt,outputDropped,failOutput;
static uint8_t alarmClip[32];
static unsigned rejoinAt;
static bool offlineSeen;
static void checkNetwork();
static uint32_t millis(){return elapsed;}
static void vTaskDelay(unsigned ms){
    elapsed+=ms;assert(elapsed<180000);
    checkNetwork();
    const auto r=speakerDriver::detail::snapshot();
    if(!r.data||r.data==alarmClip){
        if(samples)outputDropped=true;
        return;
    }
    if(!samples)firstOutput=elapsed-ms;
    // 保留不足一毫秒的采样余数，避免 44.1 kHz 下模拟消费者逐步落后。
    sampleRemainder+=ms*r.nativeRate;
    unsigned n=sampleRemainder/1000;
    sampleRemainder%=1000;
    while(n--){
        assert(r.read(r.data,samples++)==0);
        if(failOutput&&samples>6000){
            // 模拟 speakerDriver::worker 输出失败，原请求版本仍在，未被其他请求抢占。
            speakerDriver::detail::current.data=nullptr;
            speakerDriver::detail::error=true;
            return;
        }
        if(interrupt&&samples>6000){
            assert(speakerDriver::play(alarmClip,sizeof(alarmClip),5));
            return;
        }
    }
}
using esp_transport_handle_t=bool;
static std::string response,continuation;
static std::vector<std::string> requests;
static bool esp_transport_ssl_init(){usingTls=true;++openSockets;return true;}
static bool esp_transport_tcp_init(){usingTls=false;++openSockets;return true;}
static void esp_transport_destroy(bool){assert(openSockets);--openSockets;}
static constexpr int esp_crt_bundle_attach=0;
static void esp_transport_ssl_crt_bundle_attach(bool,int){assert(usingTls);++certChecks;}
static int esp_transport_connect(bool,const char*,int port,int){
    offset=0;
    if(usingTls){
        ++httpsConnections;
        assert(certChecks==httpsConnections&&port==443);
        if(rejectUpgrade)return -1;
    }else assert(port==80);
    if(failures){--failures;return -1;}
    requests.emplace_back();
    ++connected;
    return 0;
}
static int esp_transport_write(bool,const char *p,int n,int){
    assert(!requests.empty()&&n>0);
    if(n>43){n=43;++partialWrites;}
    requests.back().append(p,n);return n;
}
static int esp_transport_read(bool,char *p,unsigned n,int timeout){
    const std::string &wire=connected==1?response:continuation;
    if(offset>=wire.size()){
        if(connected>pausedLinks)return -1;
        vTaskDelay(timeout);return 0;
    }
    // 第一条连接的短前缀送完后暂停。仍在同一 TCP 连接上等到指定时间即可读到余下内容。
    if(connected==1&&prefixBytes&&elapsed<resumeMs){
        if(offset==prefixBytes){
            unsigned left=resumeMs-elapsed;
            if(left>=unsigned(timeout)){vTaskDelay(timeout);return 0;}
            vTaskDelay(left);
        }else if(n>prefixBytes-offset)n=prefixBytes-offset;
    }
    if(paceBytes){
        // 前 9 秒按码率到达，随后每 9 秒断供一段时间再补齐。平均带宽充足。
        unsigned at=offset>headerBytes?(offset-headerBytes)*1000/paceBytes:0;
        if(at>=9000&&at%9000<delayMs){
            at=at/9000*9000+delayMs;
            if(at>elapsed)++holdCount;
        }
        if(at>elapsed){
            unsigned wait=at-elapsed;
            if(wait>unsigned(timeout)){vTaskDelay(timeout);return 0;}
            vTaskDelay(wait);
        }
        if(n>1536)n=1536;
    }
    if(n>wire.size()-offset)n=unsigned(wire.size()-offset);
    memcpy(p,wire.data()+offset,n);offset+=n;return int(n);
}
#include "../player.h"
static void checkNetwork(){
    if(boxRadio::phase.load()!=boxRadio::Offline)return;
    offlineSeen=true;
    if(rejoinAt&&elapsed>=rejoinAt)boxRadio::onlineLink.store(true);
}
static std::string file(const std::string &body){
    return "HTTP/1.1 200 OK\r\nContent-Type: audio/mpeg\r\nContent-Length: "+std::to_string(body.size())+"\r\n\r\n"+body;
}
static std::string frames(unsigned count,unsigned kbps){
    // MPEG-1 Layer III，每帧 1152 样本。48 kHz 下帧长恰好是码率的三倍。
    assert(kbps==64||kbps==128);
    std::string frame(3*kbps,0),body;
    memcpy(&frame[0],kbps==64?"\xff\xfb\x54\x04":"\xff\xfb\x94\x04",4);
    while(count--)body+=frame;
    return body;
}
static std::string frames44100(unsigned count){
    // 44.1 kHz、64 kbps 的 Layer III 静音帧。按分数累积 padding，帧长 208 或 209 字节。
    std::string body;
    unsigned rest=0;
    while(count--){
        rest+=144000u*64;
        unsigned n=rest/44100u;
        rest%=44100u;
        body.append(n==208?"\xff\xfb\x50\x04":"\xff\xfb\x52\x04",4);
        body.append(n-4,'\0');
    }
    return body;
}
static void play(const std::string &wire,unsigned failuresBeforeSuccess=0,
                 const std::string &tail="",unsigned pace=0){
    // 同设备一样使用未清零的缓冲区，每个连接由播放器显式重置状态。
    std::unique_ptr<boxRadio::Player> player(new boxRadio::Player);
    strcpy(player->source,address);
    httpsConnections=certChecks=partialWrites=0;
    player->version=speakerDriver::detail::snapshot().version;
    samples=elapsed=connected=firstOutput=sampleRemainder=holdCount=0;
    outputDropped=offlineSeen=false;requests.clear();
    failures=failuresBeforeSuccess;
    boxRadio::decoded.store(0);boxRadio::retries.store(0);boxRadio::gaps.store(0);
    boxRadio::rate.store(0);boxRadio::bitrate.store(0);boxRadio::fault.store("");
    response=wire;continuation=tail;paceBytes=pace;
    headerBytes=unsigned(wire.find("\r\n\r\n")+4);
    player->run();
    assert(openSockets==0);
    for(auto &request:requests){
        assert(request.find("GET /")==0&&request.find("\r\nHost: ")!=std::string::npos);
        assert(request.find("Accept-Encoding: identity\r\n")!=std::string::npos);
        assert(request.find("\r\n\r\n")==request.size()-4);
    }
}
static void verifyPacing(const std::string &audio,unsigned bytesPerSecond){
    play(file(audio),0,"",bytesPerSecond);
    assert(holdCount>0&&connected==1);
    assert(firstOutput>=3500&&firstOutput<=6500);
    assert(boxRadio::phase==boxRadio::Idle&&boxRadio::rate==48000);
    assert(boxRadio::decoded==1400&&boxRadio::gaps==0&&boxRadio::retries==0);
}
static void verifyNoStart(){
    assert(boxRadio::phase==boxRadio::Failed&&*boxRadio::fault.load());
    assert(!boxRadio::decoded&&!samples&&!speakerDriver::playing());
    assert(boxRadio::retries>0&&boxRadio::retries<=6&&elapsed<=90000);
}
static void verifyFirstBurst(){
    // 直播走 chunked，首批约 5 KiB，暂停 5~7 秒后在原连接上恢复。正常收尾便于退出。
    const std::string audio=frames44100(600);
    char size[24];
    snprintf(size,sizeof(size),"%X\r\n",unsigned(audio.size()));
    const std::string head=std::string("HTTP/1.1 200 OK\r\nContent-Type: audio/mpeg\r\n"
                                      "Transfer-Encoding: chunked\r\n\r\n")+size;
    prefixBytes=unsigned(head.size()+frames44100(25).size());
    for(unsigned pause:{5000u,6250u,7000u}){
        resumeMs=pause;
        play(head+audio+"\r\n0\r\n\r\n");
        assert(connected==1&&!boxRadio::retries&&!boxRadio::stalls);
        assert(boxRadio::phase==boxRadio::Idle&&boxRadio::decoded==600);
        assert(boxRadio::rate==44100&&boxRadio::bitrate==64&&boxRadio::targetMs==4800);
        assert(!boxRadio::gaps&&firstOutput>=pause&&firstOutput<pause+500);
    }
    prefixBytes=resumeMs=0;
}
int main(){
    assert(boxMp3::prepare()&&speakerDriver::enable());
    // 低码率时缓存可达数百秒，换算毫秒时样本数乘 1000 超出 32 位。
    boxRadio::rate.store(24000);boxRadio::readySamples.store(12000000);
    assert(boxRadio::bufferedMs()==500000);
    boxRadio::rate.store(0);boxRadio::readySamples.store(0);
    std::string body(151,'x');
    for(unsigned i=0;i<800;++i){
        std::string frame(417,0);
        memcpy(&frame[0],"\xff\xfb\x90\x04",4);
        body+=frame;
    }
    play(file(body),2);
    assert(boxRadio::phase==boxRadio::Idle&&boxRadio::decoded==800&&boxRadio::rate==44100);
    assert(boxRadio::retries==2&&boxRadio::gaps==0&&!speakerDriver::playing());
    play(file(body.substr(151,834)));
    assert(boxRadio::decoded==2&&boxRadio::phase==boxRadio::Idle);
    play(file("not a stream"));
    assert(!boxRadio::decoded&&boxRadio::phase==boxRadio::Failed&&!speakerDriver::playing());
    play(file(body),7);
    verifyNoStart();
    verifyFirstBurst();

    // 约 1.4 MiB，强制 FIFO 多次回绕并等待消费者释放空间。
    play(file(frames(3800,128)));
    assert(boxRadio::decoded==3800&&boxRadio::phase==boxRadio::Idle&&boxRadio::gaps==0);
    verifyPacing(frames(1400,64),8000);
    // 首帧仅 64 kbps，之后 128 kbps，不能从首帧字节率推算已缓存的音频时长。
    verifyPacing(frames(1,64)+frames(1399,128),16000);

    // 抖动超过首播门槛，第一次欠载后提高缓存目标，后续同样的中断应被吸收。
    delayMs=6000;
    play(file(frames(1400,64)),0,"",8000);
    assert(boxRadio::phase==boxRadio::Idle&&boxRadio::decoded==1400);
    assert(boxRadio::gaps==1&&boxRadio::targetMs>delayMs&&boxRadio::retries==0);
    delayMs=3600;

    const std::string data=frames(700,64);
    // Wi-Fi 不可用时先等网络恢复，不向空链路发送请求，不消耗重试次数。
    boxRadio::onlineLink.store(false);
    play(file(data));
    assert(offlineSeen&&boxRadio::phase==boxRadio::Failed&&*boxRadio::fault.load());
    assert(elapsed<=31000&&!connected&&!boxRadio::attempt&&!boxRadio::retries&&!samples);
    rejoinAt=2300;
    play(file(data));
    assert(offlineSeen&&connected==1&&firstOutput>=rejoinAt&&boxRadio::onlineLink);
    assert(boxRadio::phase==boxRadio::Idle&&boxRadio::decoded==700&&!boxRadio::retries);
    rejoinAt=0;
    std::string tagged=data;
    tagged.insert(384*192,"ID3\x03\x01");
    tagged.insert(87*192,std::string(15,'x'));
    play(file(tagged));
    assert(boxRadio::phase==boxRadio::Idle&&boxRadio::decoded==700&&boxRadio::retries==0);
    assert(boxRadio::resyncs==2);

    // 定长文件提前结束须报错，不能从头开始，导致用户听见同一段反复播放。
    std::string cut=file(data);
    cut.resize(cut.size()-192);
    play(cut,0,file(data));
    assert(connected==1&&boxRadio::phase==boxRadio::Failed);

    // 无定长的直播流短断线后重新握手。第二段用完整的 chunked 结束，便于测试退出。
    // 刻意在一帧的中间断开，两端残片都应丢弃，已排队的帧必须保留。
    std::string live="ICY 200 OK\r\nContent-Type: audio/mpeg\r\n\r\n"+data+data.substr(0,91);
    const std::string rest=data.substr(91,101)+data;
    char chunk[32];snprintf(chunk,sizeof(chunk),"%X\r\n",unsigned(rest.size()));
    std::string resumed=std::string("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n")+
                        chunk+rest+"\r\n0\r\n\r\n";
    play(live,0,resumed);
    assert(connected==2&&boxRadio::retries==1&&boxRadio::phase==boxRadio::Idle);
    assert(!outputDropped&&boxRadio::gaps==0&&boxRadio::decoded==1400);

    // 重连时服务端补发了 60 帧。每帧都带不同的辅助数据，且保持正常的静音解码。
    std::string seq=frames(830,64);
    for(unsigned i=0;i<830;++i){
        seq[i*192+190]=char(i>>8);seq[i*192+191]=char(i);
    }
    const std::string header="ICY 200 OK\r\nContent-Type: audio/mpeg\r\n\r\n";
    play(header+seq.substr(0,700*192),0,file(seq.substr(640*192)));
    assert(boxRadio::duplicates==60&&boxRadio::decoded==830&&boxRadio::gaps==0);
    assert(partialWrites>2);

    // 约 13 KiB 的首批数据后无限停送。只申请同主机的加密连接，不把半段旧音频拼到新流。
    std::string stalled=header+data.substr(0,13000);
    address="http://stream.example.org/live.mp3";pausedLinks=1;
    play(stalled,0,file(data));
    assert(connected==2&&httpsConnections==1&&boxRadio::secure);
    assert(boxRadio::stalls==1&&boxRadio::tlsTries==1&&boxRadio::decoded==700&&boxRadio::gaps==0);
    assert(boxRadio::targetMs==6900);
    assert(boxRadio::worstWait>=8000&&boxRadio::worstWait<8500);
    assert(boxRadio::phase==boxRadio::Idle&&boxRadio::retries==1);
    // 首连请求精简，重试可使用 ICY 兼容格式。即使请求分多次写入，不能漏发或重复。
    assert(requests.size()==2);
    for(auto &req:requests)
        assert(req.find("GET /live.mp3 HTTP/1.1\r\nHost: stream.example.org\r\n")==0);
    assert(requests[0].find("Connection: close\r\n")!=std::string::npos);
    assert(requests[0].find("Icy-MetaData:")==std::string::npos);
    assert(requests[1].find("Icy-MetaData: 0\r\n")!=std::string::npos);
    assert(boxRadio::attempt==2&&boxRadio::recoveries==1&&boxRadio::attemptStatus==200);
    assert(boxRadio::attemptBytes==file(data).size()&&boxRadio::waitMs==0);
    assert(boxRadio::wireBytes==stalled.size()+file(data).size());

    // 同主机 TLS 试连失败，保留用户原本填写的 HTTP。原生 HTTPS 的请求始终只用 TLS。
    rejectUpgrade=true;
    play(stalled,0,file(data));
    assert(connected==2&&httpsConnections==1&&!boxRadio::secure&&boxRadio::decoded==700);
    assert(boxRadio::phase==boxRadio::Idle&&boxRadio::retries==2&&boxRadio::tlsTries==1);
    assert(!boxRadio::gaps&&!*boxRadio::fault.load());
    rejectUpgrade=false;
    address="https://stream.example.org/live.mp3";
    play(stalled,0,file(data));
    assert(connected==2&&httpsConnections==2&&boxRadio::secure&&boxRadio::tlsTries==0);

    // 一直只吐片段时禁止把互不相邻的开头拼接起来，将失败如实上报。
    pausedLinks=99;
    address="http://127.0.0.1/live.mp3";
    play(stalled,0,stalled);
    assert(connected>1&&!httpsConnections&&boxRadio::stalls==connected);
    verifyNoStart();
    // 首连停送后起播门槛升至 6.9 秒。随后每次给 6.27 秒便 EOF，
    // 不能用尚未播出的 6 秒数据反复重置失败预算。
    pausedLinks=1;
    play(stalled,0,header+frames44100(240));
    assert(connected>1&&boxRadio::targetMs==6900);
    verifyNoStart();
    pausedLinks=0;
    // 重复发送同一段约 2.35 秒的前缀便断开。不能把多个断开的前缀拼成一场直播。
    const std::string shortBurst=header+frames44100(90);
    play(shortBurst,0,shortBurst);
    assert(connected>1&&!httpsConnections);
    verifyNoStart();
    // 下一次连接完整可播，只允许解码这次新连接中的 600 帧。
    play(shortBurst,0,file(frames44100(600)));
    assert(connected==2&&boxRadio::decoded==600&&boxRadio::phase==boxRadio::Idle);
    // 排空最后一段缓存、继续收包期间的 I²S 故障都要上报。随后可正常重新开始播放。
    failOutput=true;
    for(unsigned pace:{0u,8000u}){
        play(file(data),0,"",pace);
        assert(samples==6001&&!speakerDriver::playing());
        assert(boxRadio::phase==boxRadio::Failed&&*boxRadio::fault.load()&&!boxRadio::retries);
    }
    failOutput=false;
    play(file(data));
    assert(boxRadio::phase==boxRadio::Idle&&boxRadio::decoded==700&&!speakerDriver::failed());
    interrupt=true;
    play(file(body));
    assert(boxRadio::phase==boxRadio::Idle&&speakerDriver::detail::snapshot().data==alarmClip);
    boxRadio::Player::release();
    assert(speakerDriver::detail::snapshot().data==alarmClip);
    puts("radio playback ok");
}
