#include <cstdlib>
#include <cstdint>
#include <cstdio>
#include <cassert>
#include <cstring>
#include "model_path.h"
// 真模型按软硬件合同读取和寻址。下方命令识别仅模拟接口返回值。
alignas(16) static uint8_t buffer[2207455];
unsigned psSize=3200000,largest=2000000;
namespace asrModel {
static bool active=true;
static bool available(){return active;}
static unsigned n=2203659;
const uint8_t *data(){return buffer+48;}
unsigned size(){return n;}
}
#include "mn.h"
struct model_iface_data_t{int dummy;};
static model_iface_data_t nn;
extern "C" int esp_mn_commands_alloc(const esp_mn_iface_t *, model_iface_data_t *);
extern "C" int esp_mn_commands_free(void);
extern "C" const esp_mn_iface_t *esp_mn_handle_from_name(char *);
static model_iface_data_t* start(const char *name,int ms){
 assert(!strcmp(name,"mn5q8_cn"));assert(ms==6000);
 auto *list=get_static_srmodels();assert(list->num==2);
 assert(!strcmp(list->model_name[0],"wn9_nihaoxiaozhi_tts")&&!strcmp(list->model_name[1],name));
 auto *md=list->model_data[1];assert(md->num==3);
 const int expected[]={1696,160,0},sizes[]={2201963,1536,160};const char *entries[]={"mn5q8_data","mn5q8_index","_MODEL_INFO_"};
 for(int i=0;i<3;i++){
  assert(md->sizes[i]==sizes[i]);assert(md->data[i]==(char*)asrModel::data()+expected[i]);
  assert(!strcmp(md->files[i],entries[i]));assert(!((uintptr_t)md->data[i]&15));
 }
 assert(esp_mn_commands_alloc(esp_mn_handle_from_name((char *)name),&nn)==0);
 return &nn;
}
static int rate(model_iface_data_t*){return 16000;}
static int samples(model_iface_data_t*){return 512;}
static esp_mn_state_t state{};
static esp_mn_state_t detect(model_iface_data_t*,int16_t*){return state;}
static void destroy(model_iface_data_t *p){assert(p==&nn);assert(!esp_mn_commands_free());}
static esp_mn_results_t result;
static esp_mn_results_t* get(model_iface_data_t *p){return &result;}
static void clean(model_iface_data_t *){state=ESP_MN_STATE_DETECTING;}
static esp_mn_error_t *commands(model_iface_data_t*,esp_mn_node_t* root){
 static esp_mn_error_t e{};
 assert(!root->phrase);int count=0;for(auto *p=root->next;p;p=p->next){
   assert(p->phrase&&p->phrase->command_id==1+count);++count;
 }
 assert(count==2);return &e;
}
extern "C" const esp_mn_iface_t esp_sr_multinet5_quantized8={start,rate,samples,nullptr,nullptr,nullptr,detect,destroy,get,nullptr,clean,commands};
int main(int argc,char **argv){
 assert(argc==2);
 auto *f=fopen(argv[1],"rb");assert(f);assert(fread(buffer,1,sizeof buffer,f)==sizeof buffer);fclose(f);
 psSize=2100000;assert(!mn::init());psSize=3200000;
 largest=140000;assert(!mn::init());largest=2000000;
 asrModel::n=2203000;assert(!mn::init());asrModel::n=2203659;
 buffer[48+132]^=1;assert(!mn::init());buffer[48+132]^=1;
 for(int k=0;k<100;k++){
   assert(get_static_srmodels()->num==1);assert(mn::init());assert(mn::samples()==512);
   assert(!cb_mn_bind(nullptr,0));assert(get_static_srmodels()->num==2);
   assert(!mn::add(0,"da kai"));assert(!mn::add(1,"da  kai"));assert(!mn::add(1,"da!"));
   assert(mn::add(1,"da kai"));assert(mn::add(1,"da kai"));assert(!mn::add(2,"da kai"));assert(mn::add(2,"guan bi"));assert(mn::update());
   int16_t buf[512]={};unsigned c=0;assert(mn::feed(buf,0,c)==-2);assert(mn::feed(buf,512,c)==0);
   state=ESP_MN_STATE_DETECTED;result.num=1;result.command_id[0]=2;result.prob[0]=0.96f;
   assert(mn::feed(buf,512,c)==2&&c==96);mn::reset();assert(mn::feed(buf,512,c)==0);state=ESP_MN_STATE_TIMEOUT;assert(mn::feed(buf,512,c)==-1);
   mn::clear();assert(!mn::update());mn::end();assert(mn::samples()==0);
 }
 puts("ok real model zip / C descriptor / mocked model API / rebind x100");
}
