#pragma once
// 单元测试不发网络请求。约定 IPv4 值使用 S3 的字节序。
struct WifiFixture {
    uint32_t gatewayIP(){return 0x0101a8c0u;}
    uint32_t localIP(){return 0x2001a8c0u;}
    uint32_t subnetMask(){return 0x00ffffffu;}
};
static WifiFixture WiFi;
using esp_ping_handle_t=int*;
static int pingTag,pingOpen,pingStarts;
static bool pingDenied;
struct esp_ping_config_t {
    uint32_t count,interval_ms,timeout_ms,data_size,ttl,task_prio,task_stack_size,target_addr;
};
struct esp_ping_callbacks_t {};
#define ESP_PING_DEFAULT_CONFIG() {}
constexpr int ESP_PING_COUNT_INFINITE=0,ESP_PING_PROF_REQUEST=1,ESP_PING_PROF_REPLY=2;
inline void ip_addr_set_ip4_u32(uint32_t *addr,uint32_t gw){*addr=gw;}
inline int esp_ping_new_session(const esp_ping_config_t *c,esp_ping_callbacks_t*,esp_ping_handle_t *out){
    assert(c->target_addr==WiFi.gatewayIP()&&c->interval_ms>=125&&c->ttl==1&&c->data_size<=8);
    assert(c->timeout_ms<c->interval_ms&&!pingOpen);
    if(pingDenied)return 19;
    ++pingOpen;*out=&pingTag;return 0;
}
inline int esp_ping_start(esp_ping_handle_t h){assert(h&&pingOpen);++pingStarts;return 0;}
inline int esp_ping_stop(esp_ping_handle_t h){assert(h&&pingOpen);return 0;}
inline int esp_ping_delete_session(esp_ping_handle_t h){assert(h&&pingOpen==1);--pingOpen;return 0;}
inline int esp_ping_get_profile(esp_ping_handle_t,int,void *out,unsigned){*(uint32_t*)out=3;return 0;}
