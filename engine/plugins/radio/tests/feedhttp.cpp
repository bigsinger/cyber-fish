// 在模拟闪存上验证订阅协议。网络和喇叭都用替身，命令只记录参数。
#define BOX_RADIO_CATALOG_FIXTURE
#include "catalog.cpp"
#include "../../../src/spokentext.h"
#include <fstream>
#include <iterator>
using esp_err_t=int;
enum {HTTP_POST=1,ESP_FAIL=-1};
struct httpd_req_t {
    int method;size_t content_len;
    std::string payload,out;
    bool allow;
};
static void httpd_resp_set_hdr(httpd_req_t*,const char*,const char*){}
static void httpd_resp_set_type(httpd_req_t*,const char*){}
static int httpd_resp_send(httpd_req_t *r,const char *p,int n){
    if(n)r->out.append(p,n);
    return ESP_OK;
}
#define httpd_resp_send_chunk httpd_resp_send
namespace lan {bool localRequest(httpd_req_t *r){return r->allow;}}
namespace remote {
int fail(httpd_req_t*,const char *why,const char *){return atoi(why);}
bool readBody(httpd_req_t *r,char *out,size_t cap){
    const auto &s=r->payload;
    if(s.size()>=cap||memchr(s.data(),0,s.size()))return false;
    memcpy(out,s.c_str(),s.size()+1);
    return true;
}
}
namespace boxRadio {
std::atomic<unsigned> timerMode{0};
std::atomic<const char*> blocked{nullptr};
unsigned stops=0;
std::string queued;
void stop(){++stops;}
bool queueStation(const char *addr,unsigned id,unsigned minutes,bool manual,unsigned){
    assert(manual&&id==unsigned(-2)&&minutes==15);
    queued=addr;return true;
}
}
#include "../feedhttp.h"
static std::string request(std::string text="",int expected=ESP_OK,bool allow=true){
    httpd_req_t r{!text.empty(),text.size(),text,"",allow};
    assert(feedRequest(&r)==expected);
    return r.out;
}
static void tune(const std::string &url,bool ok){
    std::string cmd="15\n测试台\n"+url;
    unsigned before=stops;
    assert((listen(&cmd[0])==nullptr)==ok);
    assert(stops==before+unsigned(ok));
    if(ok)assert(queued==url);
}
int main(int argc,char **argv){
    migrate();
    assert(request()=="0 0\n");
    const std::string link="http://radio.invalid/news.m3u8";
    const std::string list="#EXTM3U\n#EXTINF:-1,频道\n"+link+"#note\n";
    std::string post="1798930400 1\n"+list;
    request(post,403,false);
    assert(request(post).find("\"updated\":true")!=std::string::npos);
    reboot();assert(request()==post);
    auto before=writes;
    assert(request("1798930500 0\n"+list).find("\"updated\":false")!=std::string::npos);
    assert(writes==before&&request()==post);
    request("1798930400 0\n#EXTM3U\n#EXT-X-TARGETDURATION:1\n#EXTINF:1,\n"+link,400);
    request(post+"#EXTINF:-1,未完",400);
    request(post+std::string(1,char(255)),400);
    request(std::string(feedLimit+20,'x'),413);
    assert(request()==post&&writes==before);
    tune(link+"?other",false);timerMode=1;tune(link,false);timerMode=0;tune(link,true);
    assert(!countError&&writes==before);
    request("clear");reboot();assert(request()=="0 0\n");tune(link,false);
    if(argc==2){
        std::ifstream f(argv[1],std::ios::binary);assert(f);
        std::string raw((std::istreambuf_iterator<char>(f)),{});
        const std::string body="1798930600 0\n"+raw;
        request(body);reboot();assert(request()==body);
    }
    puts("feed HTTP OK");
}
