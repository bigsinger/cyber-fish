// 仅使用人工拼出的 MPEG-TS 和测试字节。不联网，不依赖真实音频或硬件。
#undef NDEBUG
#include <assert.h>
#include <stdint.h>
#include <string>
#include "../ts.h"
namespace tsFixture {
using std::string;
inline string bytes(std::initializer_list<unsigned> entries){
    string out;
    for(unsigned v:entries)out.push_back(char(v));
    return out;
}
inline string section(string data){
    unsigned len=unsigned(data.size())+1; // 不计前三字节，包含 CRC
    data[1]=char(0xb0|(len>>8));data[2]=char(len);
    uint32_t crc=0xffffffffu;
    for(unsigned char c:data){
        crc^=uint32_t(c)<<24;
        for(int n=8;n--;){
            if(crc&0x80000000u)crc=(crc<<1)^0x04c11db7u;
            else crc<<=1;
        }
    }
    return data+bytes({crc>>24,crc>>16,crc>>8,crc});
}
inline string pat(){
    return section(bytes({0,0,0,0,1,0xc1,0,0,0,0,0xe0,0x10,0,1,0xf0,0}));
}
inline string pmt(unsigned kind){
    return section(bytes({2,0,0,0,1,0xc1,0,0,0xe1,1,0xf0,0,0x1b,0xe1,0,0xf0,0,
                          kind,0xe1,1,0xf0,6,0x0a,4,'z','h','o',0}));
}
inline string packet(unsigned id,unsigned cc,bool first,const string &data,bool change=false){
    assert(data.size()<=184);
    const unsigned n=184-unsigned(data.size());
    unsigned mode=(n?32u:0u)|(data.empty()?0u:16u);
    string s=bytes({0x47,(first?64u:0u)|(id>>8),id,mode|(cc&15)});
    if(n)s+=bytes({n-1});
    if(n>=2)s+=bytes({change?128u:0u})+string(n-2,'\xff');
    s+=data;
    assert(s.size()==188);
    return s;
}
inline string pes(const string &body){
    const unsigned n=8+unsigned(body.size());
    assert(n<=65535);
    return bytes({0,0,1,0xc0,n>>8,n,0x80,0x80,5,0x21,0,1,0,1})+body;
}
inline string tables(unsigned kind){
    return packet(0,0,true,bytes({0})+pat())+packet(0x1000,0,true,bytes({0})+pmt(kind));
}
inline string segment(const string &elementary,unsigned type=0x0f){
    string data=tables(type);
    unsigned cc=0;
    for(size_t i=0;i<elementary.size();i+=4096){
        const string payload=pes(elementary.substr(i,4096));
        for(size_t j=0;j<payload.size();j+=184)
            data+=packet(0x101,cc++,!j,payload.substr(j,184));
    }
    return data;
}
}

