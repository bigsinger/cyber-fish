#pragma once
static esp_err_t modelRoute(httpd_req_t *r){
    if(!permitted(r))return fail(r,"401 Unauthorized","pin");
    using namespace asrModel;
    if(r->method==HTTP_POST){
        if(!lan::localRequest(r))return fail(r,"403 Forbidden","local controls only");
        if(services::voice()||services::closing.load()||services::tasks[0].load())
            return fail(r,"409 Conflict","asr model busy");
        if(!area)return fail(r,"503 Service Unavailable","缺少模型分区，请使用新版刷机工具");
        if(r->content_len==6){
            char cmd[7];
            if(!readBody(r,cmd,sizeof cmd)||strcmp(cmd,"remove"))return fail(r,"400 Bad Request","op");
            if(!asrModel::replace(nullptr))return fail(r,"500 Internal Server Error","清除模型失败");
        }else{
            if(r->content_len!=packageBytes)return fail(r,"422 Unprocessable Entity","请选择配套 mn5q8-cn.zip");
            uint8_t *zip=(uint8_t*)ps_malloc(packageBytes);
            if(!zip)return fail(r,"503 Service Unavailable","请先停止占用内存的服务");
            for(unsigned pos=0;pos<packageBytes;){
                int n=httpd_req_recv(r,(char*)zip+pos,packageBytes-pos>4096?4096:packageBytes-pos);
                if(n<=0){free(zip);return ESP_FAIL;}
                pos+=n;
            }
            if(!asrModel::valid(zip)){free(zip);return fail(r,"422 Unprocessable Entity","模型版本不匹配或文件损坏");}
            bool ok=asrModel::replace(zip);free(zip);
            if(!ok)return fail(r,"500 Internal Server Error","写入或映射模型失败，请重新安装");
        }
    }
    char reply[200];
    snprintf(reply,sizeof reply,"{\"installed\":%s,\"bytes\":%u,\"limit\":%u,\"name\":\"MultiNet 5 Q8 · 中文\",\"version\":\"1.0.0\"}",
        asrModel::available()?"true":"false",asrModel::available()?packageBytes:0,packageBytes);
    httpd_resp_set_type(r,"application/json");httpd_resp_set_hdr(r,"Cache-Control","no-store");
    return httpd_resp_sendstr(r,reply);
}
