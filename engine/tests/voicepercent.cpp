// 主机离线测试，使用支持 UTF-8 的 C++11 编译器即可。
#include "../src/voicepercent.h"
#include <stdio.h>

static unsigned checks = 0, failures = 0;
static void check(const char *text, int expected) {
    const int actual = voicepercent::parse(text);
    ++checks;
    if (actual != expected) {
        fprintf(stderr, "输入 %s，期望 %d，实际 %d\n", text ? text : "(null)", expected, actual);
        ++failures;
    }
}

int main() {
    // 全范围检查十进制数字和中文读法，覆盖边界附近的越界数值。
    const char *const digits[] = {"零","一","二","三","四","五","六","七","八","九"};
    for (int i = 0; i <= 110; ++i) {
        char text[48];
        const int expected = i <= 100 ? i : -1;
        snprintf(text, sizeof text, "%d", i);
        check(text, expected);
        snprintf(text, sizeof text, "%d%%", i);
        check(text, expected);
        snprintf(text, sizeof text, "百分之%d", i);
        check(text, expected);
        if (i >= 100) continue;
        snprintf(text, sizeof text, "%s%s%s", i >= 20 ? digits[i/10] : "",
                 i >= 10 ? "十" : "", i < 10 || i%10 ? digits[i%10] : "");
        check(text, i);
        char percent[64];
        snprintf(percent, sizeof percent, "百分之%s", text);
        check(percent, i);
    }
    const struct { const char *text; int value; } valid[] = {
        {"一百",100}, {"一百％",100}, {"百分之一百",100}, {"百分之百",100},
        {"五零",50}, {"一零零",100}, {"五〇",50}, {"六十趴",60}, {"二十五%",25},
        {"半",50}, {"一半",50}, {"七成",70}, {"十成",100}, {"三成五",35},
        {"两成",20}, {"一成半",15}, {"3成5",35}, {"10成",100}, {"零成",0},
        {"０％",0}, {"５０％",50}, {"１００",100}, {"百分之９７",97},
        {"最小",0}, {"最大",100}, {"最高",100}, {"最低",0}
    };
    for (const auto &v : valid) check(v.text, v.value);
    const char *const invalid[] = {
        nullptr, "", " ", "%", "％", "百分之", "成", "趴", "负一", "-1", "+1",
        "5.5", "3.0%", "十点五", "百分之三点五", "1e2", "101%", "一百零一",
        "一百一", "两百", "十成五", "十一成", "十成半", "三成五十", "二十五成",
        "50 60", "20和30", "50%50%", "五十六十", "五十5", "5五", "5\n",
        "百分之五十趴", "百分之20%", "50%%", "半%", "十零", "零十", "十十",
        "最大音量", "音量最大", "到50", "调小", "50左右", "最大最小", "七成吗",
        "9999999999999999999999999999", "00000000000000000001", "\xe4", "三\xe4\xb8"
    };
    for (const char *text : invalid) check(text, -1);
    printf("voicepercent %u checks, %u failed\n", checks, failures);
    return failures ? 1 : 0;
}
