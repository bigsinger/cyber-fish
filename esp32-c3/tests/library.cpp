// backend.py 插入实际的 JSON 和分类接口代码。只收集输出字节，不创建网络连接。
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>
#include <cstdint>
#include <string>
#include <vector>
#include "care.h"
#include "notes.h"
namespace remote {
using esp_err_t=int;
static bool lock=false;
static int libraryLock=1;
struct httpd_req_t{};
struct Workspace{char payload[6144];} ws;
static auto *work=&ws;
constexpr int ESP_OK=0,ESP_FAIL=-1,pdTRUE=1;
int pdMS_TO_TICKS(int n){return n;}
int xSemaphoreTake(int,int){assert(!lock);lock=true;return 1;}
void xSemaphoreGive(int){assert(lock);lock=false;}
bool permitted(httpd_req_t*){return true;}
int fail(httpd_req_t*,const char*,const char*){return -1;}
static int sends,failAt;
static std::string data;
static void httpd_resp_set_type(httpd_req_t*,const char*){}
static void httpd_resp_set_hdr(httpd_req_t*,const char*,const char*){}
static int httpd_resp_send_chunk(httpd_req_t*,const char* chunk,size_t n){
    if(++sends==failAt)return ESP_FAIL;
    if(n){assert(n<6144);data.append(chunk,n);}
    return 0;
}
// INSERT_JSON
// INSERT_LIST
}
int main(){
    notes::Book b{};
    notes::init(&b,notes::defaults(),999,0);
    auto &l=b.library;
    for(int i=1;i<=6;i++)l.offset[i]+=32;
    for(int j=7;j<=12;j++)l.offset[j]=72;
    for(int i=6;i<12;i++)snprintf(l.names[i],sizeof l.names[i],"q%d",i);
    l.folders=12;
    memmove(l.id+32,l.id,40);
    // 32 条自定义记录均填满 64 个四字节字符，触发跨缓冲区发送。
    std::string s;
    for(int i=0;i<64;i++)s+="🐠";
    for(int i=0;i<32;i++){
        b.custom[i]=(uint8_t*)malloc(258);
        l.id[i]=i;b.custom[i][0]=64;memcpy(b.custom[i]+1,s.c_str(),257);
    }
    remote::httpd_req_t r;
    remote::failAt=1;assert(remote::listNotes(&r)==-1);assert(!remote::lock);
    remote::failAt=0;remote::sends=0;remote::data.clear();
    assert(remote::listNotes(&r)==0);assert(!remote::lock);
    assert(remote::sends>=3);
    auto f=fopen("notes.json","wb");assert(f);
    assert(fwrite(remote::data.data(),1,remote::data.size(),f)==remote::data.size());
    assert(!fclose(f));
    printf("PASS C3 GET /notes, %zu bytes, %d HTTP chunks and failed send releases lock\n",remote::data.size(),remote::sends);
    for(auto *p:b.custom)free(p);
}
