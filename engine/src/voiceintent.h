#pragma once
#include <stdint.h>
#include <string.h>
#include "voicepercent.h"

// 在主机、设备预览和实际转写之间共用。这里只返回白名单动作，不执行任意脚本。
namespace voiceintent {
constexpr size_t maxBytes=12288, maxRules=192, maxWords=1024, slots=16;
enum Kind { Ignore, SwitchVerb, DoVerb, Shortcut, Theme, Effect, Volume, Brightness, Off };
struct Action { Kind kind; int value; };
struct Catalog {
    char names[slots][46], buttons[8][32];
    unsigned current;
    const char *title()const{return current<slots?names[current]:"";}
};
struct Error { unsigned line; const char *reason; };
namespace detail {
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
inline char *trim(char *s){
    while(*s==' '||*s=='\t')++s;
    char *p=s+strlen(s);
    while(p>s&&(p[-1]==' '||p[-1]=='\t'||p[-1]=='\r'))*--p=0;
    return s;
}
inline int valueOf(const char *s){
    if(!*s||strlen(s)>3)return -1;
    int v=0;
    for(;*s;s++){
        if(*s<'0'||*s>'9')return -1;
        v=10*v+*s-'0';
    }
    return v<=100?v:-1;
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
inline bool tail(const char *p){
    take(p,"看一下|试一下|看看|试试|一下");
    take(p,"了吧|吧|啊|呀|哦|啦|哈|呗|喔|哟|呢|嘛");
    take(p,"谢谢你|谢谢");
    return !*p;
}
inline bool full(const char *p,const char *term){
    size_t n=strlen(term);
    return n&&!strncmp(p,term,n)&&tail(p+n);
}
inline bool title(const char *p,const char *name,const char *close){
    if(!*name)return false;
    while(*name){
        if(take(name," |　|\t"))continue;
        if(!*p||*name++!=*p++)return false;
    }
    if(close&&!take(p,close))return false;
    take(p,"这个|那个|的");
    take(p,"主题玩法|主题模式|显示模式|主题|玩法|模式|场景|界面|显示|画面");
    return tail(p);
}
inline int amount(const char *p){
    take(p,"给我|帮我");
    take(p,"调整到|调整为|调整成|设置为|设置到|设置成|调节到|调节为|调高到|调低到|降低到|提高到|调至|调到|调为|调成|调回|调大到|调小到|开到|开成|设成|设为|设到|设置|调整|调节|改到|改成|改为|降至|降到|升至|升到|变成|增加到|调|到|为");
    const char *end=p;
    while(*end&&!tail(end))end++;
    if(end==p||end-p>48)return -1;
    char n[49];memcpy(n,p,end-p);n[end-p]=0;
    return voicepercent::parse(n);
}
} // namespace detail

// 分词只在载入或保存表时做一次。所有偏移均指向本对象，分配在 PSRAM。
struct Book {
    struct Rule {Kind kind; int value; uint16_t scope,begin,end;};
    char raw[maxBytes+1],buf[maxBytes+1];
    uint16_t words[maxWords];
    Rule rules[maxRules];
    unsigned count;
    const char *scope(const Rule &r)const{return buf+r.scope;}
    const char *word(unsigned i)const{return buf+words[i];}
    bool parse(const char *input,Error &err){
        using namespace detail;
        err={0,"请使用 12 KiB 以内的 UTF-8 文本"};
        if(!input||strlen(input)>maxBytes||!utf8(input))return false;
        size_t n=strlen(input)+1;memcpy(raw,input,n);memcpy(buf,raw,n);
        char *next=buf;
        if(!strncmp(next,"\xef\xbb\xbf",3))next+=3;
        count=0;
        uint16_t total=0;
        while(next){
            ++err.line;
            char *line=next;next=strchr(line,'\n');
            if(next)*next++=0;
            line=trim(line);
            if(!*line||*line=='#')continue;
            err.reason="最多 192 条规则、1024 个说法";
            if(count==maxRules)return false;
            err.reason="格式应为 动作 = 说法|别名";
            char *part=strchr(line,'=');
            if(!part||strchr(part+1,'='))return false;
            *part++=0;
            char *key=trim(line),*arg=strchr(key,'/');
            if(arg)*arg++=0;
            Rule &r=rules[count];r={Ignore,-1,0,total,total};
            err.reason="动作或参数无效，请核对动作名、玩法全名和编号";
            if(!strcmp(key,"切换")){
                r.kind=SwitchVerb;
                if(arg){
                    if(!*arg||strlen(arg)>=46||strpbrk(arg,"|\r/\t"))return false;
                    r.scope=uint16_t(arg-buf);
                }
            }
            else if(!strcmp(key,"互动")&&!arg)r.kind=DoVerb;
            else if(!strcmp(key,"关机")&&!arg)r.kind=Off;
            else if(!strcmp(key,"音量")||!strcmp(key,"亮度")){
                r.kind=!strcmp(key,"音量")?Volume:Brightness;
                if(arg){
                    if(r.kind==Volume&&!strcmp(arg,"恢复"))r.value=101;
                    else if((r.value=valueOf(arg))<0)return false;
                }
            }else if(arg&&(!strcmp(key,"主题")||!strcmp(key,"互动")||!strcmp(key,"直达"))){
                r.kind=!strcmp(key,"主题")?Theme:!strcmp(key,"直达")?Shortcut:Effect;
                if(r.kind==Effect){
                    char *number=strrchr(arg,'/');
                    if(!number)return false;
                    *number++=0;
                    r.value=valueOf(number)-1;
                    if(r.value<0||r.value>=8)return false;
                }
                if(!*arg||strlen(arg)>=46||strpbrk(arg,"|\r/\t"))return false;
                r.scope=uint16_t(arg-buf);
            }else return false;
            while(part){
                char *w=part;part=strchr(w,'|');
                if(part)*part++=0;
                w=trim(w);
                err.reason="说法不能为空、包含空格或超过 96 字节";
                if(!*w||strlen(w)>96||strpbrk(w,"\r\t ")||strstr(w,"　"))return false;
                err.reason="说法过多，最多 1024 个";
                if(total==maxWords)return false;
                err.reason="同一范围内有重复或冲突的说法";
                for(unsigned i=0;i<=count;i++){
                    const auto &old=rules[i];
                    if(old.kind==Theme||r.kind==Theme){if(old.kind!=r.kind)continue;}
                    else if(old.kind==Effect&&r.kind==Effect){if(strcmp(scope(old),scope(r)))continue;}
                    else if(old.kind==DoVerb||old.kind==SwitchVerb||r.kind==DoVerb||r.kind==SwitchVerb){
                        if(old.kind!=r.kind)continue;
                    }
                    for(unsigned k=old.begin;k<old.end;k++)if(!strcmp(word(k),w))return false;
                }
                words[total++]=uint16_t(w-buf);r.end=total;
            }
            ++count;
        }
        err.reason="请至少保留一条规则";
        return count>0;
    }
    const char *after(const char *p,Kind kind,const char **target=nullptr)const{
        size_t best=0;
        for(unsigned i=0;i<count;i++)if(rules[i].kind==kind)
            for(unsigned k=rules[i].begin;k<rules[i].end;k++){
                size_t n=strlen(word(k));
                if(n>best&&!strncmp(p,word(k),n)){
                    best=n;
                    if(target)*target=rules[i].scope?scope(rules[i]):nullptr;
                }
            }
        return best?p+best:nullptr;
    }
    bool target(const char *p,const char *name,const char *close)const{
        using namespace detail;
        if(!*name)return false;
        if(title(p,name,close))return true;
        take(p,"赛博|赛波|赛柏|赛播|赛伯|赛搏|赛勃|塞博|塞波|塞伯|塞播|賽博|賽波|Cyber|cyber|CYBER");
        if(title(p,!strncmp(name,"赛博",6)?name+6:name,close))return true;
        for(unsigned i=0;i<count;i++){
            const auto &r=rules[i];
            if(r.kind==Theme&&!strcmp(scope(r),name))
                for(unsigned k=r.begin;k<r.end;k++)if(title(p,word(k),close))return true;
        }
        return false;
    }
    // PLY3/SCN3 包自带按钮名，旧版原生包只有动作编号，沿用映射表的首个说法。
    const char *buttonName(const Catalog &cat,int index)const{
        if(index<0||index>=8)return "";
        if(*cat.buttons[index])return cat.buttons[index];
        for(unsigned i=0;i<count;i++){
            const auto &r=rules[i];
            if(r.kind==Effect&&r.value==index&&!strcmp(scope(r),cat.title()))return word(r.begin);
        }
        return "";
    }
    Action match(const char *text,const Catalog &cat)const{
        using namespace detail;
        const Action none={Ignore,-1};
        char cleanText[384];
        if(!clean(text,cleanText,sizeof cleanText))return none;
        const char *p=cleanText;
        take(p,"嗯嗯|嗯|呃|啊|哎|诶|那个");
        take(p,"你好小智|你好小志|你好小知|小智同学|小智|小志|小知");
        take(p,"嗯嗯|嗯|呃|啊|哎|诶|那个");
        take(p,"麻烦你|麻烦|请你|请");
        take(p,"能不能帮我|帮我|给我|替我|帮忙|我想要|我想|我要");
        take(p,"现在|直接");
        if(!*p||!strncmp(p,"别",3)||!strncmp(p,"不",3))return none;
        // 完整的当前互动优先，如时钟里的“返回时钟”不能变成重新加载玩法。
        const char *specific=after(p,DoVerb);
        if(specific){
            take(specific,"一下|一次|一个");
            take(specific,"互动|动作");
        }
        const char *object=p;
        take(object,"把|将");
        const char *adjust=object;
        take(adjust,"调节一下|调节|调整一下|调整|设置一下|设置|调一下|调高|调低|调大|调小|改变|调");
        Action found=none;
        auto add=[&](Kind kind,int value){
            if(found.kind==Ignore)found={kind,value};
            return found.kind==kind&&found.value==value;
        };
        const char *current=cat.title();
        auto hit=[&](const char *term){return full(p,term)||(specific&&full(specific,term));};
        if(*current)for(int j=0;j<8;j++)
            if(hit(cat.buttons[j])&&!add(Effect,j))return none;
        for(unsigned i=0;i<count;i++){
            const auto &r=rules[i];
            if(r.kind==Theme||r.kind==SwitchVerb||r.kind==DoVerb)continue;
            if(r.kind==Effect&&(!*current||strcmp(scope(r),current)))continue;
            for(unsigned k=r.begin;k<r.end;k++){
                const char *w=word(k);
                if(r.kind==Effect){
                    if(hit(w)&&!add(Effect,r.value))return none;
                }else if(r.kind==Shortcut){
                    if(full(p,w))for(unsigned j=0;j<slots;j++)
                        if(!strcmp(cat.names[j],scope(r))&&!add(Theme,int(j)))return none;
                }else if(r.value>=0||r.kind==Off){
                    if(full(object,w)&&!add(r.kind,r.value))return none;
                }else{
                    size_t len=strlen(w);
                    if(!strncmp(adjust,w,len)){
                        int v=amount(adjust+len);
                        if(v>=0&&!add(r.kind,v))return none;
                    }
                }
            }
        }
        if(found.kind!=Ignore)return found;
        take(p,"把当前的玩法|把当前玩法|把这个玩法|把当前场景|把这个场景|把玩法|把主题|把场景|把屏幕|把画面|玩法|主题|场景");
        const char *only=nullptr;
        p=after(p,SwitchVerb,&only);
        if(!p)return none;
        take(p,"一下子|一下|下");
        take(p,"玩法到|主题到|模式到|场景到|界面到|回到|成为|到|道|为|成|回|至|去");
        take(p,"一下子|一下");
        take(p,"一个|这个|那个|个|我的|你的");
        if(take(p,"主题玩法|玩法|主题|场景|模式"))take(p,"到|成|为|至");
        take(p,"叫做|名为");
        const char *close=take(p,"「")?"」":take(p,"“")?"”":take(p,"《")?"》":nullptr;
        for(unsigned i=0;i<slots;i++){
            const char *name=cat.names[i];
            if(only&&strcmp(name,only))continue;
            if(target(p,name,close)&&!add(Theme,int(i)))return none;
        }
        return found;
    }
};
} // namespace voiceintent
