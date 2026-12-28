#pragma once
#include "widgets.h"
#include <sys/time.h>
#ifndef FISH_NO_WEATHER
#include <esp_http_client.h>
#if defined(FISH_C3)
#include <esp_heap_caps.h>
#endif
// Arduino exports another esp_crt_bundle.h with an application-supplied bundle.
// Use the ESP-IDF implementation and its bundled roots from libmbedtls.
extern "C" esp_err_t esp_crt_bundle_attach(void *conf);
#include <cJSON.h>

// 只有后台任务执行 DNS、TLS 和 JSON 解析。渲染任务每帧只检查队列和计时器。
namespace weather {
struct Query {uint32_t ticket;int lat,lon;};
struct Result {uint32_t ticket;int code,temp;};
struct Body {char text[1536];size_t used;bool overflow;};
static QueueHandle_t results;
#if defined(FISH_C3)
static Query pending;
static bool inFlight=false;
#else
static QueueHandle_t requests;
#endif
static uint32_t ticket=0,nextTry=0,measured=0;
static bool running=false,connected=false;

inline esp_err_t receive(esp_http_client_event_t *event){
    if(event->event_id==HTTP_EVENT_ON_DATA&&event->data_len>0){
        Body &body=*(Body*)event->user_data;
        size_t n=event->data_len;
        if(n>=sizeof(body.text)-body.used){body.overflow=true;return ESP_FAIL;}
        memcpy(body.text+body.used,event->data,n);body.used+=n;
    }
    return ESP_OK;
}
inline Result retrieve(Query q){
    Result value={q.ticket,-1,0};
    char url[168];
    snprintf(url,sizeof(url),"https://api.open-meteo.com/v1/forecast?latitude=%s%d.%02d&longitude=%s%d.%02d&current=temperature_2m,weather_code",
        q.lat<0?"-":"",abs(q.lat)/100,abs(q.lat)%100,q.lon<0?"-":"",abs(q.lon)/100,abs(q.lon)%100);
    Body body={};
    esp_http_client_config_t cfg={};
    cfg.url=url;cfg.crt_bundle_attach=esp_crt_bundle_attach;
    cfg.timeout_ms=8500;cfg.disable_auto_redirect=true;
    cfg.event_handler=receive;cfg.user_data=&body;
    auto http=esp_http_client_init(&cfg);
    if(!http)return value;
    esp_http_client_set_header(http,"Accept-Encoding","identity");
    auto err=esp_http_client_perform(http);
    int status=esp_http_client_get_status_code(http);
    bool ok=err==ESP_OK&&status==200;
    if(!ok&&Serial)Serial.printf("forecast request failed: %s HTTP %d\n",esp_err_to_name(err),status);
    esp_http_client_cleanup(http);
    if(!ok||body.overflow||!body.used)return value;
    cJSON *root=cJSON_Parse(body.text);
    if(root){
        auto current=cJSON_GetObjectItemCaseSensitive(root,"current");
        auto temp=cJSON_GetObjectItemCaseSensitive(current,"temperature_2m");
        auto code=cJSON_GetObjectItemCaseSensitive(current,"weather_code");
        if(cJSON_IsNumber(temp)&&temp->valuedouble>=-99&&temp->valuedouble<=99&&
           cJSON_IsNumber(code)&&code->valuedouble>=0&&code->valuedouble<=99&&code->valuedouble==code->valueint){
            value.temp=lround(temp->valuedouble);value.code=code->valueint;
        }
        cJSON_Delete(root);
    }
    return value;
}
#if defined(FISH_C3)
// 单核不长期占用 HTTPS 任务栈。内存紧张或 TLS 失败时保留缓存并延时重试。
inline bool roomForTls(size_t stack){
    constexpr auto caps=MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT;
    return heap_caps_get_free_size(caps)>=stack+44*1024&&heap_caps_get_largest_free_block(caps)>=17*1024;
}
inline void worker(void*){
    const uint32_t start=millis();
    const Query q=pending;
    Result r=roomForTls(0)?retrieve(q):Result{q.ticket,-1,0};
    if(Serial)Serial.printf("forecast ok=%d ms=%u spare=%u\n",r.code>=0,millis()-start,
                            uxTaskGetStackHighWaterMark(nullptr));
    xQueueOverwrite(results,&r);
    vTaskDelete(nullptr);
}
inline bool launch(Query q){
    constexpr size_t stack=12288;
    if(!results)results=xQueueCreate(1,sizeof(Result));
    if(!results||inFlight||!roomForTls(stack))return false;
    pending=q;
    inFlight=xTaskCreate(worker,"forecast",stack,nullptr,tskIDLE_PRIORITY,nullptr)==pdPASS;
    return inFlight;
}
#else
inline void worker(void*){
    Query q;
    for(;;)if(xQueueReceive(requests,&q,portMAX_DELAY)==pdTRUE){
        uint32_t start=millis();
        Result r=retrieve(q);xQueueOverwrite(results,&r);
        if(Serial)Serial.printf("forecast ok=%d ms=%u spare=%u\n",r.code>=0,millis()-start,
                                uxTaskGetStackHighWaterMark(nullptr));
    }
}
inline bool launch(bool dma){
    if(!requests)requests=xQueueCreate(1,sizeof(Query));
    if(!results)results=xQueueCreate(1,sizeof(Result));
    if(!requests||!results)return false;
    static bool started=false;
    // DMA 传送像素时核心 0 可以继续处理 TLS，避免占用渲染的时间。
    // 若退回轮询式传屏，沿用核心 1。两种情况下都与空闲任务同优先级。
    if(!started)started=xTaskCreatePinnedToCore(worker,"forecast",12288,nullptr,tskIDLE_PRIORITY,nullptr,dma?0:1)==pdPASS;
    return started;
}
#endif
} // namespace weather
#endif // FISH_NO_WEATHER

