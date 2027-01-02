#pragma once
#include "feedstore.h"

// 只接受电台目录，不能把 HLS 媒体播放列表当成订阅。原始文本由控制台按需读取，
// 设备上不为数百个频道创建常驻对象。消费订阅时只允许用户显式点选目录中的地址。
namespace boxRadio {
static constexpr int feedStation=-2;
static char feedName[nameMax+1];
static bool directory(const char *data,const char *match=nullptr){
    if(!data||strncmp(data,"#EXTM3U",7)||!strchr(" \t\n",data[7]))return false;
    bool found=false,pendingName=false;
    const unsigned requested=match?strlen(match):0;
    for(const char *p=data;*p;){
        const char *end=p+strcspn(p,"\n");
        while(p<end&&(*p==' '||*p=='\t'))++p;
        const char *last=end;
        while(last>p&&(last[-1]==' '||last[-1]=='\t'))--last;
        unsigned n=unsigned(last-p);
        if(n>=8&&!strncmp(p,"#EXTINF:",8))pendingName=true;
        else if(n>=7&&!strncmp(p,"#EXT-X-",7))return false;
        else if(n&&*p!='#'){
            if(auto *frag=static_cast<const char*>(memchr(p,'#',n)))n=unsigned(frag-p);
            if(pendingName&&n<=urlMax&&n>=8&&(!strncasecmp(p,"http://",7)||!strncasecmp(p,"https://",8))){
                if(match){
                    if(n==requested&&!memcmp(p,match,n))return true;
                }else if(!found){
                    char link[urlMax+1];memcpy(link,p,n);link[n]=0;
                    Endpoint check;found=check.parse(link);
                }
            }
            pendingName=false;
        }
        p=end+(*end?1:0);
    }
    return found&&!pendingName;
}
static const char *listen(char *arg){
    char *label=strchr(arg,'\n');
    if(!label)return "缺少台名";
    *label++=0;
    char *url=strchr(label,'\n');
    if(!url)return "缺少订阅地址";
    *url++=0;
    unsigned duration;
    Endpoint ep;
    if(!number(arg,1440,duration)||!validName(label)||!ep.parse(url))return "请检查电台名称、地址和定时停止时间";
    if(timerMode.load()==1)return "请先停止闹钟";
    if(const char *why=blocked.load())return why;
    {
        packages::StoreGuard guard;
        if(!guard.acquired)return "资源正在写入，请稍后重试";
        FeedStore feed;
        if(!feed.read()||!directory(feed.text,url))return "订阅已变更，请重新打开订阅电台";
    }
    stop();
    strcpy(feedName,label);
    countError.store(false);
    return queueStation(url,unsigned(feedStation),duration,true,0)?nullptr:"当前电台不可用";
}

static esp_err_t feedRequest(httpd_req_t *r){
    using remote::fail;
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    FeedStore feed;
    const bool writing=r->method==HTTP_POST;
    char meta[96];
    bool changed=false,backup=false,clear=false;
    uint32_t stamp=0;
    unsigned n=0;
    char *text=nullptr;
    struct Body {char *p=nullptr;~Body(){free(p);}} body;
    if(writing){
        if(!lan::localRequest(r))return fail(r,"403 Forbidden","local controls only");
        if(!r->content_len||r->content_len>feedLimit+13)return fail(r,"413 Payload Too Large","订阅清单过大");
        body.p=static_cast<char*>(ps_malloc(r->content_len+1));
        if(!body.p)return fail(r,"503 Service Unavailable","内存不足");
        if(!remote::readBody(r,body.p,r->content_len+1))return fail(r,"400 Bad Request","订阅传输不完整");
        clear=!strcmp(body.p,"clear");
        if(!clear){
            char *flag=strchr(body.p,' ');
            if(!flag||flag-body.p>10||!flag[1]||flag[2]!='\n'||(flag[1]!='0'&&flag[1]!='1'))
                return fail(r,"400 Bad Request","订阅信息不完整");
            *flag=0;backup=flag[1]=='1';text=flag+3;n=unsigned(strlen(text));
            unsigned seconds=0;
            if(!number(body.p,UINT32_MAX,seconds)||!seconds||n>feedLimit||!spoken::utf8(text)||!directory(text))
                return fail(r,"400 Bad Request","订阅目录格式不正确");
            stamp=seconds;
        }
    }
    {
        packages::StoreGuard guard;
        if(!guard.acquired)return fail(r,"409 Conflict","资源正忙");
        bool ok=feed.read();
        if(writing&&clear){
            changed=!ok||feed.size;
            if(changed&&!feed.clear())return fail(r,"409 Conflict","目录清除失败");
        }else if(!ok)return fail(r,"409 Conflict","目录不可读，请清空订阅后重试");
        else if(writing&&(n!=feed.size||memcmp(feed.text,text,n))){
            if(!feed.save(text,n,stamp,backup))return fail(r,"507 Insufficient Storage","订阅保存失败，请检查空间");
            changed=true;
        }else{stamp=feed.stamp;backup=feed.backup;}
    }
    if(writing){
        httpd_resp_set_type(r,"application/json; charset=utf-8");
        int len=snprintf(meta,sizeof meta,"{\"updated\":%s,\"stamp\":%u,\"backup\":%s}",
                changed?"true":"false",unsigned(stamp),backup?"true":"false");
        return httpd_resp_send(r,meta,len);
    }
    httpd_resp_set_type(r,"text/plain; charset=utf-8");
    httpd_resp_set_hdr(r,"X-Content-Type-Options","nosniff");
    int len=snprintf(meta,sizeof meta,"%u %u\n",unsigned(stamp),backup?1u:0u);
    if(httpd_resp_send_chunk(r,meta,len)!=ESP_OK)return ESP_FAIL;
    for(unsigned at=0;at<feed.size;at+=4096){
        unsigned left=feed.size-at;
        if(httpd_resp_send_chunk(r,feed.text+at,left>4096?4096:left)!=ESP_OK)return ESP_FAIL;
    }
    return httpd_resp_send_chunk(r,nullptr,0);
}
} // namespace boxRadio
