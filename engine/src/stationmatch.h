#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "spokentext.h"

// 只解析当次转写。候选名来自已安装目录，按稳定 ID 逐个传入，不依赖预设顺序。
namespace stationMatch {
enum Intent { None, Play, Stop };
namespace detail {
using spoken::take;

inline bool strip(char *s,const char *words){
    const size_t n=strlen(s);
    while(*words){
        const char *end=strchr(words,'|');
        const size_t k=end?size_t(end-words):strlen(words);
        if(k&&k<=n&&!memcmp(s+n-k,words,k)){s[n-k]=0;return true;}
        if(!end)break;
        words=end+1;
    }
    return false;
}
inline bool unsafe(const char *s){
    // 询问节目、描述广播、否定和复合指令交给正常对话，不能触发最近收听。
    static const char *const reject[]={
        "不","别","没","勿","吗","么","呢","嘛","哪","谁","啥","怎样","如何","为什么",
        "几时","几点","多少","请问","能否","是否","可以","能不能","有没有","是不是",
        "介绍","推荐","告诉","帮我查","解释","搜索","查询","支持","知道","包含","试问",
        "听到","听过","听见","听说","听完","听着","昨天","明天","刚才","刚刚","以前",
        "正在","在播","说了","说的","里面","声音","音量","闹钟","提醒","设置","列表",
        "删除","添加","收藏","定时","分钟","小时","然后","再把","还是","或者","并且",
        "体操","电视","帮我讲","给我讲","给我说","历史","是个","听起来","在说","广播站","广播员","广播稿","广播室","广播学","广播网卡",
        "如果","假如","的话","觉得","喜欢","意思","好听","好玩","信号","节目单"
    };
    for(auto word:reject)if(strstr(s,word))return true;
    return false;
}
inline bool stop(const char *&p){
    return take(p,"停止播放|停止收听|停止播报|暂停播放|停止|暂停|停一下|停掉|停下|停播|关闭|关掉|关了|关上|关|停");
}
inline bool play(const char *&p){
    return take(p,"我想听|我要听|想听|继续播放|继续收听|开始播放|开始收听|打开|开启|开一下|开个|开|播放|播一下|播个|播|放一下|放个|放|收听|听听|听|切换|更换|换|转到|调到|来一个|来个|来点");
}
inline void filler(const char *&p){
    take(p,"一下子|一下|下");
    take(p,"成为|切到|回到|到|成|为|回|至|去");
    take(p,"一下|这个|那个|一个|一段|个|点|我的|上次的");
}
constexpr unsigned limit=48; // 台名至多 48 个 UTF-8 字节。
inline uint16_t next(const char *&s){
    unsigned u=uint8_t(*s++);
    if(u<128)return uint16_t(u);
    const int width=u<224?1:u<240?2:3;
    u&=127u>>(width+1);
    for(int i=0;i<width;i++)u=(u<<6)|(uint8_t(*s++)&63);
    if(u>=0xff01&&u<=0xff5e)u-=0xfee0; // 全角 ASCII
    return u>65535?0:uint16_t(u);
}
inline bool digit(uint16_t c){return c>='0'&&c<='9';}
inline uint16_t fold(uint16_t c){
    if(c<128)return uint16_t(c>='A'&&c<='Z'?c+32:c);
    const char16_t *pairs=u"臺台電电廣广國国語语兒儿聞闻聲声樂乐廳厅經经劇剧華华粵粤島岛學学術术聯联兩两點点頻频時时風风蘭兰灣湾";
    for(;*pairs;pairs+=2)if(c==pairs[0])return pairs[1];
    return c;
}
// 少量同音字只降低编辑代价，不覆盖精确命中，也不包含任何站名。
inline unsigned sound(uint16_t c){
    if(c<128)return 0;
    unsigned group=1;
    for(const char16_t *p=u"新心星兴欣|闻文温|音银|英应樱鹰|语雨与鱼娱宇|乐月粤越悦|生声升胜|时实十石食|市事式世士是|城成程诚|台抬|岛导到道|慢漫曼|速素诉|典点|经京精|国果过|剧句巨聚|中钟忠|广逛|频平评|民明名";*p;p++){
        if(*p==c)return group;
        if(*p=='|')++group;
    }
    return 0;
}
struct Word {
    uint16_t ch[limit];
    uint8_t phon[limit];
    unsigned n=0,start=0;
    void push(uint16_t c){ch[n]=c;phon[n++]=uint8_t(sound(c));}
    bool englishDigits(const char *s){
        // 只接受整串频率读法。普通英文词（如 phone）中的 one 不能变成数字。
        static const char *const words[]={"zero","one","two","three","four","five","six","seven","eight","nine","oh","point"};
        unsigned save=n;
        while(*s){
            if(*s==' '||*s=='-'||*s=='.'){++s;continue;}
            unsigned d=0;
            for(;d<12;d++){
                const char *a=s,*b=words[d];
                while(*b&&((*a|32)==*b)){++a;++b;}
                if(!*b){s=a;break;}
            }
            if(d==12||n==limit){n=save;return false;}
            if(d!=11)push(uint16_t('0'+d%10));
        }
        return n>save;
    }
    // 连读数字与按位报频率统一。九十四点七、94.7、九四七都转成 947。
    void numbers(unsigned value){
        unsigned base=1;
        while(value/base>=10)base*=10;
        do{push(uint16_t('0'+value/base%10));base/=10;}while(base);
    }
    bool build(const char *s){
        if(!s||!spoken::utf8(s))return false;
        unsigned sum=0,unit=10000;
        int pending=-1;
        while(*s||pending>=0||sum){
            const bool fm=n>=2&&((ch[n-1]=='m'&&(n==2||ch[n-3]>=128)&&(ch[n-2]=='f'||ch[n-2]=='a'))||
                                  (ch[n-2]==u'调'&&ch[n-1]==u'频'));
            if(!sum&&pending<0&&((*s>='a'&&*s<='z')||(*s>='A'&&*s<='Z'))&&
               (!n||n==start||ch[n-1]>=128||fm)){
                const unsigned before=n;
                if(englishDigits(s)){
                    if(fm){
                        memmove(ch+before-2,ch+before,(n-before)*sizeof(uint16_t));
                        memmove(phon+before-2,phon+before,n-before);
                        n-=2;
                    }
                    break;
                }
            }
            uint16_t c=*s?fold(next(s)):0;
            if(c>=128){
                if(c==u'〇')c='0';
                if(c==u'两')c='2';
                if(c==u'幺')c='1';
                for(unsigned i=0;i<10;i++)if(c==u"零一二三四五六七八九"[i]){c=uint16_t('0'+i);break;}
            }
            const unsigned k=c==u'十'?10:c==u'百'?100:c==u'千'?1000:0;
            if(k&&k<unit&&(pending>=0||k==10)&&(!n||!digit(ch[n-1]))){sum+=(pending<0?1:unsigned(pending))*k;pending=-1;unit=k;continue;}
            if(digit(c)&&fm&&pending<0&&!sum)n-=2;
            if(digit(c)&&(pending<0||(sum&&pending==0))){pending=c-'0';continue;}
            if(pending>=0||sum){
                if(n+4>limit){
                    unsigned count=1;
                    for(unsigned v=sum+(pending<0?0:pending);v>=10;v/=10)++count;
                    if(n+count>limit)return false;
                }
                numbers(sum+(pending<0?0:pending));
                sum=0;unit=10000;pending=-1;
                if(digit(c)){pending=c-'0';continue;}
                if(c==u'点'&&*s)continue;
            }
            if(!start&&n&&n<=6&&(c==0xb7||c=='|'||c==':'||c=='/'||c==0x3011||c==']'))start=n;
            if(!(c>='a'&&c<='z')&&!(c>=0x3400&&c<=0x9fff))continue;
            if(n==limit)return false;
            push(c);
        }
        if(start>=n)start=0;
        return n!=0;
    }
};
// 频率和编号必须整段匹配，不能把 101 换成 101.7 或把二台认成一台。
inline bool numbersMatch(const Word &q,const Word &v){
    unsigned j=v.start;
    for(unsigned i=0;i<q.n;){
        if(!digit(q.ch[i])){++i;continue;}
        unsigned begin=i;
        while(i<q.n&&digit(q.ch[i]))++i;
        for(;;){
            while(j<v.n&&!digit(v.ch[j]))++j;
            if(j==v.n)return false;
            unsigned at=j;
            while(j<v.n&&digit(v.ch[j]))++j;
            if(j-at==i-begin&&!memcmp(q.ch+begin,v.ch+at,(i-begin)*sizeof(uint16_t)))break;
        }
    }
    return true;
}
inline int score(const Word &q,const Word &v){
    if(q.n==v.n&&!memcmp(q.ch,v.ch,q.n*sizeof(uint16_t)))return 1000;
    if(q.n==v.n-v.start&&!memcmp(q.ch,v.ch+v.start,q.n*sizeof(uint16_t)))return 1000;
    if(q.n<2||!numbersMatch(q,v))return 0;
    // 单行局部编辑距离，站名两端额外的地区、频率等不罚分。每次只保留一条最优候选。
    uint8_t row[limit+1]={};
    for(unsigned i=1;i<=q.n;i++)row[i]=uint8_t(2*i);
    unsigned best=2*q.n;
    for(unsigned j=v.start;j<v.n;j++){
        unsigned prev=0;
        for(unsigned i=1;i<=q.n;i++){
            unsigned cost=q.ch[i-1]==v.ch[j]?0:(q.phon[i-1]&&q.phon[i-1]==v.phon[j]?1:2);
            unsigned d=prev+cost;
            prev=row[i];
            if(prev+2<d)d=prev+2;
            if(unsigned(row[i-1])+2<d)d=row[i-1]+2;
            row[i]=uint8_t(d);
        }
        if(row[q.n]<best)best=row[q.n];
    }
    if(!best)return 900;
    unsigned threshold=q.n>=7?4:q.n>=4?2:q.n==3&&q.ch[0]>=128?2:1;
    return best<=threshold?800-int(100*best/q.n):0;
}
} // namespace detail

inline Intent parse(const char *text,char *query,size_t cap){
    using namespace detail;
    if(!query||!cap)return None;
    *query=0;
    char line[192];
    if(!spoken::clean(text,line,sizeof line))return None;
    const char *p=line;
    while(take(p,"你好小智|小智你好|小智|麻烦你|麻烦|请你|请|帮我|给我|你帮我|你给我|我想要|我想|我要|现在|先|把")){}
    char *body=line+(p-line);
    strip(body,"谢谢你|谢谢");
    strip(body,"了吧|吧|呀|啊|呗|啦|哦");
    strip(body,"试试看|一下|听听|试试");
    if(!*p||unsafe(p))return None;
    const bool off=stop(p);
    const bool on=!off&&play(p);
    if(off||on)filler(p);
    const bool drama=!strncmp(p,"广播剧",9)||!strncmp(p,"廣播劇",9);
    const bool front=!drama&&take(p,"网络电台|网络广播|網絡電臺|電臺|電台|电台|廣播|广播");
    if(!front){
        if(!on&&!off)return None;
        // 广播剧是标题的一部分。只有明确请求时才可单独用它触发。
        if(!strip(line+(p-line),"网络电台|网络广播|电台|電臺|電台|廣播|广播")&&
           !strstr(p,"广播剧")&&!strstr(p,"廣播劇"))return None;
    }else if(!on&&!off){
        take(p,"给我|帮我|先|请");
        if(stop(p)){
            filler(p);
            if(*p)return None;
            return Stop;
        }
        if(play(p))filler(p);
        else if(strip(line+(p-line),"停止播放|停止|暂停|关掉|关闭|停下|停掉|关了|关|停"))return Stop;
    }
    if(off)return Stop;
    if(!strncmp(p,"的",3)||!strncmp(p,"是",3)||!strncmp(p,"有",3)||!strncmp(p,"和",3))return None;
    if(!strcmp(p,"上次播放的"))return Play;
    if(strstr(p,"关闭")||strstr(p,"停止")||strstr(p,"关掉")||strstr(p,"暂停"))return None;
    if(take(p,"上次听的|上一次的|上次的|最近听的|随便一个|随便|继续")&&*p)return None;
    take(p,"叫做|名为|一个|这个|那个");
    const size_t len=strlen(p);
    if(len>=cap)return None;
    memcpy(query,p,len+1);
    return Play;
}

struct Match {
    detail::Word query;
    int highest=0,index=-1;
    explicit Match(const char *name){if(!query.build(name))query.n=0;}
    void add(const char *name,int id){
        if(id<0||!query.n)return;
        detail::Word candidate;
        if(!candidate.build(name))return;
        int score=detail::score(query,candidate);
        if(score>highest){highest=score;index=id;}
        else if(score==highest&&id!=index)index=-1;
    }
    int best()const{return index;}
};
} // namespace stationMatch
