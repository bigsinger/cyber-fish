// 配合 portableplay.py 运行。模拟闪存按扇区擦除，写入只可把 1 改为 0。
#undef NDEBUG
#include <cassert>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

using Bytes=std::vector<uint8_t>;
static Bytes file(const std::string &path){
    std::ifstream in(path,std::ios::binary);
    assert(in);
    return Bytes(std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>());
}
static Bytes flash(0x50000,255);
static int writes=0,failAt=-1;
static bool corrupt=false;
namespace portableplay {
bool readDisk(unsigned rel,void *out,unsigned n){
    assert(rel<flash.size()&&n<=flash.size()-rel&&n<=1024&&rel%4096+n<=4096);
    memcpy(out,flash.data()+rel,n);
    return true;
}
bool erasePage(unsigned page){
    assert(page<80);
    bool torn=++writes==failAt;
    memset(flash.data()+page*4096,255,torn?507:4096);
    return !torn;
}
bool writeDisk(unsigned rel,const void *source,unsigned n){
    assert(rel<flash.size()&&n<=flash.size()-rel&&rel%4096+n<=4096);
    bool torn=++writes==failAt;
    auto *src=static_cast<const uint8_t*>(source);
    for(unsigned i=0;i<(torn?n/2:n);i++){
        assert((flash[rel+i]&src[i])==src[i]);
        flash[rel+i]=src[i];
    }
    if(corrupt){flash[rel]^=1;corrupt=false;}
    return !torn;
}
}
#include "portableplay.h"

using portableplay::Store;
static_assert(sizeof(Store)<1024,"便携版常驻对象超出预算");
static_assert(sizeof(portableplay::detail::Work)<2048,"临时校验缓冲区超出预算");

