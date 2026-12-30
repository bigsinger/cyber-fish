// 离线模拟分段网络、不可靠连接、I²S 任务取样与高优先级闹钟抢占。
// 音频只含合成的静音 MP3 帧。使用固件原装 minimp3，不加载任何站点或录音。
#undef NDEBUG
#include <assert.h>
#include <atomic>
#include <string>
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
static uint8_t alarmClip[32];
static bool interrupt;
static uint32_t millis(){return elapsed;}
static void vTaskDelay(unsigned ms){
    elapsed+=ms;assert(elapsed<180000);
    const auto r=speakerDriver::detail::snapshot();
    if(!r.data||r.data==alarmClip)return;
    unsigned n=ms*r.nativeRate/1000;
    while(n--){
        assert(r.read(r.data,samples++)==0);
        if(interrupt&&samples>6000){
            assert(speakerDriver::play(alarmClip,sizeof(alarmClip),5));
            return;
        }
    }
}
using esp_transport_handle_t=bool;
static std::string response;
static bool esp_transport_ssl_init(){++openSockets;return true;}
static bool esp_transport_tcp_init(){++openSockets;return true;}
static void esp_transport_destroy(bool){assert(openSockets);--openSockets;}
static constexpr int esp_crt_bundle_attach=0;
static void esp_transport_ssl_crt_bundle_attach(bool,int){}
static int esp_transport_connect(bool,const char*,int,int){
    offset=0;
    if(failures){--failures;return -1;}
    return 0;
}
static int esp_transport_write(bool,const char*,int n,int){return n;}
static int esp_transport_read(bool,char *p,unsigned n,int){
    if(offset>=response.size())return -1;
    if(n>response.size()-offset)n=unsigned(response.size()-offset);
    memcpy(p,response.data()+offset,n);offset+=n;return int(n);
}
#include "../player.h"
static void play(const std::string &body,unsigned failuresBeforeSuccess=0){
    static boxRadio::Player player;
    strcpy(player.source,"http://localhost/test.mp3");
    player.version=speakerDriver::detail::snapshot().version;
    samples=0;failures=failuresBeforeSuccess;
    boxRadio::decoded.store(0);boxRadio::retries.store(0);
    response="HTTP/1.1 200 OK\r\nContent-Type: audio/mpeg\r\nContent-Length: "+std::to_string(body.size())+"\r\n\r\n"+body;
    player.run();
    assert(openSockets==0);
}
int main(){
    assert(boxMp3::prepare()&&speakerDriver::enable());
    std::string body(151,'x');
    for(unsigned i=0;i<800;++i){
        std::string frame(417,0);
        memcpy(&frame[0],"\xff\xfb\x90\x04",4);
        body+=frame;
    }
    play(body,2);
    assert(boxRadio::phase==boxRadio::Idle&&boxRadio::decoded==800&&boxRadio::rate==44100);
    assert(boxRadio::retries==2&&boxRadio::gaps==0&&!speakerDriver::playing());
    play(body.substr(151,834));
    assert(boxRadio::decoded==2&&boxRadio::phase==boxRadio::Idle);
    play("not a stream");
    assert(!boxRadio::decoded&&boxRadio::phase==boxRadio::Failed&&!speakerDriver::playing());
    play(body,5);
    assert(boxRadio::phase==boxRadio::Failed&&boxRadio::retries==4);
    interrupt=true;
    play(body);
    assert(boxRadio::phase==boxRadio::Idle&&speakerDriver::detail::snapshot().data==alarmClip);
    boxRadio::Player::release();
    assert(speakerDriver::detail::snapshot().data==alarmClip);
    puts("radio playback ok");
}
