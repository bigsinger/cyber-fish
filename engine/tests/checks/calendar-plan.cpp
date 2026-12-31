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
    for(const char *bad:{
       R"("events":[],"years":[],"ink":"AAA")",R"("events":[],"years":[],"foo":true)",
       R"("events":[],"years":[],"events":[])",R"("events":[[20290229,"X"]],"years":[])",
       R"("events":[[20260229,"X"]],"years":[])",R"("events":[[20260201,""]],"years":[])",
       R"("events":[],"years":[{"label":"CN","year":2027,"days":[[20280102,0,"X"]]}])",
       R"("events":[],"years":[{"label":"CN","year":2027,"days":[[20270102,0,"X"],[20270102,1,"Y"]]}])",
       R"("events":[],"years":[{"label":"CN","year":2027,"days":[[20270102,2,"X"]]}])"
    })assert(!load(bad));
    assert(load(R"("events":[[20280229,"leap"],[20991231,"last"]],"years":[])"));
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
