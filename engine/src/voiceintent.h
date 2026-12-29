#pragma once
#include <string.h>

// 只匹配整句、单一、肯定的操作。调用方在已安装玩法中查找唯一命中项。
namespace voiceintent {
namespace detail {
inline const char *spaces(const char *p) {
    while (*p) {
        if (*p == ' ' || *p == '\t') ++p;
        else if (!strncmp(p, "　", 3)) p += 3;
        else break;
    }
    return p;
}

// 参数是固定词表，较长的词在前。只有完整匹配才推进输入位置。
inline bool take(const char *&p, const char *words) {
    for (;;) {
        const char *q = p;
        while (*words && *words != '|' && *q == *words) { ++words; ++q; }
        if (!*words || *words == '|') { p = spaces(q); return true; }
        words = strchr(words, '|');
        if (!words) return false;
        ++words;
    }
}

inline bool literal(const char *&p, const char *title) {
    const char *q = p;
    title = spaces(title);
    if (!*title) return false;
    while (*title) {
        if (*title++ != *q++) return false;
        title = spaces(title);
        q = spaces(q);
    }
    p = q;
    return true;
}

// 固定别名按包的正式名称绑定。先剥离转写出的口头前缀，再消费一个完整标题。
// 不能用 contains 或全句近似匹配，否则否定句和提问中的玩法名也会触发。
inline bool target(const char *&p, const char *name) {
    if (literal(p, name)) return true;
    const bool cyber = !strncmp(name, "赛博", 6);
    if (!cyber && strcmp(name, "信仰之光")) return false;
    if (cyber) name += 6;
    take(p, "赛博|赛波|赛柏|赛播|赛伯|赛搏|赛勃|塞博|塞波|塞伯|塞播|賽博|賽波|Cyber|cyber|CYBER");
    if (literal(p, name)) return true;
    if (!strcmp(name, "鱼缸")) return take(p, "电子鱼缸|水族箱|水族馆|浴缸|渔缸|魚缸|漁缸|鱼钢|鱼刚|鱼岗|鱼港|鱼肛|鱼干|浴钢|渔港|余刚|养鱼");
    if (!strcmp(name, "烟花")) return take(p, "烟火|煙花|煙火|焰火|烟华|烟画|燕花");
    if (!strcmp(name, "农场")) return take(p, "農場|农厂|农常|农庄|农田");
    if (!strcmp(name, "萌宠")) return take(p, "萌寵|萌虫|蒙宠|萌崇|萌冲|宠物");
    if (!strcmp(name, "草原")) return take(p, "大草原|草园|草源|草缘|草地");
    if (!strcmp(name, "星海")) return take(p, "星空|星河|星际|心海|新海|星骸|兴海");
    if (!strcmp(name, "夜市")) return take(p, "夜视|夜事|叶氏|夜是|夜式|夜食|夜景");
    if (!strcmp(name, "之城")) return take(p, "未来之城|城市|都市|之层|智城|之称|之成|之诚|支撑|直城|之晨|城");
    if (!strcmp(name, "信仰之光")) return take(p, "信仰的光|信阳之光|信仰知光|信仰之广|信仰");
    if (!strcmp(name, "养花")) return take(p, "養花|氧化|洋花|阳花|杨花|花园|种花|花房");
    if (!strcmp(name, "太阳系")) return take(p, "太陽系|太阳係|太阳戏|太阳溪|太阳西|太阳细|太阳|行星");
    if (!strcmp(name, "壁炉")) return take(p, "壁爐|碧炉|避炉|闭炉|毕露|壁卢|壁芦|壁如|火炉");
    if (!strcmp(name, "时钟")) return take(p, "桌面时钟|数字时钟|始终|时中|时忠|时种|石钟|鐘錶|時鐘|钟表");
    if (!strcmp(name, "旋转立方体")) return take(p, "旋轉立方體|旋转的立方体|旋转正方体|旋转魔方|旋转方块|旋转立方|立方体|立方體|正方体|立方|魔方");
    return false;
}
} // namespace detail

inline bool matches(const char *text, const char *themeName) {
    using namespace detail;
    if (!text || !themeName || !*themeName) return false;
    // 仅移除识别模型的元标记、标点、语气词和空格，保留否定、多指令与问句检查。
    const char *p=spaces(text);
    while(!strncmp(p,"<|",2)){
        const char *q=strstr(p+2,"|>");
        if(!q||q-p>40)return false;
        p=spaces(q+2);
    }
    char clean[384];unsigned n=0;
    while(*p){
        if(take(p,"，|,|。|！|!|…|、|：|:|.|　"))continue;
        if(n+1>=sizeof clean)return false;
        clean[n++]=*p++;p=spaces(p);
    }
    clean[n]=0;p=clean;
    take(p,"嗯嗯|嗯|呃|啊|哎|诶|那个");
    take(p,"你好小智|你好小志|你好小知|小智同学|小智|小志|小知");
    take(p,"嗯嗯|嗯|呃|啊|哎|诶|那个");
    take(p, "麻烦你|麻烦|请你|请");
    take(p, "能不能帮我|帮我|给我|替我|帮忙|我想要|我想|我要");
    take(p, "现在|直接");
    take(p, "把当前的玩法|把当前玩法|把这个玩法|把当前场景|把这个场景|把玩法|把主题|把场景|把屏幕|把画面");
    if (take(p, "放一场|放一个|放个|放一下|放|来一场|燃放")) {
        if (strcmp(themeName, "赛博烟花")) return false;
    } else if (take(p, "切换|切換|切回到|切到|切回|切|转换|切幻|切患|更换|换|換|跳转|返回|回到|调回")) {
        take(p, "一下子|一下|下");
        take(p, "玩法到|主题到|模式到|场景到|界面到|回到|成为|到|道|为|成|回|至|去");
    } else if (take(p, "打开|打開|开启|启用|进入|播放|显示|启动|调出|调到|调成|调为|看看|看一下|看|来一个|来个")) {
        take(p, "一下子|一下|下");
    } else return false;
    take(p,"一下子|一下");
    take(p,"一个|这个|那个|个|我的|你的");
    take(p, "玩法|主题|场景");
    take(p, "叫做|名为");
    const char *close = take(p, "「") ? "」" : take(p, "“") ? "”" : take(p, "《") ? "》" : nullptr;
    if (!target(p, themeName) || (close && !take(p, close))) return false;
    take(p, "这个|那个|的");
    take(p, "主题玩法|主题模式|显示模式|主题|玩法|模式|场景|界面|显示|画面");
    take(p,"看一下|试一下|看看|试试|一下");
    take(p,"了吧|吧|啊|呀|哦|啦|哈|呗|喔|哟|呢|嘛");
    take(p,"谢谢你|谢谢");
    return !*p;
}
} // namespace voiceintent
