#pragma once
#include <string.h>

namespace voicepercent {
namespace detail {
template <size_t N>
inline bool take(const char *&p, const char (&word)[N]) {
    if (strncmp(p, word, N - 1)) return false;
    p += N - 1;
    return true;
}

// 只消费一个数字。中文数字和阿拉伯数字不拼接，避免两段转写被误读。
inline int digit(const char *&p, bool chinese) {
    if (!chinese && *p >= '0' && *p <= '9') return *p++ - '0';
    if (chinese && take(p, "〇")) return 0;
    if (chinese && (take(p, "两") || take(p, "兩"))) return 2;
    const char *digits = chinese ? "零一二三四五六七八九" : "０１２３４５６７８９";
    for (int i = 0; i < 10; ++i) {
        if (!strncmp(p, digits + 3 * i, 3)) {
            p += 3;
            return i;
        }
    }
    return -1;
}

inline int number(const char *&p) {
    int first = digit(p, false);
    const bool chinese = first < 0;
    if (chinese) {
        first = digit(p, true);
        if (first == 1 && take(p, "百")) return 100;
        if (first != 0 && take(p, "十")) {
            const int units = digit(p, true);
            // “十”与“一十”均为 10，“十零”不是合法读法。
            if (units == 0) return -1;
            return (first < 0 ? 1 : first) * 10 + (units < 0 ? 0 : units);
        }
    }
    if (first < 0) return -1;
    const int second = digit(p, chinese);
    if (second < 0) return first;
    const int value = first * 10 + second;
    const int third = digit(p, chinese);
    if (third < 0) return value;
    return value == 10 && third == 0 ? 100 : -1;
}
} // namespace detail

// 仅解析已去空格的数值部分。固定次数读取，必须整串匹配，不截断也不钳位。
inline int parse(const char *text) {
    using namespace detail;
    if (!text || !*text) return -1;
    const char *p = text;
    if (take(p, "最大") || take(p, "最高")) return *p ? -1 : 100;
    if (take(p, "最小") || take(p, "最低")) return *p ? -1 : 0;
    if (take(p, "一半") || take(p, "半")) return *p ? -1 : 50;
    const bool percent = take(p, "百分之");
    if (percent && take(p, "百")) return *p ? -1 : 100;
    int value = number(p);
    if (value < 0) return -1;
    if (!percent) {
        if (take(p, "成")) {
            if (value > 10) return -1;
            value *= 10;
            if (*p) {
                int units = take(p, "半") ? 5 : digit(p, true);
                if (units < 0) units = digit(p, false);
                if (units < 0) return -1;
                value += units;
            }
        } else if (*p && !take(p, "%") && !take(p, "％") && !take(p, "趴")) {
            return -1;
        }
    }
    return !*p && value <= 100 ? value : -1;
}
} // namespace voicepercent
