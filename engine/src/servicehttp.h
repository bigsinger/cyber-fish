#pragma once
// 以下路由由同一个 ESP HTTP 任务串行操作。XIP 的入口只在校验、映射并启动后调用。
static esp_err_t voiceRoute(httpd_req_t *r){
    if(!services::voice())return fail(r,"409 Conflict","voice inactive");
    return voiceHttp(r);
}
static esp_err_t radioRoute(httpd_req_t *r){
    if(!services::radio())return fail(r,"409 Conflict","radio inactive");
    return boxRadio::http(r);
}
static esp_err_t serviceHttp(httpd_req_t *r){
    using namespace services;
    if(!permitted(r))return fail(r,"401 Unauthorized","pin");
    if(catalogBusy()||change.load()||restartAt.load())return fail(r,"503 Service Unavailable","busy");
    httpd_resp_set_type(r,"application/json");
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    if(r->method==HTTP_GET){
        Json j;
        size_t freeSlots=0;
        for(unsigned i=0;i<2;i++)if(!bank.installed(i))freeSlots+=servicebank::capacity(i);
        j.append("{\"abi\":1,\"free\":%u,\"mapError\":%u,\"heap\":%u,\"psram\":%u,\"items\":[",
            unsigned(freeSlots),mapError,ESP.getFreeHeap(),ESP.getFreePsram());
        for(unsigned i=0;i<2;i++){
            auto version=bank.version(i);
            j.append("%s{\"id\":\"%s\",\"name\":\"%s\",\"installed\":%s,\"running\":%s,\"auto\":%s,"
                     "\"bytes\":%u,\"capacity\":%u,\"version\":\"%u.%u.%u\",\"error\":\"%s\"}",
                i?",":"",i?"radio":"voice",i?"网络电台":"智能语音",bank.installed(i)?"true":"false",
                enabled(i)?"true":"false",bank.autostart(i)?"true":"false",bank.size(i),servicebank::capacity(i),
                version>>16,(version>>8)&255,version&255,
                !available?"插件区不可用，请检查固件和分区":(!bank.installed(i)&&bank.size(i))?"插件校验未通过，请重新安装匹配的 ZIP":"");
        }
        j.append("]}");
        return httpd_resp_send(r,j.buffer,j.n);
    }
    if(!lan::localRequest(r))return fail(r,"403 Forbidden","local controls only");
    if(!available||!hasNvs)return fail(r,"503 Service Unavailable","storage");
    bool reboot=false;
    char query[32]={};
    if(httpd_req_get_url_query_len(r)){
        if(httpd_req_get_url_query_str(r,query,sizeof query)!=ESP_OK||
           (strcmp(query,"id=voice")&&strcmp(query,"id=radio")))return fail(r,"400 Bad Request","id");
        unsigned id=query[3]=='r';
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
        if(!valid||!upload.finish())return fail(r,"400 Bad Request","插件类型、签名、引擎版本或数据不匹配");
        reboot=true;
    }else{
        char cmd[32];
        if(!readBody(r,cmd,sizeof cmd)||(strncmp(cmd,"voice\n",6)&&strncmp(cmd,"radio\n",6)))
            return fail(r,"400 Bad Request","id");
        unsigned id=cmd[0]=='r';
        const char *op=cmd+6;
        if(!strcmp(op,"remove\n0")){
            if(!bank.size(id))return httpd_resp_sendstr(r,"{\"ok\":true,\"reboot\":false}");
            if(!bank.remove(id,true))return fail(r,"409 Conflict","remove");
            reboot=true;
        }else if(!mapped[id])return fail(r,"409 Conflict","missing");
        else if(!strcmp(op,"auto\n0")||!strcmp(op,"auto\n1")){
            if(!bank.setAuto(id,op[5]=='1'))return fail(r,"409 Conflict","auto");
        }else if(!strcmp(op,"start\n0")||!strcmp(op,"stop\n0")){
            bool run=op[2]=='a';
            change.store((run?1:-1)*(int(id)+1));
            for(unsigned i=0;i<200&&change.load();i++)vTaskDelay(pdMS_TO_TICKS(10));
            if(change.load()||enabled(id)!=run)return fail(r,"409 Conflict","服务忙，请稍后重试");
        }else return fail(r,"400 Bad Request","op");
    }
    if(reboot)restartAt.store((millis()+900)|1);
    return httpd_resp_sendstr(r,reboot?"{\"ok\":true,\"reboot\":true}":"{\"ok\":true,\"reboot\":false}");
}
