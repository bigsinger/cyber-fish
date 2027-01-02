#pragma once
#include <new>
#include <WiFi.h>
#include <esp_http_server.h>
#include <esp_wifi.h>
#include "network.h"
#include "webdata.h"
#include "live.h"
#include "control.h"
#ifdef CYBER_PORTABLE_BANK
#include "portablehttp.h"
#endif
#ifdef CYBERBOX_S3
#include "boxdelta.h"
#include "worldhud.h"
#include <cJSON.h>
#include "classstore.h"
#include <esp_ota_ops.h>
#endif

namespace remote {
#ifdef CYBERBOX_S3
#include "worldwire.h"
#endif
// The renderer owns the tank, and the HTTP task receives coherent snapshots.
struct State {
#ifdef CYBERBOX_S3
    boxgame::Snapshot game;
#ifdef CYBER_SCENE_LUA
    scene3::ScriptStats script;
#endif
    union {boxgame::FirePacket fire; FarmFrame farm; SpaceFrame sky; SceneFrame sceneLive;};
    DecorFrame decor;
    boxgame::FirePacket global;
    bool paused;
#endif
#if defined(CYBERBOX_S3)
    quiet::Report quietPlan;
    uint8_t screenMode;
#endif
    care::Save pets;
    lan::Network network;
    unsigned caught,escaped;
    int scene,style,activity,result,kind,meeting,angle,brightness;
    bool automatic,visiting,mirror,locked,saved,assets,apActive;
#ifdef CYBERBOX_XIAOZHI_154
    uint8_t prism;
    bool reflect;
#ifdef CYBERBOX_SPEAKER
    boxSound::Status sound;
#endif
#endif
    int design,clock,cycle,whale,sleep,shake,synced,showcase;
    uint16_t sceneMinutes,styleMinutes;
    bool styleCycle;
    struct {uint8_t mask,pos[widgets::Count];} settings;
    notes::Status tips;
    int scan,names;char nearby[12][33];
};
struct Response {uint32_t id; Reply reply; State state;};
// 每个任务独占一份工作区，队列仍传完整副本。HTTP 回调同步执行，
// 读状态和等应答可共用同一块空间，不把 29 只宠物的快照放到任务栈上。
struct Workspace {
    Response render,http;
#if defined(FISH_C3)
    union {
        char payload[6144];
        uint16_t rows[3072];
    };
#elif defined(CYBERBOX_S3)
#ifdef CYBERBOX_SPEAKER
    char payload[18432+alarmPlan::limit*(80+2*alarmPlan::speechLimit)]; // 含星期、备注和带转义的播报文本。
#else
    char payload[18432];
#endif
#else
    char payload[7680]; // 设备资源、宠物名、12 个附近网络及转义字符。
#endif
};
static Workspace *work;
static QueueHandle_t requests,answers,snapshots;
static httpd_handle_t server=nullptr;
static bool online=false,saved=true;
static uint32_t sequence,reads,updates;
static SemaphoreHandle_t ready,libraryLock;
#ifdef CYBER_PORTABLE_BANK
// HTTP 只写暂存页。帧间切换目录，收到完成信号后才允许 HTTP 再次访问包信息。
static SemaphoreHandle_t portableRequest,portableDone;
static bool portableUndo,portableOK,portablePending;
static void portablePoll(){
    if(portableRequest&&xSemaphoreTake(portableRequest,0)==pdTRUE){
        auto &s=portableplay::store;
        portableOK=portableUndo?s.rollback():s.finish();
        xSemaphoreGive(portableDone);
    }
}
static bool portableCommit(bool undo){
    portableUndo=undo;
    xSemaphoreGive(portableRequest);
    if(xSemaphoreTake(portableDone,pdMS_TO_TICKS(10000))==pdTRUE)return portableOK;
    // 若主循环尚未取走请求，可直接取消；已取走时只能等待后续回执，不能再操作暂存页。
    if(xSemaphoreTake(portableRequest,0)==pdTRUE){
        if(!undo)portableplay::store.abort();
    }else portablePending=true;
    return false;
}
#endif
#if defined(FISH_C3)
static_assert(sizeof(Workspace::payload)>=sizeof(motion::Sample)&&
              sizeof(Workspace::rows)>=W*8*2,"HTTP scratch size");
constexpr unsigned noteUpload=8192;
static SemaphoreHandle_t frameLock,resumeFrame;
constexpr int captureRows=48;
static_assert(H%captureRows==0&&captureRows%16==0&&captureRows%24==0,"snapshot stripe size");
static int nextTop=-1;
static const uint16_t *borrowed;
#else
static SemaphoreHandle_t needFrame;
static uint16_t *photo;
#endif
#ifdef CYBERBOX_S3
// 已预约的截图也要及时答复，防止 HTTP 线程等待一张不会再绘制的帧。
static void pausedCapture(){
    if(online&&xSemaphoreTake(needFrame,0)){
        memset(photo,0,W*H*sizeof(uint16_t));
        xSemaphoreGive(ready);
    }
}
#endif
static void capture(const uint16_t* p
#if defined(FISH_C3)
                    ,int top
#elif defined(CYBERBOX_S3)
                    ,int brightness
#endif
){
#if defined(FISH_C3)
    if(online&&top==0)live::publish();
    if(!online||!xSemaphoreTake(frameLock,0))return;
    if(top!=nextTop){
        // 跨帧前不能跳段。丢失中间段时中止本次传输，不等待下一帧的同位置。
        if(nextTop>0){nextTop=-1;xSemaphoreGive(ready);}
        xSemaphoreGive(frameLock);
        return;
    }
    // 截图按五段借用绘制缓冲。超时后渲染可继续，HTTP 只会发送已复制的行。
    nextTop=-1;borrowed=p;
    xSemaphoreTake(resumeFrame,0);
    xSemaphoreGive(ready);
    xSemaphoreGive(frameLock);
    xSemaphoreTake(resumeFrame,pdMS_TO_TICKS(750));
    xSemaphoreTake(frameLock,portMAX_DELAY);
    borrowed=nullptr;
    xSemaphoreGive(frameLock);
#else
#ifdef CYBERBOX_S3
    if(online&&!boxgame::data.mode)live::publish();
#else
    if(online)live::publish();
#endif
    if(online && xSemaphoreTake(needFrame,0)){
#ifdef CYBERBOX_S3
        if(brightness<100){
            panel::Tone tone;
            tone.prepare(brightness,false);tone.copy(photo,p,W*H);
        }else
#endif
        memcpy(photo,p,W*H*2);
        xSemaphoreGive(ready);
    }
#endif
}
static void live(State& s){
#ifdef CYBERBOX_S3
    boxgame::capture(s.game);
#ifdef CYBER_SCENE_LUA
    const auto &player=scene3::player;
    s.script=s.game.mode==boxgame::Scene&&player.info&&player.info->script.bytes?
        player.script.stats():scene3::ScriptStats{};
#endif
    s.paused=panelPaused();
    if(s.game.mode)s.game.dynamic=!s.game.localActive;
    if(s.game.mode==boxgame::Scene&&(!packages::has(s.game.bundle)||scene3::player.fault))s.game.dynamic=false;
    for(int i=0;i<s.game.sel.num;i++)if(packages::isPicture(s.game.sel.props[i].k))s.game.dynamic=false;
    if(s.paused)s.game.dynamic=false;
    if(s.game.dynamic||!s.game.mode){
        const auto &g=s.game;
        if(g.mode==boxgame::Scene){
            // 只从渲染任务复制数据。网络线程不访问当前 Lua、图集或精灵指针。
            const auto &scene=scene3::player;
            auto &q=s.sceneLive;
            q.magic=sceneLiveTag;q.revision=packages::db->disk.serial;q.slot=g.bundle;q.ms=scene.ms;
            q.duration=g.remain?g.duration:0;q.elapsed=q.duration-g.remain;
            for(unsigned i=0;i<12;i++)q.vars[i]=uint8_t(scene.vars[i]);
        }else if(g.mode==boxgame::Fireworks)s.fire.pack(boxgame::feature);
        else if(g.mode==boxgame::Farm){
            auto &f=s.farm;
            f={0x314d5246,boxgame::rainUntil,boxgame::focus[boxgame::Farm],0,0,{}};
            for(unsigned i=0;i<12;i++){
                const auto &p=boxgame::data.plots[i];
                f.plots[i*2]=p.crop;f.plots[i*2+1]=p.age;
                if(boxgame::water[i]>0)f.wet|=1<<i;
            }
        }else if(g.mode==boxgame::Space){
            auto &f=s.sky;
            f.magic=0x31594b53;f.star=boxgame::data.star;f.quiz=g.quiz;
            f.fade=pond::autoPlay&&boxgame::skyMultiple();f.visible=g.sky.count()!=0;
            f.starAt=boxgame::starAt;f.glowUntil=boxgame::glowUntil;f.entered=boxgame::nightsky::entered;
            f.mask=widgets::config.mask;memcpy(f.pos,widgets::config.pos,sizeof f.pos);
            for(unsigned i=0;i<28;i++){
                const auto &b=boxgame::trails[i];
                f.trails[i]={b.born,uint8_t(b.x),uint8_t(b.y),int8_t(b.dir),uint8_t(b.huge)};
            }
        }
        s.decor={0x31524344,g.fest,uint8_t(boxgame::lit),boxgame::data.game[boxgame::Fireworks].style,
                 uint8_t(g.burst),boxgame::flashAt,boxgame::globalTime};
        // 场景的精灵时钟按整毫秒累加，点缀沿用浮点秒。换算点按时间，避免长时间运行后偏移。
        if(g.mode==boxgame::Scene)
            s.decor.flash=s.sceneLive.ms*.001f-(g.seconds-boxgame::flashAt);
        if(g.burst)s.global.pack(boxgame::overlay);
    }
#endif
#if defined(CYBERBOX_S3)
    s.quietPlan={quiet::plan,quiet::state};s.screenMode=quiet::manual;
#ifdef CYBERBOX_XIAOZHI_154
    s.prism=panel::prism;
    s.reflect=panel::reflect;
#ifdef CYBERBOX_SPEAKER
    boxSound::capture(s.sound);
#endif
#endif
#endif
    s.pets=care::data;s.network=lan::current;s.apActive=lan::apActive;s.caught=pond::caught;s.escaped=pond::escaped;
    s.scene=pond::scene;s.style=pond::style;s.activity=int(pond::action);
    s.result=pond::lastResult;s.kind=pond::lastKind;s.meeting=pond::pair.type;
    s.angle=(rotation+2)%4;s.brightness=pond::brightness;s.automatic=pond::autoPlay;
    s.visiting=pond::school.count!=0;s.mirror=pond::mirror;s.locked=lan::locked;s.saved=saved;
    s.showcase=int(ceilf(pond::showcase));
    s.design=ascii::design;s.clock=widgets::on(widgets::Clock);s.cycle=ascii::cycle;
    s.whale=ascii::whale>=0;s.sleep=ascii::sleep>0;s.shake=ascii::shake>0;s.synced=ascii::timeOfDay>=0;
    s.tips=notes::status();
    s.sceneMinutes=pond::rotationPlan.sceneMinutes;s.styleMinutes=pond::rotationPlan.styleMinutes;
    s.styleCycle=pond::rotationPlan.styles;
    s.settings.mask=widgets::config.mask;memcpy(s.settings.pos,widgets::config.pos,sizeof(s.settings.pos));
    s.assets=themes::available()&&pond::extrasReady;s.scan=lan::scanStatus;s.names=lan::nearbyCount;
    memcpy(s.nearby,lan::nearby,sizeof(s.nearby));
}
void publish(bool force=true){
    if(!snapshots)return;
    auto &s=work->render.state;
#ifdef CYBERBOX_S3
    // 避免每帧复制网络、闹钟等整份控制台状态。写操作、锁定变化立即同步。
    static uint32_t next=0;
    const uint32_t now=millis();
    if(!force&&s.locked==lan::locked&&s.paused==panelPaused()&&int32_t(now-next)<0)return;
    next=now+(panelPaused()?200u:60u);
#else
    (void)force;
#endif
    live(s);
#ifdef CYBERBOX_S3
    worldhud::capture(s.game.mode);
#endif
    xQueueOverwrite(snapshots,&s);
}
static void respond(uint32_t id,Reply reply){
    auto &answer=work->render;
    answer.id=id;answer.reply=reply;
    publish();
    xQueueOverwrite(answers,&answer);
}
static esp_err_t fail(httpd_req_t *req,const char* status,const char* msg){
    httpd_resp_set_status(req,status);
    httpd_resp_set_type(req,"text/plain; charset=utf-8");
    httpd_resp_set_hdr(req,"Cache-Control","no-store");
    return httpd_resp_sendstr(req,msg);
}
// HTTP 串行分发。超时不代表主循环已放弃命令，收到迟到的回执后才可再读目录。
#ifdef CYBERBOX_S3
static bool lateReply;
static unsigned classRev=0;
static bool catalogBusy(){
    if(lateReply&&xQueueReceive(answers,&work->http,pdMS_TO_TICKS(50))==pdTRUE)lateReply=false;
    return lateReply;
}
#elif defined(CYBER_PORTABLE_BANK)
static bool catalogBusy(){
    if(portablePending&&xSemaphoreTake(portableDone,0)==pdTRUE)portablePending=false;
    return portablePending;
}
#else
static bool catalogBusy(){return false;}
#endif
static bool permitted(httpd_req_t *req){
    auto &s=work->http.state;
#ifdef CYBERBOX_VOICE
    // 网页持续预览与语音并发时，给同核网络线程、I²S 和空闲任务留出调度窗口。
    if(services::voice()&&boxVoice::active()){
        // 浏览器在两次状态包之间继续逐帧绘图。语音期间合并密集的同步请求，
        // 给 TLS 握手与 Opus 留出连续时间，不延迟松键、停止、状态查询。
        bool sync=!strcmp(req->uri,"/world")||!strcmp(req->uri,"/motion")||
                  !strncmp(req->uri,"/screen?delta=",14);
        vTaskDelay(sync?pdMS_TO_TICKS(80):2);
    }else if(boxVoice::detecting.load())vTaskDelay(2);
#endif
    if(xQueuePeek(snapshots,&s,0)!=pdTRUE)return false;
    if(!s.locked)return true;
    static int attempts=0;static uint32_t until=0;
    if(until && int32_t(millis()-until)<0)return false;
    until=0;char supplied[8]={};
    if(!httpd_req_get_hdr_value_len(req,"X-Pin"))return false;
    if(httpd_req_get_hdr_value_str(req,"X-Pin",supplied,sizeof(supplied))==ESP_OK &&
       !strcmp(supplied,lan::pin)){attempts=0;return true;}
    if(++attempts>=5){attempts=0;until=millis()+30000;}
    return false;
}
struct Json {
    size_t n=0;
    char *buffer=work->payload;
    size_t limit=sizeof(work->payload);
    void append(const char *fmt,...){
        if(n>=limit)return;
        va_list args;va_start(args,fmt);
        int length=vsnprintf(buffer+n,limit-n,fmt,args);va_end(args);
        n+=length<0?limit:size_t(length);
    }
    void byte(char c){if(n<limit)buffer[n++]=c;}
    void string(const char *v,bool multiline=false){
        byte('"');
        for(;*v&&n<limit;v++){
            if(multiline&&*v=='\n'){byte('\\');byte('n');continue;}
            if(*v=='"'||*v=='\\')byte('\\');
            byte((uint8_t)*v<32?' ':*v);
        }
        byte('"');
        if(n<limit)buffer[n]=0;
    }
    void pets(const care::Pet *p,int count){
        append("[");
        for(int i=0;i<count;i++,p++){
            append("%s[%u,%d,%d,%d,%d,%d,%d,",i?",":"",p->id,p->species,p->color,p->level,p->xp,care::goal(p->level),p->hunger);
            string(p->name);append("]");
        }
        append("]");
    }
};
#ifdef CYBERBOX_S3
#include "packhttp.h"
// 镜像长度校验只在启动时做一次。动态堆信息只在 HTTP 状态请求采样，不进入渲染热路径。
static uint32_t appBytes,slotBytes;
static void resources(Json &j){
    j.append("\"frameStats\":{\"samples\":%u,\"p95Ms\":%u,\"p99Ms\":%u,\"maxUs\":%u,\"over40\":%u,\"spiMHz\":%u},",
        unsigned(performance.samples),unsigned(performance.p95),unsigned(performance.p99),
        unsigned(performance.worstUs),unsigned(performance.over40),unsigned(requestedMHz));
    j.append("\"resources\":{\"app\":%u,\"slot\":%u,\"themes\":%u,\"box\":%u",
        unsigned(appBytes),unsigned(slotBytes),sceneStorage::book?unsigned(sceneStorage::book->bytes+16):0u,
        boxgame::art?unsigned(boxgame::art->size):0u);
    for(auto caps:{MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT}){
        multi_heap_info_t h={};
        heap_caps_get_info(&h,caps);
        j.append(",\"%s\":{\"total\":%u,\"free\":%u,\"min\":%u,\"largest\":%u}",
            caps&MALLOC_CAP_SPIRAM?"psram":"sram",unsigned(heap_caps_get_total_size(caps)),
            unsigned(h.total_free_bytes),unsigned(h.minimum_free_bytes),unsigned(h.largest_free_block));
    }
    j.append("},");
}
#endif
static esp_err_t json(httpd_req_t *req,const State &s,Reply result){
    bool setup=lan::setupLink(req);
    Json j;
    j.append("{\"scene\":%d,\"style\":%d,\"activity\":%d,\"automatic\":%s,\"visiting\":%s,\"caught\":%u,\"escaped\":%u,\"result\":%d,\"kind\":%d,\"reply\":%d,",
        s.scene,s.style,s.activity,s.automatic?"true":"false",s.visiting?"true":"false",s.caught,s.escaped,s.result,s.kind,int(result));
    j.append("\"demo\":%d,\"tankLimit\":%d,\"boxLimit\":%d,",s.showcase,care::tankLimit,care::boxLimit);
#ifdef CYBER_PORTABLE_BANK
    portablehttp::status(j);
#endif
#if defined(FISH_C3)
    j.append("\"c3\":1,\"noteUpload\":%u,",noteUpload);
#endif
    bool motionAvailable=::live::lock!=nullptr;
    unsigned fps=panelFps10;
#ifdef CYBERBOX_S3
    if(s.paused){motionAvailable=false;fps=0;}
    j.append("\"paused\":%d,\"frames\":%u,\"renderUs\":%u,\"spiUs\":%u,\"gapUs\":%u,",
        int(s.paused),unsigned(sent),s.paused?0u:unsigned(renderUs),s.paused?0u:unsigned(spiUs),s.paused?0u:unsigned(gapUs));
#endif
    j.append("\"build\":\"%s\",\"live\":%d,\"dma\":%d,\"fps10\":%u,",::live::build,int(motionAvailable),int(panelDma),fps);
#ifdef CYBERBOX_S3
    boxgame::json(j,s.game);
#ifdef CYBER_SCENE_LUA
    j.append("\"luaApi\":304,");
    if(s.script.error){
        j.append("\"lua\":{\"usedBytes\":%u,\"peakBytes\":%u,\"lastUs\":%u,\"nextBudget\":%u,\"error\":",
            s.script.usedBytes,s.script.peakBytes,s.script.lastUs,s.script.nextBudget);
        j.string(s.script.error);j.append("},");
    }
#endif
    packageList(j);
    j.append("\"classRev\":%u,",classRev);
    j.append("\"clockMs\":%u,\"dynamic\":%d,",unsigned(s.game.seconds*1000.f),int(s.game.dynamic));
#endif
#if defined(CYBERBOX_S3)
    j.append("\"screenMode\":%u,",unsigned(s.screenMode));
    quiet::json(j,s.quietPlan);
#endif
#ifdef CYBERBOX_S3
    resources(j);
#ifdef CYBERBOX_XIAOZHI_154
    j.append("\"prism\":%u,\"reflect\":%d,",unsigned(s.prism),int(s.reflect));
#endif
#endif
#ifdef CYBERBOX_SPEAKER
    boxSound::json(j,s.sound);
#endif
    const auto &a=s.tips;
    j.append("\"notes\":{");
#ifdef CYBERBOX_S3
    j.append("\"follow\":%d,\"effective\":%u,",a.follow,unsigned(a.effective));
#endif
    j.append("\"rev\":%u,\"wait\":%u,\"enabled\":%d,\"folder\":%d,\"direction\":%d,\"count\":%d,\"next\":%d,\"playing\":%d,\"index\":%d,\"heading\":%d,\"writable\":%d,\"mask\":%u,\"shuffle\":%d,\"minutes\":%d,\"running\":%d},",
        unsigned(a.revision),unsigned(a.wait),a.enabled,a.folder,a.direction,a.count,a.next,a.playing,a.index,a.heading,a.writable,unsigned(a.mask),a.shuffle,a.minutes,a.running);
    j.append("\"sceneMinutes\":%u,\"styleMinutes\":%u,\"styleCycle\":%d,",
        unsigned(s.sceneMinutes),unsigned(s.styleMinutes),s.styleCycle);
    const auto &c=s.settings;
    j.append("\"widgetMask\":%d,\"positions\":[%d,%d,%d],",c.mask,c.pos[0],c.pos[1],c.pos[2]);
    j.append("\"design\":%d,\"clock\":%d,\"cycle\":%d,\"whale\":%d,\"sleep\":%d,\"shake\":%d,\"synced\":%d,",
        s.design,s.clock,s.cycle,s.whale,s.sleep,s.shake,s.synced);
    j.append("\"apName\":");j.string(lan::apName);
    j.append(",\"apActive\":%s,\"mdns\":\"%s\",",s.apActive?"true":"false",lan::localName);
    j.append("\"setup\":%s,\"net\":%d,\"ip\":\"%s\",\"oxygen\":%d,\"air\":%d,\"meeting\":%d,\"angle\":%d,\"mirror\":%d,\"brightness\":%d,\"locked\":%d,\"saved\":%d,\"assets\":%d,\"scan\":%d,\"nearby\":[",
        setup?"true":"false",s.network.phase,s.network.ip?IPAddress(s.network.ip).toString().c_str():"",
        s.pets.oxygen,s.pets.aerator,s.meeting,s.angle,s.mirror,s.brightness,s.locked,s.saved,s.assets,s.scan);
    if(setup)for(int i=0;i<s.names;i++){if(i)j.append(",");j.string(s.nearby[i]);}
    j.append("],\"tank\":");j.pets(s.pets.tank,s.pets.count);
#ifdef CYBERBOX_S3
    j.append(",\"box\":[]}");
#else
    j.append(",\"box\":");j.pets(s.pets.box,s.pets.stored);j.append("}");
#endif
    if(j.n>=j.limit)return ESP_FAIL;
    httpd_resp_set_type(req,"application/json; charset=utf-8");
    httpd_resp_set_hdr(req,"Cache-Control","no-store");
    httpd_resp_set_hdr(req,"X-Content-Type-Options","nosniff");
    return httpd_resp_send(req,j.buffer,j.n);
}
static esp_err_t getState(httpd_req_t *r){
    if(catalogBusy())return fail(r,"503 Service Unavailable","busy");
    if(!permitted(r))return fail(r,"401 Unauthorized","pin");
    reads++;return json(r,work->http.state,ACCEPT);
}
static esp_err_t screen(httpd_req_t *r){
    if(!permitted(r))return fail(r,"401 Unauthorized","pin");
    constexpr TickType_t wait=pdMS_TO_TICKS(900);
#if defined(FISH_C3)
    const int step=!strcmp(r->uri,"/fast")?3:!strcmp(r->uri,"/medium")?2:1;
    auto *out=work->rows;
    xSemaphoreTake(frameLock,portMAX_DELAY);
    xSemaphoreTake(ready,0);
    nextTop=0;
    xSemaphoreGive(frameLock);
    bool ok=true,started=false;
    for(int top=0;ok&&top<H;top+=captureRows){
        ok=xSemaphoreTake(ready,wait)==pdTRUE;
        if(ok&&!top){
            httpd_resp_set_type(r,"application/octet-stream");
            httpd_resp_set_hdr(r,"Cache-Control","no-store");
        }
        for(int row=0;ok&&row<captureRows;row+=8*step){
            xSemaphoreTake(frameLock,portMAX_DELAY);
            if(!borrowed)ok=false;
            else if(step==1)memcpy(out,borrowed+row*W,W*8*2);
            else{
                int n=0;
                for(int y=row+step/2;y<row+8*step;y+=step)
                    for(int x=step/2;x<W;x+=step)out[n++]=borrowed[y*W+x];
            }
            xSemaphoreGive(frameLock);
            if(!ok)break;
            started=true;
            ok=httpd_resp_send_chunk(r,(const char*)out,W*8*2/step)==ESP_OK;
        }
        // 不在网络发送期间持锁。交还本段、预约下一段必须在同一临界区中完成。
        xSemaphoreTake(frameLock,portMAX_DELAY);
        if(!borrowed)ok=false;
        nextTop=ok&&top+captureRows<H?top+captureRows:-1;
        if(borrowed){
            borrowed=nullptr;
            xSemaphoreGive(resumeFrame);
        }
        xSemaphoreGive(frameLock);
    }
    if(!started)return fail(r,"503 Service Unavailable","busy");
    return ok?httpd_resp_send_chunk(r,nullptr,0):ESP_FAIL;
#else
    auto releasePhoto=[](){
#ifdef CYBERBOX_S3
        boxdelta::recycle(photo);
#else
        free(photo);
#endif
        photo=nullptr;
    };
    bool fresh=false;
#ifdef CYBERBOX_S3
    const bool delta=!strncmp(r->uri,"/screen?delta=",14);
    const bool ahead=delta&&(strstr(r->uri+14,"&p=2")||strstr(r->uri+14,"&p=1"));
    static bool armed;
    static uint32_t requested,revision;
#endif
    if(photo){
        // 上次超时且渲染线程已经领取任务。等它写完，丢弃旧帧再申请新帧。
        if(!xSemaphoreTake(ready,wait))return fail(r,"503 Service Unavailable","busy");
#ifdef CYBERBOX_S3
        // 已完成的预采集只给短时间内的连续预览，控制、截图或长暂停后重新采集。
        fresh=!work->http.state.paused&&armed&&ahead&&updates==revision&&millis()-requested<=55;
        armed=false;
#endif
    }else{
#ifdef CYBERBOX_S3
        photo=boxdelta::acquire();
#else
        photo=(uint16_t*)ps_malloc(W*H*2);
#endif
        if(!photo)return fail(r,"503 Service Unavailable","memory");
    }
    if(!fresh)xSemaphoreGive(needFrame);
    if(!fresh&&!xSemaphoreTake(ready,wait)){
        // 只能回收尚未被领取的请求。复制进行中时缓冲留到下一次请求。
        if(xSemaphoreTake(needFrame,0))releasePhoto();
        return fail(r,"503 Service Unavailable","busy");
    }
    httpd_resp_set_type(r,"application/octet-stream");
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    // Only the HTTP worker consumes photo. The next request arms the next capture.
    const int step=!strcmp(r->uri,"/fast")?3:!strcmp(r->uri,"/medium")?2:1;
    if(step>1){
        int n=0;
        for(int y=step/2;y<H;y+=step)
            for(int x=step/2;x<W;x+=step)photo[n++]=photo[y*W+x];
    }
    auto sent=
#ifdef CYBERBOX_S3
        delta?boxdelta::send(r,photo):
#endif
        httpd_resp_send(r,(const char*)photo,W*H*2/(step*step));
#ifdef CYBERBOX_S3
    // 复用刚释放的基准帧，在客户端解码和下次请求往返期间预约下一张。
    // 不循环采集，页面关闭时至多多取一帧，拍摄不等待网络发送。
    if(!work->http.state.paused&&ahead&&sent==ESP_OK&&photo){
        requested=millis();revision=updates;armed=true;
        xSemaphoreGive(needFrame);
        return sent;
    }
#endif
    releasePhoto();
    return sent;
#endif
}
static bool readBody(httpd_req_t *r,char *p,size_t size){
    size_t n=0;
    if(!r->content_len||r->content_len>=size)return false;
    while(n<r->content_len){
        int k=httpd_req_recv(r,p+n,r->content_len-n);
        if(k<=0)return false;
        n+=k;
    }
    p[n]=0;return !memchr(p,0,n)&& !strchr(p,'\r');
}
#ifdef CYBERBOX_VOICE
#include "voicehttp.h"
#include "servicehttp.h"
#endif
#ifdef CYBERBOX_S3
#include "classhttp.h"
#endif
static esp_err_t configure(httpd_req_t *r){
    if(catalogBusy())return fail(r,"503 Service Unavailable","busy");
    if(!lan::localRequest(r))return fail(r,"403 Forbidden","local controls only");
    if(!permitted(r))return fail(r,"401 Unauthorized","pin");
    char data[98];lan::Profile p={};auto &s=work->http.state;
    if(!readBody(r,data,sizeof(data)))return fail(r,"400 Bad Request","invalid network");
    if(xQueuePeek(snapshots,&s,0)!=pdTRUE)return fail(r,"503 Service Unavailable","starting");
    // 家庭网只允许申请临时热点。扫描、写入和清除凭据仍限热点直连。
    if(!strcmp(data,"setup"))p.key[0]='a';
    else if(!lan::setupLink(r))return fail(r,"403 Forbidden","hotspot only");
    else if(!strcmp(data,"scan")){
        p.key[0]='s';s.scan=1;
    }else if(!strcmp(data,"offline")){
        s.network={0,lan::IDLE};
    }else{
        char *split=strchr(data,'\n');
        if(!split||split-data>32||strlen(split+1)>64||strchr(split+1,'\n'))return fail(r,"400 Bad Request","invalid fields");
        *split=0;strcpy(p.ssid,data);strcpy(p.key,split+1);
        if(!lan::valid(p))return fail(r,"400 Bad Request","invalid network");
        s.network={0,lan::JOINING};
    }
    if(xQueueSend(lan::changes,&p,0)!=pdTRUE)return fail(r,"503 Service Unavailable","busy");
    return json(r,s,ACCEPT);
}
// Fetch the text only when needed. The snapshot and regular polling contain
// only positions, counts and a revision. Never send glyph bitmaps back to clients.
static esp_err_t listNotes(httpd_req_t *r){
    if(!permitted(r))return fail(r,"401 Unauthorized","pin");
    if(!notes::book||!libraryLock)return fail(r,"503 Service Unavailable","storage");
    Json j;
#if defined(FISH_C3)
    if(xSemaphoreTake(libraryLock,pdMS_TO_TICKS(600))!=pdTRUE)
        return fail(r,"503 Service Unavailable","busy");
    httpd_resp_set_type(r,"application/json; charset=utf-8");
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
#else
    j.limit=32*1024;
    j.buffer=(char*)ps_malloc(j.limit);
    if(!j.buffer)return fail(r,"503 Service Unavailable","memory");
    if(xSemaphoreTake(libraryLock,pdMS_TO_TICKS(600))!=pdTRUE){
        free(j.buffer);return fail(r,"503 Service Unavailable","busy");
    }
#endif
    auto &l=notes::book->library;
    j.append("{\"rev\":%u,\"names\":[",unsigned(notes::revision));
    for(unsigned f=0;f<l.folders;f++){
        if(f)j.append(",");
        j.string(l.names[f]);
    }
    unsigned used=0;
    const char *keys[]={"lists","custom","defaults"};
    for(unsigned k=0;k<3;k++){
        j.append("],\"%s\":[",keys[k]);
        for(unsigned f=0;f<l.folders;f++){
            j.append(f?",[":"[");
            unsigned total=k==2?notes::presets(f):notes::count(f);
            for(unsigned i=0;i<total;i++){
#if defined(FISH_C3)
                // 一个条目最多 64 个 Unicode 字符。预留转义与空分类的标点。
                if(j.n+1024>=j.limit){
                    if(j.n>=j.limit||httpd_resp_send_chunk(r,j.buffer,j.n)!=ESP_OK){
                        xSemaphoreGive(libraryLock);
                        return ESP_FAIL;
                    }
                    j.n=0;
                }
#endif
                if(i)j.append(",");
                if(!k)j.string(notes::text(f,i));
                else if(k==2)j.string(notepresets::groups[f-1][i].text);
                else{
                    bool custom=notes::idAt(f,i)<notes::capacity;
                    if(custom)++used;
                    j.append(custom?"1":"0");
                }
            }
            j.append("]");
        }
    }
    xSemaphoreGive(libraryLock);
    j.append("],\"used\":%u}",used);
#if defined(FISH_C3)
    if(j.n>=j.limit||httpd_resp_send_chunk(r,j.buffer,j.n)!=ESP_OK)return ESP_FAIL;
    return httpd_resp_send_chunk(r,nullptr,0);
#else
    httpd_resp_set_type(r,"application/json; charset=utf-8");
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    esp_err_t rc=j.n<j.limit?httpd_resp_send(r,j.buffer,j.n):ESP_FAIL;
    free(j.buffer);return rc;
#endif
}
static esp_err_t post(httpd_req_t *r){
    if(catalogBusy())return fail(r,"503 Service Unavailable","busy");
    if(!lan::localRequest(r))return fail(r,"403 Forbidden","local controls only");
    if(!permitted(r))return fail(r,"401 Unauthorized","pin");
#ifdef CYBER_PORTABLE_BANK
    const bool undo=!strcmp(r->uri,"/bundle/rollback");
    if(undo||!strcmp(r->uri,"/bundle")){
        const uint32_t start=millis();
        auto read=[&](uint8_t *dst,unsigned len){
            while(len){
                if(millis()-start>45000)return false;
                int n=httpd_req_recv(r,reinterpret_cast<char*>(dst),len);
                if(n<=0)return false;
                dst+=n;len-=n;
            }
            return true;
        };
        const char *error=portablehttp::receive(undo,r->content_len,work->payload,read,portableCommit);
        if(portablePending)return fail(r,"503 Service Unavailable","pending");
        if(error){fail(r,error,"bundle");return ESP_FAIL;}
        ++updates;
        return json(r,work->http.state,ACCEPT);
    }
#endif
#ifdef CYBERBOX_SPEAKER
    char body[144+alarmPlan::speechLimit]; // 作用域、备注、电台键、星期与播报文本。
#else
    char body[96];
#endif
    Request item={};
#ifdef CYBERBOX_S3
    // 二进制上传的头部与旧版完全相同，归属单独跟随 HTTP 请求。
    uint8_t owner=0;uint32_t ownerRev=0;
    if(httpd_req_get_hdr_value_len(r,"X-Box-Owner")){
        char h[24]={};
        if(httpd_req_get_hdr_value_str(r,"X-Box-Owner",h,sizeof(h))!=ESP_OK)
            return fail(r,"400 Bad Request","owner");
        char *end=nullptr;unsigned long slot=strtoul(h,&end,10);
        if(!isdigit((unsigned char)h[0])||slot>=packages::slots||*end!=':'||!isdigit((unsigned char)end[1]))
            return fail(r,"400 Bad Request","owner");
        unsigned long long revision=strtoull(end+1,&end,10);
        if(*end||revision>UINT32_MAX)return fail(r,"400 Bad Request","revision");
        owner=slot+1;ownerRev=uint32_t(revision);
    }
#endif
#ifdef CYBERBOX_SPEAKER
    const bool native=!strcmp(r->uri,"/mp3");
#endif
#ifdef CYBERBOX_S3
    if(!strcmp(r->uri,"/bundle")){
        auto *db=packages::db;
        if(!db||!db->ready)return fail(r,"503 Service Unavailable","storage");
        if(r->content_len<=8||r->content_len>packages::limit+8)
            return fail(r,"413 Payload Too Large","zip size");
        uint8_t head[8];
        for(unsigned pos=0;pos<8;){
            int n=httpd_req_recv(r,(char*)head+pos,8-pos);
            if(n<=0)return fail(r,"400 Bad Request","header");
            pos+=n;
        }
        item.op=PACK_UPLOAD;item.a=r->content_len-8;
        item.b=packages::u32(head);item.c=packages::u32(head+4);
        if(item.c!=db->disk.serial||(item.b==256?packages::decorSize:item.a)>db->freeBytes())return fail(r,"409 Conflict","catalog");
        item.body=(uint8_t*)ps_malloc(item.a);
        if(!item.body)return fail(r,"503 Service Unavailable","memory");
        for(unsigned pos=0;pos<item.a;){
            int n=httpd_req_recv(r,(char*)item.body+pos,item.a-pos);
            if(n<=0){free(item.body);return fail(r,"400 Bad Request","short zip");}
            pos+=n;
        }
    }else
#endif
#ifdef CYBERBOX_SPEAKER
    if(native||!strcmp(r->uri,"/sound")){
        const size_t bytes=r->content_len;
        if(bytes<64+(native?boxFiles::minMp3Bytes:boxFiles::minBytes)||bytes>64+boxFiles::maxBytes)
            return fail(r,"413 Payload Too Large","size");
        if(!work->http.state.sound.total)return fail(r,"503 Service Unavailable","storage");
        if(bytes-64>work->http.state.sound.free)return fail(r,"409 Conflict","insufficient space");
        item.body=(uint8_t*)ps_malloc(bytes);
        if(!item.body)return fail(r,"503 Service Unavailable","memory");
        for(size_t done=0;done<bytes;){
            int n=httpd_req_recv(r,(char*)item.body+done,bytes-done);
            if(n<=0){free(item.body);return fail(r,"400 Bad Request","short audio");}
            done+=n;
        }
        if(!boxFiles::validName((const char*)item.body)){
            free(item.body);return fail(r,"400 Bad Request","invalid title");
        }
        item.op=SOUND_UPLOAD;item.a=bytes-64;item.b=native;
        boxMp3::Info info;
        if(native&&!boxMp3::inspect(item.body+64,nullptr,item.a,info)){
            free(item.body);return fail(r,"400 Bad Request","invalid mp3 frames");
        }
    }else
#endif
    if(!strcmp(r->uri,"/notes")){
        if(r->content_len<7||r->content_len>notes::maxPacket)return fail(r,"400 Bad Request","invalid size");
#if defined(FISH_C3)
        if(r->content_len>noteUpload)return fail(r,"413 Payload Too Large","batch");
        if(ESP.getFreeHeap()<r->content_len+16384)return fail(r,"503 Service Unavailable","memory");
        item.body=(uint8_t*)malloc(r->content_len);
#else
        item.body=(uint8_t*)ps_malloc(r->content_len);
#endif
        if(!item.body)return fail(r,"503 Service Unavailable","memory");
        size_t done=0;
        while(done<r->content_len){
            int chunk=httpd_req_recv(r,(char*)item.body+done,r->content_len-done);
            if(chunk<=0){free(item.body);return fail(r,"400 Bad Request","short note");}
            done+=chunk;
        }
        item.op=NOTE_TEXT;item.a=unsigned(item.body[0])-128u;
        memcpy(&item.b,item.body+1,4);item.c=done-5;
        if(item.a>=notes::groups){
            free(item.body);return fail(r,"400 Bad Request","invalid note");
        }
    }else if(!readBody(r,body,sizeof(body))||!parse(body,item))return fail(r,"400 Bad Request","invalid command");
#ifdef CYBERBOX_S3
    if(owner){
        bool ok=item.op==NOTE_TEXT||item.op==NOTE_REMOVE;
#ifdef CYBERBOX_SPEAKER
        ok|=item.op==SOUND_UPLOAD||(item.op==SOUND_CMD&&item.a==9);
#endif
        if(!ok||(item.scope&&item.scope!=owner)||(item.versioned&&item.revision!=ownerRev)){
            free(item.body);return fail(r,"400 Bad Request","owner");
        }
        item.scope=owner;item.versioned=true;item.revision=ownerRev;item.privateEdit=true;
    }
#endif
    item.id=++sequence;
    // The main loop owns the binary upload once it enters the queue, even on timeout.
    if(xQueueSend(requests,&item,0)!=pdTRUE){free(item.body);return fail(r,"503 Service Unavailable","busy");}
    auto &ack=work->http;
    unsigned timeout=item.op==NOTE_TEXT?9000:1200;
#ifdef CYBERBOX_S3
    if(item.op==PACK_UPLOAD)timeout=75000;
#endif
#ifdef CYBERBOX_SPEAKER
    if(item.op==SOUND_UPLOAD)timeout=65000;
#endif
    while(xQueueReceive(answers,&ack,pdMS_TO_TICKS(timeout))==pdTRUE){
        if(ack.id==item.id){
            if(ack.reply==ACCEPT)updates++;
            return json(r,ack.state,ack.reply);
        }
    }
#ifdef CYBERBOX_S3
    lateReply=true;
#endif
    return fail(r,"503 Service Unavailable","timeout");
}
static esp_err_t serve(httpd_req_t *r){
    auto *file=(const webdata::File*)r->user_ctx;
    httpd_resp_set_type(r,file->mime);
    if(file==webdata::files){
        httpd_resp_set_hdr(r,"Cache-Control","no-store");
        httpd_resp_set_hdr(r,"Content-Encoding","gzip");
        httpd_resp_set_hdr(r,"X-Frame-Options","DENY");
        httpd_resp_set_hdr(r,"Content-Security-Policy","style-src 'unsafe-inline'; script-src 'unsafe-inline' 'wasm-unsafe-eval'; object-src 'none'; base-uri 'none'; frame-ancestors 'none'");
    }else httpd_resp_set_hdr(r,"Cache-Control","private, max-age=3600");
    return httpd_resp_send(r,(const char*)file->data,file->size);
}
static bool route(const char *url,httpd_method_t method,esp_err_t (*handler)(httpd_req_t *),void *ctx=nullptr){
    httpd_uri_t r={};r.uri=url;r.method=method;r.handler=handler;r.user_ctx=ctx;
    return httpd_register_uri_handler(server,&r)==ESP_OK;
}
#ifdef CYBERBOX_S3
// 与本机共用 RGB565 底图及 worlddraw.h。完整状态包可丢帧重连，不依赖上次响应。
static esp_err_t world(httpd_req_t *r){
    if(catalogBusy())return fail(r,"503 Service Unavailable","busy");
    if(!permitted(r))return fail(r,"401 Unauthorized","pin");
    ::live::binary(r);
    if(httpd_req_get_url_query_len(r)){
        char query[32],key[4];
        if(httpd_req_get_url_query_str(r,query,sizeof(query))!=ESP_OK||
           httpd_query_key_value(query,"art",key,sizeof(key))!=ESP_OK)
            return fail(r,"400 Bad Request","art");
        char *end=nullptr;
        const long id=strtol(key,&end,10);
        if(end==key||*end||id<0||id>346)return fail(r,"400 Bad Request","art");
        const auto &g=work->http.state.game;
        // 26–31 为烟花和农场底图，32 为拼接的农场小图，33–121 为星座文字。
        // 仅访问只读映射区，不借用渲染线程会在换景时释放的图片缓存。
        if(id>=33&&id<=121){
            const int i=id-33;
            const auto a=boxgame::skyOffsets[i],b=boxgame::skyOffsets[i+1];
            if(!boxgame::skyData||a>=b)return fail(r,"503 Service Unavailable","sky");
            httpd_resp_set_hdr(r,"Content-Encoding","deflate");
            return httpd_resp_send(r,(const char*)boxgame::skyData+a,b-a);
        }
        if(id>=26){
            if(!boxgame::art)return fail(r,"503 Service Unavailable","art");
            if(id==32){
                if(g.mode!=boxgame::Farm)return fail(r,"409 Conflict","changed");
                auto *buf=(uint8_t*)ps_malloc(farmPixels*2);
                if(!buf)return fail(r,"503 Service Unavailable","farm");
                unsigned n=0;
                for(const auto &tile:farmTiles){
                    const auto &b=boxgame::art->images[tile.id];
                    const unsigned size=tile.w*tile.h*2;
                    if(b.w!=tile.w||b.h!=tile.h||n+size>farmPixels*2||
                       !sceneStorage::inflateInto((const uint8_t*)boxgame::art+b.offset,b.bytes,buf+n,size,true))break;
                    n+=size;
                }
                auto rc=n==farmPixels*2?httpd_resp_send(r,(const char*)buf,n):fail(r,"503 Service Unavailable","farm");
                free(buf);return rc;
            }
            const int i=id<32?id-26:id-200;
            if(id<32){
                if((g.mode!=boxgame::Fireworks&&g.mode!=boxgame::Farm)||g.sel.bg>=3||
                   i!=3*(g.mode-1)+g.sel.bg)return fail(r,"409 Conflict","changed");
            }else if(!(i>=38&&i<=48)&&i!=140&&!(i>=144&&i<=146))return fail(r,"400 Bad Request","art");
            const auto &b=boxgame::art->images[i];
            if(!b.bytes)return fail(r,"503 Service Unavailable","art");
            httpd_resp_set_hdr(r,"Content-Encoding","deflate");
            return httpd_resp_send(r,(const char*)boxgame::art+b.offset,b.bytes);
        }
        if(!boxgame::hasWorld(g.mode)||boxgame::worldId(g.mode,g.sel.bg)!=id)
            return fail(r,"409 Conflict","changed");
        unsigned n=0;
        auto *buf=packages::image(g.bundle,g.sel.bg,n);
        if(!buf)return fail(r,"503 Service Unavailable","art");
        httpd_resp_set_hdr(r,"Content-Encoding","deflate");
        auto rc=httpd_resp_send(r,(const char*)buf,n);
        free(buf);return rc;
    }
    const auto &s=work->http.state;
    const auto &g=s.game;
    if(s.paused||(g.mode&&!g.dynamic)||g.localActive)return httpd_resp_send(r,"",0);
    for(int i=0;i<g.sel.num;i++)if(packages::isPicture(g.sel.props[i].k))return httpd_resp_send(r,"",0);
    const bool fire=g.mode==boxgame::Fireworks,farm=g.mode==boxgame::Farm,scene=g.mode==boxgame::Scene;
    if(scene&&(!packages::has(g.bundle)||s.sceneLive.revision!=packages::db->disk.serial))
        return httpd_resp_send(r,"",0);
    const bool deco=g.fest||g.burst||(g.sel.num&&s.decor.lit!=255);
    const auto &v=g.sel;
    int32_t p[16]={g.mode,v.bg,v.style,v.extra,int32_t(v.mask),int32_t(g.seconds*1000.f),
        g.action,int32_t((g.seconds-g.effect)*1000.f),g.aimX,g.aimY,s.brightness,s.mirror};
    // 头部仍含前三个位置。第 4–9 个用可选尾部传送，底图编号固定在 p[15]。
    static_assert(boxgame::placementLimit==9,"world extra prop count");
    uint32_t tail[6]={};
    for(int i=0;i<v.num;i++){
        const auto &a=v.props[i];
        uint32_t packed=a.k|(a.x<<8)|(a.y<<16);
        if(i<3)p[12+i]=packed;
        else tail[i-3]=packed;
    }
    // 低位是场景开关，高位保留实屏命中的伙伴编号。0 表示全体。
    if(g.mode==boxgame::Pets)p[3]|=(g.petTarget+1)<<1;
    p[11]|=(deco?2:0)|(g.burst?4:0)|(v.num>3?8:0);
    if(scene){
        // 点击返回的动作号保存在 cue 中，它可以与最近一次按钮动作不同。
        p[5]=int32_t(s.sceneLive.ms);p[6]=g.show;p[7]=s.sceneLive.elapsed;p[15]=v.bg;
    }else p[15]=!g.mode?-4:(fire||farm)?(v.bg<3?26+3*(g.mode-1)+v.bg:2-v.bg):boxgame::worldId(g.mode,v.bg);
    uint16_t packet[(boxdelta::headroom+sizeof(p)+sizeof(s.sky)+sizeof(s.decor)+sizeof(s.global)+sizeof(tail))/2];
    auto *body=packet+boxdelta::headroom/2;
    unsigned n=0;
    auto append=[&](const void *src,unsigned size){memcpy(body+n/2,src,size);n+=size;};
    append(p,sizeof p);
    if(scene)append(&s.sceneLive,sizeof s.sceneLive);
    if(fire)append(&s.fire,sizeof s.fire);
    if(farm)append(&s.farm,sizeof s.farm);
    if(g.mode==boxgame::Space)append(&s.sky,sizeof s.sky);
    if(deco)append(&s.decor,sizeof s.decor);
    if(g.burst)append(&s.global,sizeof s.global);
    if(v.num>3)append(tail,sizeof tail);
    return worldhud::reply(r,body,n,g.mode);
}
#endif
static esp_err_t animation(httpd_req_t *r){
    if(!permitted(r))return fail(r,"401 Unauthorized","pin");
#ifdef CYBERBOX_S3
    if(work->http.state.paused&&!strcmp(r->uri,"/motion"))return httpd_resp_send(r,"",0);
#endif
#ifdef CYBER_FISH_ABI
    if(!strcmp(r->uri,"/viewer")||!strncmp(r->uri,"/viewer?",8))return fishResource(r,false);
#endif
    return ::live::serve(r);
}
static esp_err_t connected(httpd_handle_t,int fd){
    int yes=1;
    setsockopt(fd,IPPROTO_TCP,TCP_NODELAY,&yes,sizeof(yes));
    return ESP_OK;
}
bool begin(){
#ifdef CYBERBOX_S3
    const auto *part=esp_ota_get_running_partition();
    slotBytes=part?part->size:0;
    appBytes=ESP.getSketchSize();
#endif
#if defined(FISH_C3)
    void *mem=malloc(sizeof(Workspace));
#else
    void *mem=ps_malloc(sizeof(Workspace));
#endif
    if(!mem)return false;
    work=new(mem)Workspace{};
#ifdef CYBERBOX_S3
    worldhud::begin(work->payload,sizeof(work->payload));
#endif
    requests=xQueueCreate(1,sizeof(Request));answers=xQueueCreate(1,sizeof(Response));
    libraryLock=xSemaphoreCreateMutex();
    snapshots=xQueueCreate(1,sizeof(State));
#ifdef CYBER_PORTABLE_BANK
    portableRequest=xSemaphoreCreateBinary();portableDone=xSemaphoreCreateBinary();
    if(!portableRequest||!portableDone)return false;
#endif
#if defined(FISH_C3)
    ready=xSemaphoreCreateBinary();resumeFrame=xSemaphoreCreateBinary();frameLock=xSemaphoreCreateMutex();
    if(!libraryLock||!requests||!answers||!snapshots||!ready||!resumeFrame||!frameLock||!lan::begin())return false;
    ::live::begin(work->rows);::live::publish();
#else
    needFrame=xSemaphoreCreateBinary();ready=xSemaphoreCreateBinary();
    if(!libraryLock||!requests||!answers||!snapshots||!needFrame||!ready||!lan::begin())return false;
    ::live::begin();::live::publish();
#endif
    publish();
    httpd_config_t cfg=HTTPD_DEFAULT_CONFIG();
#if defined(FISH_C3)
    cfg.stack_size=8192;cfg.max_open_sockets=5;
    cfg.max_uri_handlers=sizeof(webdata::files)/sizeof(webdata::files[0])+12;
#ifdef CYBER_PORTABLE_BANK
    cfg.max_uri_handlers+=2;
#endif
#else
    cfg.stack_size=12288;cfg.max_open_sockets=9;cfg.max_uri_handlers=sizeof(webdata::files)/sizeof(webdata::files[0])+19;
#endif
#ifdef CYBERBOX_VOICE
    cfg.max_uri_handlers+=14;
#endif
    cfg.core_id=0;cfg.lru_purge_enable=true;
    cfg.open_fn=connected;
    cfg.recv_wait_timeout=3;cfg.send_wait_timeout=4;
    if(httpd_start(&server,&cfg)!=ESP_OK)return false;
    for(const auto &f:webdata::files)if(!route(f.url,HTTP_GET,serve,(void*)&f))return false;
    online=route("/state",HTTP_GET,getState)&&route("/screen",HTTP_GET,screen)
        &&route("/medium",HTTP_GET,screen)&&route("/fast",HTTP_GET,screen)
        &&route("/notes",HTTP_GET,listNotes)&&route("/notes",HTTP_POST,post)
#ifdef CYBERBOX_S3
        &&route("/categories",HTTP_GET,classes::http)&&route("/categories",HTTP_POST,classes::http)
        &&route("/world",HTTP_GET,world)
        &&route("/bundle",HTTP_POST,post)&&route("/bundle",HTTP_GET,downloadPackage)
#elif defined(CYBER_PORTABLE_BANK)
        &&route("/bundle",HTTP_POST,post)&&route("/bundle/rollback",HTTP_POST,post)
#endif
        &&route("/motion",HTTP_GET,animation)&&route("/viewer",HTTP_GET,animation)
        &&route("/plate",HTTP_GET,animation)&&route("/sprites",HTTP_GET,animation)
#ifdef CYBERBOX_SPEAKER
#ifdef CYBERBOX_VOICE
        &&route("/voice",HTTP_GET,voiceRoute)&&route("/voice",HTTP_POST,voiceRoute)
        &&route("/tts",HTTP_GET,ttsRoute)&&route("/tts",HTTP_POST,ttsRoute)
        &&route("/addons",HTTP_GET,addons::http)&&route("/addons",HTTP_POST,addons::http)
        &&route("/plugins",HTTP_GET,serviceHttp)&&route("/plugins",HTTP_POST,serviceHttp)
        &&route("/calendar",HTTP_GET,calendarRoute)&&route("/calendar",HTTP_POST,calendarRoute)
        &&route("/radio",HTTP_GET,radioRoute)&&route("/radio",HTTP_POST,radioRoute)
#endif
        &&route("/sound",HTTP_POST,post)
        &&route("/mp3",HTTP_POST,post)
#endif
        &&route("/control",HTTP_POST,post)&&route("/network",HTTP_POST,configure);
    return online;
}
void status(){
    Serial.printf("Boot reason=%d uptime=%u minHeap=%u txQuarterDbm=%d rssi=%d\n",
        int(esp_reset_reason()),millis(),ESP.getMinFreeHeap(),int(WiFi.getTxPower()),int(WiFi.RSSI()));
    wifi_config_t cfg={};
    bool ok=lan::apActive&&esp_wifi_get_config(WIFI_IF_AP,&cfg)==ESP_OK;
    Serial.printf("Hotspot %s AP=%s URL=http://%s/ wpa2=%d matches=%d clients=%u reads=%u updates=%u internal=%u\n",
        online?(ok?"READY":"OFF"):"FAIL",lan::apName,ok?WiFi.softAPIP().toString().c_str():"-",
        (int)(ok&&cfg.ap.authmode==WIFI_AUTH_WPA2_PSK),ok&&!strcmp((char*)cfg.ap.password,lagoon_ap::password),
        ok?WiFi.softAPgetStationNum():0u,reads,updates,(unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
    Serial.printf("Network phase=%d LAN=%s mdns=%d assets=%d saved=%d pets=%d stack=%u\n",lan::current.phase,
        IPAddress(lan::current.ip).toString().c_str(),lan::mdns,themes::available(),saved,care::data.count,uxTaskGetStackHighWaterMark(nullptr));
}
} // namespace remote
