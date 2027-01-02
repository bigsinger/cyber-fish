// C++11 离线运行，不访问网络或设备。
#undef NDEBUG
#include <assert.h>
#include <string>
#include "../protocol.h"
using namespace boxRadio;
using std::string;
static bool rejected(const string &s){
    HTTP h={};
    return !h.feed(reinterpret_cast<const uint8_t*>(s.data()),unsigned(s.size()),
                   [](const uint8_t*,unsigned){return true;})&&h.error;
}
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
    StationKey key;
    assert(legacySlots==20);
    for(unsigned i=0;i<legacySlots;++i){
        assert(stationKey(i,key));
        assert(string(key)=="radio"+std::to_string(i));
    }
    assert(!stationKey(legacySlots,key)&&!stationKey(UINT32_MAX,key));
    char request[800];
    assert(url.request(request,sizeof(request)));
    assert(strstr(request,"GET /?test=1 HTTP/1.1\r\nHost: localhost:8443\r\n"));
    assert(url.redirect("/radio")&&url.tls&&url.port==8443&&!strcmp(url.path,"/radio"));
    assert(url.redirect("//other.local/station")&&url.port==443);
    assert(url.request(request,sizeof(request))&&strstr(request,"Host: other.local\r\n"));
    assert(!url.redirect("http://local/radio"));
    assert(url.parse("http://local:80/live")&&url.request(request,sizeof(request)));
    assert(strstr(request,"Host: local\r\n")&&strstr(request,"Connection: keep-alive\r\n"));
    for(auto s:{"http://","http://u:p@a/b","http://a b","http://a\r\nHost: x","file:///s","https://a:0",
        "http://host:65536/","http://a:/","http://host\\path","http://a/#fragment"})assert(!url.parse(s));
    assert(url.parse("http://stream.example.org/live.mp3")&&url.tlsCandidate());
    assert(url.request(request,sizeof(request))&&strstr(request,"Cache-Control: no-cache, no-transform\r\n"));
    for(auto s:{"https://stream.example.org/live.mp3","http://10.0.0.1/a","http://intranet/stream",
                "http://home.local/stream","http://host.LAN/test","http://stream.example.org:8000/live",
                "http://stream.example.org/live?channel=1"})
        assert(url.parse(s)&&!url.tlsCandidate());
    for (auto host:{"lhttp.qtfm.cn","LHTTP-HW.QTFM.CN","lhttp.qingting.fm"}){
        assert(url.parse((string("https://")+host+"/live/123/64k.mp3").c_str())&&url.liveMP3());
        assert(url.request(request,sizeof(request))&&!strstr(request,"Icy-MetaData"));
    }
    for(auto text:{"https://lhttp.qtfm.cn.example.org/live/1/64k.mp3","http://lhttp.qtfm.cn:8888/live/3/32k.mp3",
                   "http://lhttp.qtfm.cn/live/test/64k.mp3","http://lhttp.qtfm.cn/live/12/64k.mp3?x=3"})
        assert(url.parse(text)&&!url.liveMP3());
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
    for(auto item:{"Content-Type: audio/ogg","Content-Type: video/mp4","Content-Type: audio/mpeg-extra",
                   "Content-Type: text/html","Content-Encoding: gzip","Transfer-Encoding: bad","icy-metaint: 33x",
                   "Content-Length: 4294967296","Content-Length: 0\r\nContent-Length: 0"}){
        assert(rejected(string("HTTP/1.1 200 OK\r\n")+item+"\r\n\r\n"));
    }
    for(auto item:{"G\r\n","80000000\r\n","1\r\nQ\rX0\r\n","1\r\nQ\r\n0x00\r\n"}){
        assert(rejected(string(header)+"\r\n"+item));
    }
    for(auto type:{"application/vnd.apple.mpegurl","audio/aac","audio/mpegurl","audio/x-mpegurl","video/mp2t","audio/mpeg","audio/mpeg3","audio/x-mpeg","audio/mp3","audio/x-mp3","application/octet-stream"}){
        string out;
        assert(decode(string("HTTP/1.1 200 OK\r\nContent-Type: ")+type+"; charset=UTF-8\r\nContent-Length: 3\r\n\r\nMP3",1,out)&&out=="MP3");
    }
    // ICY 每隔 4096 音频字节出现一次长度指示。HTTP chunk 大小与 ICY 边界互质，
    // 元数据中包含 CR、LF、NUL 等合法内容，不得把其当作 HTTP 行，也不能混入音频。
    string wire=string(header)+"Icy-MetaInt: 4096\r\n\r\n",audio,annotated;
    for(unsigned i=0;i<13;i++){
        string part(4096,char(i));
        audio+=part;
        annotated+=part;
        unsigned units=i==7?255:i;
        annotated+=char(units);
        for(unsigned j=0;j<units*16;j++)annotated+=char(j);
    }
    for(size_t at=0;at<annotated.size();at+=2051){
        auto part=annotated.substr(at,2051);
        char prefix[64];snprintf(prefix,sizeof(prefix),"%X;v=1\r\n",unsigned(part.size()));
        wire+=prefix+part+"\r\n";
    }
    wire+="0\r\n\r\n";
    for(unsigned step:{1u,2u,3u,9u,151u,2033u,4095u,4096u}){
        string out;
        assert(decode(wire,step,out)&&out==audio);
    }
    puts("radio protocol ok");
}
