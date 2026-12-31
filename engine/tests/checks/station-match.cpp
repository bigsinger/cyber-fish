// 本地模拟转写及任意目录顺序，测试不联网、不调用麦克风或电台。
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <initializer_list>
#include "../../src/stationmatch.h"

namespace sm=stationMatch;
struct Row {int id;const char *title;};
static const Row items[]={
    {11,"英语·慢速英语"},{12,"英语·Fun Kids Junior"},{13,"英语·英式喜剧一台"},
    {14,"英语·美式喜剧"},{15,"英语·加拿大 CJME 访谈"},{16,"国际·新西兰太平洋台"},
    {17,"国际·夏威夷 HPR-1"},{18,"国际·旧金山 KEST 多语"},{19,"新闻·星岛中文粤语"},
    {20,"新闻·星岛中文国语"},{21,"新闻·Replay 中文快讯"},{22,"新闻·得州 KERA 公共广播"},
    {23,"音乐·WUMB 当代民谣"},{24,"音乐·狮城粤语金曲"},{25,"音乐·凯尔特民谣"},
    {26,"音乐·新西兰音乐厅"},{27,"音乐·夏威夷古典乐"},{28,"音乐·丹佛 KUVO 爵士"},
    {29,"故事·英国经典广播剧"},{30,"故事·科幻广播剧"},{31,"故事·英式喜剧二台"},
    {32,"知识·新西兰深度访谈"},{33,"知识·费城 WHYY 人文"},{34,"知识·WUMB 原声音乐营"},
    {108,"新闻·BBC国际英语"},{203,"音乐·台中城市广播"},{39,"音乐·上海动感101"},
    {40,"音乐·上海经典947"},{41,"音乐·海岸FM101.7"},{614,"知识·1766百家"}
};
static void expect(const char *text,sm::Intent intent,int station=-1){
    char q[96]="old";
    sm::Intent got=sm::parse(text,q,sizeof q);
    if(got!=intent)fprintf(stderr,"intent %s => %d wanted %d, query %s\n",text,int(got),int(intent),q);
    assert(got==intent);
    if(got!=sm::Play){assert(!*q);return;}
    sm::Match forward(q),reverse(q);
    for(const auto &r:items)forward.add(r.title,r.id);
    for(unsigned i=sizeof(items)/sizeof(*items);i;i--)reverse.add(items[i-1].title,items[i-1].id);
    if(forward.best()!=station)fprintf(stderr,"%s => %s => %d wanted %d\n",text,q,forward.best(),station);
    assert(forward.best()==station&&reverse.best()==station);
}
int main(){
    for(const char *s:{"电台","广播！","小智，打开网络电台。","请给我播一下广播吧","开电台","我要听电台","切换到网络广播","请播放上次听的电台"})
        expect(s,sm::Play);
    for(const char *s:{"关电台","关闭广播","暂停播放电台","把广播停掉吧","先停止收听英国经典广播剧","广播关掉","电台暂停一下","停播网络电台"})
        expect(s,sm::Stop);
    for(const char *s:{"","你好小智","你听过电台吗","想听哪一家广播？","广播是什么","电台有没有儿童节目",
        "不要打开电台","别播广播","电台先不要停","电台关了吗","电台怎么调","广播声音小了","打开音乐",
        "停一下","播放星岛中文","我喜欢这个电台","昨天我听了广播","请问如何播放网络电台",
        "讲一个故事","广播剧","广播体操","广播电视台","广播的历史","电台和广播有什么区别",
        "把电台音量调到五十","打开电台然后关机","<|zh|>打开电台?","播放电台\n停","广播今天几点开始"})
        expect(s,sm::None);
    expect("电台慢速英语",sm::Play,11);
    expect("<|zh|><|NEUTRAL|><|Speech|>你好小智，麻烦你帮我播放一下慢速英语电台吧，谢谢。",sm::Play,11);
    expect("广播星岛中文",sm::Play); // 国语、粤语重名，不能按插入顺序选中。
    expect("播放英国经典广播剧",sm::Play,29);
    expect("我想听 B B C 国际英语电台",sm::Play,108);
    expect("换到广播台中城市广播",sm::Play,203);
    expect("打开电台新闻星岛中文国语",sm::Play,20);
    expect("电台给我换到星岛中文粤语",sm::Play,19);
    expect("电台新岛中文越语",sm::Play,19);
    expect("电台漫速英雨",sm::Play,11);
    expect("电台曼速",sm::Play,11);
    expect("广播慢速英于",sm::Play,11);
    expect("電臺新西蘭音樂廳",sm::Play,26);
    expect("请把电台切换到科幻广播剧",sm::Play,30);
    expect("播放海岸101.7电台",sm::Play,41);
    expect("请开电台 FM 九十四点七",sm::Play,40);
    expect("听上海动感一百零一电台",sm::Play,39);
    expect("电台一零一",sm::Play,39);
    expect("电台一七六六百家",sm::Play,614);
    expect("电台一千七百六十六百家",sm::Play,614);
    expect("电台二台",sm::Play,31);
    expect("电台 h.p.r. 一",sm::Play,17);
    expect("电台 F M nine four seven",sm::Play,40);
    expect("电台１０１．７",sm::Play,41);
    expect("电台 FM 104",sm::Play);
    expect("打开电台 bbc",sm::Play,108);
    expect("广播ｆＵＮ　Ｋｉｄｓ",sm::Play,12);
    expect("电台Fun Kitz Junior",sm::Play,12);
    expect("电台 WUMB",sm::Play);
    expect("广播喜剧",sm::Play);
    expect("电台夏威夷",sm::Play);
    expect("电台没有这个台",sm::None);
    expect("电台飞行探险",sm::Play);
    expect("电台新",sm::Play);
    sm::Match fresh("流萤");
    fresh.add("流萤湖畔",204);fresh.add("【夜读】流萤",103);
    assert(fresh.best()==103);
    fresh.add("故事·流萤",14);assert(fresh.best()==-1);
    sm::Match invalid(nullptr);invalid.add(nullptr,0);assert(invalid.best()==-1);
    char tiny[6]="old";
    assert(sm::parse("播放电台星岛中文",tiny,sizeof tiny)==sm::None&&!*tiny);
    assert(sm::parse("电台",nullptr,0)==sm::None);
    assert(sm::parse("电台\xef\xbd",tiny,sizeof tiny)==sm::None&&!*tiny);
    puts("station matching passed: spoken commands, guards, bilingual names, frequencies, typos and ties");
}
