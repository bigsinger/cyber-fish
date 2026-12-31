#pragma once
// 两个 28 KiB 区各存一份完整日历。先写尾部，最后写包含头部的页。
// 写后回读全部内容，无论何时掉电至少保留上一个成功版本。
namespace boxCalendar {
constexpr unsigned firstBank=0xaf2000, stride=0x7000, sector=4096;
struct Header {uint32_t magic,rev,length,crc;};
static_assert(sizeof(Header)==16&&maxInput+sizeof(Header)<=stride&&firstBank+stride*2==0xb00000,"calendar range");
constexpr uint32_t magic=0x314c4143;
inline uint32_t successor(uint32_t v){return v==0x7fffffffu?1:v+1;}
struct Journal {
    int bank;
    static bool header(const Header &h){
        return h.magic==magic&&h.length&&h.length<=maxInput&&h.rev&&h.rev<=0x7fffffffu;
    }
    static bool newer(uint32_t a,uint32_t b){
        return a!=b&&(a>b?a-b:0x7fffffffu-b+a)<=0x3fffffffu;
    }
    // buffer 至少 maxInput+1 字节，scratch 只能使用内部 RAM。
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
               Reader{buffer}.read(table)&&successor(table.rev)==cur.rev){
                bank=idx;table.rev=cur.rev;return true;
            }
        }
        table.reset();return true;
    }
    bool commit(const char *data,unsigned n,uint32_t rev,uint8_t *scratch){
        namespace io=servicebank::io;
        if(!data||!n||n>maxInput||!scratch)return false;
        const int slot=bank==0?1:0;
        const Header h={magic,successor(rev),n,io::crc(0,data,n)};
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
