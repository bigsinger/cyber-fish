#pragma once
#include <atomic>
#include <esp_wifi.h>
#include <new>
#include "motion.h"
#include "history.h"
#include "probe.h"

// Wi-Fi 任务可能在服务停止之后才递交最后一包，故回调驻留在宿主。
// 仅留一个约 128 字节的 LLTF 样本。没有句柄指向可卸载插件，回调只用宿主数据，
// 不接收包正文，也不分配内存、发网络请求或在 Wi-Fi 任务执行检测。
#if CONFIG_ESP32_WIFI_CSI_ENABLED
namespace csiMailbox {
struct Sample { int8_t iq[128]; uint8_t layout; };
static Sample slot;
struct Counters {uint32_t callbacks=0,bad=0,foreign=0,wrongChannel=0,sampled=0;};
static Counters counters;
static uint8_t accessPoint[6],primary;
static uint32_t stamp;
static uintptr_t epoch;
static bool ready,enabled;
static portMUX_TYPE lock=portMUX_INITIALIZER_UNLOCKED;
static void receive(void *cookie,wifi_csi_info_t *info){
    if(!info)return;
    const auto &rx=info->rx_ctrl;
    const uint32_t now=uint32_t(esp_timer_get_time());
    portENTER_CRITICAL(&lock);
    if(enabled&&uintptr_t(cookie)==epoch){
        ++counters.callbacks;
        if(!info->buf||info->len<128||rx.rx_state||rx.secondary_channel>2)++counters.bad;
        else if(rx.channel!=primary)++counters.wrongChannel;
        else if(memcmp(info->mac,accessPoint,6))++counters.foreign;
        else if(!counters.sampled||uint32_t(now-stamp)>=75000){
            memcpy(slot.iq,info->buf,sizeof(slot.iq));
            slot.layout=uint8_t(rx.secondary_channel);
            stamp=now;ready=true;++counters.sampled;
        }
    }
    portEXIT_CRITICAL(&lock);
}
}
#endif

