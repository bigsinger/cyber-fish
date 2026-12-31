#pragma once
// 两个 28 KiB 区各存一份完整日历。先写尾部，最后写包含头部的页。
// 写后回读全部内容，无论何时掉电至少保留上一个成功版本。
namespace boxCalendar {
constexpr unsigned firstBank=0xaf2000, stride=0x7000, sector=4096;
struct Header {uint32_t magic,rev,length,crc;};
static_assert(sizeof(Header)==16&&maxStored+sizeof(Header)<=stride&&firstBank+stride*2==0xb00000,"calendar range");
constexpr uint32_t magic=0x314c4143;
inline uint32_t successor(uint32_t v){return v==0x7fffffffu?1:v+1;}
constexpr char radioFields[]=",\"radios\":{\"holiday\":%u,\"events\":%u,\"lunar\":%u,\"terms\":%u}";
struct Journal {
    int bank;
    unsigned revAt;
    static bool header(const Header &h){
        return h.magic==magic&&h.length&&h.length<=maxStored&&h.rev&&h.rev<=0x7fffffffu;
    }
    static bool newer(uint32_t a,uint32_t b){
        return a!=b&&(a>b?a-b:0x7fffffffu-b+a)<=0x3fffffffu;
    }
    // buffer 至少 maxStored+1 字节，scratch 只能使用内部 RAM。
    bool load(Table &table,char *buffer){
        namespace io=servicebank::io;
        bank=-1;
        Header h[2]={};
        for(unsigned i=0;i<2;i++)
            if(!io::read(firstBank+stride*i,h+i,sizeof(Header)))return false;
        int idx=header(h[1])&&(!header(h[0])||newer(h[1].rev,h[0].rev))?1:0;
        for(int j=0;j<2;j++,idx^=1){
            auto &cur=h[idx];
            if(!header(cur))continue;
            if(!io::read(firstBank+idx*stride+sizeof(Header),buffer,cur.length))return false;
            buffer[cur.length]=0;
            if(io::crc(0,buffer,cur.length)==cur.crc&&strlen(buffer)==cur.length&&
               Reader{buffer}.read(table,&revAt)&&successor(table.rev)==cur.rev){
                bank=idx;table.rev=cur.rev;return true;
            }
        }
        table.reset();return true;
    }
    // 旧版上传音频引用在首次加载时绑定，一次完成升级。旧区仍可回退。
    // 仅替换数值，保留已导入的调休、事件和私有字形数据。
    bool migrate(Table &t,char *data,uint8_t *scratch){
        unsigned n=unsigned(strlen(data)),end=revAt;
        while(end<n&&data[end]>='0'&&data[end]<='9')++end;
        char number[16];
        const unsigned length=unsigned(snprintf(number,sizeof number,"%u",unsigned(t.rev)));
        if(end<=revAt||n-(end-revAt)+length+48>maxStored)return false;
        memmove(data+revAt+length,data+end,n-end);
        memcpy(data+revAt,number,length);
        if(!commit(data,n-(end-revAt)+length,t,scratch))return false;
        t.rev=successor(t.rev);return true;
    }
    bool commit(char *data,unsigned n,const Table &t,uint8_t *scratch,unsigned radioAt=0){
        namespace io=servicebank::io;
        if(!data||!n||n>maxStored||!scratch)return false;
        // 旧版网页保存时没有 radios 字段，沿用旧引用并写回同一份事务。
        const auto &r=t.cfg.radios;
        if(radioAt&&(r[Holiday]||r[Events]||r[Lunar]||r[Terms])){
            char field[112];
            const int added=snprintf(field,sizeof field,radioFields,unsigned(r[Holiday]),unsigned(r[Events]),
                                     unsigned(r[Lunar]),unsigned(r[Terms]));
            if(added<=0||unsigned(added)>=sizeof field||unsigned(added)>maxStored-n||
               radioAt>=n||data[radioAt]!='}')return false;
            memmove(data+radioAt+added,data+radioAt,n-radioAt);
            memcpy(data+radioAt,field,added);n+=added;
        }
        if(t.cfg.uploads()){
            while(n&&data[n-1]!='}')--n;
            if(!n||!t.identified)return false;
            --n;
            const auto &a=t.audio;
            int tail=snprintf(data+n,maxStored+1-n,",\"audio\":\"%08x%08x%08x%08x\"}",
                              unsigned(a[0]),unsigned(a[1]),unsigned(a[2]),unsigned(a[3]));
            if(tail<=0||unsigned(tail)>maxStored-n)return false;
            n+=unsigned(tail);
        }
        const int slot=bank==0?1:0;
        const Header h={magic,successor(t.rev),n,io::crc(0,data,n)};
        const unsigned address=firstBank+stride*slot,total=n+sizeof(Header);
        for(int i=int((total-1)/sector);i>=0;--i){
            unsigned off=i*sector,len=total-off>sector?sector:total-off;
            unsigned skip=i?0:sizeof(Header);
            if(!i)memcpy(scratch,&h,sizeof h);
            const char *src=data+(off+skip-sizeof(Header));
            memcpy(scratch+skip,src,len-skip);
            if(!io::replace(address+off,scratch,len)||!io::read(address+off,scratch,len)||
                (!i&&memcmp(scratch,&h,sizeof h))||memcmp(scratch+skip,src,len-skip))return false;
        }
        bank=slot;return true;
    }
};
} // namespace boxCalendar
