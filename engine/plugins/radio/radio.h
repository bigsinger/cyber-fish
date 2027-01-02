#pragma once
#include <atomic>
#include <esp_transport_ssl.h>
#include <esp_transport_tcp.h>
extern "C" esp_err_t esp_crt_bundle_attach(void *);
#include "protocol.h"
#include "stationmatch.h"
#include <esp_tls.h>
namespace boxRadio { static bool recordPlay(unsigned id,const char *url); }
#include "player.h"

namespace boxRadio {
static portMUX_TYPE control=portMUX_INITIALIZER_UNLOCKED;
}

// 电台按保存的直链或播放列表播放。闹钟和提醒按引用读取，不复制地址。
namespace boxRadio {
#define BOX_RADIO_API __attribute__((noinline,noclone,used))
static Preferences *storage;
static std::atomic<bool> pending{false},enabled{false};
static std::atomic<unsigned> minutes{0},until{0};
static std::atomic<int> station{-1};
static std::atomic<const char*> blocked{"正在初始化电台"};
static char nextUrl[urlMax+1];
static std::atomic<unsigned> selection{0};
static std::atomic<bool> afterVoice{false};
// 仅当前请求持有标记，主循环可区分手动播放、闹钟与提醒。
static std::atomic<unsigned> timerMode{0},dismissed{UINT32_MAX};

static BOX_RADIO_API bool idle(){return !pending.load()&&!running.load();}
static BOX_RADIO_API bool busy(){return pending.load()||(running.load()&&!cancel.load());}
static BOX_RADIO_API void stop(){
    portENTER_CRITICAL(&control);
    selection.fetch_add(1);pending.store(false);cancel.store(true);timerMode.store(0);afterVoice.store(false);
    portEXIT_CRITICAL(&control);
    Player::release();
    if(!running.load())phase.store(Idle);
}
static void resetBook();
static BOX_RADIO_API void init(Preferences &store,bool on){
    storage=&store;resetBook();
    enabled.store(on);
    if(!on)stop();
}

static constexpr unsigned playerStack=11264;
static void consume(void *context){
#ifdef CYBERBOX_PLUGIN_METER
    // 只在直播持有解码器时记到电台。普通文件播放不计入此插件。
    services::meter::Scope worker(1,playerStack,sizeof(Player)+sizeof(*boxMp3::work));
#endif
    services::tasks[1].fetch_add(1);
    auto *p=static_cast<Player*>(context);
    p->run();
    p->track();
    p->~Player();
    free(p);
#ifdef CYBERBOX_PLUGIN_METER
    worker.leave();
#endif
    running.store(false);
    services::departed(1);
}
static void failedToStart(const char *why){
    fault.store(why);phase.store(Failed);
    portENTER_CRITICAL(&control);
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
    // 转写仍在对话线程内。等该轮会话归还功放，再使用原来的网络任务。
    if(afterVoice.load()&&voiceBusy&&!muted&&!boxSound::audibleAlarm()&&enabled.load())return;
    // 普通播放不能抢占响铃。闹钟只服从免打扰的「允许闹钟」，不受普通静音影响。
    const bool alarm=timerMode.load()==1&&boxSound::audibleAlarm();
    if((alarm?(voiceBusy||quiet::state.blockAlarm):reason!=nullptr)||!enabled.load()||(minutes.load()&&int32_t(until.load()-now)<=0)){stop();return;}
    if(!pending.load()||running.load())return;
    // 主循环仅启动后台任务。切台先撤销旧输出，等待其网络任务彻底回收后再开新台。
    portENTER_CRITICAL(&control);
    if(!pending.load()){portEXIT_CRITICAL(&control);return;}
    running.store(true);pending.store(false);cancel.store(false);afterVoice.store(false);
    unsigned requestedId=unsigned(station.load());
    char url[sizeof(nextUrl)];memcpy(url,nextUrl,sizeof(url));
    portEXIT_CRITICAL(&control);
    flowPct.store(-1);standby.store(false);handoffs.store(0);probes.store(0);attemptTls.store(0);
    clearFormat();
    decoded.store(0);gaps.store(0);retries.store(0);bitrate.store(0);rate.store(0);
    fault.store("");phase.store(Connecting);
    attempt.store(0);recoveries.store(0);clearAttempt();
    if(!online){failedToStart("请先连接家庭网络");return;}
    if(speakerDriver::playing()||boxSound::running){failedToStart("扬声器正在使用，请先停止音效");return;}
    if(!speakerDriver::enable()||!boxMp3::prepare()){failedToStart("无法初始化音频缓冲");return;}
    void *mem=heap_caps_malloc(sizeof(Player),MALLOC_CAP_8BIT|MALLOC_CAP_SPIRAM);
    if(!mem){failedToStart("电台缓冲空间不足");return;}
    auto *p=new(mem) Player;
    memcpy(p->source,url,sizeof(url));
    p->stationId=requestedId;
    p->version=speakerDriver::detail::snapshot().version;
    if(xTaskCreatePinnedToCore(consume,"radio",playerStack,p,tskIDLE_PRIORITY+5,nullptr,0)!=pdPASS){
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
    StationKey key;
    if(!stationKey(i,key)){*row=0;return row;}
    if(storage->isKey(key)&&storage->getString(key,row,sizeof(row))){
        char *sep=strchr(row,'\n');
        if(sep&&strlen(sep+1)<=urlMax){*sep=0;if(validName(row))return sep+1;}
    }
    *row=0;return row;
}
} // namespace boxRadio
#include "catalog.h"
namespace boxRadio {
static void resetBook(){bookRevision.store(esp_random()|1u);}
static bool recordPlay(unsigned id,const char *source){
    if(id==unsigned(-2))return true; // 订阅试听不写入「我的电台」日志。
    packages::StoreGuard guard;
    if(!guard.acquired||!packages::db||packages::db->upload)return false;
    Book b;
    bool ok=b.read()&&b.hit(id,source);
    countError.store(!ok);
    return true;
}
// 用户操作可打断电台。脚本只能在空闲时请求已有槽位，无法写入或替换地址。
static bool queueStation(const char *url,unsigned index,unsigned duration,bool manual,unsigned revision){
    portENTER_CRITICAL(&control);
    bool ok=enabled.load()&&!blocked.load()&&(manual||(revision==selection.load()&&idle()));
    if(ok){
        strcpy(nextUrl,url);
        station.store(int(index));minutes.store(duration);until.store(millis()+duration*60000u);
        pending.store(true);
    }
    portEXIT_CRITICAL(&control);
    return ok;
}
static BOX_RADIO_API bool preset(unsigned index,unsigned duration){
    if(!duration||duration>1440||!enabled.load()||!storage||blocked.load())return false;
    unsigned revision=selection.load();
    if(!idle()||speakerDriver::playing()||boxSound::running||boxSound::audibleAlarm())return false;
    packages::StoreGuard guard;
    Book b;
    if(!guard.acquired||!b.read())return false;
    int i=b.find(index);
    return i>=0&&queueStation(b.list[i]->url(),index,duration,false,revision);
}
// 日历只有引用已存台的权限。网络连接、计次、解码仍只在原电台任务进行。
static BOX_RADIO_API bool schedule(unsigned ref,bool alarm,unsigned &ticket){
    if(!ref||!enabled.load()||!onlineLink.load()||!storage)return false;
    packages::StoreGuard guard;
    Book b;
    if(!guard.acquired||!b.read())return false;
    int i=b.resolve(ref);
    if(i<0||(!alarm&&!idle()))return false;
    stop();
    portENTER_CRITICAL(&control);
    ticket=selection.load();
    dismissed.store(ticket-1);
    timerMode.store(alarm?1:2);
    strcpy(nextUrl,b.list[i]->url());
    station.store(int(b.list[i]->id()));minutes.store(0);
    pending.store(true);
    portEXIT_CRITICAL(&control);
    return true;
}
// 仅复制有限的中文台名，保持原电台的顺序和名称。
static BOX_RADIO_API unsigned asrNames(char (*out)[34],unsigned limit){
    packages::StoreGuard guard;
    Book book;
    if(!guard.acquired||!book.read())return 0;
    unsigned count=0;
    for(unsigned i=0;i<book.count&&count<limit;i++){
        const char *p=book.list[i]->name(),*sep=strstr(p,"·");
        if(sep)p=sep+2;
        unsigned n=0;
        while(*p&&n+3<34){
            auto s=(const unsigned char*)p;
            if(s[0]>=0xe4&&s[0]<=0xe9&&s[1]&&s[2]&&(s[1]&192)==128&&(s[2]&192)==128){
                unsigned cp=((s[0]&15)<<12)|((s[1]&63)<<6)|(s[2]&63);
                if(cp>=0x4e00&&cp<=0x9fff){memcpy(out[count]+n,p,3);n+=3;}
                p+=3;
            }else ++p;
        }
        if(n>=6){out[count][n]=0;count++;}
    }
    return count;
}
// -1 非电台命令，0 拒绝，1 点播，2 停止。预览和真实转写走相同的动态目录。
static BOX_RADIO_API int voiceTune(const char *text,char *preview,unsigned size){
    char query[96];
    auto intent=stationMatch::parse(text,query,sizeof query);
    if(intent==stationMatch::None)return -1;
    if(intent==stationMatch::Stop){
        if(preview)snprintf(preview,size,"停止收听电台");
        else if(!timerMode.load())stop();
        else return 0;
        return 2;
    }
    packages::StoreGuard guard;
    Book book;
    if(!guard.acquired||!book.read()){
        if(preview)snprintf(preview,size,"电台目录忙，请稍后再试。");
        return 0;
    }
    stationMatch::Match match(query);
    if(*query)for(unsigned i=0;i<book.count;i++)match.add(book.list[i]->name(),int(i));
    int i=match.best();
    const bool fallback=i<0;
    if(fallback)i=book.recent();
    if(i<0){
        if(preview)snprintf(preview,size,book.count?"未找到明确匹配，暂无最近收听。请先说完整台名。":"请先在网络电台添加频道。");
        return 0;
    }
    auto *v=book.list[i];
    if(preview){
        snprintf(preview,size,"%s · %s",fallback?"续播最近收听":"播放电台",v->name());
        return 1;
    }
    if(!enabled.load()||!onlineLink.load()||timerMode.load()==1||boxSound::audibleAlarm()||quiet::state.mute)return 0;
    stop();
    portENTER_CRITICAL(&control);
    strcpy(nextUrl,v->url());
    station.store(int(v->id()));minutes.store(0);
    afterVoice.store(true);pending.store(true);
    portEXIT_CRITICAL(&control);
    return 1;
}
} // namespace boxRadio
#include "feedhttp.h"
namespace boxRadio {
static const char *command(char *body){
    if(!strncmp(body,"listen\n",7))return listen(body+7);
    if(!strcmp(body,"stop")){
        if(timerMode.load())dismissed.store(selection.load());
        stop();return nullptr;
    }
    char *id=strchr(body,'\n');
    if(!id)return "缺少电台编号";
    *id++=0;char *arg=strchr(id,'\n');
    if(arg)*arg++=0;
    bool adding=!strcmp(body,"save")&&!strcmp(id,"new");
    unsigned index=0;
    if(!adding&&!number(id,INT32_MAX,index))return "电台编号无效";
    packages::StoreGuard guard;
    if(!guard.acquired)return "资源正在写入，请稍后重试";
    Book b;
    if(!b.read())return "无法读取电台目录，请检查资源区";
    int i=adding?-1:b.find(index);
    if(!adding&&i<0)return "电台已移除，请刷新列表";
    if(!strcmp(body,"play")&&arg){
        unsigned duration;
        if(!number(arg,1440,duration))return "自动停止请填写 0 到 1440 分钟";
        if(timerMode.load()==1)return "请先停止闹钟";
        const char *reason=blocked.load();
        if(reason)return reason;
        stop();
        return queueStation(b.list[i]->url(),index,duration,true,0)?nullptr:"当前电台不可用";
    }
    const char *failure="目录保存失败，请检查资源区剩余空间，或等待上传结束后重试";
    if(!strcmp(body,"pin")&&arg){
        unsigned on;
        if(!number(arg,1,on))return "置顶状态无效";
        b.pin(i,on);return b.save()?nullptr:failure;
    }
    if(!strcmp(body,"move")&&arg){
        unsigned dest;
        if(!number(arg,INT32_MAX,dest))return "排序目标无效";
        int to=b.find(dest);
        if(to<0||b.list[to]->pinned()!=b.list[i]->pinned())return "请在同一组内排序，跨组请先切换置顶";
        b.move(i,to);return b.save()?nullptr:failure;
    }
    bool invalidate=true;
    alignas(4) uint8_t entry[sizeof(Record)+rowMax+4];
    if(!strcmp(body,"remove")&&!arg){
        b.move(i,int(b.count-1));--b.count;
    }else if(!strcmp(body,"save")&&arg){
        char *url=strchr(arg,'\n');
        if(!url)return "请填写电台名称和地址";
        *url++=0;
        if(!validName(arg))return "电台名称需要 1 到 48 个 UTF-8 字节";
        Endpoint ep;
        if(!ep.parse(url))return "请输入不超过 320 字节的 HTTP 或 HTTPS 直链，不含空格、账号和片段";
        if(adding){
            // 找到首个空闲编号，展示位置与编号相互独立。
            auto *used=static_cast<uint8_t*>(ps_calloc(b.count+1,1));
            if(!used)return "内存不足，请稍后重试";
            for(unsigned j=0;j<b.count;j++)if(b.list[j]->id()<b.count)used[b.list[j]->id()]=1;
            while(used[index])++index;
            free(used);i=int(b.count++);
            b.list[i]=Book::fill(entry,index,arg,url);
        }else{
            auto *old=b.list[i];
            invalidate=strcmp(old->url(),url)!=0;
            b.list[i]=Book::fill(entry,old->flags,arg,url);
            b.list[i]->hits=old->hits;
        }
    }else return "无法识别的电台操作";
    if(!b.save())return failure;
    if(invalidate&&station.load()==int(index)){stop();station.store(-1);}
    return nullptr;
}
static BOX_RADIO_API esp_err_t http(httpd_req_t *r){
    if(!remote::permitted(r))return remote::fail(r,"401 Unauthorized","pin");
    if(!enabled.load()||!storage)return remote::fail(r,"409 Conflict","请先启用网络电台插件");
    char query[36]={};
    if(httpd_req_get_url_query_len(r))httpd_req_get_url_query_str(r,query,sizeof(query));
    if(!strcmp(query,"feed=1"))return feedRequest(r);
    if(r->method==HTTP_POST){
        if(!lan::localRequest(r))return remote::fail(r,"403 Forbidden","local controls only");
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
    if(station.load()==feedStation){
        char link[sizeof(nextUrl)];
        portENTER_CRITICAL(&control);
        memcpy(link,nextUrl,sizeof link);
        portEXIT_CRITICAL(&control);
        j.append(",\"feedName\":");j.string(feedName);
        j.append(",\"feedUrl\":");j.string(link);
    }
    j.append(",\"maxWriteUs\":%u",busy()&&decoded.load()?unsigned(speakerDriver::detail::maxInterval):0u);
    j.append(",\"bufferMs\":%u,\"targetMs\":%u,\"maxWaitMs\":%u,\"resyncs\":%u,"
             "\"wireBytes\":%u,\"httpStatus\":%u,\"lastDrop\":\"%s\"",
             bufferedMs(),targetMs.load(),worstWait.load(),resyncs.load(),wireBytes.load(),lastStatus.load(),lastDrop.load());
    j.append(",\"attempt\":%u,\"attemptBytes\":%u,\"attemptStatus\":%u,\"connectMs\":%u,\"waitMs\":%u,"
             "\"netErr\":%d,\"tlsError\":%d,\"recoveries\":%u",
             attempt.load(),attemptBytes.load(),attemptStatus.load(),connectMs.load(),waitMs.load(),
             netErr.load(),tlsError.load(),recoveries.load());
    unsigned hz=rate.load();
    j.append(",\"format\":\"%s\",\"codec\":\"%s\",\"segments\":%u,\"skippedSegments\":%u",
             streamFormat.load(),codecName.load(),segments.load(),skippedSegments.load());
    unsigned played=hz?unsigned(uint64_t(decoded.load())*(codecName.load()[0]=='A'?1024000:hz>=32000?1152000:576000)/hz):0;
    j.append(",\"tls\":%s,\"tlsTries\":%u,\"duplicates\":%u,\"stalls\":%u,\"transitMs\":%u,\"audioMs\":%u",
             secure.load()?"true":"false",tlsTries.load(),duplicates.load(),stalls.load(),transitMs.load(),played);
    j.append(",\"firstByteMs\":%u,\"inputMs\":%u,\"inputSpanMs\":%u,\"reads\":%u",
             firstByteMs.load(),inputMs.load(),inputSpanMs.load(),readCount.load());
    j.append(",\"flowPct\":%d,\"standby\":%s,\"handoffs\":%u,\"probes\":%u,\"attemptTls\":%s",
             flowPct.load(),standby.load()?"true":"false",handoffs.load(),probes.load(),attemptTls.load()?"true":"false");
    httpd_resp_set_type(r,"application/json; charset=utf-8");
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    unsigned rev=bookRevision.load(),seen=0;
    bool brief=!strcmp(query,"status=1")||(!strncmp(query,"rev=",4)&&number(query+4,UINT32_MAX,seen)&&seen==rev);
    Book b;
    if(!brief){
        packages::StoreGuard guard;
        if(!guard.acquired||!b.read())return remote::fail(r,"503 Service Unavailable","电台目录忙，请稍后刷新");
        rev=bookRevision.load();
    }
    j.append(",\"source\":\"%s\"",timerMode.load()==1?"alarm":timerMode.load()==2?"reminder":"manual");
    j.append(",\"radioRev\":%u,\"countError\":%s",rev,countError.load()?"true":"false");
    bool chunks=false;
    if(!brief){
        int recent=b.recent();
        j.append(",\"recent\":%d,\"stations\":[",recent<0?-1:int(b.list[recent]->id()));
        for(unsigned i=0;i<b.count;++i){
            if(j.n>=j.limit)return ESP_FAIL;
            if(j.limit-j.n<1024){
                if(httpd_resp_send_chunk(r,j.buffer,j.n)!=ESP_OK)return ESP_FAIL;
                chunks=true;j.n=0;
            }
            const auto *v=b.list[i];
            j.append("%s{\"id\":%u,\"ref\":%u,\"pinned\":%s,\"plays\":%u,\"name\":",i?",":"",v->id(),unsigned(v->reference()),v->pinned()?"true":"false",v->hits);
            j.string(v->name());j.append(",\"url\":");j.string(v->url());j.append("}");
        }
        j.append("]");
    }
    j.append("}");
    if(j.n>=j.limit)return ESP_FAIL;
    if(!chunks)return httpd_resp_send(r,j.buffer,j.n);
    if(httpd_resp_send_chunk(r,j.buffer,j.n)!=ESP_OK)return ESP_FAIL;
    return httpd_resp_send_chunk(r,nullptr,0);
}
#undef BOX_RADIO_API
} // namespace boxRadio
