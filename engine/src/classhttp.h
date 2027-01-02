#pragma once
// 仅 HTTP 任务读写，目录在处理请求时按需读入。三类分类相互隔离，版本号阻止跨网页覆盖。
namespace classes {
using ::classes::PageSet;
using ::classes::limit;
inline bool index(cJSON *p,int count){
    return cJSON_IsNumber(p)&&p->valuedouble==p->valueint&&p->valueint>=-1&&p->valueint<count;
}
inline bool validSet(cJSON *p,unsigned k){
    if(cJSON_IsNull(p))return true;
    if(!cJSON_IsArray(p)||cJSON_GetArraySize(p)!=3)return false;
    auto *labels=p->child,*defaults=labels->next,*links=defaults->next;
    if(!cJSON_IsArray(labels)||!cJSON_IsArray(defaults)||!cJSON_IsArray(links)||
       cJSON_GetArraySize(defaults)!=(k==0?4:7))return false;
    const int size=cJSON_GetArraySize(labels);
    if(size>32)return false;
    for(auto *label=labels->child;label;label=label->next){
        if(!cJSON_IsString(label))return false;
        auto *s=label->valuestring;
        auto n=notes::chars((const uint8_t*)s,strlen(s));
        if(!n||n>16||!strcmp(s,"全部")||!strcmp(s,"未分类"))return false;
        for(auto *other=labels->child;other!=label;other=other->next)if(!strcmp(s,other->valuestring))return false;
    }
    for(auto *slot=defaults->child;slot;slot=slot->next)if(!index(slot,size))return false;
    const char *prev=nullptr;
    for(auto *pair=links->child;pair;pair=pair->next){
        if(!cJSON_IsArray(pair)||!cJSON_IsString(pair->child)||!index(pair->child->next,size)||pair->child->next->next)return false;
        auto *id=pair->child->valuestring;
        if(!*id||strlen(id)>32||strspn(id,"abcdefghijklmnopqrstuvwxyz0123456789-")!=strlen(id)||
           (prev&&strcmp(id,prev)<=0))return false;
        prev=id;
    }
    return true;
}
inline bool validBody(const char *body){
    // 仅接收数组、字符串、整数和 null。先限制嵌套深度，避免解析器递归耗尽 HTTP 线程栈。
    bool quoted=false;unsigned depth=0;
    for(auto *p=body;*p;p++){
        if(*p=='"')quoted=!quoted;
        else if(quoted){
            if(*p=='\\'){if(p[1]!='\\'&&p[1]!='"')return false;++p;}
            else if(uint8_t(*p)<32)return false;
        }else if(*p=='['){if(++depth>4)return false;}
        else if(*p==']'){if(depth--==0)return false;}
        else if(!strchr("0123456789,-nul",*p))return false;
    }
    if(depth||quoted)return false;
    cJSON *root=cJSON_ParseWithOpts(body,nullptr,1);
    bool ok=cJSON_IsArray(root)&&cJSON_GetArraySize(root)==3;
    if(ok){unsigned i=0;for(auto *p=root->child;p;p=p->next)if(!validSet(p,i++)){ok=false;break;}}
    cJSON_Delete(root);
    return ok;
}
struct Input {char *text=nullptr;~Input(){free(text);}};
static esp_err_t http(httpd_req_t *r){
    static const char marker[]="CB-CLASS-1";
    asm volatile("" :: "r"(marker));
    const bool writing=r->method==HTTP_POST;
    if(writing&&!lan::localRequest(r))return fail(r,"403 Forbidden","local controls only");
    if(!permitted(r))return fail(r,"401 Unauthorized","pin");
    Input input;
    const char *body=nullptr;
    unsigned version=0,len=0;
    if(writing){
        if(r->content_len>limit+11)return fail(r,"413 Payload Too Large","too large");
        input.text=(char*)ps_malloc(r->content_len+1);
        if(!input.text)return fail(r,"503 Service Unavailable","memory");
        if(!readBody(r,input.text,r->content_len+1))return fail(r,"400 Bad Request","missing");
        auto *sep=strchr(input.text,'\n');
        if(!sep||sep==input.text||sep-input.text>10)return fail(r,"400 Bad Request","revision");
        for(auto *p=input.text;p<sep;p++){
            const unsigned v=unsigned(*p-'0');
            if(v>9||version>(UINT32_MAX-v)/10)return fail(r,"400 Bad Request","revision");
            version=version*10+v;
        }
        body=sep+1;len=strlen(body);
        if(len>limit||len+unsigned(body-input.text)!=r->content_len||!validBody(body))return fail(r,"400 Bad Request","categories");
    }
    PageSet old;
    {
        packages::StoreGuard guard;
        if(!guard.acquired||catalogBusy())return fail(r,"503 Service Unavailable","busy");
        if(!old.read())return fail(r,"503 Service Unavailable","directory");
        if(writing){
            if(old.rev()!=version)return fail(r,"409 Conflict","stale");
            PageSet next;
            if(!next.commit(body,len,version))return fail(r,"507 Insufficient Storage","not saved");
            classRev=next.rev();
        }else{
            classRev=old.rev();
            body=old.buf?old.data():"[null,null,null]";
            len=strlen(body);
        }
    }
    httpd_resp_set_type(r,"application/json; charset=utf-8");
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    char head[52];
    int n=snprintf(head,sizeof(head),"{\"rev\":%u,\"data\":",classRev);
    if(httpd_resp_send_chunk(r,head,n)!=ESP_OK||httpd_resp_send_chunk(r,body,len)!=ESP_OK||
       httpd_resp_send_chunk(r,"}",1)!=ESP_OK)return ESP_FAIL;
    return httpd_resp_send_chunk(r,nullptr,0);
}
} // namespace classes
