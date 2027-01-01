#pragma once
// 只允许使用当前 STA 上同子网的默认网关。不接受外部地址，不启动混杂模式。
// 协议收发和短超时由 IDF 的低优先级线程处理，不注册指向插件的异步回调。
#if CONFIG_ESP32_WIFI_CSI_ENABLED
#include <ping/ping_sock.h>
namespace boxPresence {
struct Support {
    static constexpr unsigned probeStack=3072;
    esp_ping_handle_t session=nullptr;
    uint32_t next=0,since=0,gw=0,requests=0,replies=0;
    int error=0;
    unsigned ample=0;
    bool cooldown=false;
    static bool allowed(uint32_t local,uint32_t mask,uint32_t gateway){
        // Arduino IPv4 按网络字节序存储，S3 上首字节在低位。
        unsigned first=gateway&255;
        return local&&mask&&gateway!=local&&first&&first!=127&&first<224&&
            !((gateway^local)&mask)&&(gateway&~mask)&&(gateway&~mask)!=~mask;
    }
    void stop(uint32_t now,uint32_t delay=1800){
        if(session){
            esp_ping_stop(session);
            esp_ping_delete_session(session);
#ifdef CYBERBOX_PLUGIN_METER
            services::meter::ram(3,-int(probeStack));
#endif
            session=nullptr;cooldown=true;next=now+delay;
        }
        ample=0;
    }
    void poll(uint32_t now,unsigned hz10,unsigned age){
        if(session){
            esp_ping_get_profile(session,ESP_PING_PROF_REQUEST,&requests,sizeof(requests));
            esp_ping_get_profile(session,ESP_PING_PROF_REPLY,&replies,sizeof(replies));
            if(hz10>=95&&age<320)++ample;else ample=0;
            // 已有足量业务帧时停止补样，留下滞回区，避免频繁申请线程。
            if(ample>=20){stop(now);return;}
            // 网关禁 ICMP 或驱动持续收不到有效帧时不空转，等一段时间再试。
            if(now-since>14000&&age>=6000){stop(now,30000);return;}
            if(uint32_t(WiFi.gatewayIP())!=gw)stop(now);
            return;
        }
        if(cooldown&&int32_t(now-next)<0)return;
        cooldown=false;
        if(hz10>=50&&age<430)return;
        next=now+10000;cooldown=true;
        gw=uint32_t(WiFi.gatewayIP());
        if(!allowed(uint32_t(WiFi.localIP()),uint32_t(WiFi.subnetMask()),gw))return;
        esp_ping_config_t cfg=ESP_PING_DEFAULT_CONFIG();
        cfg.count=ESP_PING_COUNT_INFINITE;cfg.data_size=4;cfg.interval_ms=150;
        cfg.timeout_ms=90;cfg.ttl=1;cfg.task_prio=1;cfg.task_stack_size=probeStack;
        ip_addr_set_ip4_u32(&cfg.target_addr,gw);
        esp_ping_callbacks_t cb={};
        esp_ping_handle_t candidate=nullptr;
        error=esp_ping_new_session(&cfg,&cb,&candidate);
        if(error!=ESP_OK)return;
#ifdef CYBERBOX_PLUGIN_METER
        services::meter::ram(3,probeStack);
#endif
        session=candidate;requests=replies=0;since=now;
        error=esp_ping_start(session);
        if(error!=ESP_OK)stop(now,10000);
    }
};
}
#endif