// 时钟和日期不依赖天气。两种构建沿用同一份组件位置和时区存档。
namespace weather {
static widgets::Config savedConfig=widgets::defaults;
inline void reset(){
#ifdef FISH_NO_WEATHER
    widgets::config.mask&=~(1u<<widgets::Weather);
    widgets::reading=widgets::Reading{};
#else
    ++ticket;running=false;nextTry=millis();widgets::reading=widgets::Reading{};
#if !defined(FISH_C3)
    if(requests)xQueueReset(requests);
#endif
#endif
}
#ifndef FISH_NO_WEATHER
inline void place(int lat,int lon,const char *name){
    auto &c=widgets::config;c.lat=lat;c.lon=lon;
    memset(c.place,0,sizeof(c.place));memcpy(c.place,name,strlen(name));reset();
}
#endif
inline bool clock(uint32_t utc,int offset){
    timeval tv={(time_t)utc,0};
    if(settimeofday(&tv,nullptr)!=0)return false;
    widgets::config.offset=offset;
    ascii::timeOfDay=widgets::localSeconds(utc);
    return true;
}
inline void tick(bool online,bool dma){
    using namespace widgets;
    static bool ntp=false;
    bool needsTime=config.mask!=0;
#if defined(CYBERBOX_S3) || defined(CYBERBOX_C3)
    needsTime=needsTime||quiet::plan.enabled;
#endif
#ifdef CYBERBOX_SPEAKER
    needsTime=needsTime||boxSound::alarms.enabled();
#endif
    if(needsTime && online && !ntp){
        configTime(0,0,"ntp.aliyun.com","time.cloudflare.com","pool.ntp.org");
        ntp=true;
    }
    time_t utc=time(nullptr);
    static time_t previous=0;
    if(utc>=1577836800 && utc!=previous){
        previous=utc;ascii::timeOfDay=localSeconds(utc);
    }
#ifndef FISH_NO_WEATHER
    uint32_t now=millis();
    if(online&&!connected)nextTry=now;
    connected=online;
    Result value;
    bool finished=results&&xQueueReceive(results,&value,0)==pdTRUE;
#if defined(FISH_C3)
    if(finished)inFlight=false;
#endif
    if(finished&&value.ticket==ticket){
        running=false;
        if(value.code>=0){
            reading.temp=value.temp;reading.code=value.code;
            reading.status=FRESH;measured=now;nextTry=now+1800000u;
        }else{
            reading.status=FAILED;nextTry=now+300000u;
        }
    }
    if(!on(Weather)){reading.status=OFF;return;}
    if(!config.place[0]){reading.status=NO_PLACE;return;}
    if(reading.code>=0){
        reading.age=(now-measured)/60000u;
        if(reading.age>=90){reading.code=-1;reading.age=-1;}
    }
    if(!online){reading.status=NO_NETWORK;return;}
    if(utc<1577836800){reading.status=WAIT_CLOCK;return;}
    if(running){reading.status=FETCHING;return;}
    if(int32_t(now-nextTry)<0)return;
#if defined(FISH_C3)
    // 修改地点时，等待旧请求退出才复用 pending。ticket 隔离过期结果。
    if(inFlight){reading.status=FETCHING;return;}
    Query q={++ticket,config.lat,config.lon};
    if(launch(q)){running=true;reading.status=FETCHING;}
#else
    Query q={++ticket,config.lat,config.lon};
    if(launch(dma)&&xQueueOverwrite(requests,&q)==pdTRUE){running=true;reading.status=FETCHING;}
#endif
    else {reading.status=FAILED;nextTry=now+300000u;}
#else
    (void)dma;
#endif
}
inline void load(Preferences &prefs){
    widgets::Config c;
    if(prefs.getBytesLength("widgets1")==sizeof(c)&&prefs.getBytes("widgets1",&c,sizeof(c))==sizeof(c)&&widgets::valid(c))
        widgets::config=c;
    reset();
    savedConfig=widgets::config;
}
inline bool save(Preferences &prefs){
    const auto &c=widgets::config;
    if(!memcmp(&c,&savedConfig,sizeof(c)))return true;
    if(!widgets::valid(c)||prefs.putBytes("widgets1",&c,sizeof(c))!=sizeof(c))return false;
    savedConfig=c;return true;
}
} // namespace weather
