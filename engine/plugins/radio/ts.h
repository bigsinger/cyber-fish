#pragma once
#include <stdint.h>
#include <string.h>

// MPEG-TS 直播分片。每次只缓存一个传输包和两张节目表，按先后顺序交出原始音频。
// 初次使用及换台、跳片时 reset。连续分片 finish 后可以继续 feed，保留未结束的 PES。
namespace boxRadio {
struct TsDemux {
    const char *error;
    uint8_t streamType;
    void reset(){memset(this,0,sizeof(*this));}
    template<class Emit> bool feed(const uint8_t *data,unsigned size,Emit emit){
        if(error)return false;
        while(size){
            const unsigned left=188-used,n=size<left?size:left;
            memcpy(packet+used,data,n);
            used+=n;data+=n;size-=n;
            if(used==188){
                used=0;
                if(!parse(emit))return false;
            }
        }
        return true;
    }
    bool finish(){
        if(error)return false;
        if(used)return fail("TS 分片末尾缺少数据");
        if(!audio)return fail("TS 分片中没有可播放的音频");
        // 不同切片器可能从 0 重编包序号。分片内仍校验每个音频包的连续性。
        memset(last,0,sizeof(last));audio=false;
        return true;
    }
private:
    struct Section { uint8_t data[1024]; unsigned used; };
    Section pat,pmt;
    uint8_t packet[188],last[3],prefix[9];
    unsigned used,program,mapPid,audioPid,header,skip,remaining;
    bool started,audio;

    bool fail(const char *why){error=why;return false;}
    static unsigned word(const uint8_t *p){return (unsigned(p[0])<<8)|p[1];}
    static unsigned pid(const uint8_t *p){return word(p)&0x1fff;}
    static bool checksum(const uint8_t *p,unsigned n){
        uint32_t value=0xffffffffu;
        while(n--){
            value^=uint32_t(*p++)<<24;
            for(unsigned bit=0;bit<8;++bit)
                value=(value<<1)^((value>>31)?0x04c11db7u:0u);
        }
        return !value;
    }
    bool table(const uint8_t *p,unsigned length,bool isMap){
        if(!(p[1]&0x80)||p[0]!=(isMap?2:0)||!checksum(p,length))
            return fail("TS 节目表校验失败");
        if(!(p[5]&1)||p[6])return true; // 选当前版本首个节目
        const unsigned end=length-4;
        if(!isMap){
            if((end-8)%4)return fail("TS 节目表长度无效");
            for(unsigned i=8;i<end;i+=4){
                unsigned pr=word(p+i),next=pid(p+i+2);
                if(!pr||!next||next==0x1fff)continue;
                if(program!=pr||mapPid!=next){
                    program=pr;mapPid=next;audioPid=streamType=0;
                    pmt.used=0;last[1]=last[2]=0;started=false;
                }
                break;
            }
            return true;
        }
        if(program!=word(p+3))return true;
        if(end<12)return fail("TS 映射表缺少数据");
        unsigned kind=0;
        unsigned i=12+(word(p+10)&0xfff),selected=0;
        while(i<end){
            if(end-i<5)return fail("TS 音轨描述无效");
            unsigned type=p[i],id=pid(p+i+1);
            if(!selected&&id&&id!=mapPid&&id!=0x1fff&&(type==0x0f||type==3||type==4)){
                selected=id;kind=type;
            }
            i+=5+(word(p+i+3)&0xfff);
        }
        if(i!=end)return fail("TS 音轨描述长度无效");
        if(!selected)return fail("TS 需要 ADTS AAC 或 MPEG 音频轨道");
        if(audioPid!=selected||streamType!=kind){
            audioPid=selected;streamType=uint8_t(kind);
            started=false;last[2]=0;
        }
        return true;
    }
    bool append(Section &s,const uint8_t *p,unsigned n,bool isMap){
        while(n){
            if(!s.used&&*p==0xff)break; // 节目表之后的填充
            while(n&&s.used<3){s.data[s.used++]=*p++;--n;}
            if(s.used<3)return true;
            unsigned length=3+(word(s.data+1)&0xfff);
            if(length<12||length>sizeof(s.data))return fail("TS 节目表长度无效");
            unsigned need=length-s.used,take=need<n?need:n;
            memcpy(s.data+s.used,p,take);p+=take;n-=take;s.used+=take;
            if(s.used==length){
                s.used=0;
                if(!table(s.data,length,isMap))return false;
            }
        }
        return true;
    }
    bool psi(Section &s,const uint8_t *p,unsigned n,bool start,bool isMap){
        if(!start&&!s.used)return true;
        if(start){
            unsigned pointer=*p++;--n;
            if(pointer>=n)return fail("TS 节目表偏移无效");
            if(s.used&&!append(s,p,pointer,isMap))return false;
            if(s.used)return fail("TS 节目表不完整");
            p+=pointer;n-=pointer;
        }
        return append(s,p,n,isMap);
    }
    template<class Emit> bool pes(const uint8_t *p,unsigned n,bool start,Emit &emit){
        if(start){
            if(audio&&started&&(header<9||skip||(remaining&&remaining!=UINT32_MAX)))
                return fail("TS 音频包提前结束");
            started=true;header=skip=remaining=0;
        }
        if(!started)return true; // 从直播中间加入，跳过没有起点的音频尾巴
        if(header<9){
            while(header<9&&n){prefix[header++]=*p++;--n;}
            if(header<9)return true;
            const unsigned sid=prefix[3];
            if(prefix[0]||prefix[1]||prefix[2]!=1||
               ((sid&0xe0)!=0xc0&&sid!=0xbd&&sid!=0xfd)||(prefix[6]&0xc0)!=0x80)
                return fail("TS 音频头无效");
            if(prefix[6]&0x30)return fail("不支持加密 TS 音频");
            const unsigned len=word(prefix+4);
            skip=prefix[8];
            if(len&&len<3+skip)return fail("TS 音频长度无效");
            remaining=len?len-3-skip:UINT32_MAX;
        }
        const unsigned offset=skip<n?skip:n;
        p+=offset;n-=offset;skip-=offset;
        if(n>remaining)n=remaining;
        if(!n)return true;
        if(remaining!=UINT32_MAX)remaining-=n;
        audio=true;
        return emit(p,n);
    }
    template<class Emit> bool parse(Emit &emit){
        if(packet[0]!=0x47)return fail("需要 188 字节 MPEG-TS 分片");
        const unsigned id=pid(packet+1);
        if(id&&id!=mapPid&&id!=audioPid)return true;
        const unsigned track=id==0?0:id==mapPid?1:2;
        if(packet[1]&0x80)return fail("TS 传输包损坏");
        if(packet[3]&0xc0)return fail("不支持加密 TS 分片");
        bool start=packet[1]&0x40,adapt=packet[3]&0x20,payload=packet[3]&0x10;
        const unsigned off=adapt?5u+packet[4]:4;
        if(payload?off>=188:off!=188)return fail("TS 传输包长度无效");
        if(adapt&&packet[4]&&(packet[5]&0x80)){
            last[track]=0;
            if(!track)pat.used=0;
            else if(track==1)pmt.used=0;
            else started=false;
        }
        if(!payload)return true;
        unsigned cc=packet[3]&15;
        if(last[track]==cc+1)return true; // 重发的同一个包不重复输出
        if(last[track]&&(last[track]&15u)!=cc)return fail("TS 分片缺包");
        last[track]=uint8_t(cc+1);
        if(track==2)return pes(packet+off,188-off,start,emit);
        return psi(track?pmt:pat,packet+off,188-off,start,track!=0);
    }
};
} // namespace boxRadio