namespace boxPresence {
#define BOX_PRESENCE_API __attribute__((noinline,noclone,used))
static std::atomic<bool> active{false},relearn{false};
static std::atomic<unsigned> config{2}; // bit 0 小屏趋势，bit 1..2 灵敏度
static std::atomic<Preferences*> storage{nullptr};
static bool connected,listening;
static uint8_t source[6],channel;
static uint32_t sampleAt,checkAt;
#if CONFIG_ESP32_WIFI_CSI_ENABLED
static uint32_t retryAt;
static Support support;
static int driverError;
#endif
static portMUX_TYPE guard=portMUX_INITIALIZER_UNLOCKED;
enum Phase : uint8_t { NoData, Learning, Steady, Change };
struct View {
    Phase phase;
    Evidence evidence;
    bool csi;
    int8_t strength;
    uint8_t progress,score,gain;
    uint8_t floor90,gate,delta;
    uint32_t hitAt;
    uint16_t count;
    uint8_t hz10,csiProgress;
    uint32_t total,at;
    int error;
    bool subscribed,probing;
    uint32_t requests,replies;
    int probeError;
#if CONFIG_ESP32_WIFI_CSI_ENABLED
    csiMailbox::Counters counts;
#endif
};
// 检测器和两层趋势仅在插件开启期间驻留 PSRAM。主循环独占启停和写入，
// HTTP 仅在短临界区内复制快照，不在锁内分配内存、编码或发送响应。
struct Runtime {
    Analysis track;
    Trend trend;
    View view;
    History history;
};
static Runtime *runtime;
static uint32_t generation;
static void publish(const View &state,const Detector *m,uint32_t now){
    portENTER_CRITICAL(&guard);
    runtime->view=state;
    auto &history=runtime->history;
    if(m){
        runtime->trend.update(now,*m,state.csi,state.gain);
        if(state.evidence==Unknown)history.gap(now);
        else if(m->last==now){
            // 仅按本次有效比较投票。不会把为便于观察而保留的状态当成新活动。
            const unsigned mark=m->moving&&m->hit==now?2u:m->pulse&&m->newest==now?1u:0u;
            history.observe(now,state.score,uint8_t(mark),state.csi?780u:700u);
        }else history.advance(now);
    }else{
        runtime->trend.clear();
        history.gap(now);
    }
    portEXIT_CRITICAL(&guard);
}
static View snapshot(Trend *history=nullptr,HistoryPoint *seconds=nullptr){
    portENTER_CRITICAL(&guard);
    View result=runtime?runtime->view:View{};
    if(runtime){
        if(history)*history=runtime->trend;
        if(seconds)runtime->history.seconds.copy(seconds,0,60);
    }else{
        if(history)history->clear();
        if(seconds)memset(seconds,0xff,60*sizeof(HistoryPoint));
    }
    portEXIT_CRITICAL(&guard);
    return result;
}
static void disableCsi(){
#if CONFIG_ESP32_WIFI_CSI_ENABLED
    support.stop(millis());
    if(!listening)return;
    portENTER_CRITICAL(&csiMailbox::lock);
    csiMailbox::enabled=false;csiMailbox::ready=false;
    memset(csiMailbox::accessPoint,0,sizeof(csiMailbox::accessPoint));
    memset(&csiMailbox::slot,0,sizeof(csiMailbox::slot));
    portEXIT_CRITICAL(&csiMailbox::lock);
    esp_wifi_set_csi(false);
    esp_wifi_set_csi_rx_cb(nullptr,nullptr);
    listening=false;
#endif
}
#if CONFIG_ESP32_WIFI_CSI_ENABLED
static void enableCsi(){
    wifi_csi_config_t cfg={};
    cfg.lltf_en=true;
    cfg.ltf_merge_en=true;
    cfg.channel_filter_en=true;
    driverError=esp_wifi_set_csi_config(&cfg);
    if(driverError!=ESP_OK)return;
    portENTER_CRITICAL(&csiMailbox::lock);
    memcpy(csiMailbox::accessPoint,source,sizeof(source));
    csiMailbox::primary=channel;
    csiMailbox::stamp=0;
    csiMailbox::counters={};
    uintptr_t token=++csiMailbox::epoch;
    portEXIT_CRITICAL(&csiMailbox::lock);
    driverError=esp_wifi_set_csi_rx_cb(csiMailbox::receive,reinterpret_cast<void*>(token));
    if(driverError!=ESP_OK)return;
    driverError=esp_wifi_set_csi(true);
    if(driverError!=ESP_OK){
        esp_wifi_set_csi_rx_cb(nullptr,nullptr);
        return;
    }
    portENTER_CRITICAL(&csiMailbox::lock);
    csiMailbox::enabled=true;
    portEXIT_CRITICAL(&csiMailbox::lock);
    listening=true;
}
#endif
static void resetLink(uint32_t now){
    disableCsi();
    connected=false;
    memset(source,0,sizeof(source));
    runtime->track.reset();
    publish({},nullptr,now);
}
static BOX_PRESENCE_API bool init(Preferences &store,bool on){
    active.store(false);
    storage.store(nullptr);
    disableCsi();
    connected=false;memset(source,0,sizeof(source));
    portENTER_CRITICAL(&guard);
    auto *old=runtime;
    runtime=nullptr;++generation;
    portEXIT_CRITICAL(&guard);
    if(old){old->~Runtime();heap_caps_free(old);}
    relearn.store(false);
    if(on){
        auto *mem=heap_caps_malloc(sizeof(Runtime),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
        if(!mem)return false;
        auto *next=new(mem) Runtime{};
        next->trend.clear();
        next->history.at=millis();
        portENTER_CRITICAL(&guard);
        runtime=next;
        portEXIT_CRITICAL(&guard);
        storage.store(&store);
        unsigned value=store.isKey("wifi-dot")?store.getUChar("wifi-dot",2):2;
        config.store(value<6?value:2);
        sampleAt=checkAt=millis();
        active.store(true);
    }
    return true;
}
static BOX_PRESENCE_API void tick(uint32_t now,bool online){
    if(!active.load())return;
    if(!online){
        if(connected)resetLink(now);
        else if(int32_t(now-sampleAt)>=0){
            sampleAt=now+500;
            portENTER_CRITICAL(&guard);
            runtime->history.gap(now);
            portEXIT_CRITICAL(&guard);
        }
        return;
    }
    auto &track=runtime->track;
    if(int32_t(now-sampleAt)<0)return;
    sampleAt=now+44;
    if(relearn.exchange(false)){track.reset();checkAt=now;}
    unsigned sensitivity=config.load()>>1;
    if(int32_t(now-checkAt)>=0){
        checkAt=now+400;
        // 查询当前关联的 AP，不扫描周围设备，不打开混杂模式。
        wifi_ap_record_t ap={};
        if(esp_wifi_sta_get_ap_info(&ap)!=ESP_OK||ap.rssi>=0||ap.rssi<=-120||!ap.primary){
            resetLink(now);return;
        }
        if(!connected||channel!=ap.primary||memcmp(source,ap.bssid,sizeof(source))){
            resetLink(now);
            memcpy(source,ap.bssid,sizeof(source));channel=ap.primary;
            connected=true;
#if CONFIG_ESP32_WIFI_CSI_ENABLED
            retryAt=now;
            support.requests=support.replies=0;support.error=0;
#endif
        }
#if CONFIG_ESP32_WIFI_CSI_ENABLED
        // 驱动启动过早或同 AP 重连丢失订阅时定期恢复。没有可用 CSI 时继续采 RSSI。
        if(int32_t(now-retryAt)>=0){
            disableCsi();
            enableCsi();
            retryAt=now+(listening?60000u:30000u);
        }
        if(listening)support.poll(now,track.rate10(now),track.total?now-track.prevAt:0xffffffffu);
#endif
        track.signal(now,ap.rssi,sensitivity);
    }
    if(!connected)return;
    View v={};
#if CONFIG_ESP32_WIFI_CSI_ENABLED
    if(listening){
        csiMailbox::Sample data={};
        portENTER_CRITICAL(&csiMailbox::lock);
        v.counts=csiMailbox::counters;
        bool got=csiMailbox::ready;
        if(got){data=csiMailbox::slot;csiMailbox::ready=false;}
        portEXIT_CRITICAL(&csiMailbox::lock);
        Band next;
        if(got&&spectrum(data.iq,sizeof(data.iq),data.layout,next)){
            track.receive(now,next,sensitivity);
            retryAt=now+60000u;
        }
    }
#endif
    track.expire(now);
    // 稀疏的突发包不能把已正常工作的 RSSI 反复切回“校准中”。
    const bool csi=track.useCsi&&(track.csi.ready||!track.rssi.ready);
    const Detector &m=csi?track.csi:track.rssi;
    v.evidence=m.gain==sensitivity?m.evidence(now):Unknown;
    v.phase=!m.ready?Learning:v.evidence>=Confirmed?Change:Steady;
    if(v.evidence!=Unknown){
        v.floor90=m.floorUsed;v.gate=m.gateUsed;v.delta=m.difference;
        v.hitAt=m.hit;
    }
    v.csi=csi;v.strength=int8_t(track.strength);v.progress=uint8_t(m.progress(now,csi?30:16));
    v.score=m.gain==sensitivity?m.level:0;v.count=m.count;v.gain=uint8_t(sensitivity);
#if CONFIG_ESP32_WIFI_CSI_ENABLED
    v.hz10=uint8_t(track.rate10(now));v.csiProgress=uint8_t(track.csi.progress(now,30));
    v.total=track.total;v.at=track.prevAt;v.error=driverError;
    v.subscribed=listening;v.probing=support.session!=nullptr;
    v.requests=support.requests;v.replies=support.replies;v.probeError=support.error;
#endif
    publish(v,&m,now);
}
static BOX_PRESENCE_API void overlay(uint16_t *pixels){
    if(!(config.load()&1u)||!pixels)return;
    Trend t;
    const View s=snapshot(&t);
    if(s.phase==NoData)return;
    // 右侧 36 × 17 像素，最近 16 秒。校准只显示进度，缺样断开线段。
    constexpr int width=32,height=12;
    uint16_t *base=pixels+126*240+203;
    for(int y=-height-2;y<=2;y++){
        auto *row=base+240*y;
        const int trim=y==-height-2||y==2?1:0;
        for(int x=-2+trim;x<width+2-trim;x++)
            row[x]=uint16_t(((row[x]&0xe79c)>>2)+0x0906);
    }
    int prev=-1;
    for(int x=0;x<width;x++){
        if(s.phase==Learning){
            base[x-240*6]=x*100<width*int(s.progress)?0xfde8:0x4208;
            continue;
        }
        const int i=Trend::length-width+x;
        if(t.peak[i]<0){prev=-1;continue;}
        const int y=(t.peak[i]*height+50)/100;
        const uint16_t color=t.density[i]>0?0x3ff8:0x8cde;
        const int from=prev<0||prev==y?y:prev+(y>prev?1:-1);
        for(int j=from<y?from:y;j<=(from>y?from:y);j++)base[x-240*j]=color;
        prev=y;
    }
}
static unsigned writeScore(char *out,unsigned len,int n,char end){
    if(n<0){out[len++]='-';n=1;}
    if(n>=100)out[len++]='1';
    if(n>=10)out[len++]=char('0'+n/10%10);
    out[len++]=char('0'+n%10);
    out[len++]=end;
    return len;
}
// 一格最多 6 字节（100,2,）。调用者预留两个数组的标题和结尾。
static unsigned writePoints(char *out,unsigned len,const HistoryPoint *points,unsigned count){
    for(unsigned i=0;i<count;i++)len=writeScore(out,len,points[i].value,i+1==count?']':',');
    static constexpr char marks[]=",\"marks\":[";
    memcpy(out+len,marks,sizeof(marks)-1);len+=sizeof(marks)-1;
    for(unsigned i=0;i<count;i++){
        out[len++]=char('0'+(points[i].value<0?0:points[i].mark));
        out[len++]=i+1==count?']':',';
    }
    out[len++]='}';
    return len;
}
static bool snapshotHistory(bool daily,HistoryPoint *points,unsigned count){
    // 分段复制时跨过整秒边界则从头再来，不能把两个时刻的数据拼在一起。
    for(unsigned pass=0;pass<2;pass++){
        uint32_t serial=0,revision=0;
        unsigned pos=0;
        while(pos<count){
            const unsigned n=count-pos<48?count-pos:48;
            portENTER_CRITICAL(&guard);
            if(!pos&&runtime){serial=generation;revision=runtime->history.revision;}
            bool valid=runtime&&generation==serial&&revision==runtime->history.revision;
            if(valid)runtime->history.copy(daily,points,pos,n);
            portEXIT_CRITICAL(&guard);
            if(!valid)break;
            pos+=n;
        }
        if(pos==count)return true;
    }
    return false;
}
static esp_err_t sendHistory(httpd_req_t *r,bool daily){
    const unsigned count=daily?History::dayCount:History::hourCount;
    constexpr unsigned header=96;
    auto *points=static_cast<HistoryPoint*>(heap_caps_malloc(
        count*(sizeof(HistoryPoint)+6)+header,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(!points)return remote::fail(r,"503 Service Unavailable","历史读取内存不足，请稍后重试");
    if(!snapshotHistory(daily,points,count)){
        heap_caps_free(points);
        return remote::fail(r,"503 Service Unavailable","历史数据已变化，请稍后重试");
    }
    char *out=reinterpret_cast<char*>(points+count);
    unsigned len=snprintf(out,header,"{\"stepMs\":%u,\"values\":[",(daily?History::dayStep:History::hourStep)*1000u);
    len=writePoints(out,len,points,count);
    httpd_resp_set_type(r,"application/json; charset=utf-8");
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    auto result=httpd_resp_send(r,out,len);
    heap_caps_free(points);
    return result;
}
static BOX_PRESENCE_API esp_err_t http(httpd_req_t *r){
    if(!remote::permitted(r))return remote::fail(r,"401 Unauthorized","pin");
    auto *store=storage.load();
    if(!active.load()||!store)return remote::fail(r,"409 Conflict","请先启动 Wi-Fi 探人");
    if(r->method==HTTP_GET&&httpd_req_get_url_query_len(r)){
        char query[24];
        if(httpd_req_get_url_query_str(r,query,sizeof query)==ESP_OK){
            if(!strcmp(query,"history=hour"))return sendHistory(r,false);
            if(!strcmp(query,"history=day"))return sendHistory(r,true);
        }
        return remote::fail(r,"400 Bad Request","历史时间范围无效");
    }
    if(r->method==HTTP_POST){
        if(!lan::localRequest(r))return remote::fail(r,"403 Forbidden","local controls only");
        char cmd[18];
        if(!remote::readBody(r,cmd,sizeof(cmd)))return remote::fail(r,"400 Bad Request","无效请求");
        unsigned next=config.load();
        if(!strcmp(cmd,"calibrate"))relearn.store(true);
        else if(!strncmp(cmd,"dot\n",4)&&cmd[4]>='0'&&cmd[4]<='1'&&!cmd[5])
            next=(next&~1u)|unsigned(cmd[4]-'0');
        else if(!strncmp(cmd,"gain\n",5)&&cmd[5]>='0'&&cmd[5]<='2'&&!cmd[6])
            next=(next&1u)|(unsigned(cmd[5]-'0')<<1);
        else return remote::fail(r,"400 Bad Request","设置无效");
        if(next!=config.load()){
            if(store->putUChar("wifi-dot",uint8_t(next))!=1)
                return remote::fail(r,"503 Service Unavailable","无法保存灵敏度或实屏趋势开关");
            config.store(next);
        }
    }
    Trend t;
    HistoryPoint seconds[60];
    View s=snapshot(&t,seconds);
    unsigned value=config.load();
    if(relearn.load()&&s.phase!=NoData){s.phase=Learning;s.count=0;s.progress=0;}
    if(s.phase==NoData||s.phase==Learning||s.gain!=(value>>1)){
        if(s.phase==Change)s.phase=Steady;
        s.score=s.floor90=s.gate=s.delta=0;s.evidence=Unknown;t.clear();
    }
    const char *motion=s.evidence==Quiet?"quiet":s.evidence==Brief?"brief":
        s.evidence==Confirmed?"active":s.evidence==Sustained?"sustained":s.evidence==Decay?"decay":"unknown";
    const int elapsed=s.phase==Change?int((millis()-s.hitAt)&0x7fffffffu):-1;
    const char *stage=s.phase==Learning?"calibrating":s.phase==Steady?"steady":s.phase==Change?"activity":"offline";
    int age=s.total?int((millis()-s.at)&0x7fffffffu):-1;
    const char *health="offline";
    if(s.phase!=NoData){
#if CONFIG_ESP32_WIFI_CSI_ENABLED
        health=!s.subscribed?"driver":!s.total?"waiting":age>=780||s.hz10<20?"sparse":
            s.csiProgress<100?"calibrating":s.csi?"ready":"sparse";
#else
        health="unsupported";
#endif
    }
    // 两组定长整数，每个最多 3 位及分隔符。只为当前请求占用栈空间。
    constexpr unsigned header=704;
    char out[header+Trend::length*8+60*6+32];
    int len=snprintf(out,sizeof(out),
       "{\"phase\":\"%s\",\"mode\":\"%s\",\"rssi\":%d,\"score\":%u,\"progress\":%u,\"samples\":%u,\"dot\":%s,\"gain\":%u,"
       "\"motion\":\"%s\",\"floor90\":%u,\"gate\":%u,\"delta\":%u,\"hitAgeMs\":%d,"
       "\"csiHz10\":%u,\"csiProgress\":%u,\"csiAgeMs\":%d,\"csiStatus\":\"%s\",\"csiSamples\":%u,\"csiError\":%d,"
       "\"probing\":%s,\"probeSent\":%u,\"probeReply\":%u,\"probeError\":%d"
#if CONFIG_ESP32_WIFI_CSI_ENABLED
       ",\"rxTotal\":%u,\"rxInvalid\":%u,\"rxOther\":%u,\"rxChannel\":%u,\"rxAccepted\":%u"
#endif
       ",\"stepMs\":%u,\"offsetMs\":%u,\"trend\":[",
       stage,s.phase==NoData?"none":s.csi?"csi":"rssi",int(s.strength),unsigned(s.score),
       unsigned(s.progress),unsigned(s.count),value&1u?"true":"false",value>>1,
       motion,unsigned(s.floor90),unsigned(s.gate),unsigned(s.delta),elapsed,
       unsigned(s.hz10),unsigned(s.csiProgress),age,health,unsigned(s.total),s.error,
       s.probing?"true":"false",unsigned(s.requests),unsigned(s.replies),s.probeError
#if CONFIG_ESP32_WIFI_CSI_ENABLED
       ,unsigned(s.counts.callbacks),unsigned(s.counts.bad),unsigned(s.counts.foreign),
       unsigned(s.counts.wrongChannel),unsigned(s.counts.sampled)
#endif
       ,Trend::stepMs,unsigned(t.offsetMs));
    static const char divider[]=",\"density\":[";
    if(len<=0||unsigned(len)+sizeof(divider)>header)return httpd_resp_send_500(r);
    for(unsigned array=0;array<2;array++){
        if(array){memcpy(out+len,divider,sizeof(divider)-1);len+=sizeof(divider)-1;}
        const int8_t *data=array?t.density:t.peak;
        for(unsigned i=0;i<Trend::length;i++){
            len=writeScore(out,len,data[i],i+1==Trend::length?']':',');
        }
    }
    static constexpr char sec[]=",\"seconds\":[";
    memcpy(out+len,sec,sizeof(sec)-1);len+=sizeof(sec)-1;
    len=writePoints(out,len,seconds,60);
    httpd_resp_set_type(r,"application/json; charset=utf-8");
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    return httpd_resp_send(r,out,len);
}
#undef BOX_PRESENCE_API
} // namespace boxPresence
