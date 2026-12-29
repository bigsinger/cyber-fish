// 用逐日例外清单独立检查固件的连续放假区间，包含跨月、跨年和未覆盖年份。
#include <assert.h>
#include <stdio.h>
#include "workdays.h"

static bool listed(const int *days,int md){
    for(;*days;++days)if(md==*days)return true;
    return false;
}
int main(){
    // 与普通周一到周五安排不同的日期，休假只列平日，补班只列周末。
    const int rest[][20]={
        {101,128,129,130,131,203,204,404,501,502,505,602,1001,1002,1003,1006,1007,1008},
        {101,102,216,217,218,219,220,223,406,501,504,505,619,925,1001,1002,1005,1006,1007},
        {101,205,208,209,210,211,212,405,503,504,505,609,915,1001,1004,1005,1006,1007}
    };
    const int makeUp[][7]={
        {126,208,427,928,1011},
        {104,214,228,509,920,1010},
        {131,214,508,926,1009}
    };
    const int lengths[]={31,28,31,30,31,30,31,31,30,31,30,31};
    int weekday=1,total=0; // 2024-01-01 周一
    assert(workdays::firstYear==2025&&workdays::lastYear==2027);
    for(int y=2024;y<=2028;++y){
        const bool known=y>=2025&&y<=2027;
        assert(workdays::covered(y)==known);
        int count=0;
        for(int m=1;m<=12;++m){
            int days=lengths[m-1]+(m==2&&y%4==0);
            for(int d=1;d<=days;++d){
                bool expected=weekday>=1&&weekday<=5;
                if(known){
                    int md=m*100+d;
                    if(listed(rest[y-2025],md)){assert(expected);expected=false;}
                    if(listed(makeUp[y-2025],md)){assert(!expected);expected=true;}
                }
                bool actual=workdays::isWorkday(y,m,d,weekday);
                if(actual!=expected)fprintf(stderr,"workday mismatch %04d-%02d-%02d\n",y,m,d);
                assert(actual==expected);
                count+=actual;
                ++total;
                weekday=(weekday+1)%7;
            }
        }
        if(known)assert(count==248);
    }
    assert(total==1827);
    assert(!workdays::isWorkday(2026,0,15,4));
    assert(!workdays::isWorkday(2026,13,1,4));
    assert(!workdays::isWorkday(2026,1,0,4));
    assert(!workdays::isWorkday(2026,1,32,4));
    assert(!workdays::isWorkday(2026,1,4,7));
    printf("PASS %d dates, mainland China 2025-2027 and weekday fallback\n",total);
}
