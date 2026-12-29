#pragma once
#include <stdint.h>

// 中国大陆统一放假与调休。日期均为十进制 月×100+日，区间含首尾，未填的槽为 0。
// 依据国务院办公厅年度通知，来源和更新办法见 docs/development/法定工作日.md。
namespace workdays {
struct Break { uint16_t start,end; };
struct Calendar { Break holidays[7]; uint16_t shifts[6]; };
constexpr int firstYear=2025;
constexpr Calendar calendars[]={
    // 2025 年中秋与国庆合并
    {{{101,101},{128,204},{404,406},{501,505},{531,602},{1001,1008}},
     {126,208,427,928,1011}},
    // 2026 年
    {{{101,103},{215,223},{404,406},{501,505},{619,621},{925,927},{1001,1007}},
     {104,214,228,509,920,1010}},
    // 2027 年
    {{{101,103},{205,213},{403,405},{501,505},{609,609},{915,915},{1001,1007}},
     {131,214,508,926,1009}}
};
constexpr int lastYear=firstYear+int(sizeof(calendars)/sizeof(calendars[0]))-1;

inline bool covered(int year){
    return year>=firstYear&&year<=lastYear;
}

// 传入已校时的本地公历日期，月份 1～12，星期沿用 tm_wday 的周日 0 到周六 6。
inline bool isWorkday(int year,int month,int day,int wday){
    if(month<1||month>12||day<1||day>31||wday<0||wday>6)return false;
    const bool weekday=wday>=1&&wday<=5;
    if(!covered(year))return weekday;
    const auto &c=calendars[year-firstYear];
    const int md=month*100+day;
    if(weekday){
        for(const auto &h:c.holidays)if(md>=h.start&&md<=h.end)return false;
    }else{
        for(auto shift:c.shifts)if(md==shift)return true;
    }
    return weekday;
}
} // namespace workdays
