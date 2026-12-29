// 在任意主机上用 C++11 编译运行，不依赖 Arduino 或设备。
#include "../src/voiceintent.h"
#include <assert.h>
#include <stdio.h>

static const char *const titles[] = {
    "赛博鱼缸", "赛博烟花", "赛博农场", "赛博萌宠", "赛博草原",
    "赛博星海", "赛博夜市", "赛博之城", "信仰之光", "赛博养花",
    "赛博太阳系", "赛博壁炉", "赛博时钟", "赛博旋转立方体"
};
#include <fstream>
#include <string>
using namespace voiceintent;
static Catalog catalog={};
static Book book;
static int total;
static void expect(const char *p,Kind kind,int value=-1){
    Action a=book.match(p,catalog);
    ++total;
    if(a.kind!=kind||a.value!=value){
        fprintf(stderr,"指令 %s 返回 %d/%d，预期 %d/%d\n",p?p:"(null)",int(a.kind),a.value,int(kind),value);
        assert(false);
    }
}
static void check(const char *p,int n){expect(p,n<0?Ignore:Theme,n);}
int main(int argc,char **argv){
    std::ifstream f(argc>1?argv[1]:"engine/config/voice-commands.txt",std::ios::binary);
    std::string file((std::istreambuf_iterator<char>(f)),{});
    Error error{};
    if(!book.parse(file.c_str(),error)){
        fprintf(stderr,"第 %u 行 %s\n",error.line,error.reason);return 1;
    }
    for(unsigned i=0;i<14;++i)snprintf(catalog.names[i],46,"%s",titles[i]);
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
    snprintf(catalog.names[14],46,"赛博月球");
    snprintf(catalog.names[15],46,"猫和狗");
    check("切到月球",14);
    check("打开猫和狗",15);
    check("更换鱼缸",0);
    check("更换一下主题为星海",5);
    check("请切换场景到壁炉",11);
    check("放个烟火",1);
    expect("触发互动喂鱼",Effect,0);
    expect("关一下声音",Volume,0);
    check("帮我换个赛博时钟吧",12);
    check("更换为信仰之光",8);
    check("切换到赛博夜市",6);
    expect("把声音调到百分之五十", Volume,50);
    expect("小智，请把屏幕的亮度调到 80% 吧",Brightness,80);
    expect("把声音关掉",Volume,0);
    expect("关声音",Volume,0);
    expect("音量调到零",Volume,0);
    expect("调节音量到１００％。",Volume,100);
    expect("声音调到三成五",Volume,35);
    expect("音量调到一百",Volume,100);
    expect("音量调到最大",Volume,100);
    expect("把声音打开",Volume,101);
    expect("屏幕亮度调到一半",Brightness,50);
    expect("帮我把亮度调到最低",Brightness,0);
    expect("关屏幕",Brightness,0);
    expect("小智，关机。",Off);
    expect("触发喂食",Effect,0);
    expect("喂鱼",Effect,0);
    expect("来个爱心泡泡",Effect,5);
    for(auto p:{"不要关机","关机？","怎么关机","关机吗","请不要关掉声音","不想喂鱼了","喂鱼还是钓鱼",
                "先喂食再关机","如果关机会怎样","把亮度调到101","音量调到-1","音量 5.5","声音调到一百二",
                "声音调到5，5","不要把亮度调到零","将声音调到60然后关机","声音调到20亮度调到60","音量调整到多少","启动秒表"})
        expect(p,Ignore);
    for(unsigned n=0;n<=100;n++){
        char cmd[128];
        snprintf(cmd,sizeof cmd,"将声音设置为%u%%",n);expect(cmd,Volume,int(n));
        snprintf(cmd,sizeof cmd,"屏幕亮度%u",n);expect(cmd,Brightness,int(n));
    }
    // 检查 14 个主题包内所有互动的命中目标，且别名只在对应主题有效。
    int buttons=0;
    for(unsigned j=0;j<14;j++){
        catalog.current=j;
        for(int k=0;k<8;k++){
            const char *name=book.buttonName(catalog,k);
            assert(*name);
            expect(name,Effect,k);
        }
    }
    for(unsigned j=0;j<14;j++){
        catalog.current=j;
        for(unsigned i=0;i<book.count;i++){
            auto &r=book.rules[i];
            if(r.kind!=Effect||strcmp(book.scope(r),catalog.title()))continue;
            ++buttons;
            snprintf(catalog.buttons[r.value],32,"%s",book.word(r.begin));
        }
        for(unsigned i=0;i<book.count;i++){
            auto &r=book.rules[i];
            if(r.kind!=Effect||strcmp(book.scope(r),catalog.title()))continue;
            for(unsigned k=r.begin;k<r.end;k++){
                expect(book.word(k),Effect,r.value);
                expect((std::string("请帮我触发")+book.word(k)+"吧").c_str(),Effect,r.value);
            }
        }
        if(j)expect("喂鱼",Ignore);
    }
    assert(buttons==112);
    catalog.current=14;
    snprintf(catalog.buttons[2],32,"登月");
    expect("登月",Effect,2);
    assert(!strcmp(book.buttonName(catalog,2),"登月"));
    assert(book.buttonName(catalog,9)[0]==0);
    assert(book.parse("切换=带我去\r\n直达/赛博月球=去看月亮\n主题/赛博月球=月宫\n互动/赛博月球/3=登上月球\n音量/36=轻点声\n亮度/80=阅读亮度\n",error));
    expect("带我去月宫",Theme,14);
    expect("去看月亮",Theme,14);
    expect("登上月球",Effect,2);
    expect("登月",Effect,2);
    expect("轻点声",Volume,36);
    expect("阅读亮度",Brightness,80);
    expect("关机",Ignore);
    expect("切换到鱼缸",Ignore);
    assert(book.parse("切换=换\n主题/赛博草原=月球",error));
    expect("换月球",Ignore);
    for(auto p:{"","  # 只有注释","#x\n关机 = ","关机=关机|","切换=打开||切换","执行脚本=启动",
                "主题/=鱼缸","互动/赛博鱼缸/0=喂鱼","互动/赛博草原/9=小羊","音量/120=大声","音量/-1=低",
                "亮度/恢复=打开","音量/5=轻点\n音量/10=轻点","关机=关机\n亮度/0=关机","关机=\xF0\x80\x80\x80"})
        assert(!book.parse(p,error));
    assert(!book.parse(std::string(maxBytes+1,'c').c_str(),error));
    printf("voiceintent OK: %d phrases, %d buttons\n",total,buttons);
}
