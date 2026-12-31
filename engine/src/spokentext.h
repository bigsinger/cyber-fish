#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
// 单独装语音或电台时也可使用的转写清理器，两个插件不直接引用对方的代码段。
namespace spoken {
inline bool utf8(const char *s){
    const auto *p=(const unsigned char*)s;
    while(*p){
        unsigned c=*p++;
        if(c<128){if((c<32&&c!='\t'&&c!='\n'&&c!='\r')||c==127)return false;continue;}
        if(c<194||c>244)return false;
        if((c==224&&*p<160)||(c==237&&*p>=160)||(c==240&&*p<144)||(c==244&&*p>=144))return false;
        for(unsigned i=c<224?1:c<240?2:3;i;i--)if((*p++&192)!=128)return false;
    }
    return true;
}
inline bool take(const char *&p,const char *words){
    while(*words){
        const char *end=strchr(words,'|');
        size_t n=end?size_t(end-words):strlen(words);
        if(n&&!strncmp(p,words,n)){p+=n;return true;}
        if(!end)break;
        words=end+1;
    }
    return false;
}
inline bool clean(const char *text,char *out,size_t cap){
    if(!text||!*text||strlen(text)>=cap||!utf8(text)||strpbrk(text,"\n\r?")||strstr(text,"？"))return false;
    const char *p=text;
    while(take(p," |　|\t")){}
    while(!strncmp(p,"<|",2)){
        const char *q=strstr(p+2,"|>");
        if(!q||q-p>40)return false;
        p=q+2;
        while(take(p," |　|\t")){}
    }
    char *d=out;
    while(*p){
        // 数值中间的分隔符不能消失，避免把“5.5”或“5，5”误判为 55。
        if(take(p," |　|\t|，|,|。|！|!|…|、|：|:")){
            if(d>out&&d[-1]>='0'&&d[-1]<='9'&&*p>='0'&&*p<='9')return false;
            continue;
        }
        *d++=*p++;
    }
    if(d>out&&d[-1]=='.')--d;
    *d=0;
    return d!=out;
}
} // namespace spoken
