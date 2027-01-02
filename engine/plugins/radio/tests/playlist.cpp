// 只用内存中的清单，分别检查 M3U、HLS 主列表、滑动窗口和地址解析。
#undef NDEBUG
#include <assert.h>
#include <string>
#include "../playlist.h"

using namespace boxRadio;
using std::string;
static void url(const char *base,const char *ref,const char *wanted){
    char out[urlMax+1];
    assert(resolveUrl(base,ref,out));
    assert(!strcmp(out,wanted));
}
int main(){
    const char *base="https://example.org:8443/a/b/index.m3u8?expire=10";
    url(base,"radio.ts","https://example.org:8443/a/b/radio.ts");
    url(base,"/radio.ts","https://example.org:8443/radio.ts");
    url(base,"?v=123","https://example.org:8443/a/b/index.m3u8?v=123");
    url(base,"../x/./y/../radio.ts?uri=../v","https://example.org:8443/a/x/radio.ts?uri=../v");
    url(base,"../../../../radio.ts","https://example.org:8443/radio.ts");
    url(base,"//example.net:1234/radio.ts","https://example.net:1234/radio.ts");
    url(base,"https://example.net/x/../r","https://example.net/r");
    url("http://example.org?old","radio","http://example.org/radio");
    url("http://example.org","//example.net?q","http://example.net?q");
    url("http://example.org/a/","..","http://example.org/");
    char scratch[urlMax+1];
    strcpy(scratch,base);
    assert(resolveUrl(scratch,"./r",scratch)&&!strcmp(scratch,"https://example.org:8443/a/b/r"));
    for(const char *ref:{"","data:foo","https://u:p@h/foo","//u@host/f","http://example.org","s p",
                         "https://",":foo","#frag","X\r\nHost:x","file:///etc","abc\\def"})
        assert(!resolveUrl(base,ref,scratch));
    assert(!resolveUrl(base,string(urlMax,'x').c_str(),scratch));
    Playlist l;
    char plain[]="\xef\xbb\xbf#EXTM3U\r\n#EXTINF:-1 group-title=\"分类\",新闻\r\n https://example.org/a \n"
                 "#EXTINF:99,英语\r../radio.mp3?token=A%2fb";
    assert(l.parse(plain)&&l.kind==ListKind::Plain&&l.count==2&&!l.ended&&!l.error);
    assert(!strcmp(l.items[0].uri,"https://example.org/a")&&!strcmp(l.items[1].uri,"../radio.mp3?token=A%2fb"));
    char credentials[]="#EXTM3U\nhttp://u:p@example.test/feed\n//u@host\nhttps://ok.test/?mail=a@b";
    assert(l.parse(credentials)&&l.count==1&&!strcmp(l.items[0].uri,"https://ok.test/?mail=a@b"));
    char master[]="#EXTM3U\n#EXT-X-VERSION:3\n"
                  "#EXT-X-STREAM-INF:BANDWIDTH=32000,CODECS=\"avc1,mp4a.40.2\"\nvideo.m3u8\n"
                  "#EXT-X-STREAM-INF:BANDWIDTH=128000,CODECS=\"mp4a.40.2\"\nhigh.m3u8\n"
                  "#EXT-X-STREAM-INF:BANDWIDTH=192000\neng.m3u8\n"
                  "#EXT-X-MEDIA:TYPE=SUBTITLES,URI=\"text.m3u8\"\n"
                  "#EXT-X-MEDIA:TYPE=AUDIO,URI=\"eng.m3u8\",NAME=\"EN,Us\"\n"
                  "#EXT-X-MEDIA:GROUP-ID=\"mix\",TYPE=AUDIO,DEFAULT=YES,URI=\"zh.m3u8?a=2,3\"\n"
                  "#EXT-X-STREAM-INF:CODECS=\"mp4a.40.2\",BANDWIDTH=64000\nlow.m3u8\n";
    assert(l.parse(master)&&l.kind==ListKind::Master&&l.count==5);
    const char *order[]={"zh.m3u8?a=2,3","eng.m3u8","low.m3u8","high.m3u8","video.m3u8"};
    for(unsigned i=0;i<5;++i)assert(!strcmp(order[i],l.items[i].uri));
    char live[]="#EXTM3U\n#EXT-X-VERSION:3\n#EXT-X-MEDIA-SEQUENCE:4294967297\n#EXT-X-TARGETDURATION:10\n"
                "#EXT-X-KEY:METHOD=NONE\n#EXTINF:10.005,\n0.ts\n#EXT-X-DISCONTINUITY\n"
                "#EXTINF:9.9,tag\n1.ts\n#EXT-X-GAP\n#EXTINF:10,\n2.ts\n#EXTINF:10.0123,\n3.ts\n#EXT-X-ENDLIST";
    assert(l.parse(live)&&l.kind==ListKind::Media&&l.ended&&l.count==3&&l.targetMs==10000);
    assert(l.items[0].ms==10005&&!l.items[0].discontinuity);
    assert(l.items[1].discontinuity&&l.items[1].ms==9900);
    assert(l.items[2].seq==4294967300ULL&&l.items[2].discontinuity&&l.items[2].ms==10012);
    char simple[]="#EXTM3U\n#EXT-X-VERSION:3\n#EXTINF:5.025,\nclip.ts\n#EXT-X-ENDLIST";
    assert(l.parse(simple)&&l.kind==ListKind::Media&&l.targetMs==5025&&l.ended);
    for(unsigned n:{1u,63u,64u,65u,100u,127u,128u,135u}){
        string window="#EXTM3U\n#EXT-X-MEDIA-SEQUENCE:1000\n", normal;
        for(unsigned i=0;i<n;++i){
            string row=std::to_string(i)+".ts\n";
            window+="#EXTINF:3,\n"+row;normal+=row;
        }
        unsigned size=n>64?64:n;
        assert(l.parse(&window[0])&&l.count==size&&l.targetMs==3000);
        for(unsigned i=0;i<size;++i){
            assert(l.items[i].seq==1000+n-size+i&&l.items[i].uri==std::to_string(n-size+i)+".ts");
        }
        assert(l.parse(&normal[0])&&l.count==size);
        for(unsigned i=0;i<size;++i)assert(l.items[i].uri==std::to_string(i)+".ts");
    }
    for(const char *bad:{"#EXTM3U\n","#EXT-X-KEY:METHOD=AES-128,URI=\"key\"\n",
          "#EXT-X-MAP:URI=\"init.mp4\"\n","#EXT-X-BYTERANGE:50@10\n",
          "#EXT-X-TARGETDURATION:8\n#EXTINF:-1,\nf.ts\n","#EXT-X-MEDIA-SEQUENCE:18446744073709551616\n",
          "#EXT-X-MEDIA-SEQUENCE:18446744073709551615\n#EXTINF:1,\na\n#EXTINF:1,\nb\n",
          "#EXT-X-TARGETDURATION:9\n#EXT-X-STREAM-INF:BANDWIDTH=2\nx\n",
          "#EXT-X-MEDIA:TYPE=AUDIO,URI=\"broken\n","#EXT-X-STREAM-INF:BANDWIDTH=600\n",
          "#EXT-X-TARGETDURATION:8\n#EXTINF:8,\nsegment.m4s?x=1\n",
          "#EXT-X-I-FRAMES-ONLY\nx\n","<html>not a playlist</html>"}){
        string row=bad;
        assert(!l.parse(&row[0])&&l.error);
    }
    return 0;
}
