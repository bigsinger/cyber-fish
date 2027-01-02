#pragma once
#include <esp_http_client.h>
#include "addonformat.h"
#include "addonlua.h"
#include "addongate.h"

// 扩展和控制请求共用低优先级执行器。主循环不碰脚本、ZIP、TLS 与计时器。
namespace addons {
struct Item {
    Meta *meta;
    Runtime *rt;
    const char *error;
};
struct Job {
    char *cmd;const uint8_t *zip;unsigned size;
    bool check,enable;
    remote::Json *json;
    const char *error;
};
struct Fetch {
    unsigned slot,epoch;
    char url[321],response[4097],code[12];
};
struct Letter {Job *job;Fetch *reply;};
static Item items[slots];
static QueueHandle_t inbox;
static SemaphoreHandle_t done;
static std::atomic<bool> netBusy{false};
static unsigned revision=1;
static int radioOwner=-1;
static unsigned radioEpoch=0,radioSelection=0;
// 音效和留言与全局共享。主循环只撤销原插件仍持有的那次播放，不抢走后来用户的操作。
struct Playback {
    int owner=-1;
    unsigned epoch=0,stamp=0;
    void take(const Action &a,unsigned value){owner=int(a.slot);epoch=a.epoch;stamp=value;}
    bool expired()const{return epochs[owner].load()!=epoch;}
};
static Playback effect,notice;
static constexpr unsigned fetchStack=10240;
static void network(void *ctx){
    auto f=(Fetch*)ctx;
#ifdef CYBERBOX_PLUGIN_METER
    services::meter::Scope remoteWork(services::meter::addon(f->slot),fetchStack,sizeof(Fetch));
#endif
    esp_http_client_config_t cfg={};
    cfg.url=f->url;cfg.timeout_ms=3500;cfg.crt_bundle_attach=esp_crt_bundle_attach;
    cfg.disable_auto_redirect=true;
    auto client=esp_http_client_init(&cfg);
    unsigned used=0;int code=0;
    if(client){
        if(epochs[f->slot].load()==f->epoch&&esp_http_client_open(client,0)==ESP_OK){
            uint32_t when=millis();
            int len=esp_http_client_fetch_headers(client);
            if(len>=0&&len<=4096){
                code=esp_http_client_get_status_code(client);
                while(code==200&&used<4096&&epochs[f->slot].load()==f->epoch&&millis()-when<5000){
                    int n=esp_http_client_read(client,f->response+used,4096-used);
                    if(n<=0)break;
                    used+=n;
                    if(esp_http_client_is_complete_data_received(client))break;
                }
                if(!esp_http_client_is_complete_data_received(client)||!text(f->response,4096,true)||strlen(f->response)!=used)
                    code=0;
            }
        }
        esp_http_client_cleanup(client);
    }
    if(code!=200)f->response[0]=0;
    snprintf(f->code,sizeof(f->code),"%d",code);
#ifdef CYBERBOX_PLUGIN_METER
    remoteWork.leave();
#endif
    Letter msg={nullptr,f};
    if(xQueueSend(inbox,&msg,0)!=pdTRUE){free(f);netBusy.store(false);}
    vTaskDelete(nullptr);
}
static bool requestNet(unsigned slot,unsigned epoch,const char *url){
    if(netBusy.exchange(true))return false;
    auto *p=(Fetch*)ps_calloc(1,sizeof(Fetch));
    if(p){
        p->epoch=epoch;p->slot=slot;
        strcpy(p->url,url);
        if(xTaskCreatePinnedToCore(network,"addon-http",fetchStack,p,1,nullptr,0)==pdPASS)return true;
        free(p);
    }
    netBusy.store(false);return false;
}
static void prefsKey(const char *id,char *key){
    uint32_t n=2166136261u;
    for(;*id;id++)n=(n^uint8_t(*id))*16777619u;
    snprintf(key,12,"plg%08x",unsigned(n));
}
// 键值同时保存完整 ID。冲突时拒绝覆盖其他插件的配置。
static bool config(Meta &m,int mode){
    char key[12];prefsKey(m.id,key);
    size_t prefix=strlen(m.id)+1,size=prefs.isKey(key)?prefs.getBytesLength(key):0;
    char *buf=(char*)ps_calloc(1,2501);
    if(!buf)return false;
    bool ok=true;
    if(size&&(size>2500||size<prefix||prefs.getBytes(key,buf,size)!=size||memcmp(buf,m.id,prefix)))ok=false;
    else if(mode==2)ok=!size||prefs.remove(key);
    else if(mode==1){
        memcpy(buf,m.id,prefix);
        remote::Json j;j.buffer=buf+prefix;j.limit=2500-prefix;
        j.append("{");
        bool first=true;
        for(unsigned i=0;i<m.controls;i++){
            auto &c=m.c[i];if(c.kind==Button)continue;
            j.append("%s\"%s\":",first?"":",",c.key);first=false;j.string(c.value);
        }
        j.append("}");
        ok=j.n<j.limit&&prefs.putBytes(key,buf,j.n+prefix)==j.n+prefix;
    }else if(size){
        JsonDoc saved(buf+prefix);
        for(unsigned i=0;i<m.controls;i++){
            auto &c=m.c[i];auto p=field(saved.p,c.key);
            if(cJSON_IsString(p)&&c.accepts(p->valuestring))strcpy(c.value,p->valuestring);
        }
    }
    free(buf);return ok;
}
static void info(remote::Json &j,const Meta &m,unsigned size,bool update){
    j.append("{\"id\":\"%s\",\"name\":",m.id);j.string(m.name);
    j.append(",\"version\":");j.string(m.version);
    j.append(",\"description\":");j.string(m.description);
    j.append(",\"update\":%s,\"bytes\":%u,\"requires\":[",update?"true":"false",size);
    bool first=true;
    for(unsigned bit=0;bit<sizeof(capabilities)/sizeof(*capabilities);bit++)if(m.perms&(1u<<bit)){
        j.append("%s\"%s\"",first?"":",",capabilities[bit]);first=false;
    }
    j.append("],\"hosts\":[");first=true;
    for(auto &h:m.hosts)if(*h){j.append("%s\"%s\"",first?"":",",h);first=false;}
    j.append("]");
}
static void list(remote::Json &j){
    auto &db=*packages::db;
    j.append("{\"api\":1,\"capacity\":%u,\"maxZip\":%u,\"free\":%u,\"items\":[",slots,packages::pluginLimit,db.freeBytes());
    bool first=true;
    for(unsigned i=0;i<slots;i++){
        auto &d=db.disk.plugin[i];
        if(!d.bytes[0])continue;
        auto &entry=items[i];auto *m=entry.meta;auto *r=entry.rt;
        if(!first)j.append(",");
        first=false;
        if(!m)j.append("{\"id\":\"%s\",\"name\":\"%s\",\"version\":\"?\",\"requires\":[],\"hosts\":[],\"description\":\"\",\"bytes\":%u",d.id,d.id,d.bytes[0]);
        else info(j,*m,d.bytes[0],true);
        j.append(",\"running\":%s,\"auto\":%s,\"backup\":%u,\"used\":%u,\"lastUs\":%u,\"error\":",
            r?"true":"false",d.autostart?"true":"false",d.bytes[1],r?r->heap.used:0u,r?r->lastUs:0u);
        j.string(entry.error?entry.error:"");
#ifdef CYBERBOX_PLUGIN_METER
        // 脚本线程内快照，独立记录实例与解压文件，Lua 堆只加一次。
        unsigned bytes=m?sizeof(Meta)+m->controls*sizeof(Control):0;
        if(r){
            bytes+=sizeof(Runtime)+r->heap.used;
            for(unsigned f=0;f<r->archive.n;f++)bytes+=r->archive.file[f].bytes+1;
        }
        services::meter::append(j,services::meter::addon(i),r!=nullptr,bytes);
#endif
        j.append(",\"status\":");j.string(r?r->status:"",true);
        j.append(",\"ui\":%s,\"values\":{",m&&m->ui?m->ui:"{\"controls\":[]}");
        bool comma=false;
        if(m)for(unsigned k=0;k<m->controls;k++){
            auto &c=m->c[k];
            if(c.kind==Button)continue;
            j.append("%s\"%s\":",comma?",":"",c.key);comma=true;
            if(c.kind==Number)j.append("%d",atoi(c.value));
            else if(c.kind==Switch)j.append("%s",*c.value=='1'?"true":"false");
            else j.string(c.value);
        }
        j.append("}}");
    }
    j.append("]}");
}
static void stop(unsigned slot,bool notify=true){
    auto &a=items[slot];auto r=a.rt;
    epochs[slot].store(0);
    if(r){
        r->closing=true;
        if(notify)r->call("stop");
        a.meta->dropForm();
        r->dispose();a.rt=nullptr;
    }
}
static void fire(unsigned i,const char *type,const char *key="",const char *arg="",
                 Control *edited=nullptr,const char *previous=nullptr){
    auto &a=items[i];auto r=a.rt;
    if(!r)return;
    if(r->call(type,key,arg))r->flush();
    else{
        // 隔离会在本次调用内销毁表单，失败的设置必须先恢复，再释放。
        if(edited){strcpy(edited->value,previous);config(*a.meta,1);}
        a.error=r->problem?r->problem:"脚本执行异常，已隔离此服务";stop(i,false);
        if(packages::db->disk.plugin[i].autostart)packages::db->autoPlugin(i,false);
    }
}
static const char *const memory="插件内存不足，请停止其他服务";
static const char *const invalid="包格式、文件校验、接口版本、权限或表单不符合 API 1";
static const char *const writeError="写入未完成，请检查剩余空间，等待其他安装任务结束";
struct Trial {
    Meta *m=nullptr;Runtime *r=nullptr;
    ~Trial(){if(m)m->dropForm();if(r)r->dispose();free(m);}
    const char *parseZip(const uint8_t *zip,unsigned size,const char *id=nullptr){
        m=(Meta*)ps_calloc(1,sizeof(Meta));r=(Runtime*)ps_calloc(1,sizeof(Runtime));
        if(!m||!r)return memory;
        if(!r->archive.load(zip,size)||!m->init(r->archive)||(id&&strcmp(id,m->id)))return invalid;
        if(!config(*m,0))return "配置不可读或 ID 冲突";
        r->meta=m;r->testing=true;
        return nullptr;
    }
    const char *read(unsigned i,unsigned copy=0){
        auto d=packages::db->disk.plugin[i];
        auto *zip=packages::db->loadPlugin(i,copy);
        if(!zip)return "读取插件失败，请检查备份或重新上传";
        auto error=parseZip(zip,d.bytes[copy],d.id);
        free(zip);return error;
    }
    const char *probe(unsigned i){
        r->slot=i;r->epoch=++revision;
        if((m->perms&Radio)&&!services::radio())return "请先安装并启动网络电台";
        if(!r->call("start"))return "启动试运行失败，请检查 on_event、脚本语法、权限或资源预算";
        return nullptr;
    }
    void take(unsigned i,bool start){
        auto &a=items[i];stop(i);free(a.meta);a.meta=m;m=nullptr;
        a.error=nullptr;
        if(start){
#ifdef CYBERBOX_PLUGIN_METER
            services::meter::reset(services::meter::addon(i));
#endif
            a.rt=r;r=nullptr;
            epochs[i].store(a.rt->epoch);a.rt->testing=false;a.rt->flush();
        }else a.meta->dropForm();
    }
};
static const char *install(Job &j){
    Trial t;auto &db=*packages::db;
    if(auto e=t.parseZip(j.zip,j.size))return e;
    int idx=db.locatePlugin(t.m->id);bool update=idx>=0;
    if(!update)for(unsigned i=0;i<slots;i++)if(!db.disk.plugin[i].bytes[0]){idx=i;break;}
    if(idx<0)return "服务槽位已满，请先卸载一个插件";
    if(db.freeBytes()<j.size)return "共享资源空间不足，需同时容纳新旧两包";
    if(auto e=t.probe(idx))return e;
    if(j.check){
        info(*j.json,*t.m,j.size,update);j.json->append("}");return nullptr;
    }
    bool run=update?items[idx].rt!=nullptr:j.enable;
    bool boot=update?db.disk.plugin[idx].autostart:j.enable;
    if(!db.installPlugin(idx,t.m->id,j.zip,j.size,boot))return writeError;
    t.take(idx,run);return nullptr;
}
static const char *manage(Job &j){
    auto &db=*packages::db;
    if(j.zip)return install(j);
    if(!j.cmd){list(*j.json);return nullptr;}
    char *s=j.cmd,*op=strchr(s,'\n');if(!op)return invalid;*op++=0;
    char *v=strchr(op,'\n');if(v)*v++=0;else v=op+strlen(op);
    int idx=db.locatePlugin(s);if(idx<0)return "插件不存在，请刷新列表";
    auto &a=items[idx];auto &d=db.disk.plugin[idx];
    bool flag=!strcmp(v,"1");
    if(!strcmp(op,"remove")){
        if(!flag&&strcmp(v,"0"))return invalid;
        if(flag&&!a.meta)return "包损坏时请先保留设置卸载";
        if(!db.removePlugin(idx))return writeError;
        stop(idx);
        bool cleared=!flag||config(*a.meta,2);
        free(a.meta);a={};return cleared?nullptr:"插件已移除，旧设置尚未清除";
    }
    if(!strcmp(op,"release"))return db.releasePlugin(idx)?nullptr:writeError;
    if(!strcmp(op,"auto")){
        if(!flag&&strcmp(v,"0"))return invalid;
        return db.autoPlugin(idx,flag)?nullptr:writeError;
    }
    if(!strcmp(op,"stop")){stop(idx);return nullptr;}
    bool inspect=!strcmp(op,"inspect"),rollback=!strcmp(op,"rollback");
    if(inspect||rollback||!strcmp(op,"start")){
        if(!inspect&&!rollback&&a.rt)return nullptr;
        Trial t;
        if(auto e=t.read(idx,(inspect||rollback)?1:0))return e;
        if(inspect){info(*j.json,*t.m,d.bytes[1],true);j.json->append("}");return nullptr;}
        if(auto e=t.probe(idx))return e;
        bool run=!rollback||a.rt;
        if(rollback&&!db.rollbackPlugin(idx))return writeError;
        t.take(idx,run);return nullptr;
    }
    if(!a.rt||!a.meta)return "请先启动插件";
    if(!strcmp(op,"set")){
        char *val=strchr(v,'\n');if(!val)return invalid;*val++=0;
        auto *c=a.meta->lookup(v);if(!c||!c->accepts(val))return "设置值超出范围";
        char old[97];strcpy(old,c->value);strcpy(c->value,val);
        if(!config(*a.meta,1)){strcpy(c->value,old);return "保存配置失败";}
        fire(idx,"change",v,val,c,old);
        return a.error;
    }
    if(!strcmp(op,"button")){
        auto c=a.meta->lookup(v);if(!c||c->kind!=Button)return invalid;
        fire(idx,"button",v);return a.error;
    }
    return "未知插件操作";
}
static void restore(){
    auto &db=*packages::db;
    for(unsigned i=0;i<slots;i++)if(db.disk.plugin[i].bytes[0]){
        Trial t;auto &d=db.disk.plugin[i];
        auto e=t.read(i);bool start=!e&&d.autostart;
        if(start)e=t.probe(i);
        if(!e||start)t.take(i,start&&!e);
        items[i].error=e;
        if(e&&start&&!(items[i].meta->perms&Radio))db.autoPlugin(i,false);
    }
}
static bool loaded=false;
static AddonGate gate;
static std::atomic<bool> queuesReady{false};
static bool idle(){
    for(auto &a:items)if(a.rt)return false;
    return !netBusy.load();
}
static void worker(void *){
    if(!loaded){restore();loaded=true;}
    for(;;){
        unsigned wait=UINT32_MAX;
        for(unsigned i=0;i<slots;i++){
            auto r=items[i].rt;
            if(!r||!r->due)continue;
            uint32_t now=millis();
            if(int32_t(now-r->due)>=0){
                r->due=r->period?((now+r->period)|1u):0;
                fire(i,"timer");r=items[i].rt;
            }
            if(r&&r->due){
                int32_t diff=int32_t(r->due-millis());
                unsigned ms=diff<1?1:unsigned(diff);if(ms<wait)wait=ms;
            }
        }
        if(wait==UINT32_MAX&&idle()&&gate.retire()){vTaskDelete(nullptr);return;}
        Letter letter;
        if(!xQueueReceive(inbox,&letter,wait==UINT32_MAX?portMAX_DELAY:pdMS_TO_TICKS(wait)))continue;
        if(auto j=letter.job){
            gate.received();
            j->error=manage(*j);
            xSemaphoreGive(done);
        }else if(auto f=letter.reply){
            netBusy.store(false);
            if(f->slot<slots&&f->epoch==epochs[f->slot].load())fire(f->slot,"network",f->code,f->response);
            free(f);
        }
    }
}
static bool wakeWorker(bool http){
    // 启动阶段早于 HTTP。未用脚本插件时不建队列，首次使用后复用，
    // 避免主循环读队列时另一核将其释放。分配失败可在下一次请求重试。
    if(!queuesReady.load()){
        if(!actions)actions=xQueueCreate(16,sizeof(Action));
        if(!inbox)inbox=xQueueCreate(3,sizeof(Letter));
        if(!done)done=xSemaphoreCreateBinary();
        if(!actions||!inbox||!done)return false;
        queuesReady.store(true);
    }
    if(!gate.needTask(http))return true;
    if(xTaskCreatePinnedToCore(worker,"addon-lua",14336,nullptr,1,nullptr,0)==pdPASS)return true;
    gate.failed();return false;
}
static bool ready=false;
static void begin(){
    if(!hasNvs||!packages::db||!packages::db->ready)return;
    ready=true;
    loaded=true;
    for(auto &p:packages::db->disk.plugin)if(p.bytes[0]){
        loaded=false;
        if(p.autostart){wakeWorker(false);return;}
    }
}
static esp_err_t http(httpd_req_t *r){
    using namespace remote;
    if(!permitted(r))return fail(r,"401 Unauthorized","pin");
    if(!ready||catalogBusy())return fail(r,"503 Service Unavailable","插件宿主尚未就绪");
    if(r->method!=HTTP_GET&&!lan::localRequest(r))return fail(r,"403 Forbidden","local controls only");
    Job j={};Json json;char cmd[224]={};char query[24]={};
    j.json=&json;
    bool get=r->method==HTTP_GET;
    if(!get){
        if(httpd_req_get_url_query_len(r)){
            if(httpd_req_get_url_query_str(r,query,sizeof(query))!=ESP_OK||
              (strcmp(query,"check=1")&&strcmp(query,"install=0")&&strcmp(query,"install=1")))
                return fail(r,"400 Bad Request","上传命令无效");
            if(r->content_len<22||r->content_len>packages::pluginLimit)
                return fail(r,"413 Payload Too Large","请选择 96 KiB 以内的插件 ZIP");
            j.check=query[0]=='c';j.enable=query[strlen(query)-1]=='1';
            auto *p=(uint8_t*)ps_malloc(r->content_len);
            if(!p)return fail(r,"503 Service Unavailable",memory);
            while(j.size<r->content_len){
                int n=httpd_req_recv(r,(char*)p+j.size,r->content_len-j.size);
                if(n<=0){free(p);return ESP_FAIL;}
                j.size+=n;
            }
            j.zip=p;
        }else{
            if(!readBody(r,cmd,sizeof(cmd)))return fail(r,"400 Bad Request","命令无效");
            j.cmd=cmd;
        }
    }else{
        // 增删只在本 HTTP 线程同步执行。小列表直接使用请求工作区。
        unsigned required=512;
        for(const auto &p:packages::db->disk.plugin)if(p.bytes[0])required+=8680;
        if(required>json.limit){
            json.limit=required;
            json.buffer=(char*)ps_malloc(json.limit);
            if(!json.buffer)return fail(r,"503 Service Unavailable",memory);
        }
    }
    Letter job={&j,nullptr};
    if(get&&gate.sleeping()&&loaded)list(json);
    else if(!wakeWorker(true))j.error="服务繁忙";
    else {
        // 队列容量为 3，最多一个在途网络回调和一个同步 HTTP 请求。
        xQueueSend(inbox,&job,portMAX_DELAY);
        xSemaphoreTake(done,portMAX_DELAY);
    }
    free((void*)j.zip);
    httpd_resp_set_type(r,"application/json; charset=utf-8");
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    esp_err_t rc=j.error?fail(r,"409 Conflict",j.error):json.n>=json.limit?httpd_resp_send_500(r):
        json.n?httpd_resp_send(r,json.buffer,json.n):httpd_resp_sendstr(r,"{\"ok\":true}");
    if(json.buffer!=work->payload)free(json.buffer);
    return rc;
}
struct Utterance {unsigned slot,epoch,stamp;char text[181];};
static std::atomic<Utterance*> speech{nullptr};
static Playback speaking;
static bool postSpeech(unsigned slot,unsigned epoch,const char *text){
    auto *q=(Utterance*)ps_malloc(sizeof(Utterance));
    if(!q)return false;
    q->slot=slot;q->epoch=epoch;q->stamp=millis();strcpy(q->text,text);
    Utterance *empty=nullptr;
    if(speech.compare_exchange_strong(empty,q))return true;
    free(q);return false;
}
static void poll(bool paused){
    if(!ready)return;
    bool quietNow=paused||quiet::state.mute||boxVoice::powerOff.load();
    suspended.store(quietNow);
    themeIndex.store(packages::selected);
    if(!queuesReady.load())return;
    if(speaking.owner>=0){
        if(!speechBridge::busy()||speaking.stamp!=speechBridge::metric(4))speaking.owner=-1;
        else if(speaking.expired()){speechBridge::cancel();speaking.owner=-1;}
    }
    if(auto *q=speech.exchange(nullptr)){
        if(!quietNow&&q->slot<slots&&epochs[q->slot].load()==q->epoch&&millis()-q->stamp<1500&&
           speechBridge::request(q->text,false)){
            speaking.owner=q->slot;speaking.epoch=q->epoch;speaking.stamp=speechBridge::metric(4);
        }
        free(q);
    }
    if(effect.owner>=0){
        auto s=speakerDriver::detail::snapshot();
        if(!s.data||s.version!=effect.stamp)effect.owner=-1;
        else if(effect.expired()){
            // 不影响新接管的闹钟、电台或音效，宿主 tick() 将正常清理此条目。
            using namespace speakerDriver::detail;
            portENTER_CRITICAL(&mux);
            if(current.data&&current.version==effect.stamp){
                ++current.version;current.data=nullptr;error=false;
            }
            portEXIT_CRITICAL(&mux);
            effect.owner=-1;
        }
    }
    if(notice.owner>=0){
        if(notes::running||notes::playing<0||notes::started!=notice.stamp)notice.owner=-1;
        else if(notice.expired()){notes::stop();notice.owner=-1;}
    }
    if(radioOwner>=0){
        if(!services::radio()||radioSelection!=boxRadio::selection.load()||!boxRadio::busy())radioOwner=-1;
        else if(quietNow||epochs[radioOwner].load()!=radioEpoch){boxRadio::stop();radioOwner=-1;}
    }
    Action a;
    if(!uxQueueMessagesWaiting(actions)||xQueueReceive(actions,&a,0)!=pdTRUE)return;
    if(quietNow||a.slot>=slots||epochs[a.slot].load()!=a.epoch||millis()-a.time>1500)return;
    if(a.op==Show){
        unsigned n=notes::count(a.a);
        if(n&&!notes::running&&notes::playing<0&&(a.b<0||unsigned(a.b)<n)&&
           notes::play(a.a,a.b<0?esp_random()%n:a.b,millis(),false))notice.take(a,notes::started);
        return;
    }
    if(a.op==Silence){
        if(radioOwner==int(a.slot)&&services::radio()){boxRadio::stop();radioOwner=-1;}
        return;
    }
    if((services::voice()&&boxVoice::active())||boxSound::audibleAlarm()||boxSound::running||
        speakerDriver::playing()||(services::radio()&&boxRadio::busy()))return;
    if(a.op==Play){
        if(boxSound::start(a.a,false,0,true))effect.take(a,speakerDriver::detail::snapshot().version);
    }else if(a.op==Tune&&services::radio()){
        radioSelection=boxRadio::selection.load();
        if(boxRadio::preset(a.a,a.b)){radioOwner=a.slot;radioEpoch=a.epoch;}
    }
}
}
