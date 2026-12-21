#pragma once
#include "motion.h"
#include "packedart.h"
#include "viewerdata.h"
#include <lwip/tcp.h>

namespace live {
// 只有显示循环写最新帧。HTTP 线程复制后马上释放锁，慢客户端不会阻塞动画。
static SemaphoreHandle_t lock;
static motion::Sample *latest,*copy;
static size_t bytes;

inline bool begin(){
    auto *p=static_cast<motion::Sample*>(ps_calloc(2,sizeof(motion::Sample)));
    if(!p)return false;
    lock=xSemaphoreCreateMutex();
    if(!lock){free(p);return false;}
    latest=p;copy=p+1;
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
    binary(r);
    return httpd_resp_send(r,(const char*)copy,n);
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
    binary(r,true);
    // 仅访问上电后不再写入的只读资源，不能借用正在翻页的屏幕缓存。
    constexpr int n=W*H;
    if(id<25)return httpd_resp_send(r,(const char*)pond::background(id),n*2);
    auto *buffer=(uint16_t*)ps_malloc(n*2);
    if(!buffer)return httpd_resp_send_500(r);
    for(int i=0;i<n;i++)buffer[i]=pond::backdropAt(id,nullptr,i);
    auto result=httpd_resp_send(r,(const char*)buffer,n*2);
    free(buffer);
    return result;
}
inline esp_err_t serve(httpd_req_t *r){
    if(!strncmp(r->uri,"/plate?",7))return plate(r);
    if(!strcmp(r->uri,"/motion"))return pose(r);
    if(!strcmp(r->uri,"/viewer")||!strncmp(r->uri,"/viewer?",8)){
        httpd_resp_set_type(r,"application/wasm");
        httpd_resp_set_hdr(r,"Content-Encoding","gzip");
        httpd_resp_set_hdr(r,"Cache-Control",caching(r));
        return httpd_resp_send(r,(const char*)module,sizeof(module));
    }
    if(strcmp(r->uri,"/sprites")&&strncmp(r->uri,"/sprites?",9))return httpd_resp_send_404(r);
    binary(r,true);
    httpd_resp_set_hdr(r,"Content-Encoding","gzip");
    return httpd_resp_send(r,(const char*)packedArt::gzip,sizeof(packedArt::gzip));
}
} // namespace live