#ifndef BOX_RADIO_TS_FIXTURES
#include <stdio.h>
using namespace tsFixture;
using boxRadio::TsDemux;
static bool feed(TsDemux &d,const string &wire,string &out,unsigned step=188){
    for(size_t i=0;i<wire.size();i+=step){
        const unsigned rest=unsigned(wire.size()-i);
        if(!d.feed((const uint8_t*)wire.data()+i,rest<step?rest:step,[&](const uint8_t *p,unsigned n){
            out.append((const char*)p,n);return true;
        }))return false;
    }
    return true;
}
static void bad(const string &wire){
    TsDemux d={};string out;
    assert((!feed(d,wire,out,5)||!d.finish())&&d.error);
    assert(!d.feed(nullptr,0,[](const uint8_t*,unsigned){return true;}));
    d.reset();assert(d.error==nullptr&&d.streamType==0);
}
int main(){
    static_assert(sizeof(TsDemux)<2500,"TS state does not fit budget");
    TsDemux d={};string audio,out;
    for(unsigned i=0;i<11665;i++)audio.push_back(char(i*79));
    for(unsigned kind:{3,4,15}){
        const string wire=segment(audio,kind);
        for(unsigned chunk=1;chunk<=377;chunk++){
            d.reset();out.clear();
            assert(feed(d,wire,out,chunk)&&d.finish());
            assert(out==audio&&d.streamType==kind&&!d.error);
        }
    }
    const string body=pes(audio),ac=tables(15),sample=segment("fixture");
    // 多包节目表、指针域、重复包、填充、无关的视频或空包、跨两个切片的 PES。
    d.reset();out.clear();
    string split=packet(0,15,true,bytes({0})+pat().substr(0,1))+
                 packet(0,0,true,bytes({unsigned(pat().size()-1)})+pat().substr(1)+pat())+
                 packet(0x1000,0,true,bytes({2,0xff,0xff})+pmt(15).substr(0,20))+
                 packet(0x1000,1,false,pmt(15).substr(20)+string(23,'\xff'))+
                 packet(0x100,1,true,"not audio")+packet(0x1fff,7,false,"unused")+
                 packet(0x101,9,false,"previous PES tail")+
                 packet(0x101,10,true,body.substr(0,2))+
                 packet(0x101,11,false,body.substr(2,9))+
                 packet(0x101,11,false,body.substr(2,9))+
                 packet(0x101,11,false,"")+
                 packet(0x101,12,false,body.substr(11,9));
    assert(feed(d,split,out,1)&&d.finish()&&out==audio.substr(0,6));
    split.clear();
    for(unsigned i=20;i<body.size();i+=184)split+=packet(0x101,(i-20)/184,false,body.substr(i,184));
    assert(feed(d,split,out,23)&&d.finish()&&out==audio);
    // 新分片独立编号，无界 PES，以及声明长度后附带填充字节。
    out.clear();
    string raw=pes("raw");
    raw[4]=raw[5]=0;
    assert(feed(d,ac+packet(0x101,1,true,raw)+packet(0x101,2,true,pes("next")+string(6,'\xff')),out));
    assert(d.finish()&&out=="rawnext");
    out.clear();
    assert(feed(d,packet(0x101,9,true,pes("first"))+packet(0x101,6,true,pes("seek"),true),out));
    assert(d.finish()&&out=="firstseek");
    d.reset();
    assert(!d.feed((const uint8_t*)sample.data(),unsigned(sample.size()),[](const uint8_t*,unsigned){return false;}));
    assert(!d.error);
    // 负例涵盖错误媒体、损坏的 PSI、截断、乱序、加密、PES 头不匹配。
    bad("");bad(string(188,'x'));bad(ac);bad(segment("unsupported",0x11));
    bad(sample.substr(0,sample.size()-1));
    string corrupted=sample;corrupted[187]^=1;bad(corrupted);
    corrupted=sample;corrupted[375]^=2;bad(corrupted);
    corrupted=sample;corrupted[379]|='\x80';bad(corrupted);
    corrupted=sample;corrupted[377]|='\x80';bad(corrupted);
    corrupted=sample;corrupted[380]='\xff';bad(corrupted);
    bad(packet(0,0,true,bytes({255,0,0})));
    bad(packet(0,0,true,bytes({0,0,0xbf,0xff})));
    bad(ac+packet(0x101,1,true,body.substr(0,10))+packet(0x101,3,false,body.substr(10,30)));
    bad(ac+packet(0x101,1,true,body.substr(0,35))+packet(0x101,2,true,pes("early")));
    raw=pes("short");raw[5]=1;bad(ac+packet(0x101,1,true,raw));
    raw=pes("scrambled");raw[6]='\xa0';bad(ac+packet(0x101,1,true,raw));
    raw=pes("wrong");raw[0]=1;bad(ac+packet(0x101,1,true,raw));
    printf("MPEG-TS synthetic audio OK, 3 stream types, 377 chunk sizes, state=%zu B\n",sizeof(d));
}
#endif
