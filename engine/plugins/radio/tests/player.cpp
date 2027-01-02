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
static unsigned burstPeriod,firstOutputOffset,longLivePause;
static constexpr unsigned burstBytes=64*1024;
static unsigned pausedLinks,httpsConnections,certChecks,partialWrites;
static bool usingTls,rejectUpgrade;
static bool failThirdHandshake;
static std::string dialOrder;
static const char *address="http://localhost/test.mp3";
static bool interrupt,outputDropped,failOutput;
static uint8_t alarmClip[32];
static unsigned rejoinAt,stopAt;
static bool offlineSeen;
static void checkNetwork();
static uint32_t millis(){return elapsed;}
static void vTaskDelay(unsigned ms){
    elapsed+=ms;assert(elapsed<(burstPeriod?390000u:180000u));
    checkNetwork();
    const auto r=speakerDriver::detail::snapshot();
    if(!r.data||r.data==alarmClip){
        if(samples)outputDropped=true;
        return;
    }
    if(!samples){firstOutput=elapsed-ms;firstOutputOffset=offset;}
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
#define ESP_TLS_ERR_SSL_WANT_READ  (-0x6900)
#define ESP_TLS_ERR_SSL_WANT_WRITE (-0x6880)
static std::string response,continuation,partialTls;
static std::vector<std::string> requests;
static unsigned pendingPolls,polls,dialStart,lastPoll;
static bool hangHandshake,wantWrite,wantRead;
static const char *retryBuffer;
static std::string retryBytes;
static bool esp_transport_ssl_init(){usingTls=true;polls=0;++openSockets;return true;}
static bool esp_transport_tcp_init(){usingTls=false;++openSockets;return true;}
static void esp_transport_destroy(bool){
    assert(openSockets);
    if(usingTls&&hangHandshake){
        assert(polls>=1800&&elapsed-dialStart>=18000&&elapsed-dialStart<=18010);
    }
    --openSockets;
}
static constexpr int esp_crt_bundle_attach=0;
static void esp_transport_ssl_crt_bundle_attach(bool,int){assert(usingTls);++certChecks;}
static int esp_transport_connect_async(bool,const char*,int port,int timeout){
    assert(usingTls&&port==443&&timeout==5500);
    if(!polls){
        dialStart=elapsed;
        dialOrder+='T';
        ++httpsConnections;
        assert(certChecks==httpsConnections);
        if(failThirdHandshake&&dialOrder.size()==3){
            assert(samples>0&&connected==2);
            return -1;
        }
        if(rejectUpgrade)return -1;
    }else{
        // 每次握手未完成都必须让出 CPU；即使时钟没前进也能及时发现忙等。
        assert(elapsed-lastPoll==10);
    }
    lastPoll=elapsed;
    if(++polls<=pendingPolls||hangHandshake)return 0;
    offset=0;
    requests.emplace_back();
    ++connected;
    return 1;
}
static int esp_transport_connect(bool,const char*,int port,int){
    assert(!usingTls&&port==80);
    dialOrder+='H';
    offset=0;
    if(failures){--failures;return -1;}
    requests.emplace_back();
    ++connected;
    return 0;
}
static int esp_transport_write(bool,const char *p,int n,int){
    assert(!requests.empty()&&n>0);
    if(wantWrite&&!requests.back().empty()){
        assert(usingTls);
        wantWrite=false;retryBuffer=p;retryBytes.assign(p,n);
        return ESP_TLS_ERR_SSL_WANT_WRITE;
    }
    if(retryBuffer){
        assert(p==retryBuffer&&size_t(n)==retryBytes.size()&&!memcmp(p,retryBytes.data(),n));
        retryBuffer=nullptr;
    }
    if(n>43){n=43;++partialWrites;}
    requests.back().append(p,n);return n;
}
static void (*onRead)()=nullptr;
static int esp_transport_read(bool,char *p,unsigned n,int timeout){
    if(onRead)onRead();
    const std::string &wire=(connected==1||(failThirdHandshake&&connected==2))?response:
        connected==2&&usingTls&&!partialTls.empty()?partialTls:continuation;
    if(wantRead&&offset){
        assert(usingTls&&offset<wire.size());
        wantRead=false;
        return ESP_TLS_ERR_SSL_WANT_READ;
    }
    if(offset>=wire.size()){
        if(connected>pausedLinks)return -1;
        vTaskDelay(timeout);return 0;
    }
    // 第一条连接的短前缀送完后暂停。仍在同一 TCP 连接上等到指定时间即可读到余下内容。
    if(connected==1&&prefixBytes){
        if(offset<prefixBytes){
            if(n>prefixBytes-offset)n=prefixBytes-offset;
        }else{
            const unsigned bytes=offset-prefixBytes;
            // 播放中第九批多等 6.1 秒，下一批恢复原定的发送时刻。
            const unsigned batch=bytes/burstBytes;
            const bool late=burstPeriod&&batch==8;
            const unsigned at=resumeMs+batch*burstPeriod+(late?6100u:0u);
            if(elapsed<at){
                unsigned left=at-elapsed;
                if(left>=unsigned(timeout)){vTaskDelay(timeout);return 0;}
                vTaskDelay(left);
            }
            if(burstPeriod){
                if(bytes%burstBytes==0){
                    ++holdCount;
                    if(late){
                        assert(samples>0);
                        longLivePause=elapsed-(resumeMs+(batch-1)*burstPeriod);
                    }
                }
                const unsigned left=burstBytes-bytes%burstBytes;
                if(n>left)n=left;
            }
        }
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
#define BOX_RADIO_TS_FIXTURES 1
#include "ts.cpp"
#undef BOX_RADIO_TS_FIXTURES
static void checkNetwork(){
    // 与 radio.h 的 stop() 一样同时取消拉流和释放播放请求。
    if(stopAt&&elapsed>=stopAt&&!boxRadio::cancel.exchange(true))boxRadio::Player::release();
    if(boxRadio::phase.load()!=boxRadio::Offline)return;
    offlineSeen=true;
    if(rejoinAt&&elapsed>=rejoinAt)boxRadio::onlineLink.store(true);
}
static std::string file(const std::string &body){
    return "HTTP/1.1 200 OK\r\nContent-Type: audio/mpeg\r\nContent-Length: "+std::to_string(body.size())+"\r\n\r\n"+body;
}
static std::string frames(unsigned count,unsigned kbps){
    // MPEG-1 Layer III，每帧 1152 样本。48 kHz 下帧长恰好是码率的三倍。
    assert(kbps==64||kbps==128||kbps==320);
    std::string frame(3*kbps,0),body;
    memcpy(&frame[0],kbps==64?"\xff\xfb\x54\x04":kbps==128?"\xff\xfb\x94\x04":"\xff\xfb\xe4\x04",4);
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
    samples=elapsed=connected=firstOutput=firstOutputOffset=sampleRemainder=holdCount=0;
    longLivePause=0;
    outputDropped=offlineSeen=false;requests.clear();
    dialOrder.clear();
    failures=failuresBeforeSuccess;
    boxRadio::decoded.store(0);boxRadio::retries.store(0);boxRadio::gaps.store(0);
    boxRadio::rate.store(0);boxRadio::bitrate.store(0);boxRadio::fault.store("");
    response=wire;continuation=tail;paceBytes=pace;
    headerBytes=unsigned(wire.find("\r\n\r\n")+4);
    player->run();
    assert(openSockets==0);
    for(auto &request:requests){
        assert(request.find("GET /")==0&&request.find("\r\nHost: ")!=std::string::npos);
        bool icy=request.find("Icy-MetaData: 1\r\n")!=std::string::npos;
        assert(request.find(icy?"Accept-Encoding: identity;q=1,*;q=0\r\n":
                                 "Accept-Encoding: identity\r\n")!=std::string::npos);
        assert(request.find("\r\n\r\n")==request.size()-4);
    }
}
// 不访问网络。按实际发出的请求逐个交付响应，相同 URL 支持返回不同的滑动窗口。
struct Route {
    std::string path,wire;
};
static std::vector<Route> routes;
static void scripted(const char *path,std::initializer_list<Route> replies){
    assert(!onRead&&!prefixBytes&&!pausedLinks);
    const char *saved=address;
    const std::string base=std::string("http://localhost")+path;
    address=base.c_str();
    routes=replies;
    onRead=[](){
        if(offset)return;
        assert(connected&&connected<=routes.size()&&openSockets==1);
        const auto &r=routes[connected-1];
        assert(requests.back().find("GET "+r.path+" HTTP/1.1\r\nHost: localhost\r\n")==0);
        (connected==1?response:continuation)=r.wire;
    };
    play("");
    assert(connected==routes.size()&&!radioaac_mock::count&&!speakerDriver::playing());
    onRead=nullptr;routes.clear();address=saved;
}
static std::string typed(const char *type,const std::string &body){
    return std::string("HTTP/1.1 200 OK\r\nContent-Type: ")+type+
           "\r\nContent-Length: "+std::to_string(body.size())+"\r\n\r\n"+body;
}
static std::string adtsFrames(unsigned count){
    // 48 kHz 双声道 AAC-LC，ADTS 每帧 128 字节。帧负载仅供桌面解码替身计数。
    std::string frame=tsFixture::bytes({0xff,0xf1,0x4c,0x80,0x10,0x1f,0xfc}),data;
    frame.resize(128,0);
    while(count--)data+=frame;
    return data;
}
static void verifyPlaylists(){
    using namespace boxRadio;
    const auto m3u=typed("audio/x-mpegurl","\xef\xbb\xbf#EXTM3U\r\n#EXTINF:-1,示例\r\n../live.mp3?a=1\r\n");
    scripted("/list/demo.m3u",{{"/list/demo.m3u",m3u},{"/live.mp3?a=1",file(frames(400,64))}});
    assert(phase==Idle&&!strcmp(streamFormat.load(),"M3U")&&!strcmp(codecName.load(),"MP3"));
    assert(decoded==400&&rate==48000&&!segments&&!retries&&!gaps);
    const auto manifest=[](const std::string &list){
        return typed("application/vnd.apple.mpegurl","#EXTM3U\n"+list);
    };
    const auto master=manifest("#EXT-X-STREAM-INF:BANDWIDTH=900000,RESOLUTION=640x480\npicture.m3u8\n"
                               "#EXT-X-MEDIA:TYPE=AUDIO,DEFAULT=YES,URI=\"audio/radio.m3u8?q=1\"\n");
    const std::string child="/station/audio/radio.m3u8?q=1";
    const auto window=[&](unsigned n,bool end){
        return manifest("#EXT-X-TARGETDURATION:2\n#EXT-X-MEDIA-SEQUENCE:"+std::to_string(n)+
             "\n#EXTINF:2.048,\n../"+std::to_string(n)+".ts\n#EXTINF:2.048,\n../"+
             std::to_string(n+1)+".ts\n"+(end?"#EXT-X-ENDLIST\n":""));
    };
    const auto ts=typed("video/mp2t",tsFixture::segment(adtsFrames(96)));
    // 三份列表、两次刷新。相邻窗口重叠一段，四个分片应各取一次。
    scripted("/station/root.m3u8",{{"/station/root.m3u8",master},{child,window(700,false)},
        {"/station/700.ts",ts},{"/station/701.ts",ts},{child,window(701,false)},
        {"/station/702.ts",ts},{child,window(702,true)},{"/station/703.ts",ts}});
    assert(phase==Idle&&!strcmp(streamFormat.load(),"HLS")&&!strcmp(codecName.load(),"AAC"));
    assert(segments==4&&!skippedSegments&&!duplicates&&decoded==384&&rate==48000);
    assert(!gaps&&!retries&&firstOutput<2000&&elapsed>=8192);
    // 在 TS 包内部短断，重取同一段应准确接续，不重播前半段，也不丢失半包。
    scripted(child.c_str(),{{child,window(22,true)},{"/station/22.ts",ts.substr(0,5939)},
        {"/station/22.ts",ts},{"/station/23.ts",ts}});
    assert(phase==Idle&&segments==2&&retries==1&&!gaps&&!skippedSegments&&decoded==192);
    // 直播窗口跳号不能卡在旧序号。正常记下漏掉的分片数。
    scripted(child.c_str(),{{child,window(30,false)},{"/station/30.ts",ts},{"/station/31.ts",ts},
        {child,window(33,true)},{"/station/33.ts",ts},{"/station/34.ts",ts}});
    assert(phase==Idle&&segments==4&&skippedSegments==1&&decoded==384&&!gaps);
    // 分片直接承载 ADTS，首帧和末帧都可能跨网络包，列表还可能短暂不变。
    const auto raw=typed("audio/aac",adtsFrames(96));
    const auto start=manifest("#EXT-X-TARGETDURATION:2\n#EXTINF:2.048,\n1.aac\n#EXTINF:2.048,\n2.aac\n");
    const auto end=manifest("#EXT-X-TARGETDURATION:2\n#EXT-X-MEDIA-SEQUENCE:1\n"
                            "#EXTINF:2.048,\n2.aac\n#EXTINF:2.048,\n3.aac\n#EXT-X-ENDLIST\n");
    scripted("/plain.m3u8",{{"/plain.m3u8",start},{"/1.aac",raw},{"/2.aac",raw},
        {"/plain.m3u8",start},{"/plain.m3u8",end},{"/3.aac",raw}});
    assert(phase==Idle&&segments==3&&!skippedSegments&&decoded==288&&!gaps&&!retries);
    // 刷新间隔内点击停止，须及时释放解码器和套接字，不能继续拉清单。
    stopAt=375;
    scripted("/stop.m3u8",{{"/stop.m3u8",start},{"/1.aac",raw},{"/2.aac",raw}});
    assert(phase==Idle&&segments==2&&decoded&&elapsed>=stopAt&&elapsed<stopAt+50);
    stopAt=0;cancel.store(false);
    // 密钥与不支持的格式一律在解析清单时拒绝，不再对密钥或分片发出请求。
    for(const char *tag:{"#EXT-X-KEY:METHOD=AES-128,URI=\"key\"","#EXT-X-MAP:URI=\"init.mp4\"",
                         "#EXT-X-BYTERANGE:2048@0"}){
        scripted("/bad.m3u8",{{"/bad.m3u8",manifest(std::string("#EXT-X-TARGETDURATION:2\n")+
            tag+"\n#EXTINF:2,\nclip.ts\n#EXT-X-ENDLIST\n")}});
        assert(phase==Failed&&*boxRadio::fault.load()&&!segments&&!decoded&&!samples&&!retries);
    }
}
static void verifyPacing(const std::string &audio,unsigned bytesPerSecond){
    play(file(audio),0,"",bytesPerSecond);
    assert(holdCount>0&&connected==1);
    assert(firstOutput>=3500&&firstOutput<=6500);
    assert(boxRadio::phase==boxRadio::Idle&&boxRadio::rate==48000);
    assert(boxRadio::decoded==1400&&boxRadio::gaps==0&&boxRadio::retries==0);
}
static void verifyNoStart(unsigned deadline=90000){
    assert(boxRadio::phase==boxRadio::Failed&&*boxRadio::fault.load());
    assert(!boxRadio::decoded&&!samples&&!speakerDriver::playing());
    assert(boxRadio::retries>0&&boxRadio::retries<=6&&elapsed<=deadline);
}
static void verifyAsyncTls(){
    const char *saved=address;
    address="https://stream.example.org/live.mp3";
    // 前四轮握手未完成，写出一段请求头之后再遇到 WANT_WRITE。
    // 首段响应后的 WANT_READ 也不应丢掉已经收到的半帧。
    const auto wire=file(frames44100(600));
    pendingPolls=4;wantWrite=wantRead=true;
    play(wire);
    assert(polls==5&&boxRadio::connectMs==40&&certChecks==1&&httpsConnections==1);
    assert(!wantWrite&&!wantRead&&!retryBuffer&&!retryBytes.empty());
    assert(connected==1&&boxRadio::phase==boxRadio::Idle&&boxRadio::secure);
    assert(!boxRadio::retries&&!boxRadio::gaps&&boxRadio::decoded==600);
    assert(boxRadio::wireBytes==wire.size()&&boxRadio::attemptBytes==wire.size());
    // 每轮握手始终返回 0，必须在自己的十八秒期限内结束，不发请求、不降级。
    pendingPolls=0;hangHandshake=true;
    play(wire);
    assert(!connected&&requests.empty()&&httpsConnections==boxRadio::retries+1);
    assert(certChecks==httpsConnections&&!boxRadio::wireBytes);
    verifyNoStart(120000);
    hangHandshake=false;
    // 即使握手毫无进展，停止也应在下一轮检查时释放连接。
    pendingPolls=2000;stopAt=85;
    play(wire);
    assert(httpsConnections==1&&elapsed==90&&boxRadio::phase==boxRadio::Idle);
    assert(requests.empty()&&!connected&&!boxRadio::retries&&!boxRadio::wireBytes);
    stopAt=pendingPolls=0;boxRadio::cancel.store(false);
    address=saved;
}
static std::string broadcast(const std::string &audio){
    char size[24];
    snprintf(size,sizeof(size),"%X\r\n",unsigned(audio.size()));
    return std::string("HTTP/1.1 200 OK\r\nContent-Type: audio/mpeg\r\n"
                       "Transfer-Encoding: chunked\r\n\r\n")+size+audio+"\r\n0\r\n\r\n";
}
static unsigned audioStart(const std::string &wire){
    return unsigned(wire.find("\r\n",wire.find("\r\n\r\n")+4)+2);
}
static void verifyFirstBurst(){
    // 直播走 chunked，首批约 5 KiB，暂停 5~7 秒后在原连接上恢复。正常收尾便于退出。
    const std::string wire=broadcast(frames44100(600));
    prefixBytes=audioStart(wire)+unsigned(frames44100(25).size());
    for(unsigned pause:{5000u,6250u,7000u}){
        resumeMs=pause;
        play(wire);
        assert(connected==1&&!boxRadio::retries&&!boxRadio::stalls);
        assert(boxRadio::phase==boxRadio::Idle&&boxRadio::decoded==600);
        assert(boxRadio::rate==44100&&boxRadio::bitrate==64&&boxRadio::targetMs==4800);
        assert(!boxRadio::gaps&&firstOutput>=pause&&firstOutput<pause+500);
    }
    prefixBytes=resumeMs=0;
}
static void verifyLiveStartupAndRefill(){
    // 只走上面的虚拟 transport。48 kHz 静音每帧 24 ms、192 字节，按帧界限计时。
    const char *saved=address;
    address="https://lhttp.qtfm.cn/live/0/64k.mp3";
    const std::string wire=broadcast(frames(2200,64));
    const unsigned start=audioStart(wire);

    // 恰好 3 秒后暂停 1.2 秒，须在收到下一批之前开始消费。
    prefixBytes=start+125*192;resumeMs=1200;
    play(wire);
    assert(firstOutputOffset==prefixBytes&&firstOutput<resumeMs);
    assert(boxRadio::decoded==2200&&!boxRadio::gaps&&!boxRadio::retries);

    // 先按四倍速接收 22.8 秒的直播，在第 19 秒恢复供给。
    // 单次虚拟读取最多 1536 字节，首声时不应已经收完整个前缀。
    prefixBytes=start+950*192;resumeMs=19000;
    play(wire,0,"",32000);
    assert(firstOutputOffset<=start+125*192+1536&&firstOutput<850);
    assert(boxRadio::worstWait>=13000&&connected==1&&certChecks==1);
    assert(boxRadio::decoded==2200&&boxRadio::phase==boxRadio::Idle);
    assert(!boxRadio::gaps&&!boxRadio::retries&&!boxRadio::stalls&&!outputDropped);

    // 4.8 秒音频送完后等到第 6.1 秒，每次补 64 KiB（约 8.19 秒）。
    // 应在第一批补给后恢复，不能等到第二批或 EOF 才一次性排空。
    prefixBytes=start+200*192;resumeMs=6100;burstPeriod=6800;
    play(wire);
    assert(connected==1&&holdCount>1&&!boxRadio::retries&&!outputDropped);
    assert(boxRadio::gaps==1&&boxRadio::targetMs>=3000&&boxRadio::targetMs<=8000);
    assert(boxRadio::decoded==2200&&elapsed>=54000&&elapsed<55000);
    assert(boxRadio::phase==boxRadio::Idle&&!boxRadio::resyncs);
    prefixBytes=resumeMs=burstPeriod=0;

    // 每次都只给 1.5 秒就断线，不能跨连接拼接起播，也不能降级到明文。
    const auto fragment=wire.substr(0,start+12000);
    play(fragment,0,fragment);
    assert(httpsConnections==connected&&certChecks==connected);
    verifyNoStart();
    // 同一域名下的定长文件仍走通用策略。
    play(file(frames(700,64)));
    assert(boxRadio::targetMs==4800&&!boxRadio::gaps&&boxRadio::decoded==700);
    address=saved;
}
static void verifyLiveTlsFallback(){
    // 虚拟直播连续两条连接分别送出 16.8 秒合成静音后停送，不发送结束块。
    // 第三次拨号在 TLS 握手中失败，最后一条连接正常发到结束块。
    const char *saved=address;
    std::string stalled=broadcast(frames(700,64));
    stalled.resize(stalled.size()-5);
    const auto good=broadcast(frames(800,64));
    pausedLinks=2;failThirdHandshake=true;
    for(bool explicitTls:{false,true}){
        address=explicitTls?"https://lhttp.qingting.fm/live/6/64k.mp3":
                            "http://lhttp.qingting.fm/live/6/64k.mp3";
        play(stalled,0,good);
        // 仅原始 HTTP 可以退回。即便已开始输出过，探测失败也不能锁在 TLS 上。
        assert(dialOrder==(explicitTls?"TTTT":"HHTH"));
        assert(boxRadio::stalls==2&&connected==3&&boxRadio::retries==3);
        assert(certChecks==httpsConnections&&certChecks==(explicitTls?4u:1u));
        assert(boxRadio::secure==explicitTls&&boxRadio::tlsTries==(explicitTls?0u:1u));
        assert(boxRadio::phase==boxRadio::Idle&&!*boxRadio::fault.load());
        assert(boxRadio::decoded==2200&&!outputDropped&&!speakerDriver::playing());
    }
    failThirdHandshake=false;pausedLinks=0;address=saved;
}
static void verifyDeliveryWindow(){
    boxRadio::Delivery flow;
    constexpr unsigned hz=48000;
    flow.reset();
    // 重复轮询未新增有效样本，不能推迟干旱判定。窗口内的新帧仍应立即解除干旱。
    flow.observe(0,1,hz,false);
    flow.observe(1499,1,hz,false);
    assert(!flow.weak(1499,0)&&flow.weak(1500,3999)&&!flow.weak(1500,4000));
    flow.observe(1500,1153,hz,false);
    assert(!flow.weak(1500,0)&&flow.num==1);

    for(unsigned percent:{84u,85u}){
        flow.reset();
        unsigned n=1;
        flow.observe(0,n,hz,false);
        for(unsigned i=1;i<=3;++i){
            n+=hz*2*percent/100;
            flow.observe(2000*i-1,n-1,hz,false);
            assert(flow.num==i&&flow.pct==-1&&boxRadio::flowPct==-1);
            flow.observe(2000*i,n,hz,false);
        }
        assert(flow.pct==int(percent)&&boxRadio::flowPct==int(percent));
        assert(flow.weak(6000,3999)==(percent<85)&&!flow.weak(6000,4000));
        // 后续十二秒稳定供给，旧的低速样本应全部滑出窗口。
        for(unsigned i=4;i<=9;++i)flow.observe(2000*i,n+=2*hz,hz,false);
        assert(flow.pct==100&&!flow.weak(18000,0));
        flow.observe(18500,n,hz,true);
        assert(!flow.num&&boxRadio::flowPct==-1&&!flow.weak(24000,0));
        flow.observe(24000,n,hz,false);
        assert(flow.num==1&&!flow.weak(24000,0));
    }
    // 毫秒计数和累计样本同时跨越 32 位边界，仍应得到准确的实时比率。
    flow.reset();
    constexpr uint32_t t=UINT32_MAX-3000u,base=UINT32_MAX-3*hz;
    for(unsigned i=0;i<=3;++i)flow.observe(t+i*2000,base+i*2*hz,hz,false);
    assert(flow.pct==100&&!flow.weak(t+6000,0)&&flow.weak(t+7500,0));
    flow.observe(t+8000,0,hz,false);
    assert(!flow.num&&boxRadio::flowPct==-1);
    flow.observe(t+9000,1152,0,false);
    assert(!flow.num&&!flow.weak(t+11000,0));
}
static void verifyPrefetchFrames(){
    std::unique_ptr<boxRadio::Prefetch> p;
    const auto start=[&](){
        p.reset(new boxRadio::Prefetch);
        p->parser.reset();p->hz=48000;p->first=UINT32_MAX-1000u;
    };
    const auto feed=[&](const std::string &s){
        return p->feed(reinterpret_cast<const uint8_t*>(s.data()),unsigned(s.size()));
    };
    // 头、分块长度、前导杂字节都不算音频。首帧须等后一帧的完整帧头确认。
    start();
    const std::string wire=broadcast("ID3"+frames(180,64));
    const unsigned begin=audioStart(wire),audio=begin+3;
    assert(feed(wire.substr(0,begin-1))&&feed(wire.substr(begin-1,1)));
    assert(!p->size&&!p->samples&&!p->sufficient(p->first));
    assert(feed(wire.substr(begin,3+192+3))&&!p->samples);
    assert(feed(wire.substr(audio+195,1))&&p->start==3&&p->samples==1152);
    // 166 帧为 3984 毫秒，下一帧残缺时不可切换。补齐后按 4008 毫秒供给验证速度。
    const unsigned last=audio+167*192-1;
    assert(feed(wire.substr(audio+196,last-(audio+196))));
    assert(p->samples==166*1152&&!p->sufficient(p->first+2000));
    assert(feed(wire.substr(last,1))&&p->samples==167*1152);
    assert(p->sufficient(p->first+4258)&&!p->sufficient(p->first+4259));
    assert(!feed(wire.substr(last+1))); // 已收到结束块，不能交接为直播。

    start();
    assert(feed("ICY 200 OK\r\nicy-metaint: 192\r\n\r\n"));
    assert(feed(frames(1,64)+"\1"+std::string(16,'x')+frames(1,64)));
    assert(p->size==384&&p->samples==2304&&!p->sufficient(p->first+1));

    const std::string header="HTTP/1.1 200 OK\r\nContent-Type: audio/mpeg\r\n\r\n";
    start();
    assert(feed(header+frames44100(5))&&!p->samples);
    assert(!feed(frames44100(20))&&!p->sufficient(p->first+1));
    start();
    assert(feed(header+frames(2,64))&&!feed(frames44100(2)));
    assert(!p->sufficient(p->first+1));

    for(const auto &bad:{std::string("HTTP/1.1 503 Unavailable\r\n\r\n"),
                         std::string("HTTP/1.1 302 Found\r\nLocation: /elsewhere\r\n\r\n"),
                         std::string("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n"),
                         file(frames(180,64))}){
        start();
        assert(!feed(bad)&&!p->samples&&!p->sufficient(p->first+1));
    }
    start();
    assert(feed(header+frames(427,64).substr(0,p->capacity)));
    assert(p->size==p->capacity&&!feed("x")&&p->size==p->capacity);
}
static void verifyHandoff(){
    using namespace boxRadio;
    std::unique_ptr<Player> p(new Player);
    p->version=speakerDriver::detail::snapshot().version;
    p->hz=48000;p->codec=Encoding::Mp3;p->live=true;p->quick=true;p->cursor=p->count=0;
    p->hardError=nullptr;
    p->beginAttempt();
    rate.store(p->hz);cancel.store(false);badFrame.store(false);onlineLink.store(true);
    readAt.store(0);writeAt.store(0);readySamples.store(0);retries.store(0);
    duplicates.store(0);handoffs.store(0);
    std::string seq=frames(600,64);
    for(unsigned i=0;i<600;++i){
        seq[i*192+190]=char(i>>8);seq[i*192+191]=char(i);
    }
    auto push=[&](const std::string &s){
        for(unsigned i=0;i<s.size();i+=1536){
            std::string chunk=s.substr(i,1536);
            assert(p->push(reinterpret_cast<const uint8_t*>(chunk.data()),unsigned(chunk.size())));
        }
    };
    push(seq.substr(0,300*192));
    assert(readySamples==300*1152);
    // 模拟已经播放 270 帧，FIFO 中留有 30 帧，副连接尚未接管。
    readAt.store(270*192);readySamples.store(30*1152);
    // 使用与固件相同的 HTTP 管道实际预取，再核对准备期间没有改动原 FIFO。
    assert(p->url.parse("http://lhttp.qtfm.cn/live/0/64k.mp3"));
    failures=connected=prefixBytes=resumeMs=paceBytes=0;
    response=broadcast(seq);requests.clear();
    std::unique_ptr<Player::Spare> warm(new Player::Spare);
    warm->owner=p.get();warm->hz=p->hz;
    assert(warm->fill()&&warm->samples>=4*p->hz&&openSockets==1);
    assert(requests.size()==1&&requests.front().find("GET /live/0/64k.mp3 HTTP/1.1")==0);
    assert(readySamples==30*1152&&writeAt==300*192&&p->received==300*1152);
    esp_transport_destroy(warm->net);warm.reset(new Player::Spare);
    warm->owner=p.get();warm->abort.store(true);
    assert(!warm->fill()&&!openSockets&&requests.size()==1);
    auto active=esp_transport_tcp_init();
    auto makeSpare=[&](unsigned i,unsigned frames,unsigned extra=0){
        assert(!p->spare&&openSockets==1);
        auto *s=p->spare=new(malloc(sizeof(Player::Spare))) Player::Spare;
        s->net=esp_transport_tcp_init();s->hz=p->hz;s->parser.reset();
        std::string wire="HTTP/1.1 200 OK\r\nContent-Type: audio/mpeg\r\n\r\n"+seq.substr(i*192,frames*192+extra);
        s->first=millis();
        assert(s->feed(reinterpret_cast<const uint8_t*>(wire.data()),unsigned(wire.size())));
        assert(s->sufficient(s->first+400));
        s->result.store(1);standby.store(true);
    };
    uint32_t first=0,last=0;
    elapsed=8000;
    p->flow.observe(2000,300*1152,48000,false);
    // 副本落后、没有新帧时不接管。
    makeSpare(50,180);
    assert(!p->manageSpare(active,first,last,false));
    assert(!standby&&!p->spare&&openSockets==1&&readySamples==30*1152&&!handoffs);
    // 首帧已不在历史窗内，末尾仍和旧帧重合，不能重播旧片段。
    makeSpare(20,180);
    assert(!p->manageSpare(active,first,last,false));
    assert(!standby&&!p->spare&&openSockets==1&&readySamples==30*1152&&!handoffs);
    // 原流自行恢复时，即使已经有可交接的流，也不要跳到新的直播点。
    p->flow.changed=elapsed;
    makeSpare(240,250);
    assert(!p->manageSpare(active,first,last,false)&&p->spare&&standby);
    elapsed+=1100;p->flow.changed=elapsed;
    assert(!p->manageSpare(active,first,last,false));
    assert(!standby&&!p->spare&&openSockets==1&&readySamples==30*1152&&!handoffs);
    // 前 60 帧与当前流重合，最后 71 字节是后续帧的前半段。
    elapsed+=2000;
    makeSpare(240,250,71);
    assert(p->manageSpare(active,first,last,false));
    assert(!standby&&!p->spare&&openSockets==1&&handoffs==1&&duplicates==60);
    assert(readySamples==(30+190)*1152&&p->used==71);
    assert(p->http.stage==HTTP::Data&&first==elapsed&&last==elapsed);
    push(seq.substr(490*192+71));
    assert(writeAt==600*192&&readySamples==330*1152&&!memcmp(p->fifo,seq.data(),seq.size()));
    assert(p->used==0&&p->received==300*1152);
    // 服务停止时，释放已经准备好但未用的连接。主连接仍由原网络任务回收。
    makeSpare(100,180);
    p->disposeSpare();
    assert(!standby&&openSockets==1);
    esp_transport_destroy(active);
    assert(!openSockets);
    readAt.store(0);writeAt.store(0);readySamples.store(0);
}
static void verifyLiveRescue(){
    using namespace boxRadio;
    const char *saved=address;
    address="http://lhttp.qtfm.cn/live/0/64k.mp3";
    std::string seq=frames(1200,64);
    for(unsigned i=0;i<1200;++i){
        seq[i*192+190]=char(i>>8);seq[i*192+191]=char(i);
    }
    const auto primary=broadcast(seq);
    // 原流先交付 10.56 秒，然后停送至第 13.5 秒。没有后备流时会真实欠载。
    prefixBytes=audioStart(primary)+440*192;resumeMs=13500;
    play(primary);
    assert(gaps==1&&decoded==1200&&!retries&&!handoffs);
    const unsigned baseline=elapsed;
    // 按相同时间表运行，后备流第 9.25 秒准备完成，重叠 60 帧。
    static std::string replacement;
    replacement=broadcast(seq.substr(380*192));
    onRead=[](){
        if(elapsed<9250)return;
        const auto snap=speakerDriver::detail::snapshot();
        assert(snap.data);
        Player *current=reinterpret_cast<Player*>(const_cast<uint8_t*>(snap.data));
        const unsigned cut=audioStart(replacement)+230*192+71;
        if(handoffs.load()){
            assert(!current->spare&&openSockets==1);
            response=replacement;offset=cut;prefixBytes=resumeMs=0;onRead=nullptr;
        }else if(!current->spare){
            assert(current->flow.weak(millis(),bufferedMs()));
            auto *s=current->spare=new(malloc(sizeof(Player::Spare))) Player::Spare;
            s->net=esp_transport_tcp_init();s->hz=48000;s->parser.reset();
            s->first=millis()-2000;s->dial=s->first-100;
            assert(s->feed(reinterpret_cast<const uint8_t*>(replacement.data()),cut)&&s->sufficient(millis()));
            s->result.store(1);standby.store(true);
        }
    };
    play(primary);
    assert(!onRead&&handoffs==1&&!standby&&!retries&&!gaps&&duplicates==60);
    assert(decoded==1200&&phase==Idle&&!outputDropped);
    assert(elapsed>=28800&&elapsed<28900&&baseline>elapsed+2800);
    address=saved;
}
static void verifyRefillLevels(){
    std::unique_ptr<boxRadio::Player> p(new boxRadio::Player);
    p->quick=true;p->hz=44100;
    boxRadio::targetMs.store(2400);
    // 反复发生时提升恢复门槛，达到上限后不再延长。稳定时长按解码样本计算。
    for(unsigned ms:{3600u,5200u,7600u,7600u}){
        p->steadySamples=30*p->hz-1;
        p->underrun();
        assert(boxRadio::targetMs==ms&&p->steadySamples==0);
        assert(!p->primed(ms*p->hz/1000-1)&&p->primed(ms*p->hz/1000));
    }
    p->steadySamples=30*p->hz;
    p->underrun();
    assert(boxRadio::targetMs==3600&&p->steadySamples==0);
    boxRadio::targetMs.store(boxRadio::initialMs);
}
static void verifySlowBroadcast(){
    // 6,400 字节之后停送 14.3 秒，后续约每 8.2 秒送 64 KiB。
    // 44.1 kHz 的 12,800 帧相当于 334 秒，消费时间须从实际起播开始计算。
    const unsigned framesSent=12800;
    const std::string wire=broadcast(frames44100(framesSent));
    prefixBytes=audioStart(wire)+6400;
    resumeMs=14300;burstPeriod=8200;
    play(wire);
    assert(holdCount==(wire.size()-prefixBytes+burstBytes-1)/burstBytes);
    assert(longLivePause==14300);
    assert(connected==1&&boxRadio::attempt==1&&boxRadio::phase==boxRadio::Idle);
    assert(boxRadio::targetMs==18000&&boxRadio::worstWait==resumeMs);
    // 两次补给共约 17.2 秒，第三次才足以起播。
    assert(firstOutput==resumeMs+2*burstPeriod);
    assert(elapsed-firstOutput>=300000&&samples>=300u*44100);
    assert(boxRadio::decoded==framesSent&&boxRadio::rate==44100&&boxRadio::bitrate==64);
    assert(!boxRadio::gaps&&!boxRadio::retries&&!boxRadio::stalls&&!boxRadio::resyncs);
    // 计数来自同一条直连，首字节在第 0 毫秒到达时也要正确计算后续供给时长。
    assert(boxRadio::wireBytes==wire.size()&&boxRadio::attemptBytes==wire.size());
    assert(boxRadio::attemptStatus==200&&boxRadio::readCount>holdCount);
    assert(boxRadio::firstByteMs==0&&boxRadio::inputSpanMs==resumeMs+(holdCount-1)*burstPeriod);
    assert(boxRadio::inputMs==uint64_t(framesSent)*1152000u/44100u);
    burstPeriod=0;

    // 320 kbps 的 18 秒约需 720 KB。必须在 FIFO 耗尽写入空间前开始消费。
    const std::string high=broadcast(frames(1200,320));
    prefixBytes=audioStart(high)+6400;
    play(high);
    assert(connected==1&&boxRadio::phase==boxRadio::Idle&&boxRadio::worstWait==resumeMs);
    assert(firstOutput==resumeMs&&firstOutputOffset<high.size());
    assert(firstOutputOffset<=audioStart(high)+boxRadio::fifoBytes+4096);
    assert(boxRadio::decoded==1200&&boxRadio::rate==48000&&boxRadio::bitrate==320);
    assert(!boxRadio::gaps&&!boxRadio::retries&&!boxRadio::stalls);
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
    verifyPlaylists();
    verifyAsyncTls();
    verifyFirstBurst();
    verifyLiveStartupAndRefill();
    verifyLiveTlsFallback();
    verifyDeliveryWindow();
    verifyPrefetchFrames();
    verifyRefillLevels();
    verifyHandoff();
    verifyLiveRescue();
    verifySlowBroadcast();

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

    // 公开 CDN 直播不强制 ICY。初次连接超时没有旧帧，不应推高下一次的预缓冲。
    address="http://lhttp.qtfm.cn/live/15318317/64k.mp3";
    play(broadcast(data),1);
    assert(connected==1&&boxRadio::attempt==2&&boxRadio::decoded==700&&!boxRadio::gaps);
    assert(boxRadio::targetMs==2400&&requests[0].find("Icy-MetaData:")==std::string::npos);
    address="https://lhttp.qtfm.cn/live/20500172/64k.mp3";
    const std::string missing="HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n\r\n";
    play(missing,0,broadcast(data));
    assert(httpsConnections==2&&certChecks==2&&boxRadio::decoded==700&&boxRadio::secure);
    assert(boxRadio::targetMs==2400&&requests[0].find("Accept-Encoding: identity\r\n")!=std::string::npos);
    play(missing,0,missing);
    assert(httpsConnections==2&&boxRadio::phase==boxRadio::Failed&&!samples);
    pausedLinks=1;
    play(header+data.substr(0,12000),0,broadcast(data));
    assert(httpsConnections==2&&boxRadio::targetMs==2400&&boxRadio::decoded==700&&!boxRadio::gaps);
    assert(boxRadio::worstWait>=8500&&boxRadio::worstWait<9000);
    pausedLinks=0;
    // 真实慢链路的延迟量级。热身中有抖动，正常播放后还会延迟一批。
    auto uneven=broadcast(frames44100(4680));
    prefixBytes=audioStart(uneven)+6400;resumeMs=2100;burstPeriod=8200;
    play(uneven);
    // 第九批比手头音频多停约 5 秒，先播，不再为了这一次停送把所有人的起播推迟到 26 秒。
    assert(firstOutput<2500&&connected==1&&boxRadio::targetMs==3600&&boxRadio::decoded==4680&&boxRadio::gaps==1);
    assert(longLivePause==14300);
    // 普通和定时播放共用相同的首播逻辑，定时播放仍有独立的 8 秒兜底。
    burstPeriod=0;play(uneven);
    assert(firstOutput<2500&&boxRadio::targetMs==2400&&boxRadio::decoded==4680&&!boxRadio::gaps);
    prefixBytes=resumeMs=0;
    // 约 13 KiB 的首批数据后无限停送。只申请同主机的加密连接，不把半段旧音频拼到新流。
    std::string stalled=header+data.substr(0,13000);
    address="http://stream.example.org/live.mp3";pausedLinks=1;
    play(stalled,0,file(data));
    assert(connected==2&&httpsConnections==1&&boxRadio::secure);
    assert(boxRadio::stalls==1&&boxRadio::tlsTries==1&&boxRadio::decoded==700&&boxRadio::gaps==0);
    assert(boxRadio::targetMs==6900);
    assert(boxRadio::worstWait>=22000&&boxRadio::worstWait<22500);
    assert(boxRadio::phase==boxRadio::Idle&&boxRadio::retries==1);
    // 升级 TLS 时保持相同的直播请求。即使请求分多次写入，不能漏发或重复。
    assert(requests.size()==2);
    for(auto &req:requests)
        assert(req.find("GET /live.mp3 HTTP/1.1\r\nHost: stream.example.org\r\n")==0);
    assert(requests[0].find("Connection: keep-alive\r\n")!=std::string::npos);
    assert(requests[0].find("Icy-MetaData: 1\r\n")!=std::string::npos);
    assert(requests[0]==requests[1]);
    assert(boxRadio::attempt==2&&boxRadio::recoveries==1&&boxRadio::attemptStatus==200);
    assert(boxRadio::attemptBytes==file(data).size()&&boxRadio::waitMs==0);
    assert(boxRadio::wireBytes==stalled.size()+file(data).size());

    // 同主机 TLS 试连失败，保留用户原本填写的 HTTP。原生 HTTPS 的请求始终只用 TLS。
    rejectUpgrade=true;
    play(stalled,0,file(data));
    assert(connected==2&&httpsConnections==1&&!boxRadio::secure&&boxRadio::decoded==700);
    assert(boxRadio::phase==boxRadio::Idle&&boxRadio::retries==2&&boxRadio::tlsTries==1);
    assert(requests.back().find("Connection: close\r\n")!=std::string::npos);
    assert(requests.back().find("Icy-MetaData:")==std::string::npos);
    assert(!boxRadio::gaps&&!*boxRadio::fault.load());
    rejectUpgrade=false;
    // 自动试连虽有 20 帧，但尚未起播就断开。第三次恢复原 HTTP 直播，
    // 两个失败的短前缀均不得出声。原始地址为 HTTPS 时，三次均需校验证书。
    partialTls=header+frames(20,64);
    const std::string good=broadcast(frames(1000,64));
    for(bool secure:{false,true}){
        address=secure?"https://stream.example.org/live.mp3":"http://stream.example.org/live.mp3";
        play(stalled,0,good);
        assert(connected==3&&boxRadio::attempt==3&&boxRadio::retries==2);
        assert(httpsConnections==(secure?3u:1u)&&certChecks==httpsConnections);
        assert(boxRadio::tlsTries==(secure?0u:1u)&&boxRadio::secure==secure);
        assert(boxRadio::wireBytes==stalled.size()+partialTls.size()+good.size());
        assert(boxRadio::phase==boxRadio::Idle&&boxRadio::decoded==1000&&!boxRadio::gaps);
        assert(boxRadio::targetMs>=12000);
    }
    partialTls.clear();
    address="https://stream.example.org/live.mp3";
    play(stalled,0,file(data));
    assert(connected==2&&httpsConnections==2&&boxRadio::secure&&boxRadio::tlsTries==0);

    // 一直只吐片段时禁止把互不相邻的开头拼接起来，将失败如实上报。
    pausedLinks=99;
    address="http://127.0.0.1/live.mp3";
    play(stalled,0,stalled);
    assert(connected>1&&!httpsConnections&&boxRadio::stalls==connected);
    assert(!strcmp(boxRadio::lastDrop.load(),"timeout"));
    assert(boxRadio::wireBytes==stalled.size()*connected&&boxRadio::attemptBytes==stalled.size());
    verifyNoStart(155000);
    // 首连停送后仅给 6.27 秒便 EOF，重连的直播应提高预缓冲要求。
    // 不能用尚未播出的 6 秒数据反复重置失败预算。
    pausedLinks=1;
    play(stalled,0,header+frames44100(240));
    assert(connected>1&&boxRadio::targetMs>=12000);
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
