// C++14。逐日走过全部农历月、闰月和节气，额外校验 JSON 接收边界。
#include <cassert>
#include <cstdlib>
#include <string>
#include "../../plugins/calendar/plan.h"
using namespace boxCalendar;
static Table data;
static bool load(const std::string &fields){
    std::string text=std::string("{\"rev\":1,\"cfg\":{\"enabled\":true,\"holiday\":true,\"terms\":true,")+
        "\"lunar\":false,\"events\":true,\"minute\":1439,\"clip\":-1},"+fields+"}";
    return Reader{text.c_str()}.read(data);
}
int main(int argc,char **argv){
    assert(load(u8R"("years":[{"label":"调休","year":2026,"days":[[20260110,1,"补班"],[20260112,0,"放假"]]}],"events":[[20261225,"圣诞节"]])"));
    assert(data.working(20260110,6)&&!data.working(20260112,1));
    assert(data.working(20260101,4)); // 该年整份覆盖，未列出的日子按周一至周五
    assert(!data.working(20250101,3)); // 其他年份仍然查内置表
    assert(load(R"("events":[],"years":[],"ink":"AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA")"));
    assert(data.nGlyph==1&&!data.working(20260101,4));
    assert(load(R"("events":[[31,"month end","month"],[1,"first","month"]],"years":[],"schedule":1)"));
    assert(data.extended&&data.hasExtended());
    for(auto date:{20280229,20290228,20280331,20280430,20281231}){
        Date d{};d.date=date;assert(d.matches(data.events[0]));
        --d.date;assert(!d.matches(data.events[0]));
        d.date=date/100*100+1;assert(d.matches(data.events[1]));
    }
    assert(!load(R"("events":[[32,"bad","month"]],"years":[])"));
    assert(!load(R"("events":[[1,"bad","lunar"]],"years":[])"));
    assert(!load(R"("events":[[0,"bad","month"]],"years":[])"));
    static_assert(sizeof(Day)==56,"repeat must fit in existing alignment padding");
    assert(load(u8R"("events":[[229,"公历生日","solar"],[601,"六月","lunar"],[630,"六月末","lunar"],[20250228,"仅本次"]],"years":[],"annual":1)"));
    assert(data.annual&&data.hasAnnual()&&data.nEvents==4);
    int solar=0,june=0,juneLast=0,once=0;
    Date now{};
    for(int i=0;i<47482;++i){
        now.set(i*1440);
        if(now.matches(data.events[0])){
            assert(now.date%10000==((now.date/10000)%4?228:229));++solar;
        }
        if(now.matches(data.events[1])){
            assert(!strcmp(now.lunar,u8"农历六月初一"));++june;
        }
        if(now.matches(data.events[2])){
            Date next{};next.set((i+1)*1440);
            assert(now.lunarMonth==6&&next.lunarDay==1);++juneLast;
        }
        if(now.matches(data.events[3])){assert(now.date==20250228);++once;}
    }
    assert(solar==130&&june==31&&juneLast==31&&once==1);
    for(const char *bad:{
       R"("events":[[101,"bad"]],"years":[])",
       R"("events":[[101,"bad","weekly"]],"years":[])",
       R"("events":[[230,"bad","solar"]],"years":[])",
       R"("events":[[231,"bad","lunar"]],"years":[])",
       R"("events":[[1301,"bad","lunar"]],"years":[])",
       R"("events":[[20250101,"bad","solar"]],"years":[])",
       R"("events":[],"years":[],"annual":2)",
       R"("events":[],"years":[],"ink":"AAA")",R"("events":[],"years":[],"foo":true)",
       R"("events":[],"years":[],"events":[])",R"("events":[[20290229,"X"]],"years":[])",
       R"("events":[[20260229,"X"]],"years":[])",R"("events":[[20260201,""]],"years":[])",
       R"("events":[],"years":[{"label":"CN","year":2027,"days":[[20280102,0,"X"]]}])",
       R"("events":[],"years":[{"label":"CN","year":2027,"days":[[20270102,0,"X"],[20270102,1,"Y"]]}])",
       R"("events":[],"years":[{"label":"CN","year":2027,"days":[[20270102,2,"X"]]}])"
    })assert(!load(bad));
    assert(load(R"("events":[[20280229,"leap"],[20991231,"last"]],"years":[])"));
    assert(!data.annual&&!data.hasAnnual());
    auto clips=[](const std::string &sound){
        std::string body=std::string(R"({"rev":21,"cfg":{"enabled":true,"minute":45,")")+
            R"(events":true,"holiday":false,"terms":false,"lunar":true,)"+sound+R"(},"events":[],"years":[]})";
        return Reader{body.c_str()}.read(data);
    };
    assert(clips(R"("clip":8)"));
    for(int id:data.cfg.clips)assert(id==8);
    for(const std::string extra:{"",",\"clip\":-1"}){
        assert(clips(R"("clips":{"events":11,"holiday":0,"lunar":33,"terms":-1})"+extra));
        assert(data.cfg.clips[Holiday]==0&&data.cfg.clips[Events]==11);
        assert(data.cfg.clips[Lunar]==33&&data.cfg.clips[Terms]==-1);
    }
    for(const char *bad:{
        R"("clips":{"events":2,"holiday":1,"lunar":-1})",
        R"("clips":{"events":34,"holiday":1,"lunar":-1,"terms":2})",
        R"("clips":{"events":1,"holiday":1,"lunar":-2,"terms":2})",
        R"("clips":{"events":2,"holiday":1,"lunar":-1,"terms":2,"events":5})",
        R"("clips":{"events":2,"holiday":1,"lunar":-1,"terms":false})",
        R"("clip":3,"clip":4)"
    })assert(!clips(bad));
    assert(!load(R"("events":[],"years":[],"audio":"00000000000000000000000000000000")"));
    Date d={};int last=0,termsFound=0,n=0,leaps=0;
    for(int i=0;i<47482;i++){
        d.set(i*1440);
        assert(validDate(d.date)&&d.date>last&&d.wday==(i+4)%7);
        last=d.date;
        if(d.date<20200101||d.date>20501231){
            assert(!d.lunarDay&&!*d.lunar&&!*d.term);continue;
        }
        ++n;
        if(d.lunarDay==1&&strstr(d.lunar,u8"闰"))++leaps;
        assert(d.lunarDay>=1&&d.lunarDay<=30&&strlen(d.lunar)>6);
        if(*d.term)++termsFound;
        if(d.date==20250203)assert(!strcmp(d.term,u8"立春"));
        if(d.date==20250725)assert(!strcmp(d.lunar,u8"农历闰六月初一"));
        if(d.date==20260217||d.date==20270206)assert(!strcmp(d.lunar,u8"农历正月初一"));
        if(argc>1&&!strcmp(argv[1],"--csv"))printf("%d,%s,%s\n",d.date,d.lunar,d.term);
    }
    assert(last==20991231&&termsFound==24*31&&n==11323&&leaps>10);
    d.set(-1);assert(!d.date);
    printf("%d Gregorian days, %d lunar days, %d terms, %d leap months\n",47482,n,termsFound,leaps);
}
