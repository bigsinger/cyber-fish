#pragma once
// 桌面离线回归专用的 IDF Wi-Fi 子集。无网络和设备访问。
#include <stdint.h>
#include <string.h>
#ifndef CONFIG_ESP32_WIFI_CSI_ENABLED
#define CONFIG_ESP32_WIFI_CSI_ENABLED 1
#endif
constexpr int ESP_OK=0;
struct wifi_ap_record_t { uint8_t bssid[6]={2,3,4,5,6,7}; int8_t rssi=-51; uint8_t primary=6; };
struct wifi_csi_info_t {
    struct { unsigned channel=6,rx_state=0,cwb=0,secondary_channel=0; } rx_ctrl;
    uint8_t mac[6]={2,3,4,5,6,7};
    int8_t *buf=nullptr;
    uint16_t len=128;
};
struct wifi_csi_config_t {
    bool lltf_en,channel_filter_en,ltf_merge_en;
};
using Rx=void(*)(void*,wifi_csi_info_t*);
static Rx callback=nullptr;
static void *mockCookie=nullptr;
static bool csiEnabled=false,missingAP=false,failCsi=false;
static wifi_ap_record_t fake;
inline int esp_wifi_sta_get_ap_info(wifi_ap_record_t *p){*p=fake;return missingAP?1:0;}
inline int esp_wifi_set_csi_config(const wifi_csi_config_t *s){return s->lltf_en?0:1;}
inline int esp_wifi_set_csi_rx_cb(Rx cb,void *arg){callback=cb;mockCookie=arg;return ESP_OK;}
inline int esp_wifi_set_csi(bool value){csiEnabled=value&&!failCsi;return (value&&failCsi)?1:0;}
