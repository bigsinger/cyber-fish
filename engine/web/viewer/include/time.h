#pragma once
// 时间与日历由开发板计算。仅满足未使用的校时函数的类型检查。
using time_t=long long;
struct tm {int tm_mon,tm_mday,tm_wday,tm_hour,tm_min,tm_sec;};
tm *gmtime_r(const time_t*,tm*);
