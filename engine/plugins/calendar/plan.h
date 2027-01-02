#pragma once
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <time.h>
#include "../../src/workdays.h"
#ifndef CAL_DATA
#define CAL_DATA
#endif

namespace boxCalendar {
struct Glyph { uint32_t cp; uint8_t bits[32]; };
struct Month {uint16_t start; int8_t number;};
#include "tables.h"
constexpr unsigned maxInput=24192, maxStored=maxInput+64, maxYears=8, maxEvents=240, maxRows=1500, glyphLimit=440;
enum Kind : uint8_t { Holiday, Events, Lunar, Terms, Types };
struct Config {
    bool enabled,holiday,terms,lunar,events;
    int minute,clips[Types];
    // 电台独立于本地备用提示音。键为零时仅播放本地音效。
    uint32_t radios[Types];
    char speech[Types][97];
    bool hasSpeech()const{for(const auto &s:speech)if(s[0])return true;return false;}
    bool uploads()const{
        for(int id:clips)if(id>=11&&id<31)return true;
        return false;
    }
};
// 单次日期为 YYYYMMDD，年度规则为 MMDD，不在闪存或内存中逐年展开。
enum Repeat : uint8_t { OnceDate, EverySolar, EveryLunar, EveryMonth };
struct Day {int date;bool work;char title[49];Repeat repeat;};
struct Year {int year;unsigned offset,count;char label[49];};
inline bool validDate(int d){
    if(d<19700101||d>20991231)return false;
    int y=d/10000,m=d/100%100;
    const int months[]={0,31,28,31,30,31,30,31,31,30,31,30,31};
    return m>=1&&m<=12&&d%100>0&&d%100<=months[m]+(m==2&&y%4==0);
}
struct Table {
    uint32_t rev;
    Config cfg;
    // 上传文件槽位可以被复用。设备保存时绑定目录标识，不能由浏览器指定。
    uint32_t audio[Types];
    bool identified,annual,extended;
    int soundRev;
    unsigned nYears,nDays,nEvents,nGlyph;
    Year years[maxYears];
    Day days[maxRows],events[maxEvents];
    Glyph ink[glyphLimit];
    void reset(){
        rev=1;cfg={false,true,true,true,true,540,{-1,-1,-1,-1},{}};
        identified=annual=extended=false;soundRev=-1;memset(audio,0,sizeof audio);
        nYears=nDays=nEvents=nGlyph=0;
    }
    bool hasAnnual()const{
        for(unsigned i=0;i<nEvents;i++)if(events[i].repeat!=OnceDate)return true;
        return false;
    }
    bool hasExtended()const{
        if(cfg.hasSpeech())return true;
        for(unsigned i=0;i<nEvents;i++)if(events[i].repeat==EveryMonth)return true;
        return false;
    }
    const Day *find(int date,bool &covered)const{
        covered=false;
        for(unsigned i=0;i<nYears;i++)if(years[i].year==date/10000){
            covered=true;
            for(unsigned j=0;j<years[i].count;j++){
                const auto &row=days[years[i].offset+j];
                if(row.date==date)return &row;
            }
            break;
        }
        return nullptr;
    }
    bool working(int date,int weekday)const{
        bool covered;
        auto p=find(date,covered);
        if(p)return p->work;
        if(covered)return weekday>=1&&weekday<=5;
        return workdays::isWorkday(date/10000,date/100%100,date%100,weekday);
    }
};

struct Date {
    int date,wday,lunarDay;
    int8_t lunarMonth;
    bool shortMonth;
    bool matches(const Day &e)const{
        if(!date)return false;
        if(e.repeat==OnceDate)return e.date==date;
        if(e.repeat==EveryMonth){
            // 公历月的最后一天接住缺失的 29、30、31 日，下个月仍按原定日执行。
            return date%100==e.date||(date%100<e.date&&!validDate(date+1));
        }
        if(e.repeat==EverySolar){
            const int md=date%10000;
            return md==e.date||(md==228&&e.date==229&&(date/10000)%4!=0);
        }
        // 表中闰月为负值，只在普通月提醒一次。遇小月，三十改在廿九提醒。
        return lunarMonth==e.date/100&&(lunarDay==e.date%100||
            (shortMonth&&lunarDay==29&&e.date%100==30));
    }
    char lunar[40],term[12];
    void set(int32_t minute){
        *this={};
        if(minute<0)return;
        // 本地 Unix 分钟数已包含时区。按公历日换算，避开 2038 年的 32 位 time_t 边界。
        int days=minute/1440,rest=days,y=1970,m=1;
        if(days>47481)return;
        for(;;++y){
            int len=365+(y%4==0);
            if(rest<len)break;
            rest-=len;
        }
        while(m<12){
            const int widths[]={31,28+(y%4==0),31,30,31,30,31,31,30,31,30,31};
            if(rest<widths[m-1])break;
            rest-=widths[m-1];++m;
        }
        date=y*10000+m*100+rest+1;
        wday=(days+4)%7;
        if(y<2020||y>2050)return;
        const char *const names[]={"小寒","大寒","立春","雨水","惊蛰","春分","清明","谷雨","立夏","小满","芒种","夏至","小暑","大暑","立秋","处暑","白露","秋分","寒露","霜降","立冬","小雪","大雪","冬至"};
        for(int i=m*2-2;i<m*2;i++)if(terms[y-2020][i]==rest+1)snprintf(term,sizeof term,"%s",names[i]);
        const char *const months[]={"正","二","三","四","五","六","七","八","九","十","冬","腊"};
        const char *const nums[]={"十","一","二","三","四","五","六","七","八","九"};
        unsigned lo=0,hi=sizeof(starts)/sizeof(starts[0]);
        while(lo+1<hi){
            unsigned k=(lo+hi)/2;
            if(starts[k].start<=days)lo=k;else hi=k;
        }
        lunarMonth=starts[lo].number;
        const int month=lunarMonth;
        shortMonth=lo+1<sizeof(starts)/sizeof(starts[0])&&starts[lo+1].start-starts[lo].start==29;
        lunarDay=days-starts[lo].start+1;
        const char *tens=lunarDay<=10?"初":lunarDay<20?"十":lunarDay==20?"二":lunarDay<30?"廿":"三";
        snprintf(lunar,sizeof lunar,"农历%s%s月%s%s",month<0?"闰":"",months[(month<0?-month:month)-1],tens,nums[lunarDay%10]);
    }
};

// 只解析指定的无递归结构。长日历不在内存中展开成几千个动态 JSON 节点。
struct Reader {
    const char *p;
    void ws(){while(*p==' '||*p=='\t'||*p=='\r'||*p=='\n')++p;}
    bool take(char c){ws();if(*p!=c)return false;++p;return true;}
    bool digits(uint32_t &v,uint32_t limit){
        if(*p<'0'||*p>'9'||(*p=='0'&&p[1]>='0'&&p[1]<='9'))return false;
        v=0;
        do{
            unsigned d=*p++-'0';
            if(v>(limit-d)/10u)return false;
            v=v*10+d;
        }while(*p>='0'&&*p<='9');
        return true;
    }
    bool integer(int &n,int a,int b){
        ws();bool neg=*p=='-';if(neg)++p;
        uint32_t v;
        if(!digits(v,2147483647u))return false;
        n=neg?-int(v):int(v);return n>=a&&n<=b;
    }
    bool flag(bool &b){
        ws();if(!strncmp(p,"true",4)){p+=4;b=true;return true;}
        if(!strncmp(p,"false",5)){p+=5;b=false;return true;}
        return false;
    }
    bool string(char *dest,unsigned limit){
        if(!take('"'))return false;
        unsigned n=0;
        while(*p!='"'){
            unsigned c=uint8_t(*p);
            if(c<32||n>=limit)return false;
            if(c=='\\'){
                ++p;if(*p!='"'&&*p!='\\'&&*p!='/')return false;
                c=uint8_t(*p);
            }
            if(c>=128){
                unsigned rest=c<224?1:c<240?2:3;
                unsigned d=uint8_t(p[1]);
                if(c<194||c>244||(c==224&&d<160)||(c==237&&d>=160)||(c==240&&d<144)||(c==244&&d>=144)||n+rest>=limit)return false;
                dest[n++]=*p++;
                while(rest--){if((uint8_t(*p)&192)!=128)return false;dest[n++]=*p++;}
            }else dest[n++]=*p++;
        }
        ++p;dest[n]=0;return n!=0;
    }
    int key(const char *keys,unsigned &seen){
        char name[16];
        if(!string(name,15)||!take(':'))return -1;
        for(int i=0;*keys;i++,keys+=strlen(keys)+1)if(!strcmp(keys,name)){
            if(seen&(1u<<i))return -1;
            seen|=1u<<i;return i;
        }
        return -1;
    }
    bool sounds(Config &c,bool radio){
        unsigned seen=0;
        if(!take('{'))return false;
        do{
            int k=key("holiday\0events\0lunar\0terms\0",seen);
            if(k<0)return false;
            ws();
            if(radio?!digits(c.radios[k],UINT32_MAX):!integer(c.clips[k],-1,33))return false;
        }while(take(','));
        return seen==(1u<<Types)-1&&take('}');
    }
    bool identity(Table &out){
        if(!take('"'))return false;
        for(auto &tag:out.audio)for(unsigned n=0;n<8;++n){
            char c=*p++;
            if(c>='0'&&c<='9')tag=(tag<<4)+c-'0';
            else if(c>='a'&&c<='f')tag=(tag<<4)+c-'a'+10;
            else return false;
        }
        if(*p++!='"')return false;
        out.identified=true;return true;
    }
    bool speech(Config &c){
        unsigned seen=0;
        if(!take('{'))return false;
        if(take('}'))return true;
        do{
            const int k=key("holiday\0events\0lunar\0terms\0",seen);
            if(k<0||!string(c.speech[k],96))return false;
        }while(take(','));
        return take('}');
    }
    bool settings(Config &c,bool &hasRadios){
        int legacy=-1;
        unsigned seen=0;if(!take('{'))return false;
        do{
            bool ok;
            switch(key("enabled\0holiday\0terms\0lunar\0events\0minute\0clip\0clips\0radios\0tts\0",seen)){
                case 0:ok=flag(c.enabled);break;
                case 1:ok=flag(c.holiday);break;
                case 2:ok=flag(c.terms);break;
                case 3:ok=flag(c.lunar);break;
                case 4:ok=flag(c.events);break;
                case 5:ok=integer(c.minute,0,1439);break;
                case 6:ok=integer(legacy,-1,33);break;
                case 7:ok=sounds(c,false);break;
                case 8:ok=sounds(c,true);break;
                case 9:ok=speech(c);break;
                default:return false;
            }
            if(!ok)return false;
        }while(take(','));
        if((seen&63)!=63||!(seen&192)||!take('}'))return false;
        if(!(seen&128))for(int &id:c.clips)id=legacy;
        for(unsigned i=0;i<Types;++i)if(c.radios[i]&&c.speech[i][0])return false;
        hasRadios=(seen&256)!=0;
        return true;
    }
    bool row(Day &d,bool rules){
        if(!take('[')||!integer(d.date,1,20991231)||!take(','))return false;
        int work=0;
        if(rules&&(!integer(work,0,1)||!take(',')))return false;
        d.work=work!=0;
        d.repeat=OnceDate;
        if(!string(d.title,48))return false;
        if(rules||!take(','))return validDate(d.date)&&take(']');
        char mode[6];
        if(d.date>1231||!string(mode,5)||!take(']'))return false;
        if(!strcmp(mode,"month")){d.repeat=EveryMonth;return d.date<=31;}
        if(d.date<101)return false;
        if(!strcmp(mode,"solar")){
            d.repeat=EverySolar;
            return validDate(20000000+d.date);
        }
        if(strcmp(mode,"lunar"))return false;
        d.repeat=EveryLunar;
        return d.date%100>=1&&d.date%100<=30;
    }
    bool year(Table &t){
        if(t.nYears>=maxYears||!take('{'))return false;
        auto &y=t.years[t.nYears];y.offset=t.nDays;
        unsigned seen=0;
        do{
            switch(key("year\0label\0days\0",seen)){
                case 0:if(!integer(y.year,1970,2099))return false;break;
                case 1:if(!string(y.label,48))return false;break;
                case 2:
                    if(!take('['))return false;
                    do{
                        if(t.nDays==maxRows||t.nDays-y.offset==366||!row(t.days[t.nDays],true))return false;
                        ++t.nDays;
                    }while(take(','));
                    if(!take(']'))return false;
                    break;
                default:return false;
            }
        }while(take(','));
        if(seen!=7||!take('}'))return false;
        for(unsigned i=0;i<t.nYears;i++)if(t.years[i].year==y.year)return false;
        y.count=t.nDays-y.offset;
        uint32_t bits[39]={};
        for(unsigned j=y.offset;j<t.nDays;j++){
            int d=t.days[j].date,md=d%10000;
            uint32_t mask=1u<<(md%32);
            if(d/10000!=y.year||(bits[md/32]&mask))return false;
            bits[md/32]|=mask;
        }
        ++t.nYears;return true;
    }
    bool readInk(Table &out){
        if(!take('"'))return false;
        unsigned n=0,acc=0,bits=0;
        while(*p!='"'){
            const int c=*p++;
            int value=c>='A'&&c<='Z'?c-'A':c>='a'&&c<='z'?c-'a'+26:c>='0'&&c<='9'?c-'0'+52:c=='+'?62:c=='/'?63:-1;
            if(value<0)return false;
            acc=(acc<<6)|value;bits+=6;
            if(bits>=8){
                if(n==sizeof(out.ink))return false;
                bits-=8;reinterpret_cast<uint8_t*>(out.ink)[n++]=uint8_t(acc>>bits);
            }
        }
        ++p;if(bits||n%sizeof(Glyph))return false;
        out.nGlyph=n/sizeof(Glyph);return true;
    }
    bool read(Table &out,unsigned *revAt=nullptr,unsigned *radioAt=nullptr){
        const char *start=p;
        out.reset();
        if(!take('{'))return false;
        unsigned seen=0;
        do{
            int rev;
            switch(key("rev\0cfg\0years\0events\0ink\0audio\0soundRev\0annual\0schedule\0",seen)){
                case 0:
                    ws();
                    if(revAt)*revAt=unsigned(p-start);
                    if(!integer(rev,1,2147483647))return false;
                    out.rev=rev;break;
                case 1:{
                    bool hasRadios;
                    if(!settings(out.cfg,hasRadios))return false;
                    if(radioAt)*radioAt=hasRadios?0:unsigned(p-start-1);
                    break;
                }
                case 2:
                    if(!take('['))return false;
                    if(!take(']')){
                        do{if(!year(out))return false;}while(take(','));
                        if(!take(']'))return false;
                    }
                    break;
                case 3:
                    if(!take('['))return false;
                    if(!take(']')){
                        do{
                            if(out.nEvents==maxEvents||!row(out.events[out.nEvents],false))return false;
                            ++out.nEvents;
                        }while(take(','));
                        if(!take(']'))return false;
                    }
                    break;
                case 4:if(!readInk(out))return false;break;
                case 5:if(!revAt||!identity(out))return false;break;
                case 6:if(!integer(out.soundRev,0,2147483647))return false;break;
                case 7:if(!integer(rev,1,1))return false;out.annual=true;break;
                case 8:if(!integer(rev,1,1))return false;out.extended=true;break;
                default:return false;
            }
        }while(take(','));
        if(!take('}'))return false;
        ws();return !*p&&(seen&15)==15;
    }
};
} // namespace boxCalendar
