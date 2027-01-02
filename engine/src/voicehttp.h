#pragma once
// 在 remote 命名空间内引入。与原有控制接口共享局域网来源和访问码检查。
static int voiceConfig(const char *data){
    namespace v=boxVoice;
    if(strstr(data,"\\u0000"))return 400;
    std::unique_ptr<cJSON,decltype(&cJSON_Delete)> json(cJSON_ParseWithOpts(data,nullptr,1),cJSON_Delete);
    if(!cJSON_IsObject(json.get()))return 400;
    auto get=[&](const char *name){return cJSON_GetObjectItemCaseSensitive(json.get(),name);};
    for(auto k:{"enabled","wake","control","barge"})if(!cJSON_IsBool(get(k)))return 400;
    if(!cJSON_IsString(get("theme")))return 400;
    auto seconds=get("idle"),follow=get("follow");
    if(!cJSON_IsNumber(seconds)||seconds->valueint!=seconds->valuedouble||seconds->valueint<10||seconds->valueint>3600)return 400;
    if(!cJSON_IsNumber(follow)||follow->valueint!=follow->valuedouble)return 400;
    const int n=follow->valueint;
    if(n!=0&&n!=3&&n!=6&&n!=10&&n!=15)return 400;
    const char *theme=get("theme")->valuestring;
    if(strlen(theme)>=32||strspn(theme,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-")!=strlen(theme))return 400;
    v::Config c;
    c.idle=seconds->valueint;c.follow=n;c.barge=cJSON_IsTrue(get("barge"));
    c.control=cJSON_IsTrue(get("control"));c.enabled=cJSON_IsTrue(get("enabled"));c.wake=cJSON_IsTrue(get("wake"));
    if(c.wake&&!voicewake::available())return 400;
    strcpy(c.theme,theme);
    v::Lock lock;
    if(v::active())return 409;
    Preferences store;
    if(!store.begin("lagoon",false))return 503;
    if(memcmp(&v::cfg,&c,sizeof(c))&&store.putBytes(v::key,&c,sizeof(c))!=sizeof(c))return 503;
    v::cfg=c;v::configured.store(c.enabled);
    v::cancel.store(true);v::dirty=true;v::issue.store("");v::stamp.store(millis());
    return 0;
}
static esp_err_t voicePhrases(httpd_req_t *r){
    Json j;
    auto *raw=ps_malloc(sizeof(asrWords::List));
    if(!raw)return fail(r,"503 Service Unavailable","busy");
    std::unique_ptr<asrWords::List,decltype(&free)> words(new(raw)asrWords::List,free);
    if(!boxVoice::dictionary(*words)&&!words->revision)return fail(r,"503 Service Unavailable","busy");
    j.limit=asrWords::capacity*(asrWords::limit*3+4)+128;
    std::unique_ptr<char,decltype(&free)> reply((char*)ps_malloc(j.limit),free);
    if(!reply)return fail(r,"503 Service Unavailable","busy");
    j.buffer=reply.get();
    j.append("{\"missing\":%u,\"phrases\":[",words->missing);
    for(unsigned i=0;i<words->count;i++){if(i)j.byte(',');j.string(words->items[i].text);}
    j.append("]}");
    httpd_resp_set_type(r,"application/json");
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    return httpd_resp_send(r,j.buffer,j.n);
}
static esp_err_t voiceRules(httpd_req_t *r,const char *op){
    namespace cmd=voicecommands;
    if(!cmd::book)return fail(r,"503 Service Unavailable","rules unavailable");
    Json j;
    httpd_resp_set_type(r,"application/json");
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    if(!strcmp(op,"rules")||!strcmp(op,"rules-default")){
        bool local=cmd::custom&&!strcmp(op,"rules");
        const char *src=local?cmd::book->raw:voiceDefaults;
        j.limit=2*strlen(src)+64;
        std::unique_ptr<char,decltype(&free)> reply((char*)ps_malloc(j.limit),free);
        if(!reply)return fail(r,"503 Service Unavailable","busy");
        j.buffer=reply.get();
        j.append("{\"custom\":%s,\"fallback\":%s,\"rules\":\"",local?"true":"false",cmd::fallback?"true":"false");
        // Json::string 会把换行替成空格。此处要保留文本文件中的换行和缩进。
        for(;*src;src++){
            if(*src=='\n'||*src=='\t'||*src=='\r'){
                j.byte('\\');j.byte(*src=='\n'?'n':*src=='\t'?'t':'r');
            }else{
                if(*src=='"'||*src=='\\')j.byte('\\');
                j.byte(*src);
            }
        }
        j.append("\"}");
        return httpd_resp_send(r,j.buffer,j.n);
    }
    if(!strncmp(op,"rules-test\n",11)){
        if(!op[11]||strlen(op+11)>191)return fail(r,"400 Bad Request","phrase");
        char msg[180];
        bool matched;
        {boxVoice::Lock lock;matched=cmd::preview(op+11,msg,sizeof msg);}
        if(!matched)stationLink::command(op+11,msg,sizeof msg);
        j.append("{\"result\":");j.string(msg);j.append("}");
    }else if(!strncmp(op,"rules-save\n",11)){
        if(boxVoice::active())return fail(r,"409 Conflict","busy");
        const char *text=op+11;
        if(!strcmp(text,voiceDefaults))text="";
        const char *input=*text?text:voiceDefaults;
        std::unique_ptr<voiceintent::Book,decltype(&free)> next(cmd::allocate(),free);
        if(!next)return fail(r,"503 Service Unavailable","busy");
        voiceintent::Error error{};
        if(!next->parse(input,error)){
            j.append("{\"ok\":false,\"line\":%u,\"error\":",error.line);j.string(error.reason);j.append("}");
        }else if(!cmd::persist(text)){
            j.append("{\"ok\":false,\"line\":0,\"error\":\"配置存储不足或写入失败，原规则未变。请缩小改动后重试。\"}");
        }else{
            auto *old=cmd::book;
            {boxVoice::Lock lock;cmd::book=next.release();cmd::custom=bool(*text);cmd::fallback=false;++cmd::revision;}
            free(old);
            j.append("{\"ok\":true,\"custom\":%s",cmd::custom?"true":"false");j.byte('}');
        }
    }else return fail(r,"400 Bad Request","rules");
    return httpd_resp_send(r,j.buffer,j.n);
}
static __attribute__((noinline,noclone)) esp_err_t voiceHttp(httpd_req_t *r){
    namespace v=boxVoice;
    if(!v::guard||catalogBusy())return fail(r,"503 Service Unavailable","busy");
    if(!permitted(r))return fail(r,"401 Unauthorized","pin");
    if(r->method==HTTP_POST){
        if(!lan::localRequest(r))return fail(r,"403 Forbidden","local controls only");
        char *b=work->payload;
        static_assert(sizeof(work->payload)>voiceintent::maxBytes+11,"voice rule request size");
        if(!readBody(r,b,voiceintent::maxBytes+12))return fail(r,"400 Bad Request","invalid");
        if(!strncmp(b,"rules",5))return voiceRules(r,b);
        if(r->content_len>=1220)return fail(r,"400 Bad Request","invalid");
        int rc=0;
        if(*b=='{')rc=voiceConfig(b);
        else if(!strcmp(b,"power-on"))v::powerOff.store(false);
        else if(!strcmp(b,"stop"))v::stop.store(true);
        else if(!strcmp(b,"abort"))v::interrupt();
        else if(!strcmp(b,"phrases"))return voicePhrases(r);
        else if(!strncmp(b,"selftest\n",9)){
            char out[asrWords::limit*7+1];
            if(!asrWords::pinyin(b+9,out))rc=400;
            else if(!v::request(v::Selftest,b+9))rc=409;
        }else if(!strcmp(b,"start")||!strcmp(b,"test")){
            if(!v::request(*b=='s'?v::Talk:v::Check))rc=409;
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
        static const char *names[]={"idle","test","loading","listening"};
        unsigned phase=v::state.load();
        const char *status=phase?names[phase]:v::pending.load()?"loading":v::standby.load()?"standby":s.enabled?"idle":"off";
        j.append("{\"enabled\":%s,\"wake\":%s,\"control\":%s,\"idle\":%u,\"theme\":",
            yes(s.enabled),yes(s.wake),yes(s.control),s.idle);
        j.string(s.theme);
        j.append(",\"powerOff\":%s,\"wakeAvailable\":%s,\"detecting\":%s,\"modelReady\":%s",
            yes(v::powerOff.load()),yes(voicewake::available()),yes(v::detecting.load()),yes(mn::available()));
        j.append(",\"state\":\"%s\",\"level\":%u,\"peak\":%u,\"wakes\":%u,\"calls\":%u,\"stack\":%u,\"error\":",
            status,v::level.load(),v::peak.load(),v::wakes.load(),v::calls.load(),v::minStack.load());
        j.string(v::issue.load());
        j.append(",\"follow\":%u,\"remaining\":%u,\"recognized\":%u,\"switched\":%u",
            unsigned(s.follow),v::remaining(),v::recognized.load(),v::switched.load());
        j.append(",\"barge\":%s,\"bargeActive\":%s,\"echoFrames\":%u,\"echoLocks\":%u,\"echoHits\":%u",
            yes(s.barge),yes(voiceBarge::active.load()),voiceBarge::blocks.load(),voiceBarge::locks.load(),voiceBarge::hits.load());
        j.append(",\"confidence\":%u,\"commands\":%u,\"invalid\":%u,\"lastText\":",
            v::confidence.load(),v::commands.load(),v::invalid.load());
        j.string(v::lastText);
        j.append(",\"selfMs\":%u,\"selfDone\":%u,\"selfConfidence\":%u,\"selfText\":",
            v::selfMs.load(),v::selfDone.load(),v::selfConfidence.load());
        j.string(v::selfText);
        j.append(",\"fifoPeak\":%u,\"overruns\":%u,\"mnAudioMs\":%u,\"mnRunMs\":%u",
            v::fifoPeak.load(),v::overruns.load(),v::mnAudioMs.load(),v::mnRunMs.load());
        j.append(",\"readyMs\":%u,\"skipMs\":%u,\"endWaitMs\":%u,\"feedMs\":%u,\"selfTailMs\":%u,\"selfSpeechMs\":%u,\"selfWorkMs\":%u}",
            v::readyMs.load(),v::skipMs.load(),v::endWaitMs.load(),v::lastFeedMs.load(),
            v::selfTailMs.load(),v::selfSpeechMs.load(),v::selfWorkMs.load());
    }
    httpd_resp_set_type(r,"application/json");
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    return httpd_resp_send(r,j.buffer,j.n);
}
