#pragma once
// 官方服务发现只负责取得当前设备的语音通道或配对码。这里没有激活、升级、
// 跳转、外部文件下载、凭据持久化与音频上传路径。由独立的语音任务调用。
#include <esp_http_client.h>
#include "voicewire.h"

namespace voicediscovery {
struct Result {
    char url[241];
    char token[321];
    char code[20];
};
static const char *lastError="";
static const char *error() { return lastError; }
namespace discovery {
static bool fail(const char *msg) {
    lastError=msg;
    return false;
}
static bool endpoint(const char *url) {
    voicewire::wire::Endpoint ep;
    return ep.parse(url) && ep.tls && ep.port==443 && !strcmp(ep.host,"api.tenclass.net")
        && !strchr(ep.path,'?');
}
static bool unpack(const char *json,Result &out) {
    using voicewire::wire::Session;
    cJSON *root=cJSON_ParseWithOpts(json,nullptr,1);
    if (!cJSON_IsObject(root)) {
        cJSON_Delete(root);
        return fail("小智官方配置格式异常");
    }
    auto *activation=cJSON_GetObjectItemCaseSensitive(root,"activation");
    const char *code=Session::stringField(activation,"code");
    if (*code && strlen(code)<sizeof(out.code) && strspn(code,"0123456789")==strlen(code))
        strcpy(out.code,code);
    auto *ws=cJSON_GetObjectItemCaseSensitive(root,"websocket");
    const char *url=Session::stringField(ws,"url");
    const char *token=Session::stringField(ws,"token");
    if (!strncmp(token,"Bearer ",7)) token+=7;
    auto *v=cJSON_GetObjectItemCaseSensitive(ws,"version");
    bool v1=!v || cJSON_IsNull(v) || (cJSON_IsNumber(v) && v->valuedouble==1)
        || (cJSON_IsString(v) && (!*v->valuestring || !strcmp(v->valuestring,"1")));
    if (v1 && endpoint(url) && voicewire::wire::ascii(token,sizeof(out.token)-1)) {
        strcpy(out.url,url);
        strcpy(out.token,token);
    }
    cJSON_Delete(root);
    if (*out.code || *out.url) return true;
    return fail(v1?"未取得可信的小智官方语音地址":"小智官方未提供 WebSocket v1");
}
static bool request(esp_http_client_handle_t client,const char *mac,const char *uuid,
                    char *reply,int capacity) {
    char body[576];
    int size=snprintf(body,sizeof(body),
        "{\"version\":2,\"chip_model_name\":\"esp32s3\",\"mac_address\":\"%s\",\"uuid\":\"%s\","
        "\"flash_size\":%u,\"psram_size\":%u,"
        "\"application\":{\"name\":\"CyberBox\",\"version\":\"3.6.0\",\"idf_version\":\"v4.4.7\"},"
        "\"board\":{\"type\":\"xingzhi-cube-1.54tft-wifi\",\"name\":\"xingzhi-cube-1.54tft-wifi\"}}",
        mac,uuid,unsigned(ESP.getFlashChipSize()),unsigned(ESP.getPsramSize()));
    if (size<=0 || size>=int(sizeof(body))
        || esp_http_client_set_header(client,"Content-Type","application/json")!=ESP_OK
        || esp_http_client_set_header(client,"Activation-Version","1")!=ESP_OK
        || esp_http_client_set_header(client,"Device-Id",mac)!=ESP_OK
        || esp_http_client_set_header(client,"Client-Id",uuid)!=ESP_OK)
        return fail("小智官方请求参数有误");
    // 手动收发一次。显式拒绝非 200 响应，不把任何设备信息转给重定向地址。
    if (esp_http_client_open(client,size)!=ESP_OK) return fail("小智官方 HTTPS 失败，请检查联网、时间和证书");
    if (esp_http_client_write(client,body,size)!=size) return fail("小智官方配置请求失败");
    int expected=esp_http_client_fetch_headers(client);
    if (expected<0 || esp_http_client_get_status_code(client)!=200)
        return fail("小智官方服务未接受配置请求");
    if (expected>=capacity) return fail("小智官方配置过长");
    int n=esp_http_client_read(client,reply,capacity-1);
    if (n<=0 || (expected && n!=expected) || !esp_http_client_is_complete_data_received(client))
        return fail("小智官方配置响应不完整");
    reply[n]=0;
    return true;
}
} // namespace discovery

static bool fetch(const char *uuid,Result &out) {
    using namespace discovery;
    out={};
    lastError="";
    if (!uuid || !*uuid || !voicewire::wire::ident(uuid,64)) return fail("语音客户端编号无效");
    uint8_t addr[6];
    if (esp_read_mac(addr,ESP_MAC_WIFI_STA)!=ESP_OK) return fail("读取本机标识失败");
    char mac[18];
    snprintf(mac,sizeof(mac),"%02x:%02x:%02x:%02x:%02x:%02x",addr[0],addr[1],addr[2],addr[3],addr[4],addr[5]);
    esp_http_client_config_t cfg={};
    cfg.url="https://api.tenclass.net/xiaozhi/ota/";
    cfg.method=HTTP_METHOD_POST;
    cfg.transport_type=HTTP_TRANSPORT_OVER_SSL;
    cfg.crt_bundle_attach=esp_crt_bundle_attach;
    cfg.user_agent="xingzhi-cube-1.54tft-wifi/3.6.0";
    cfg.timeout_ms=6500;
    cfg.disable_auto_redirect=true;
    cfg.max_authorization_retries=-1;
    constexpr int limit=8193;
    char *reply=(char*)heap_caps_malloc(limit,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if (!reply) return fail("语音配置缓冲区不足");
#ifdef CYBERBOX_PLUGIN_METER
    services::meter::Charge replyMemory(0,0,limit);
#endif
    auto client=esp_http_client_init(&cfg);
    bool ok=client?request(client,mac,uuid,reply,limit):fail("语音 HTTPS 内存不足");
    if (client) esp_http_client_cleanup(client);
    if (ok) ok=unpack(reply,out);
    memset(reply,0,limit);
    heap_caps_free(reply);
    return ok;
}
} // namespace voicediscovery