static void original(const Store &s){
    assert(s.ready()&&!strcmp(s.meta().id,"cyber.aquarium")&&s.meta().api==3);
    assert(!strcmp(s.action(0),"喂食")&&!strcmp(s.action(7),"寻宝")&&!s.action(8)[0]);
    assert(s.meta().duration[1]==8900&&s.meta().autoMs==15000&&s.meta().autoBits==255);
}
static void updated(const Store &s){
    assert(s.ready()&&!strcmp(s.meta().version,"9.8.7")&&!strcmp(s.action(0),"测试动作"));
    assert(s.meta().autoMs==9345&&s.meta().autoBits==129&&s.meta().taps[0]==4&&s.meta().spread==5);
}
static bool upload(Store &s,const Bytes &data,unsigned step=1229){
    unsigned n=static_cast<unsigned>(data.size());
    if(!s.begin(n))return false;
    for(unsigned pos=0;pos<n;pos+=step){
        if(!s.append(data.data()+pos,step>n-pos?n-pos:step))return false;
    }
    return s.finish();
}
static packages::Directory directory(unsigned index){
    packages::Directory d;
    memcpy(&d,flash.data()+4096*index,sizeof(d));
    return d;
}
static void save(unsigned index,packages::Directory d){
    d.check=packages::crc32(0,&d,sizeof(d)-4);
    memcpy(flash.data()+4096*index,&d,sizeof(d));
}
int main(int argc,char **argv){
    assert(argc==2);
    int bad=atoi(argv[1]);
    auto factory=file("factory.bin"),raw=file("original.zip"),next=file("update.zip");
    factory.resize(flash.size(),255);
    Store s;
    assert(!s.mount()&&!s.ready()&&!s.canRollback()&&!s.action(0)[0]);
    assert(upload(s,raw));
    original(s);
    assert(s.revision()==1&&s.size()==raw.size()&&flash==factory);
    assert(s.mount()&&!s.rollback()&&!s.begin(99)&&!s.begin(portableplay::maxBytes+1));
    assert(s.begin(105)&&!s.begin(105)&&!s.append(raw.data(),106)&&!s.finish());
    assert(s.begin(300)&&s.append(raw.data(),200)&&!s.finish());
    assert(s.begin(120)&&!s.append(nullptr,2)&&!s.finish());
    Bytes oversized(portableplay::maxBytes,0);
    assert(!upload(s,oversized)&&s.mount()&&s.revision()==1);
    for(int i=0;i<bad;i++){
        assert(!upload(s,file("invalid"+std::to_string(i)+".zip")));
        assert(s.revision()==1&&!s.canRollback());
        original(s);
    }
    corrupt=true;
    assert(!upload(s,next));
    assert(s.mount()&&s.revision()==1);
    original(s);
    assert(upload(s,next)&&s.canRollback()&&s.revision()==2&&s.size()==next.size());
    updated(s);
    auto two=flash;
    assert(s.mount()&&s.canRollback());
    updated(s);
    assert(s.rollback()&&s.revision()==3);
    original(s);
    assert(s.mount()&&s.rollback()&&s.revision()==4);
    updated(s);
    assert(s.begin(static_cast<unsigned>(raw.size()))&&s.append(raw.data(),4171)&&!s.rollback());
    s.abort();
    assert(s.mount()&&s.canRollback());
    updated(s);

    // 第三代上传必须与当前包和回滚包共存。对每一次擦除或写入分别模拟中途断电。
    flash=two;assert(s.mount());writes=0;
    assert(upload(s,raw,4096));
    int operations=writes;
    for(int cut=1;cut<=operations;cut++){
        flash=two;assert(s.mount());
        failAt=cut;writes=0;
        assert(!upload(s,raw,4096));
        updated(s);
        failAt=-1;
        Store reboot;
        assert(reboot.mount()&&reboot.revision()==2&&reboot.canRollback());
        updated(reboot);
        assert(reboot.rollback());
        original(reboot);
    }
    // 回滚本身也仅改备份目录。即使目录写到一半，仍可再次启动并回滚。
    for(int cut=1;cut<=2;cut++){
        flash=two;assert(s.mount());
        failAt=cut;writes=0;
        assert(!s.rollback());
        failAt=-1;
        assert(s.mount()&&s.revision()==2&&s.canRollback());
        updated(s);
        assert(s.rollback());
        original(s);
    }
    // 新目录或正文损坏时恢复较早版本。旧包损坏时保持当前版本并停用回滚。
    flash=two;flash[4096+1023]^=1;
    assert(s.mount()&&s.revision()==1);
    original(s);
    flash=two;
    auto d=directory(1);
    for(unsigned i=0;i<78;i++)if(d.owner[i]==1){flash[(i+2)*4096+17]^=1;break;}
    assert(s.mount()&&s.revision()==1);
    original(s);
    flash=two;flash[8192]^=1;
    assert(s.mount()&&s.revision()==2&&!s.canRollback()&&!s.rollback());
    updated(s);

    // 大区目录不能越过当前板的边界，序号环绕后仍选最新目录。
    flash=factory;d=directory(0);
    d.owner[78]=d.owner[0];d.owner[0]=0;save(0,d);
    assert(!s.mount()&&!s.ready()&&!s.begin(1024));
    flash=factory;d=directory(0);d.serial=UINT32_MAX;save(0,d);
    assert(s.mount()&&upload(s,next)&&s.mount()&&s.revision()==0);
    updated(s);
    // 把一页搬到数据区末尾，验证非连续页的读取，以及多轮更新后的页回收。
    flash=factory;d=directory(0);
    unsigned last=unsigned((raw.size()-1)/4096);
    memcpy(flash.data()+79*4096,flash.data()+(last+2)*4096,4096);
    d.owner[77]=1;d.owner[last]=0;save(0,d);
    assert(s.mount());
    original(s);
    for(int i=0;i<8;i++){
        assert(upload(s,i%2?raw:next,i==0?1:8191)&&s.mount()&&s.canRollback());
        if(i%2)original(s);else updated(s);
    }
    std::cout<<"portableplay OK: ZIP="<<raw.size()<<" invalid="<<bad+1<<" power cuts="<<operations+2
             <<" store="<<sizeof(Store)<<" temporary="<<sizeof(portableplay::detail::Work)<<"\n";
}
