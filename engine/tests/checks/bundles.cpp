// 配合 bundles.py 运行。使用固件的包解析器及分页目录，读写仅限本进程内的模拟区。
#undef NDEBUG
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace packages {
uint32_t crc32(uint32_t,const void*,unsigned);
bool validImage(const uint8_t*,unsigned,unsigned);
bool readDisk(unsigned,void*,unsigned);
bool writeDisk(unsigned,const void*,unsigned);
}
static bool noMem=false;
static void *ps_malloc(size_t n){return noMem?nullptr:malloc(n);}
#include "bundleio.h"

using Bytes=std::vector<uint8_t>;
using namespace packages;
static Bytes file(const std::string &path){
    std::ifstream src(path,std::ios::binary);
    assert(src);
    return Bytes(std::istreambuf_iterator<char>(src),std::istreambuf_iterator<char>());
}
static Bytes flash((pages+2)*page,255),images;
static unsigned writes=0;
static bool noRead=false,tear=false,corrupt=false;
namespace packages {
uint32_t crc32(uint32_t previous,const void *ptr,unsigned n){
    static uint32_t table[256];
    if(!table[1])for(unsigned i=0;i<256;++i){
        unsigned v=i;
        for(unsigned j=0;j<8;++j)v=(v>>1)^((v&1)?0xedb88320u:0u);
        table[i]=v;
    }
    uint32_t crc=~previous;
    auto p=static_cast<const uint8_t*>(ptr);
    while(n--)crc=table[(crc^*p++)&255]^(crc>>8);
    return ~crc;
}
// 图像内容已由 Python zlib 校验。这里只接受同一块压缩数据和对应像素数。
bool validImage(const uint8_t *ptr,unsigned n,unsigned bytes){
    for(unsigned at=0;at<images.size();){
        assert(at+8<=images.size());
        unsigned unpacked=u32(images.data()+at),size=u32(images.data()+at+4);
        at+=8;
        assert(at+size<=images.size());
        if(size==n&&unpacked==bytes&&!memcmp(images.data()+at,ptr,n))return true;
        at+=size;
    }
    return false;
}
bool readDisk(unsigned offset,void *out,unsigned n){
    assert(offset<=flash.size()&&n<=flash.size()-offset&&n&&n<=page-offset%page);
    if(noRead)return false;
    memcpy(out,flash.data()+offset,n);
    return true;
}
bool writeDisk(unsigned offset,const void *src,unsigned n){
    assert(offset%page==0&&offset<flash.size()&&n&&n<=page);
    ++writes;
    memset(flash.data()+offset,255,page);
    memcpy(flash.data()+offset,src,tear?n/2:n);
    if(corrupt)flash[offset]^=1;
    return !tear;
}
} // namespace packages

