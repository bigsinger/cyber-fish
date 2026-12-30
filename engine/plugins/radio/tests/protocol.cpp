// C++11 离线运行，不访问网络或设备。
#include <assert.h>
#include <string>
#include "../protocol.h"
using namespace boxRadio;
using std::string;
static bool decode(const string &s,unsigned step,string &out,bool redirect=false){
    HTTP h={};
    for(size_t i=0;i<s.size();i+=step){
        unsigned n=unsigned(s.size()-i);if(n>step)n=step;
        if(!h.feed(reinterpret_cast<const uint8_t*>(s.data()+i),n,[&](const uint8_t *p,unsigned len){
            out.append((const char*)p,len);return true;
        }))return false;
    }
    return h.stage==HTTP::End&&h.redirect==redirect&&(!redirect||!strcmp(h.location,"/radio"));
}
int main(){
    Endpoint url;
    assert(url.parse("https://localhost:8443?test=1"));
    assert(url.tls&&url.port==8443&&!strcmp(url.path,"/?test=1"));
    char request[800];
    assert(url.request(request,sizeof(request)));
    assert(strstr(request,"GET /?test=1 HTTP/1.1\r\nHost: localhost:8443\r\n"));
    assert(url.redirect("/radio")&&url.tls&&url.port==8443&&!strcmp(url.path,"/radio"));
    assert(url.redirect("//other.local/station")&&url.port==443);
    assert(!url.redirect("http://local/radio"));
    for(auto s:{"http://","http://u:p@a/b","http://a b","http://a\r\nHost: x","file:///s","https://a:0",
        "http://host:65536/","http://a:/","http://host\\path","http://a/#fragment"})assert(!url.parse(s));
    auto header="HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\nContent-Type: audio/mpeg\r\n";
    string raw="abc"; raw.push_back(1); raw+=string(16,'X');raw+="def";raw.push_back(0);raw+="ghi";
    for(unsigned step=1;step<222;++step){
        string out;
        string test=string(header)+"icy-metaint: 3\r\n\r\n4;a=b\r\n"+raw.substr(0,4)+"\r\n17\r\n"+raw.substr(4)+"\r\n0\r\n\r\n";
        assert(decode(test,step,out)&&out=="abcdefghi");
        out.clear();
        assert(decode(string("ICY 200 OK\r\nICY-MetaInt: 3\r\nContent-Length: 27\r\n\r\n")+raw+"extra",step,out)&&out=="abcdefghi");
        out.clear();
        assert(decode("HTTP/1.0 302 Found\r\nLocation: /radio\r\nContent-Type: text/html\r\n\r\n",step,out,true));
    }
    for(auto item:{"Content-Type: audio/aac","Content-Encoding: gzip","Transfer-Encoding: bad","icy-metaint: 33x",
                   "Content-Length: 4294967296","Content-Length: 0\r\nContent-Length: 0"}){
        string out;
        assert(!decode(string("HTTP/1.1 200 OK\r\n")+item+"\r\n\r\n",1,out));
    }
    for(auto item:{"G\r\n","80000000\r\n","1\r\nQ\rX0\r\n","1\r\nQ\r\n0x00\r\n"}){
        string out;
        assert(!decode(string(header)+"\r\n"+item,1,out));
    }
    puts("radio protocol ok");
}
