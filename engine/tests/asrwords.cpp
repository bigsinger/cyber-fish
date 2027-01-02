// 只联接指令生成器和应用的映射器，不访问板端或 ESP-SR。
#define ASR_WORDS_TEST
#include "../plugins/asr/words.h"
#include <assert.h>
#include <fstream>
#include <string>
using namespace voiceintent;
static const char *const titles[]={
    "赛博鱼缸","赛博烟花","赛博农场","赛博萌宠","赛博草原","赛博星海","赛博夜市","赛博之城",
    "信仰之光","赛博养花","赛博太阳系","赛博壁炉","赛博时钟","赛博旋转立方体"
};
static const char stations[][34]={"上海新闻","中国之声","江苏音乐","儿童故事","古典音乐","城市之声",
    "新闻广播","经典金曲","中央广播","经济之声","文艺之声","北京交通"};
static Book book;
static Catalog cat{};
static asrWords::List table;
static void expect(const char *text,const char *pinyin){
    for(unsigned i=0;i<table.count;i++)if(!strcmp(table.items[i].text,text)){
        if(pinyin&&strcmp(table.items[i].py,pinyin)){
            fprintf(stderr,"%s -> %s\n",text,table.items[i].py);assert(false);
        }
        return;
    }
    fprintf(stderr,"missing: %s\n",text);assert(false);
}
int main(int argc,char **argv){
    std::ifstream rules(argc>1?argv[1]:"engine/config/voice-commands.txt",std::ios::binary);
    std::ifstream dict(argc>2?argv[2]:"engine/plugins/tts/zh.bin",std::ios::binary);
    std::string input((std::istreambuf_iterator<char>(rules)),{});
    assert(dict.read(reinterpret_cast<char*>(asr_pinyin),sizeof asr_pinyin));
    Error error{};
    assert(book.parse(input.c_str(),error));
    for(unsigned i=0;i<14;i++)strcpy(cat.names[i],titles[i]);
    unsigned checked=0,errors=0;
    for(cat.current=0;cat.current<14;++cat.current){
        table.build(book,cat,stations,12,cat.current);
        assert(table.revision==cat.current&&table.count<=asrWords::capacity);
        for(unsigned i=0;i<table.count;i++){
            const auto &r=table.items[i];
            if(cat.current==0&&argc>3)printf("%s %s\n",r.text,r.py);
            ++checked;
            for(unsigned j=0;j<i;j++)assert(strcmp(table.items[j].py,r.py));
            if(!strstr(r.text,"电台")&&book.match(r.text,cat).kind==Ignore){
                fprintf(stderr,"not mapped: %s -> %s\n",cat.title(),r.text);
                errors++;
            }
        }
        expect("打开鱼缸","da kai yu gang");
        expect("切换到草原","qie huan dao cao yuan");
        expect("切换到时钟","qie huan dao shi zhong");
        expect("亮度调到一百","liang du tiao dao yi bai");
        expect("音量调到五十","yin liang tiao dao wu shi");
        expect("电台中国之声","dian tai zhong guo zhi sheng");
        expect("电台江苏音乐","dian tai jiang su yin yue");
        expect("打开萌宠","da kai meng chong");
        expect("打开太阳系","da kai tai yang xi");
        expect("打开壁炉","da kai bi lu");
        expect("静音","jing yin");
    }
    assert(errors==0);
    cat.current=0;
    assert(book.parse("直达/赛博鱼缸 = 带我看鱼\n音量/30 = 小声一点\n",error));
    table.build(book,cat,nullptr,0,15);
    assert(table.count==2);
    expect("带我看鱼","dai wo kan yu");
    expect("小声一点","xiao sheng yi dian");
    assert(!table.add("带我看鱼"));
    assert(!table.add("eleven"));
    assert(!table.add("一二三四五六七八九十一"));
    printf("asrwords: %u generated commands checked\n",checked);
}
