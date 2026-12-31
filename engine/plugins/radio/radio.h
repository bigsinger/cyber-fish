#pragma once
#include <atomic>
#include <esp_transport_ssl.h>
#include <esp_transport_tcp.h>
extern "C" esp_err_t esp_crt_bundle_attach(void *);
#include "protocol.h"
#include <esp_tls.h>
#include "feed.h"

namespace boxRadio {
// 控制线程只借用指针做一次块复制，网络读取和 PSRAM 拷贝不进入临界区。
static portMUX_TYPE control=portMUX_INITIALIZER_UNLOCKED;
static Feed *pipeIn;
static std::atomic<bool> borrowing{false};
static std::atomic<unsigned> relayId{0};
static void publishFeed(Feed *next){
    portENTER_CRITICAL(&control);
    pipeIn=next;
    portEXIT_CRITICAL(&control);
    if(!next)while(borrowing.load())vTaskDelay(1);
}
}
#define BOX_RADIO_PIPE
#include "player.h"
#undef BOX_RADIO_PIPE

// 电台只接受用户填写的 MP3 直链，不附带站点、账号、音频或开机自动播放。
namespace boxRadio {
#define BOX_RADIO_API __attribute__((noinline,noclone,used))
static Preferences *storage;
static std::atomic<bool> pending{false},enabled{false};
static std::atomic<unsigned> minutes{0},until{0};
static std::atomic<int> station{-1};
static std::atomic<const char*> blocked{"正在初始化电台"};
static char nextUrl[urlMax+1];
static std::atomic<unsigned> selection{0};

static BOX_RADIO_API bool idle(){return !pending.load()&&!running.load();}
static BOX_RADIO_API bool busy(){return pending.load()||(running.load()&&!cancel.load());}
static BOX_RADIO_API void stop(){
    portENTER_CRITICAL(&control);
    selection.fetch_add(1);pending.store(false);cancel.store(true);relayId.store(0);
    portEXIT_CRITICAL(&control);
    Player::release();
    if(!running.load())phase.store(Idle);
}
static BOX_RADIO_API void init(Preferences &store,bool on){
    storage=&store;
    enabled.store(on);
    if(!on)stop();
}

static void consume(void *context){
    services::tasks[1].fetch_add(1);
    auto *p=static_cast<Player*>(context);
    p->run();
    unsigned old=p->relay;
    if(old)relayId.compare_exchange_strong(old,0);
    p->~Player();
    free(p);
    running.store(false);
    services::departed(1);
}
static void failedToStart(const char *why){
    fault.store(why);phase.store(Failed);
    portENTER_CRITICAL(&control);
    if(!pending.load())relayId.store(0);
    running.store(false);
    portEXIT_CRITICAL(&control);
}
static BOX_RADIO_API void tick(uint32_t now,bool muted,bool online,bool voiceBusy){
    const char *reason=muted?"当前处于免打扰静音或软关机":
                       voiceBusy?"请在语音对话结束后播放":
                       boxSound::audibleAlarm()?"请在闹钟结束后播放":nullptr;
    onlineLink.store(online);
    blocked.store(reason?reason:online?nullptr:"请先连接家庭网络");
    if(!busy())return;
    if(reason||!enabled.load()||(minutes.load()&&int32_t(until.load()-now)<=0)){stop();return;}
    if(!pending.load()||running.load())return;
    // 主循环仅启动后台任务。切台先撤销旧输出，等待其网络任务彻底回收后再开新台。
    portENTER_CRITICAL(&control);
    if(!pending.load()){portEXIT_CRITICAL(&control);return;}
    running.store(true);pending.store(false);cancel.store(false);
    char url[sizeof(nextUrl)];memcpy(url,nextUrl,sizeof(url));
    unsigned relay=relayId.load();
    portEXIT_CRITICAL(&control);
    decoded.store(0);gaps.store(0);retries.store(0);bitrate.store(0);rate.store(0);
    fault.store("");phase.store(Connecting);
    attempt.store(0);recoveries.store(0);clearAttempt();
    if(!online){failedToStart("请先连接家庭网络");return;}
    if(speakerDriver::playing()||boxSound::running){failedToStart("扬声器正在使用，请先停止音效");return;}
    if(!speakerDriver::enable()||!boxMp3::prepare()){failedToStart("无法初始化 MP3 解码器");return;}
    void *mem=heap_caps_malloc(sizeof(Player),MALLOC_CAP_8BIT|MALLOC_CAP_SPIRAM);
    if(!mem){failedToStart("电台缓冲空间不足");return;}
    auto *p=new(mem) Player;
    p->relay=relay;
    memcpy(p->source,url,sizeof(url));
    p->version=speakerDriver::detail::snapshot().version;
    if(xTaskCreatePinnedToCore(consume,"radio",9216,p,tskIDLE_PRIORITY+3,nullptr,0)!=pdPASS){
        p->~Player();free(p);failedToStart("电台任务内存不足");
    }
}

static bool validName(const char *s){
    if(!*s||strlen(s)>nameMax)return false;
    const auto *p=reinterpret_cast<const uint8_t*>(s);
    bool visible=false;
    while(*p){
        unsigned c=*p++;
        if(c<32||c==127)return false;
        if(c>32)visible=true;
        if(c<128)continue;
        if(c<194||c>244||(c==224&&*p<160)||(c==237&&*p>=160)||(c==240&&*p<144)||(c==244&&*p>=144))return false;
        for(unsigned i=c<224?1:c<240?2:3;i;i--)if((*p++&192)!=128)return false;
    }
    return visible;
}
// 每站一个短 NVS 值。名称和地址一起提交，断电不会令新名称配上旧地址。
constexpr unsigned rowMax=nameMax+urlMax+2;
static char *load(unsigned i,char (&row)[rowMax]){
    char key[]="radio0";key[5]+=i;
    if(storage->isKey(key)&&storage->getString(key,row,sizeof(row))){
        char *sep=strchr(row,'\n');
        if(sep&&strlen(sep+1)<=urlMax){*sep=0;if(validName(row))return sep+1;}
    }
    *row=0;return row;
}
// 用户操作可打断电台。脚本只能在空闲时请求已有槽位，无法写入或替换地址。
static bool queueStation(const char *url,unsigned index,unsigned duration,bool manual,unsigned revision,unsigned browser=0){
    portENTER_CRITICAL(&control);
    bool ok=enabled.load()&&!blocked.load()&&(manual||(revision==selection.load()&&idle()));
    if(ok){
        strcpy(nextUrl,url);
        relayId.store(browser);
        station.store(int(index));minutes.store(duration);until.store(millis()+duration*60000u);
        pending.store(true);
    }
    portEXIT_CRITICAL(&control);
    return ok;
}
static BOX_RADIO_API bool preset(unsigned index,unsigned duration){
    if(index>=slotCount||!duration||duration>1440||!enabled.load()||!storage||blocked.load())return false;
    unsigned revision=selection.load();
    if(!idle()||speakerDriver::playing()||boxSound::running||boxSound::audibleAlarm())return false;
    char row[rowMax];const char *url=load(index,row);
    return *url&&queueStation(url,index,duration,false,revision);
}
static const char *command(char *body){
    if(!strcmp(body,"stop")){stop();return nullptr;}
    char *id=strchr(body,'\n');
    if(!id)return "缺少电台编号";
    *id++=0;char *arg=strchr(id,'\n');
    if(arg)*arg++=0;
    unsigned index;
    if(!number(id,slotCount-1,index))return "电台编号无效";
    char key[]="radio0";key[5]+=index;
    const bool browser=!strcmp(body,"browser");
    if((browser||!strcmp(body,"play"))&&arg){
        unsigned duration;
        if(!number(arg,1440,duration))return "自动停止请填写 0 到 1440 分钟";
        const char *reason=blocked.load();
        if(reason)return reason;
        char row[rowMax];const char *url=load(index,row);
        if(!*url)return "请先保存电台";
        stop();
        return queueStation(url,index,duration,true,0,browser?(esp_random()|1u):0u)?nullptr:"当前电台不可用";
    }
    if(!strcmp(body,"remove")&&!arg){
        if(storage->isKey(key)&&!storage->remove(key))return "删除失败";
    }else if(!strcmp(body,"save")&&arg){
        char *url=strchr(arg,'\n');
        if(!url)return "请填写电台名称和地址";
        *url++=0;
        if(!validName(arg))return "电台名称需要 1 到 48 个 UTF-8 字节";
        Endpoint ep;
        if(!ep.parse(url))return "请输入不超过 320 字节的 HTTP 或 HTTPS 直链，不含空格、账号和片段";
        url[-1]='\n';
        if(storage->putString(key,arg)!=strlen(arg))return "保存失败，请检查配置区空间";
    }else return "无法识别的电台操作";
    selection.fetch_add(1);
    if(station.load()==int(index)){stop();station.store(-1);}
    return nullptr;
}
static esp_err_t feedHttp(httpd_req_t *r){
    const auto fail=remote::fail;
    char query[64]={};
    const unsigned size=r->content_len;
    if(httpd_req_get_url_query_str(r,query,sizeof(query))!=ESP_OK||r->content_len>Feed::limit)
        return fail(r,"400 Bad Request","转送参数或数据长度无效");
    static_assert(sizeof(remote::work->payload)>=Feed::limit,"radio receive buffer");
    char *data=remote::work->payload;
    for(unsigned at=0;at<size;){
        int n=httpd_req_recv(r,data+at,size-at);
        if(n<=0)return ESP_FAIL;
        at+=unsigned(n);
    }
    char *seq=strstr(query,"&seq=");
    if(seq)*seq=0;
    bool lost=!strncmp(query,"lost=",5);
    char *boundary=seq?strchr(seq+5,'&'):nullptr;
    if(boundary){
        if(strcmp(boundary,"&reset=1")||!size)return fail(r,"400 Bad Request","重连标记无效");
        *boundary=0;
    }
    unsigned id=0,n=0;
    if((!lost&&strncmp(query,"feed=",5))||!number(query+5,UINT32_MAX,id)||!id||
       (lost?(seq||size):(!seq||!number(seq+5,UINT32_MAX,n))))
        return fail(r,"400 Bad Request","转送参数无效");
    if(id!=relayId.load())return fail(r,"409 Conflict","转送已结束");
    if(lost)stop();
    else{
        portENTER_CRITICAL(&control);
        auto *channel=pipeIn;
        if(channel)borrowing.store(true);
        portEXIT_CRITICAL(&control);
        auto result=channel&&channel->session==id?channel->append(id,n,data,size,boundary!=nullptr):Feed::Full;
        if(channel)borrowing.store(false);
        if(result==Feed::Full)return fail(r,"429 Too Many Requests","正在等待电台缓冲");
        if(result!=Feed::Accepted)return fail(r,"409 Conflict","数据序号已失效");
    }
    httpd_resp_set_type(r,"application/json");
    return httpd_resp_sendstr(r,"{\"ok\":true}");
}
static BOX_RADIO_API esp_err_t http(httpd_req_t *r){
    if(!remote::permitted(r))return remote::fail(r,"401 Unauthorized","pin");
    if(!enabled.load()||!storage)return remote::fail(r,"409 Conflict","请先启用网络电台插件");
    if(r->method==HTTP_POST){
        if(!lan::localRequest(r))return remote::fail(r,"403 Forbidden","local controls only");
        if(httpd_req_get_url_query_len(r))return feedHttp(r);
        char body[rowMax+16];
        if(!remote::readBody(r,body,sizeof(body)))return remote::fail(r,"400 Bad Request","电台请求内容无效");
        const char *why=command(body);
        if(why)return remote::fail(r,"400 Bad Request",why);
    }
    remote::Json j;
    const char *states[]={"idle","connecting","buffering","playing","retrying","error","offline"};
    bool starting=pending.load(),stopping=!starting&&running.load()&&cancel.load();
    unsigned status=phase.load();
    int32_t remain=int32_t(until.load()-millis());
    j.append("{\"phase\":\"%s\",\"station\":%d,\"rate\":%u,\"kbps\":%u,\"frames\":%u,\"underruns\":%u,"
             "\"retries\":%u,\"minutes\":%u,\"remaining\":%u,\"error\":",
             starting?"connecting":stopping?"stopping":states[status],station.load(),rate.load(),bitrate.load(),
             decoded.load(),gaps.load(),retries.load(),minutes.load(),
             busy()&&minutes.load()&&remain>0?unsigned(remain+999)/1000:0);
    j.string(!starting&&status==Failed?fault.load():"");
    j.append(",\"maxWriteUs\":%u",busy()&&decoded.load()?unsigned(speakerDriver::detail::maxInterval):0u);
    j.append(",\"bufferMs\":%u,\"targetMs\":%u,\"maxWaitMs\":%u,\"resyncs\":%u,"
             "\"wireBytes\":%u,\"httpStatus\":%u,\"lastDrop\":\"%s\"",
             bufferedMs(),targetMs.load(),worstWait.load(),resyncs.load(),wireBytes.load(),lastStatus.load(),lastDrop.load());
    j.append(",\"attempt\":%u,\"attemptBytes\":%u,\"attemptStatus\":%u,\"connectMs\":%u,\"waitMs\":%u,"
             "\"netErr\":%d,\"tlsError\":%d,\"recoveries\":%u,\"relay\":%u",
             attempt.load(),attemptBytes.load(),attemptStatus.load(),connectMs.load(),waitMs.load(),
             netErr.load(),tlsError.load(),recoveries.load(),relayId.load());
    unsigned hz=rate.load();
    unsigned played=hz?unsigned(uint64_t(decoded.load())*(hz>=32000?1152000:576000)/hz):0;
    j.append(",\"tls\":%s,\"tlsTries\":%u,\"duplicates\":%u,\"stalls\":%u,\"transitMs\":%u,\"audioMs\":%u",
             secure.load()?"true":"false",tlsTries.load(),duplicates.load(),stalls.load(),transitMs.load(),played);
    j.append(",\"stations\":[");
    for(unsigned i=0;i<slotCount;++i){
        char row[rowMax];const char *url=load(i,row);
        j.append("%s{\"name\":",i?",":"");j.string(row);
        j.append(",\"url\":");j.string(url);j.append("}");
    }
    j.append("]}");
    if(j.n>=j.limit)return httpd_resp_send_500(r);
    httpd_resp_set_type(r,"application/json; charset=utf-8");
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    return httpd_resp_send(r,j.buffer,j.n);
}
#undef BOX_RADIO_API
} // namespace boxRadio
