#pragma once
#include "motion.h"
#include "packedart.h"
#include "viewerdata.h"
#include <lwip/tcp.h>
#ifdef CYBERBOX_S3
#include "boxdelta.h"
#endif

namespace live {
// 只有显示循环写最新帧。HTTP 线程复制后马上释放锁，慢客户端不会阻塞动画。
static SemaphoreHandle_t lock;
static motion::Sample *latest,*copy;
static size_t bytes;

#if defined(FISH_C3)
// 单一 HTTP 工作线程复用 JSON 缓冲区，位置副本和每次读取的 8 行底图不会同时使用。
inline bool begin(uint16_t *scratch){
    auto *p=static_cast<motion::Sample*>(calloc(1,sizeof(motion::Sample)));
#else
inline bool begin(){
#ifdef CYBERBOX_S3
    // 在 HTTP 的独立副本前预留响应头，避免每个姿态包拆成多次小写入。
    static_assert(boxdelta::headroom%alignof(motion::Sample)==0,"aligned motion buffer");
    auto *p=static_cast<motion::Sample*>(ps_calloc(1,2*sizeof(motion::Sample)+boxdelta::headroom));
#else
    auto *p=static_cast<motion::Sample*>(ps_calloc(2,sizeof(motion::Sample)));
#endif
#endif
    if(!p)return false;
    lock=xSemaphoreCreateMutex();
    if(!lock){free(p);return false;}
    latest=p;
#if defined(FISH_C3)
    copy=reinterpret_cast<motion::Sample*>(scratch);
#elif defined(CYBERBOX_S3)
    copy=reinterpret_cast<motion::Sample*>(reinterpret_cast<uint8_t*>(p+1)+boxdelta::headroom);
#else
    copy=p+1;
#endif
    return true;
}
inline void publish(){
    if(lock && xSemaphoreTake(lock,0)){
        bytes=motion::capture(*latest,millis());
        xSemaphoreGive(lock);
    }
}
inline const char* caching(httpd_req_t *r){
    char query[64],version[20];
    if(!lan::locked && httpd_req_get_url_query_str(r,query,sizeof(query))==ESP_OK &&
       httpd_query_key_value(query,"v",version,sizeof(version))==ESP_OK && !strcmp(version,build))
        return "private, max-age=604800, immutable";
    return "private, no-store";
}
inline void binary(httpd_req_t *r,bool asset=false){
    httpd_resp_set_type(r,"application/octet-stream");
    httpd_resp_set_hdr(r,"Cache-Control",asset?caching(r):"private, no-store");
}
inline esp_err_t pose(httpd_req_t *r){
    if(!lock || !xSemaphoreTake(lock,pdMS_TO_TICKS(100)))return httpd_resp_send_500(r);
    size_t n=bytes;
    memcpy(copy,latest,n);
    xSemaphoreGive(lock);
    if(!n)return httpd_resp_send_500(r);
#ifdef CYBERBOX_S3
    return boxdelta::reply(r,reinterpret_cast<uint16_t*>(copy),n);
#else
    binary(r);
    return httpd_resp_send(r,(const char*)copy,n);
#endif
}
inline esp_err_t plate(httpd_req_t *r){
    char query[64],index[4];
    if(httpd_req_get_url_query_str(r,query,sizeof(query))!=ESP_OK ||
       httpd_query_key_value(query,"id",index,sizeof(index))!=ESP_OK ||
       !isdigit((unsigned char)index[0]))return httpd_resp_send_404(r);
    char *end;
    long id=strtol(index,&end,10);
    if(*end||id<0||id>=pond::sceneCount||pond::isAscii(id)||
       (!pond::extrasReady&&id>=pond::valley))return httpd_resp_send_404(r);
#if defined(FISH_C3)
    if(!pond::supportsScene(id))return httpd_resp_send_404(r);
    if(!copy)return httpd_resp_send_500(r);
    binary(r,true);
    char option[4];
    bool thumb=httpd_query_key_value(query,"thumb",option,sizeof(option))==ESP_OK&&!strcmp(option,"1");
    auto *stripe=reinterpret_cast<uint16_t*>(copy);
    for(int y=0;y<H;y+=8){
        if(!pond::readRows(id,y,8,stripe))return ESP_FAIL;
        // 旧浏览器的布置页只取 60 × 60，不传九张整幅底图。
        int pixels=0;
        if(thumb){
            for(int row=2;row<8;row+=4)
                for(int x=2;x<W;x+=4)stripe[pixels++]=stripe[row*W+x];
        }else pixels=W*8;
        if(httpd_resp_send_chunk(r,(const char*)stripe,pixels*2)!=ESP_OK)return ESP_FAIL;
    }
    return httpd_resp_send_chunk(r,nullptr,0);
#else
    if(pond::retiredScene(id))return httpd_resp_send_404(r);
    binary(r,true);
    // 仅访问上电后不再写入的只读资源，不能借用正在翻页的屏幕缓存。
    constexpr int n=W*H;
    auto *buffer=(uint16_t*)ps_malloc(n*2);
    if(!buffer)return httpd_resp_send_500(r);
    if(!pond::readPlate(id,buffer))cyber::backdrop(buffer);
    auto result=httpd_resp_send(r,(const char*)buffer,n*2);
    free(buffer);
    return result;
#endif
}
inline esp_err_t serve(httpd_req_t *r){
    if(!strncmp(r->uri,"/plate?",7))return plate(r);
    if(!strcmp(r->uri,"/motion"))return pose(r);
#ifndef CYBER_FISH_ABI
    if(!strcmp(r->uri,"/viewer")||!strncmp(r->uri,"/viewer?",8)){
        httpd_resp_set_type(r,"application/wasm");
        httpd_resp_set_hdr(r,"Content-Encoding","gzip");
        httpd_resp_set_hdr(r,"Cache-Control",caching(r));
        return httpd_resp_send(r,(const char*)module,sizeof(module));
    }
#endif
    if(strcmp(r->uri,"/sprites")&&strncmp(r->uri,"/sprites?",9))return httpd_resp_send_404(r);
    binary(r,true);
#if defined(FISH_C3)
    return httpd_resp_send(r,(const char*)packedArt::bytes,packedArt::baseBytes+packedArt::extraBytes);
#else
    httpd_resp_set_hdr(r,"Content-Encoding","gzip");
    return httpd_resp_send(r,(const char*)packedArt::gzip,sizeof(packedArt::gzip));
#endif
}
} // namespace live