static void equal(const Store &s,unsigned slot,const Bytes &zip){
    assert(slot<=slots&&s.disk.bytes[slot]==zip.size());
    auto *data=s.load(slot,{0,unsigned(zip.size())});
    assert(data&&!memcmp(data,zip.data(),zip.size()));
    free(data);
}
static void reboot(Store &s){
    s=Store{};
    assert(s.mount()&&s.ready);
}
static void add(Store &s,Bytes &zip,unsigned slot,unsigned old=none){
    assert(s.begin(zip.data(),unsigned(zip.size()),old,s.disk.serial));
    assert(unsigned(s.target)==slot);
    const unsigned rev=s.disk.serial;
    unsigned blocks=0;
    int result;
    do{
        result=s.step();
        if(!result)assert(++blocks<=limit/page&&s.disk.serial==rev);
    }while(!result);
    s.upload=nullptr;
    assert(result==1&&s.disk.serial==rev+1&&blocks==(zip.size()+page-1)/page);
    equal(s,slot,zip);
}
static void invalid(Store &s){
    Bytes bad=file("bad.dat");
    unsigned count=0,start=writes;
    for(unsigned i=0;i<bad.size();){
        assert(i+4<=bad.size());
        unsigned size=u32(bad.data()+i);i+=4;
        assert(size&&i+size<=bad.size());
        Meta m={};
        if(parse(bad.data()+i,size,m,true))fprintf(stderr,"Unexpected valid sample %u\n",count);
        assert(!parse(bad.data()+i,size,m,true));
        assert(!s.begin(bad.data()+i,size,none,s.disk.serial));
        ++count;i+=size;
    }
    assert(count>=55u+(s.items[8].artMask?18u:0u)&&!s.upload&&start==writes);
    Directory d=s.disk;
    d.owner[0]=slots+2;d.check=crc32(0,&d,sizeof(d)-4);assert(!valid(d));
    d=s.disk;d.owner[0]=0;d.check=crc32(0,&d,sizeof(d)-4);assert(!valid(d));
    d=s.disk;d.bytes[0]=limit+1;d.check=crc32(0,&d,sizeof(d)-4);assert(!valid(d));
    uint8_t byte;
    assert(!s.read(0,{s.disk.bytes[0],1},&byte)&&!s.read(slots+1,{0,1},&byte));
    assert(!s.read(0,{0,1},nullptr)&&!s.load(0,{0,limit+1}));
    noRead=true;assert(!s.load(0,{0,1}));noRead=false;
    noMem=true;assert(!s.load(0,{0,1}));noMem=false;
    printf("PASS %u malformed ZIP, manifest, image and WAV fixtures, catalog and read bounds\n",count);
}
static void powerLoss(Store &s,Bytes &old,Bytes &update){
    // 资源写到一半、全部写完但没有提交、目录只写了一半、回读校验失败。
    const unsigned slot=9,serial=s.disk.serial,avail=s.freeBytes();
    for(unsigned stage=0;stage<4;++stage){
        assert(s.begin(update.data(),unsigned(update.size()),slot,serial));
        assert(!s.remove(0)&&!s.rollback(slot)&&!s.begin(old.data(),unsigned(old.size()),slot,serial));
        if(stage==0){tear=true;assert(s.step()==-1);tear=false;}
        else if(stage==3){corrupt=true;assert(s.step()==-1);corrupt=false;}
        else{
            while(s.done<update.size())assert(s.step()==0);
            if(stage==2){tear=true;assert(s.step()==-1);tear=false;}
        }
        reboot(s);
        assert(s.disk.serial==serial&&s.freeBytes()==avail&&s.rollbackSlot()<0);
        equal(s,slot,old);
    }
    add(s,update,slot,slot);
    assert(s.rollbackSlot()==int(slot)&&!s.rollback(0));
    equal(s,undo,old);
    reboot(s);equal(s,slot,update);equal(s,undo,old);
    tear=true;assert(!s.rollback(slot));tear=false;
    reboot(s);equal(s,slot,update);
    assert(s.rollback(slot));
    reboot(s);equal(s,slot,old);equal(s,undo,update);
    assert(s.rollback(slot));equal(s,slot,update);
    tear=true;assert(!s.remove(slot));tear=false;
    reboot(s);equal(s,slot,update);equal(s,undo,old);
    assert(s.remove(slot)&&!s.remove(slot)&&s.rollbackSlot()<0);
    reboot(s);assert(!s.disk.bytes[undo]&&s.locate("test.garden")==-1);
}
static void samePlugin(const Store &s,unsigned slot,unsigned copy,const Bytes &data){
    auto *raw=s.loadPlugin(slot,copy);
    assert(raw&&s.disk.plugin[slot].bytes[copy]==data.size()&&!memcmp(raw,data.data(),data.size()));
    free(raw);
}
static void testPlugins(Store &s,const Bytes &seed){
    auto firstZip=file("garden.zip"),secondZip=file("upgrade.zip");
    const unsigned capacity=s.freeBytes(),serial=s.disk.serial;
    // 存储层保留上传的精确字节。宿主在提交前验证插件清单、权限和脚本。
    auto put=[&](unsigned slot,const char *id,const Bytes &data,bool on=false){
        return s.installPlugin(slot,id,data.data(),unsigned(data.size()),on);
    };
    assert(s.disk.api==2&&s.locatePlugin("test.one")==-1);
    assert(!put(pluginSlots,"test.one",firstZip));
    assert(!put(0,"../path",firstZip)&&!put(0,"",firstZip));
    assert(!put(0,"test.one",Bytes(pluginLimit+1)));
    assert(!s.loadPlugin(pluginSlots)&&!s.loadPlugin(0,2));
    tear=true;assert(!put(0,"test.one",firstZip));tear=false;
    reboot(s);assert(s.disk.api==2&&s.freeBytes()==capacity);
    assert(put(0,"test.one",firstZip,true));reboot(s);
    assert(s.disk.api==3&&s.disk.serial==serial&&s.disk.order()>serial);
    assert(u32(flash.data())==sharedSignature&&u32(flash.data()+page)==sharedSignature);
    assert(s.disk.plugin[0].autostart&&s.locatePlugin("test.one")==0&&!s.loadPlugin(0,1));
    assert(!put(0,"test.two",secondZip)&&!put(1,"test.one",secondZip));
    unsigned available=s.freeBytes();
    assert(available==capacity-((firstZip.size()+page-1)/page)*page);
    tear=true;assert(!s.autoPlugin(0,false)&&!put(0,"test.one",secondZip));tear=false;
    reboot(s);samePlugin(s,0,0,firstZip);
    assert(s.freeBytes()==available&&s.disk.plugin[0].autostart);
    noMem=true;assert(!s.loadPlugin(0));noMem=false;
    assert(s.autoPlugin(0,false));reboot(s);
    assert(!s.disk.plugin[0].autostart&&s.disk.serial==serial);
    auto oldWrites=writes;
    assert(s.autoPlugin(0,false)&&writes==oldWrites);
    assert(put(0,"test.one",secondZip));reboot(s);
    samePlugin(s,0,0,secondZip);samePlugin(s,0,1,firstZip);
    // 交由换机工具解析固件原样产出的双目录和离散页，防止两端常量漂移。
    std::ofstream sample("shared.bin",std::ios::binary);
    sample.write(reinterpret_cast<const char*>(flash.data()),flash.size());
    sample.close();assert(sample);
    assert(s.rollbackPlugin(0));reboot(s);
    samePlugin(s,0,0,firstZip);samePlugin(s,0,1,secondZip);
    assert(s.rollbackPlugin(0)&&s.rollbackPlugin(0)&&s.releasePlugin(0));
    assert(!s.releasePlugin(0)&&!s.rollbackPlugin(0)&&!s.loadPlugin(0,1)&&s.freeBytes()==available);
    assert(s.disk.serial==serial&&!s.disk.bytes[undo]);
    for(unsigned i=1;i<pluginSlots;++i)
        assert(put(i,("test.plg"+std::to_string(i)).c_str(),firstZip));
    reboot(s);
    for(unsigned i=0;i<pluginSlots;++i)samePlugin(s,i,0,firstZip);
    // 与当前主题共享原子提交目录，主题断电、热插件损坏都不应令所有包无法挂载。
    assert(s.begin(firstZip.data(),unsigned(firstZip.size()),none,s.disk.serial));
    assert(!s.removePlugin(1)&&!put(0,"test.one",secondZip));
    assert(s.step()==0);reboot(s);assert(s.disk.serial==serial&&!s.disk.bytes[9]);
    add(s,firstZip,9);reboot(s);equal(s,9,firstZip);samePlugin(s,0,0,firstZip);
    assert(put(0,"test.one",secondZip));
    unsigned p=0;while(p<pages&&s.disk.owner[p]!=pluginOwner(0))++p;
    assert(p<pages);flash[(p+2)*page]^=1;
    reboot(s);assert(!s.loadPlugin(0));equal(s,9,firstZip);samePlugin(s,1,0,firstZip);
    assert(s.rollbackPlugin(0));samePlugin(s,0,0,firstZip);
    assert(s.remove(9));
    for(unsigned i=0;i<pluginSlots;++i)assert(s.removePlugin(i));
    reboot(s);assert(s.freeBytes()==capacity&&s.disk.serial==serial+2);
    flash=seed;reboot(s);
    printf("PASS hot install, autostart, rollback, torn writes, shared storage, 8 plugins, CRC, no leaked pages; directory grows %u B in PSRAM\n",
           unsigned(2*(sizeof(SharedDirectory)-sizeof(Directory))));
}
int main(){
    Store s={};
    images=file("images.dat");
    auto a=file("art/bundles-a.bin"),b=file("art/bundles-b.bin");
    assert(a.size()>=2*page&&a.size()<=first*page&&!(a.size()%page)&&!(b.size()%page));
    assert((b.empty()||a.size()==first*page)&&a.size()+b.size()<=flash.size());
    memcpy(flash.data(),a.data(),a.size());
    if(!b.empty())memcpy(flash.data()+first*page,b.data(),b.size());
    const Bytes seed=flash;
    reboot(s);
    const unsigned initial=s.freeBytes();
    assert(writes==0&&s.disk.serial==1&&s.rollbackSlot()<0);
    // 目录保留位兼容旧镜像，上传不会把未提交的资源暴露给玩法。
    Bytes picture(46+decorSize);
    memcpy(picture.data(),"star",4);
    for(unsigned i=46;i<picture.size();++i)picture[i]=uint8_t(i);
    assert(!s.importPicture(picture.data(),picture.size(),2));
    assert(!s.importPicture(picture.data(),45+decorSize,1));
    picture[0]='<';assert(!s.importPicture(picture.data(),picture.size(),1));picture[0]='s';
    tear=true;assert(!s.importPicture(picture.data(),picture.size(),1));tear=false;
    reboot(s);assert(s.freeBytes()==initial&&!s.disk.picture[0].name[0]);
    assert(s.importPicture(picture.data(),picture.size(),1));reboot(s);
    assert(!strcmp(s.disk.picture[0].name,"star")&&!memcmp(s.pixels[0],picture.data()+46,decorSize));
    assert(s.modifyPicture(4,29,2)&&!s.modifyPicture(4,31,3));
    assert(s.importPicture(picture.data(),picture.size(),3));
    assert(!s.importPicture(picture.data(),picture.size(),4));reboot(s);
    assert(s.freeBytes()+2*decorSize==initial&&u32(s.disk.removed)==1u<<29);
    assert(!s.modifyPicture(3,30,3)&&s.modifyPicture(3,30,4));reboot(s);
    assert(!s.disk.picture[0].name[0]&&s.disk.picture[1].name[0]);
    assert(s.modifyPicture(3,31,5)&&s.modifyPicture(5,29,6));reboot(s);
    assert(s.freeBytes()==initial&&!u32(s.disk.removed));
    flash=seed;reboot(s);
    puts("PASS picture slots, torn writes, stale edit, hide, restore and page reuse");
    Bytes zips[9];
    const bool sparse=s.items[3].artMask||s.items[8].artMask;
    unsigned used=0,total=0,scenes=0;
    for(unsigned i=0;i<9;++i){
        auto &zip=zips[i];
        zip=file(std::string("bundles/")+ids[i]+".zip");
        Meta m={};
        assert(parse(zip.data(),unsigned(zip.size()),m,true));
        assert(m.mode==i&&m.id==std::string("cyber.")+ids[i]&&s.locate(m.id)==int(i));
        assert(!strcmp(m.version,m.play.bytes?"3.0.0":"2.0.0")&&!strcmp(m.name,s.items[i].name));
        assert(m.api==(m.play.bytes?3:2)&&m.policy.bytes==(m.play.bytes?464:0));
        for(unsigned j=0;j<8;++j)assert(m.duration[j]>=500&&m.duration[j]<=60000);
        const unsigned expected=!sparse?0:i==3?0x029:i==8?0x19d:0;
        assert(m.artMask==expected&&s.items[i].artMask==expected);
        for(unsigned j=0;j<10;++j){
            const bool present=j<count[i]&&(!expected||(expected&(1u<<j)));
            const auto f=m.image[j],mounted=s.items[i].image[j];
            assert(bool(f.bytes)==present&&mounted.pos==f.pos&&mounted.bytes==f.bytes);
            assert(m.artCrc[j]==s.items[i].artCrc[j]);
            auto *block=s.load(i,f);
            if(!present){assert(!block&&!f.pos&&!m.artCrc[j]);continue;}
            assert(block&&validImage(block,f.bytes,115200)&&crc32(0,block,f.bytes)==m.artCrc[j]);
            ++scenes;
            free(block);
        }
        equal(s,i,zip);
        total+=unsigned(zip.size());
        used+=unsigned((zip.size()+page-1)/page)*page;
    }
    assert(initial+used==page*pages&&a.size()+b.size()==used+2*page);
    assert(scenes==(sparse?19u:26u));
    printf("PASS official seed, nine ZIPs, %u scenes: %u B, allocated %u B, free %u B\n",scenes,total,used,initial);
    invalid(s);
    testPlugins(s,seed);
    auto garden=file("garden.zip"),update=file("upgrade.zip"),wrong=file("wrong.zip");
    assert(!s.begin(garden.data(),unsigned(garden.size()),none,0)); // 旧页面
    assert(!s.begin(garden.data(),unsigned(garden.size()),9,s.disk.serial)); // 不能更新空槽
    add(s,garden,9);
    assert(!s.begin(garden.data(),unsigned(garden.size()),none,s.disk.serial));
    assert(!s.begin(garden.data(),unsigned(garden.size()),8,s.disk.serial));
    assert(!s.begin(wrong.data(),unsigned(wrong.size()),9,s.disk.serial));
    reboot(s);
    assert(s.items[9].sound.bytes==32000&&s.items[9].prop.bytes);
    auto *pcm=s.load(9,s.items[9].sound);
    assert(pcm&&std::all_of(pcm,pcm+32000,[](uint8_t v){return v==0;}));free(pcm);
    powerLoss(s,garden,update);
    assert(s.freeBytes()==initial);
    // 删除部分小包再插入含音频和图像的第十种玩法，确保读操作能穿过空洞。
    assert(s.remove(1)&&s.remove(5));
    add(s,garden,9);reboot(s);equal(s,9,garden);
    bool split=false;
    for(unsigned i=1;i<(garden.size()+page-1)/page;++i)
        if(s.map[s.start[9]+i-1]+1!=s.map[s.start[9]+i])split=true;
    assert(split);
    add(s,zips[1],1);add(s,zips[5],5);
    for(unsigned i=0;i<6;++i){
        auto z=file("extra"+std::to_string(i)+".zip");
        add(s,z,10+i);
    }
    auto full=file("extra6.zip");
    assert(!s.begin(full.data(),unsigned(full.size()),none,s.disk.serial));
    assert(s.remove(12));add(s,full,12);
    // 镜像中的各个包可删除再装回，最后一个空位也可复用。
    for(unsigned i=0;i<9;++i){
        assert(s.remove(i));reboot(s);assert(!s.disk.bytes[i]);
        add(s,zips[i],i);
    }
    // 3.4 鱼缸含独立实机与预览模块，16 槽全满时可能放不下第二份最大包。
    // 先确认拒绝不会动旧包，再让出萌宠所占的页，覆盖更新和回滚空间回收。
    const bool crowded=s.freeBytes()<zips[8].size();
    if(crowded){
        assert(!s.begin(zips[8].data(),unsigned(zips[8].size()),8,s.disk.serial));
        reboot(s);equal(s,8,zips[8]);
        assert(s.remove(3));
    }
    add(s,zips[8],8,8);
    auto large=file("full-color.zip");
    Meta original={};
    assert(parse(large.data(),unsigned(large.size()),original,true)&&original.mode==8);
    assert(original.api==2&&!original.artMask);
    // 精简后能容纳一次完整旧包更新。重启、回滚都必须恢复各自的背景编号。
    if(sparse){
        add(s,large,8,8);
        reboot(s);equal(s,8,large);equal(s,undo,zips[8]);
        assert(!s.items[8].artMask&&s.items[undo].artMask==0x19d);
    }
    // 精简图集提高了剩余容量。先用真实页写入将可用空间降到不足一份旧包，检查拒绝和回收。
    unsigned occupied=0,remaining=s.freeBytes();
    while(s.freeBytes()>=large.size()){
        unsigned need=unsigned(s.freeBytes()-large.size())+1;
        Bytes padding(need>pluginLimit?pluginLimit:need,0x5a);
        std::string id="test.pad"+std::to_string(occupied);
        assert(occupied<pluginSlots&&s.installPlugin(occupied,id.c_str(),padding.data(),unsigned(padding.size()),false));
        ++occupied;
    }
    assert(s.freeBytes()<large.size()&&!s.begin(large.data(),unsigned(large.size()),8,s.disk.serial));
    while(occupied)assert(s.removePlugin(--occupied));
    assert(s.freeBytes()==remaining);
    if(sparse){
        assert(s.rollback(8));
        reboot(s);equal(s,8,zips[8]);equal(s,undo,large);
        assert(s.items[8].artMask==0x19d&&!s.items[undo].artMask);
    }
    // 量化后即使保留一个回滚副本，仍有空间再次更新。同一事务不实际写页。
    if(s.freeBytes()>=zips[8].size()){
        assert(s.begin(zips[8].data(),unsigned(zips[8].size()),8,s.disk.serial));
        reboot(s);
    }
    assert(s.rollbackSlot()==8&&s.remove(undo)&&s.rollbackSlot()<0);
    if(crowded)add(s,zips[3],3);
    reboot(s);for(unsigned i=0;i<9;++i)equal(s,i,zips[i]);
    // 最新包数据错误时应挂载旧目录。两个目录都不可用或未知数据时不要写入。
    flash=seed;reboot(s);add(s,garden,9);
    flash[s.map[s.start[9]]*page]^=1;
    reboot(s);assert(s.disk.serial==1&&!s.disk.bytes[9]&&s.freeBytes()==initial);
    flash[0]^=1;
    const unsigned before=writes;
    assert(!s.mount()&&!s.ready&&!s.remove(1)&&writes==before);
    flash.assign(flash.size(),255);flash.back()=0;
    assert(!s.mount()&&writes==before);
    flash.back()=255;
    reboot(s);
    assert(s.freeBytes()==pages*page&&s.locate("cyber.aquarium")==-1);
    assert(s.begin(garden.data(),unsigned(garden.size()),none,s.disk.serial));
    assert(!s.step()); // 空白设备首次写入一页后停电
    reboot(s);assert(!s.disk.bytes[9]&&s.freeBytes()==pages*page);
    for(unsigned i=9;i>0;--i)add(s,zips[i-1],i-1);
    reboot(s);for(unsigned i=0;i<9;++i)equal(s,i,zips[i]);
    assert(s.freeBytes()==initial);
    puts("PASS 10th theme, private audio and sprite, fragmented reads, slot/space limits, update, rollback, delete, power loss, blank recovery");
}
