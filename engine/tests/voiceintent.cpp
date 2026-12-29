// 在任意主机上用 C++11 编译运行，不依赖 Arduino 或设备。
#include "../src/voiceintent.h"
#include <assert.h>
#include <stdio.h>

static const char *const titles[] = {
    "赛博鱼缸", "赛博烟花", "赛博农场", "赛博萌宠", "赛博草原",
    "赛博星海", "赛博夜市", "赛博之城", "信仰之光", "赛博养花",
    "赛博太阳系", "赛博壁炉", "赛博时钟", "赛博旋转立方体"
};
static void check(const char *text, int index) {
    for (unsigned i = 0; i < sizeof(titles)/sizeof(*titles); ++i) {
        bool m = voiceintent::matches(text, titles[i]);
        if (m != (int(i) == index)) {
            fprintf(stderr, "匹配错误 %s / %s\n", text ? text : "(null)", titles[i]);
            assert(false);
        }
    }
}
int main() {
    for (unsigned i = 0; i < sizeof(titles)/sizeof(*titles); ++i) {
        char command[128];
        snprintf(command, sizeof command, "请帮我切换到「%s」！", titles[i]);
        check(command, i);
        snprintf(command, sizeof command, "打开%s", titles[i] + (i == 8 ? 0 : 6));
        check(command, i);
    }
    check("切换到赛博鱼缸", 0);
    check("帮我打开时钟", 12);
    check("放一场烟花", 1);
    check("小智，放个烟花吧。", 1);
    check("你好，小智！切换至养花。", 9);
    check("请切换玩法到太阳系", 10);
    check("你好小智，请把玩法换成“太阳系”主题。", 10);
    check("  进入　《赛博 养花》 !", 9);
    check("请给我打开一下花园", 9);
    check("麻烦你切换一下到星空模式", 5);
    check("帮我切换到城市", 7);
    check("小智同学，切回立方体。", 13);
    check("请把当前玩法换成宠物吧！", 3);
    check("你好，小智。给我打开一下时钟，谢谢。",12);
    check("打开时钟，",12);
    check("<|zh|><|NEUTRAL|>打 开 时 钟。",12);
    check("嗯，打开赛博时钟啊。",12);
    check("打开始终。",12);
    const char *const spoken[] = {
        "浴缸", "烟火", "农厂", "萌虫", "草园", "心海", "夜视", "之称", "信阳之光",
        "氧化", "太阳西", "避炉", "始终", "旋转魔方"
    };
    for (unsigned i = 0; i < sizeof(spoken)/sizeof(*spoken); ++i) {
        char cmd[192];
        snprintf(cmd, sizeof cmd, "你好，小智，帮我切换到赛波%s模式吧。", spoken[i]);
        check(cmd, i);
        snprintf(cmd, sizeof cmd, "我想看一下塞博%s，谢谢！", spoken[i]);
        check(cmd, i);
    }
    check("<|zh|><|NEUTRAL|>切换到赛博鱼缸。",0);
    check("切 换 到 赛 伯 渔 缸",0);
    check("帮我把场景切回到塞波魚缸看看",0);
    check("切换一下玩法到赛博浴缸这个主题呗",0);
    check("小智，把画面换成赛博鱼缸的画面吧",0);
    check("换到信仰之光",8);
    check("换成赛博城市",7);
    check("赛博鱼缸怎么切换？",-1);
    check("别切换到赛波浴缸",-1);
    check("切换到渔缸还是烟花",-1);
    check("切到塞博星空再打开时钟",-1);
    check("换到赛博夜市吗",-1);
    const char *reject[] = {
        nullptr, "", "烟花", "赛博时钟", "赛博", "你好小智", "应该怎么切换到赛博鱼缸？",
        "请不要切换到鱼缸", "不要放烟花", "别打开时钟", "先打开壁炉，再打开养花",
        "打开时钟好吗", "打开时钟？", "放一场烟花吗？", "播放太阳系的介绍。",
        "我想知道，打开时钟会怎样", "切换到农场和草原", "打开鱼缸或烟花",
        "打开鱼缸，别打开烟花", "放一场壁炉", "我喜欢烟花", "请打开时钟。再打开壁炉。",
        "帮我打开“时钟", "切换到未知玩法", "切换到", "换一个", "打开时钟\n关闭声音"
    };
    for (const char *s : reject) check(s, -1);
    assert(voiceintent::matches("切到月球", "赛博月球"));
    assert(voiceintent::matches("打开猫和狗", "猫和狗"));
    assert(!voiceintent::matches("打开", nullptr));
    assert(!voiceintent::matches("打开", ""));
    assert(!voiceintent::matches("打开", "赛博"));
    assert(!voiceintent::matches("打开月球", "月球|太阳"));
    puts("voiceintent OK");
}