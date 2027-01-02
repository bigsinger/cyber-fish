#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <initializer_list>
#ifdef ASR_WORDS_TEST
#include "../../src/voiceintent.h"
static uint8_t asr_pinyin[41984];
#else
#include "../voiceintent.h"

// 拼音索引复用已发布的汉字读音表，随本插件打入独立只读区。不依赖 TTS 是否安装。
extern "C" const uint8_t asr_pinyin[41984];
#endif
namespace asrWords {
using namespace voiceintent;
constexpr unsigned capacity=128,limit=10;
struct Item { char text[limit*3+1],py[limit*7+1]; };
static bool pinyin(const char *text,char *buf){
    static const char initials[][3]={"","","","","","","","","b","p","m","f","d","t","n","l","g","k","h","j","q","x","zh","ch","sh","r","z","c","s"};
    static const char finals[][5]={"a","o","e","i","u","v","er","i","i","ai","ei","ao","ou","ia","ie","ua","uo","ve",
        "iao","iu","uai","ui","an","en","in","vn","ian","uan","van","un","ang","eng","ing","ong","iang","uang","iong","ueng"};
    static const char zero[][6]={"a","o","e","yi","wu","yu","er","","","ai","ei","ao","ou","ya","ye","wa","wo","yue",
        "yao","you","wai","wei","an","en","yin","yun","yan","wan","yuan","wen","ang","eng","ying","ong","yang","wang","yong","weng"};
    static const uint16_t digits[]={0x96f6,0x4e00,0x4e8c,0x4e09,0x56db,0x4e94,0x516d,0x4e03,0x516b,0x4e5d};
    const uint8_t *s=(const uint8_t*)text;
    unsigned n=0,last=0,pos=0;
    while(*s){
        if(++n>limit)return false;
        unsigned c;
        if(*s>='0'&&*s<='9')c=digits[*s++-'0'];
        else{
            if((*s&0xf0)!=0xe0||(s[1]&0xc0)!=0x80||(s[2]&0xc0)!=0x80)return false;
            c=((*s&15)<<12)|((s[1]&63)<<6)|(s[2]&63);s+=3;
        }
        if(c<0x4e00||c>=0xa000)return false;
        unsigned k=2*(c-0x4e00),v=asr_pinyin[k]|unsigned(asr_pinyin[k+1])<<8;
        unsigned ini=v&31,fin=((v>>5)&127)-29;
        if(ini>=sizeof(initials)/sizeof(*initials)||fin>=sizeof(finals)/sizeof(*finals))return false;
        const char *left=initials[ini],*right=ini?finals[fin]:zero[fin];
        if(ini>=19&&ini<=21&&*right=='v')right=fin==5?"u":fin==17?"ue":fin==25?"un":"uan";
        if(c==0x8c03){left="";right="tiao";} // 调音量
        if(c==0x4e50&&last==0x97f3){left="";right="yue";}
        if(c==0x884c&&last==0x94f6){left="";right="hang";}
        if(c==0x91cd){left="";right="chong";}
        if(c==0x7761){left="";right="shui";}
        if(c==0x7740){left="";right="zhe";}
        if(!*right||strlen(left)+strlen(right)>6)return false;
        if(pos)buf[pos++]=' ';
        strcpy(buf+pos,left);pos+=strlen(left);
        strcpy(buf+pos,right);pos+=strlen(right);
        last=c;
    }
    return n>=2&&pos<=63;
}
struct List {
    Item items[capacity];
    unsigned count=0,missing=0,revision=0;
    bool add(const char *a,const char *b=nullptr,const char *suffix=nullptr){
        if(!a||!*a)return false;
        Item row;
        int n=snprintf(row.text,sizeof(row.text),"%s%s%s",a,b?b:"",suffix?suffix:"");
        if(n<=0||unsigned(n)>=sizeof(row.text)||!pinyin(row.text,row.py)){++missing;return false;}
        for(unsigned i=0;i<count;i++)if(!strcmp(items[i].py,row.py))return false;
        if(count>=capacity){++missing;return false;}
        items[count++]=row;return true;
    }
    // 必须来自映射表或已安装包。只显示实际进入离线词表的短语，切换玩法时换掉互动名。
    void build(const Book &book,const Catalog &cat,const char stations[][34],unsigned num,unsigned rev){
        count=missing=0;revision=rev;
        auto has=[&](const char *name){
            for(const auto &s:cat.names)if(*s&&!strcmp(s,name))return true;
            return false;
        };
        auto enabled=[&](const char *term,Kind kind){
            for(unsigned i=0;i<book.count;i++){
                const auto &r=book.rules[i];if(r.kind!=kind||r.scope||r.value!=-1)continue;
                for(unsigned k=r.begin;k<r.end;k++)if(!strcmp(book.word(k),term))return true;
            }
            return false;
        };
        const bool open=enabled("打开",SwitchVerb),change=enabled("切换",SwitchVerb);
        for(unsigned i=0;i<book.count&&count<16;i++){
            const auto &r=book.rules[i];
            if(r.kind==Shortcut&&has(book.scope(r)))
                for(unsigned k=r.begin;k<r.end&&count<16;k++)add(book.word(k));
        }
        for(const auto &title:cat.names)if(*title){
            const char *shortName=strncmp(title,"赛博",6)?title:title+6;
            if(open)add("打开",shortName);
            if(change)add("切换到",shortName);
            if(open&&shortName!=title)add("打开",title);
        }
        for(unsigned i=0;i<8;i++){
            const char *title=book.buttonName(cat,i);
            add(title);
            if(*title&&enabled("触发",DoVerb))add("触发",title);
        }
        for(unsigned i=0;i<book.count;i++){
            const auto &r=book.rules[i];
            if(r.kind==Off||((r.kind==Volume||r.kind==Brightness)&&r.value>=0))
                for(unsigned k=r.begin;k<r.end&&k<r.begin+2;k++)add(book.word(k));
        }
        if(book.match("关闭声音",cat).kind==Volume)add("关闭声音");
        if(book.match("关闭屏幕",cat).kind==Brightness)add("关闭屏幕");
        if(num){
            add("播放电台");add("关闭电台");
            for(unsigned i=0;i<num;i++)add("电台",stations[i]);
        }
        for(auto level:{"十","二十","三十","四十","五十","六十","七十","八十","九十","一百"}){
            if(enabled("音量",Volume))add("音量调到",level);
            if(enabled("亮度",Brightness))add("亮度调到",level);
        }
        for(unsigned i=0;i<book.count&&count<capacity;i++){
            const auto &r=book.rules[i];
            if(r.kind==Effect&&!strcmp(cat.title(),book.scope(r)))
                for(unsigned k=r.begin;k<r.end&&k<r.begin+2;k++)add(book.word(k));
        }
        if(change)for(const auto &title:cat.names)if(*title&&!strncmp(title,"赛博",6))add("切换到",title);
        for(unsigned i=0;i<book.count&&count<capacity;i++){
            const auto &r=book.rules[i];
            if(r.kind==SwitchVerb){
                for(unsigned k=r.begin;k<r.end&&count<capacity;k++){
                    if(r.scope&&!has(book.scope(r)))continue;
                    const char *word=book.word(k);
                    if(strlen(word)<6)continue;
                    for(const auto &title:cat.names)if(*title&&(!r.scope||!strcmp(title,book.scope(r))))
                        add(word,strncmp(title,"赛博",6)?title:title+6);
                }
            }
        }
    }
};
}
