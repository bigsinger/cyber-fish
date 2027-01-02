#pragma once
// 以下路由由同一个 ESP HTTP 任务串行操作。XIP 的入口只在校验、映射并启动后调用。
static esp_err_t ttsRoute(httpd_req_t *r){
    using namespace speechBridge;
    if(!permitted(r))return fail(r,"401 Unauthorized","pin");
    if(!available())return fail(r,"409 Conflict","tts inactive");
    if(r->method==HTTP_POST){
        if(!lan::localRequest(r))return fail(r,"403 Forbidden","local controls only");
        if(mail==2)return fail(r,"503 Service Unavailable","busy");
        mail=0;
        if(!readBody(r,inbox,sizeof inbox)||(strcmp(inbox,"stop")&&
            (strncmp(inbox,"say\n",4)||!inbox[4]||strchr(inbox+4,'\n'))))
            return fail(r,"400 Bad Request","text");
        mail=2;
        for(unsigned i=0;i<180&&mail==2;i++)vTaskDelay(pdMS_TO_TICKS(10));
        if(mail!=3||reply.load()!=1)return fail(r,"409 Conflict","busy");
    }
    Json j;
    j.append("{\"phase\":%u,\"result\":%d,\"ms\":%u,\"samples\":%u,\"peak\":%u,\"runs\":%u}",
        metric(0),poll(),metric(1),metric(2),metric(3),metric(4));
    httpd_resp_set_type(r,"application/json");httpd_resp_set_hdr(r,"Cache-Control","no-store");
    return httpd_resp_send(r,j.buffer,j.n);
}
#include "asrmodelhttp.h"
static esp_err_t asrRoute(httpd_req_t *r){
    if(!services::voice())return fail(r,"409 Conflict","asr inactive");
    services::meter::Scope route(0);
    return voiceHttp(r);
}
static esp_err_t radioRoute(httpd_req_t *r){
    if(!services::radio())return fail(r,"409 Conflict","radio inactive");
    services::meter::Scope route(1);
    return boxRadio::http(r);
}
static esp_err_t calendarRoute(httpd_req_t *r){
    if(!services::dates())return fail(r,"409 Conflict","calendar inactive");
    services::meter::Scope route(2);
    return boxCalendar::http(r);
}
static esp_err_t serviceHttp(httpd_req_t *r){
    using namespace services;
    if(!permitted(r))return fail(r,"401 Unauthorized","pin");
    if(catalogBusy()||change.load())return fail(r,"503 Service Unavailable","busy");
    httpd_resp_set_type(r,"application/json");
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    if(r->method==HTTP_GET){
        Json j;
        size_t freeSlots=0;
        for(unsigned i=0;i<servicebank::slots;i++)if(!bank.installed(i))freeSlots+=servicebank::capacity(i);
        j.append("{\"abi\":1,\"free\":%u,\"mapError\":%u,\"heap\":%u,\"psram\":%u,\"items\":[",
            unsigned(freeSlots),mapError,ESP.getFreeHeap(),ESP.getFreePsram());
        for(unsigned i=0;i<servicebank::slots;i++){
            auto version=bank.version(i);
            const bool live=enabled(i);
            const bool draining=!live&&(tasks[i].load()||(!i&&closing.load())||
                (i==1&&available&&bank.installed(i)&&!boxRadio::idle()));
            j.append("%s{\"id\":\"%s\",\"name\":\"%s\",\"installed\":%s,\"running\":%s,\"auto\":%s,"
                     "\"bytes\":%u,\"capacity\":%u,\"version\":\"%u.%u.%u\",\"ticks\":%u,\"tickUs\":%u,\"workers\":%u,\"draining\":%s,\"error\":\"%s\"",
                i?",":"",ids[i],names[i],bank.installed(i)?"true":"false",
                live?"true":"false",bank.autostart(i)?"true":"false",bank.size(i),servicebank::capacity(i),
                version>>16,(version>>8)&255,version&255,
                services::activity[i].ticks.load(),services::activity[i].elapsed.load(),tasks[i].load(),
                draining?"true":"false",
                !available?"插件区不可用，请检查固件和分区":(!bank.installed(i)&&bank.size(i))?"插件校验未通过，请重新安装匹配的 ZIP":"");
            meter::append(j,i,live||draining);
            j.append("}");
        }
        j.append("]}");
        return httpd_resp_send(r,j.buffer,j.n);
    }
    if(!lan::localRequest(r))return fail(r,"403 Forbidden","local controls only");
    if(!available||!hasNvs)return fail(r,"503 Service Unavailable","storage");
    // HTTP 串行执行。先让主循环解除所有入口，等待录音、网络和 I²S 收尾。
    auto switchTo=[](unsigned id,bool run){
        if(enabled(id)!=run){
            change.store((run?1:-1)*(int(id)+1));
            for(unsigned i=0;i<240&&change.load();i++)vTaskDelay(pdMS_TO_TICKS(10));
            if(change.load()||enabled(id)!=run)return false;
        }
        if(run)return true;
        for(unsigned i=0;i<950;i++){
            if(!tasks[id].load()&&(id>=2||(id?!bank.installed(id)||boxRadio::idle():!closing.load())))return true;
            vTaskDelay(pdMS_TO_TICKS(10));
        }
        return false;
    };
    char query[32]={};
    if(httpd_req_get_url_query_len(r)){
        if(httpd_req_get_url_query_str(r,query,sizeof query)!=ESP_OK||
           strncmp(query,"id=",3))return fail(r,"400 Bad Request","id");
        unsigned id=lookup(query+3);
        if(id>=servicebank::slots)return fail(r,"400 Bad Request","id");
        servicebank::Upload upload;
        if(r->content_len>servicebank::capacity(id)+servicebank::zipOverhead||
           !upload.begin(bank,id,r->content_len))return fail(r,"400 Bad Request","size");
        unsigned n=r->content_len;
        bool valid=true;
        while(n){
            int k=httpd_req_recv(r,work->payload,n>4096?4096:n);
            if(k<=0){upload.abort();return ESP_FAIL;}
            if(valid)valid=upload.feed(work->payload,k);
            n-=k;
        }
        bool installed=bank.installed(id),was=enabled(id);
        if(!valid){upload.abort();return fail(r,"400 Bad Request","插件类型、签名、引擎版本或数据不匹配");}
        if(!switchTo(id,false)){upload.abort();return fail(r,"409 Conflict","服务仍在退出，请稍后重试");}
        if(!upload.finish()){
            if(was)switchTo(id,true);
            return fail(r,"400 Bad Request","插件类型、签名、引擎版本或数据不匹配");
        }
        if(!bank.apply(id))return fail(r,"409 Conflict","激活校验失败，已停用。请重启后重试");
        if((was||!installed)&&!switchTo(id,true))return fail(r,"409 Conflict","已安装，当前资源紧张，请稍后启动");
    }else{
        char cmd[32];
        if(!readBody(r,cmd,sizeof cmd))return fail(r,"400 Bad Request","id");
        char *op=strchr(cmd,'\n');
        if(!op)return fail(r,"400 Bad Request","id");
        *op++=0;
        unsigned id=lookup(cmd);
        if(id>=servicebank::slots)return fail(r,"400 Bad Request","id");
        if(!strcmp(op,"remove\n0")){
            if(!bank.size(id))return httpd_resp_sendstr(r,"{\"ok\":true,\"reboot\":false}");
            if(!switchTo(id,false))return fail(r,"409 Conflict","服务仍在退出，请稍后重试");
            if(!bank.detach(id))return fail(r,"409 Conflict","remove");
        }else if(!mapped[id]||!bank.installed(id))return fail(r,"409 Conflict","missing");
        else if(!strcmp(op,"auto\n0")||!strcmp(op,"auto\n1")){
            if(!bank.setAuto(id,op[5]=='1'))return fail(r,"409 Conflict","auto");
        }else if(!strcmp(op,"start\n0")||!strcmp(op,"stop\n0")){
            bool run=op[2]=='a';
            if(!switchTo(id,run))return fail(r,"409 Conflict","服务忙，请稍后重试");
        }else return fail(r,"400 Bad Request","op");
    }
    return httpd_resp_sendstr(r,"{\"ok\":true,\"reboot\":false}");
}
