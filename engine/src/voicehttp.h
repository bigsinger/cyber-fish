#pragma once
// 在 remote 命名空间内引入。与原有控制接口共享局域网来源和访问码检查。
static int voiceConfig(const char *data){
    using namespace boxVoice;
    if(strstr(data,"\\u0000"))return 400;
    std::unique_ptr<cJSON,decltype(&cJSON_Delete)> json(cJSON_ParseWithOpts(data,nullptr,1),cJSON_Delete);
    if(!cJSON_IsObject(json.get()))return 400;
    auto get=[&](const char *name){return cJSON_GetObjectItemCaseSensitive(json.get(),name);};
    for(auto k:{"enabled","official","wake","control","clearToken"})if(!cJSON_IsBool(get(k)))return 400;
    for(auto k:{"url","token","theme"})if(!cJSON_IsString(get(k)))return 400;
    auto seconds=get("idle");
    if(!cJSON_IsNumber(seconds)||seconds->valueint!=seconds->valuedouble||seconds->valueint<10||seconds->valueint>3600)return 400;
    const char *url=get("url")->valuestring,*token=get("token")->valuestring,*theme=get("theme")->valuestring;
    if(*url&&(!voicewire::validUrl(url)||strchr(url,'?')))return 400;
    if(strlen(theme)>=32||strspn(theme,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-")!=strlen(theme))return 400;
    if(!strncmp(token,"Bearer ",7))token+=7;
    if(*token&&(!voicewire::wire::ascii(token,256)||strncmp(url,"wss://",6)))return 400;
    Lock lock;
    if(active())return 409;
    Config v;
    v.idle=seconds->valueint;
    v.follow=cfg.follow;
    bool barge=cfg.barge();
    if(auto b=get("barge")){
        if(!cJSON_IsBool(b))return 400;
        barge=cJSON_IsTrue(b);
    }
    v.noBarge=!barge;
    if(auto f=get("follow")){
        if(!cJSON_IsNumber(f)||f->valueint!=f->valuedouble)return 400;
        int n=f->valueint;
        if(n!=0&&n!=3&&n!=6&&n!=10&&n!=15)return 400;
        v.follow=uint8_t(n);
    }
    if(get("say")&&!cJSON_IsBool(get("say")))return 400;
    v.say=get("say")?cJSON_IsTrue(get("say")):cfg.say;
    v.official=cJSON_IsTrue(get("official"));v.control=cJSON_IsTrue(get("control"));
    v.enabled=cJSON_IsTrue(get("enabled"));v.wake=cJSON_IsTrue(get("wake"));
    if(v.wake&&!voicewake::available())return 400;
    strcpy(v.theme,theme);strcpy(v.url,url);
    if(*token)strcpy(v.token,token);
    else if(!cJSON_IsTrue(get("clearToken"))&&!strcmp(cfg.url,url))strcpy(v.token,cfg.token);
    Preferences store;
    if(!store.begin("lagoon",false))return 503;
    bool ok=(!v.enabled||identity(store))&&(!memcmp(&cfg,&v,sizeof(v))||store.putBytes(key,&v,sizeof(v))==sizeof(v));
    store.end();
    if(!ok)return 503;
    cfg=v;
    configured.store(cfg.enabled);
    if(!v.enabled||!v.official){paired.store(false);code[0]=0;}
    cancel.store(true);dirty=true;issue.store("");stamp.store(millis());
    return 0;
}
static esp_err_t voiceHttp(httpd_req_t *r){
    namespace v=boxVoice;
    if(!v::guard||catalogBusy())return fail(r,"503 Service Unavailable","busy");
    if(!permitted(r))return fail(r,"401 Unauthorized","pin");
    if(r->method==HTTP_POST){
        if(!lan::localRequest(r))return fail(r,"403 Forbidden","local controls only");
        char *b=work->payload;
        if(!readBody(r,b,1220))return fail(r,"400 Bad Request","invalid");
        int rc=0;
        if(*b=='{')rc=voiceConfig(b);
        else if(!strcmp(b,"stop"))v::stop.store(true);
        else if(!strcmp(b,"abort"))v::interrupt();
        else if(!strcmp(b,"read")){if(!v::sample(true))rc=409;}
        else if(!strcmp(b,"sample")){if(!v::sample())rc=409;}
        else if(!strcmp(b,"start")||!strcmp(b,"test")||!strcmp(b,"pair")){
            if(!v::request(*b=='s'?v::Talk:*b=='p'?v::Pair:v::Check))rc=409;
        }else rc=400;
        memset(b,0,r->content_len);
        if(rc==503)return fail(r,"503 Service Unavailable","storage");
        if(rc==409)return fail(r,"409 Conflict","busy");
        if(rc)return fail(r,"400 Bad Request","invalid voice config");
    }
    Json j;
    {
        v::Lock lock;
        const auto &s=v::cfg;
        auto yes=[](bool flag){return flag?"true":"false";};
        static const char *names[]={"idle","test","connecting","listening","thinking","speaking"};
        unsigned phase=v::state.load();
        const char *status=phase?names[phase]:v::standby.load()?"standby":s.enabled?"idle":"off";
        j.append("{\"enabled\":%s,\"official\":%s,\"wake\":%s,\"control\":%s,\"idle\":%u,\"theme\":",
            yes(s.enabled),yes(s.official),yes(s.wake),yes(s.control),s.idle);
        j.string(s.theme);j.append(",\"say\":%s,\"url\":",yes(s.say));j.string(s.url);
        j.append(",\"hasToken\":%s,\"wakeAvailable\":%s,\"online\":%s,\"detecting\":%s,\"pairing\":%s,\"paired\":%s,\"code\":",
            yes(*s.token),yes(voicewake::available()),yes(v::online.load()),yes(v::detecting.load()),yes(v::pairing.load()),yes(v::paired.load()));
        j.string(v::code);
        j.append(",\"state\":\"%s\",\"level\":%u,\"peak\":%u,\"wakes\":%u,\"calls\":%u,\"sent\":%u,\"played\":%u,\"stack\":%u,\"error\":",
            status,v::level.load(),v::peak.load(),v::wakes.load(),v::calls.load(),v::tx.load(),v::rx.load(),v::minStack.load());
        j.string(v::issue.load());
        j.append(",\"follow\":%u,\"remaining\":%u,\"turns\":%u,\"reused\":%u",
            unsigned(s.follow),v::remaining(),v::turns.load(),v::reused.load());
        j.append(",\"recognized\":%u,\"switched\":%u",v::recognized.load(),v::switched.load());
        j.append(",\"barge\":%s,\"interruptions\":%u,\"bargeActive\":%s,\"bargeFrames\":%u,\"bargeHits\":%u,\"bargeErrors\":%u,\"bargeStack\":%u",
            yes(s.barge()),v::interruptions.load(),yes(voiceBarge::active.load()),voiceBarge::blocks.load(),
            voiceBarge::hits.load(),voiceBarge::failures.load(),voiceBarge::stack.load());
        j.append(",\"wakeBase\":%u,\"wakePlayback\":%u,\"echoLocks\":%u,\"echoShift\":%d,\"echoMatches\":%u,\"echoClips\":%u,\"echoGuards\":%u",
            voicewake::defaultScore.load(),voicewake::playScore.load(),voiceBarge::locks.load(),voiceBarge::adjustment.load(),
            voiceBarge::calibrations.load(),voiceBarge::clipped.load(),voiceBarge::protections.load());
        j.append(",\"bargeRawMax\":%u,\"bargeCleanMax\":%u",voiceBarge::rawMax.load(),voiceBarge::cleanMax.load());
        j.append(",\"bargeMs\":%u,\"decodeMaxUs\":%u,\"underruns\":%u",
            voiceBarge::elapsed.load(),voicewire::wire::maxDecodeUs.load(),voicewire::wire::underruns.load());
        j.append(",\"wireStack\":%u}",voicewire::wire::stackFree.load());
    }
    httpd_resp_set_type(r,"application/json");
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    return httpd_resp_send(r,j.buffer,j.n);
}
