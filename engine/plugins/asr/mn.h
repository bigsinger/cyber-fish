#pragma once
// MultiNet 5 Q8。唯一的 ASR 工作线程创建、使用、释放实例，不可从控制台线程直接操作。
// 模型所有权在宿主。自 init 成功至 end 返回，宿主不得撤销外部模型映射。
#include <stdint.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_mn_iface.h"
extern "C" {
extern const esp_mn_iface_t esp_sr_multinet5_quantized8;
int cb_mn_bind(const uint8_t *,size_t);
esp_mn_node_t *cb_mn_root(model_iface_data_t *);
}

namespace mn {
constexpr unsigned maxPhrases=200;
struct Entry {
    esp_mn_node_t link;
    esp_mn_phrase_t phrase;
    char text[ESP_MN_MAX_PHRASE_LEN+1];
};
static Entry *pool=nullptr;
static model_iface_data_t *net=nullptr;
static esp_mn_node_t *rootNode=nullptr;
static unsigned chunk=0, count=0, rejected=0;
static bool ready=false;
static bool available(){
    return asrModel::available() && asrModel::size()==2203659u && asrModel::data();
}
static unsigned samples(){ return chunk; }
static unsigned invalid(){ return rejected; }
static void reset(){
    if(net)esp_sr_multinet5_quantized8.clean(net);
}
static void clear(){
    ready=false;
    count=rejected=0;
    if(rootNode)rootNode->next=nullptr;
}
static void end(){
    ready=false;
    if(net)esp_sr_multinet5_quantized8.destroy(net);
    net=nullptr;rootNode=nullptr;
    if(pool)heap_caps_free(pool);
    pool=nullptr;chunk=count=rejected=0;
    cb_mn_bind(nullptr,0);
}
static bool init(){
    if(net)return true;
    // 最大单层 conv2_w 长 160020 B。连续块要容纳权重和转码暂存，避免 SDK 低内存异常。
    // 2.31 MB 仅为网络本身。另留拼音词表、解码树、工作块和驱动的余量。
    constexpr unsigned ps=MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT;
    if(!available()||heap_caps_get_free_size(ps)<2650*1024||
       heap_caps_get_largest_free_block(ps)<384*1024||
       heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)<24*1024||
       !cb_mn_bind(asrModel::data(),asrModel::size()))return false;
    pool=(Entry *)heap_caps_calloc(maxPhrases,sizeof(Entry),ps);
    if(!pool){end();return false;}
    const auto &api=esp_sr_multinet5_quantized8;
    net=api.create("mn5q8_cn",6000);
    if(!net||!(rootNode=cb_mn_root(net))||api.get_samp_rate(net)!=16000){end();return false;}
    chunk=api.get_samp_chunksize(net);
    if(!chunk||chunk>1024){end();return false;}
    clear();return true;
}
// 按 ESP-SR 协议构建单链表，节点与文本在 PSRAM 连续存储。禁止使用声明的伪 ID。
static bool add(unsigned id,const char *pinyin){
    if(!net||!rootNode||ready||!id||id>32767||count>=maxPhrases||!pinyin)return false;
    const size_t n=strnlen(pinyin,ESP_MN_MAX_PHRASE_LEN+1);
    if(n<ESP_MN_MIN_PHRASE_LEN||n>ESP_MN_MAX_PHRASE_LEN||pinyin[0]==' '||pinyin[n-1]==' ')return false;
    for(unsigned i=0;i<n;i++){
        const char c=pinyin[i];
        if(c==' '&&i&&pinyin[i-1]!=' ')continue;
        if(c<'a'||c>'z')return false;
    }
    for(unsigned i=0;i<count;i++){
        if(!strcmp(pool[i].text,pinyin))return pool[i].phrase.command_id==id;
    }
    Entry &slot=pool[count];
    memset(&slot,0,sizeof(slot));
    memcpy(slot.text,pinyin,n+1);
    slot.phrase.string=slot.text;
    slot.phrase.command_id=int16_t(id);
    slot.link.phrase=&slot.phrase;
    (count?&pool[count-1].link:rootNode)->next=&slot.link;
    ++count;
    return true;
}
static bool update(){
    if(!count||!net||!rootNode)return false;
    if(ready)return true;
    // 只解析一次。ESP-SR v1.9.5 的接口返回空错误链或错误条数。
    const auto *errors=esp_sr_multinet5_quantized8.set_speech_commands(net,rootNode);
    if(!errors||errors->num<0)return false;
    rejected=unsigned(errors->num);
    ready=rejected<count;
    if(ready)reset();
    return ready;
}
// 每次仅传精确一帧 16kHz 单声道 PCM16。状态 0 继续，-1 超时，-2 输入错误。
static int feed(int16_t *pcm,unsigned size,unsigned &confidence){
    confidence=0;
    if(!ready||!net||!pcm||size!=chunk)return -2;
    const auto &api=esp_sr_multinet5_quantized8;
    const auto state=api.detect(net,pcm);
    if(state==ESP_MN_STATE_DETECTING)return 0;
    if(state==ESP_MN_STATE_TIMEOUT)return -1;
    if(state!=ESP_MN_STATE_DETECTED)return -2;
    auto *r=api.get_results(net);
    if(!r||r->num<=0||r->num>ESP_MN_RESULT_MAX_NUM||r->command_id[0]<=0)return 0;
    const float p=r->prob[0];
    if(!(p>0.f))return 0;
    confidence=p>=1.f?100u:unsigned(100.f*p+0.5f);
    return r->command_id[0];
}
}
