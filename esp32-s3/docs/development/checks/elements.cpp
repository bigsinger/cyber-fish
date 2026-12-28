// S3 2.0 元素测试。用内存模拟 NVS，使用实机物理更新、渲染及位姿压缩路径。
#define CYBERBOX_S3 1
#include <cassert>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "motion.h"
namespace boxgame {static void fishOverlay(float){}}
static std::map<std::string,std::vector<uint8_t>> nv;
static bool failWrite;
using nvs_handle_t=int;
using esp_err_t=int;
constexpr int ESP_OK=0, ESP_ERR_NVS_NOT_FOUND=1, NVS_READONLY=1;
static int nvs_open(const char*,int,int *p){*p=1;return 0;}
static void nvs_close(int){}
static int nvs_get_blob(int,const char *key,void *dst,size_t *n){
    if(!nv.count(key))return ESP_ERR_NVS_NOT_FOUND;
    const auto &v=nv[key];
    if(*n<v.size())return -1;
    memcpy(dst,v.data(),v.size());*n=v.size();return 0;
}
static struct {
    size_t putBytes(const char *key,const void *src,size_t n){
        if(failWrite)return 0;
        auto *p=static_cast<const uint8_t*>(src);
        nv[key].assign(p,p+n);return n;
    }
} prefs;
static uint32_t millis(){return 0;}
#include "tankstore.h"

static bool boot(){
    hasNvs=true;tankWritable=false;previous={};
    return loadTank();
}
template<class Image>
static void migration(const char *key,uint32_t version){
    nv.clear();
    Image src={};
    src.version=version;src.count=3;src.stored=2;src.oxygen=31;src.aerator=true;src.nextId=17;
    auto fill=[](care::Pet &p,int id,int species){
        p.id=id;p.species=species;p.level=2;p.color=3;p.hunger=4;
    };
    fill(src.tank[0],5,23);fill(src.tank[1],6,0);fill(src.tank[2],7,23);
    fill(src.box[0],8,23);fill(src.box[1],9,12);
    strcpy(src.tank[0].name,"金龙");strcpy(src.box[1].name,"伙伴");
    prefs.putBytes(key,&src,sizeof(src));
    auto original=nv[key];
    failWrite=true;
    assert(!boot()&&nv[key]==original&&!nv.count("pets3"));
    failWrite=false;
    assert(boot()&&care::valid(care::data));
    assert(care::data.count==2&&care::data.stored==1&&care::data.aerator);
    assert(care::elementMask()==0x800001&&care::data.tank[0].id==5);
    assert(care::select(0xffffff)&&care::data.count==24&&care::slot(9)>=0);
    assert(!strcmp(care::data.tank[care::slot(9)].name,"伙伴"));
    assert(care::select(0)&&saveTank()&&boot()&&care::data.count==0);
    assert(care::select(1u<<23)&&care::data.tank[0].id==5&&!strcmp(care::data.tank[0].name,"金龙"));
    assert(nv[key]==original&&nv["pets3"].size()==1464);
    nv["pets3"][0]^=255;
    assert(!boot()&&!saveTank()&&nv[key]==original);
}
static uint16_t base[W*H],night[W*H],pixels[W*H],atlas[themes::byteCount/2];
static notes::Book book;
static void packets(){
    for(unsigned n=0;n<=24;++n){
        assert(pond::selectElements((1u<<n)-1));
        for(unsigned i=0;i<n;i++)pond::group[i].turningLeft=true;
        for(int text=0;text<2;++text){
            if(text)notes::play(1,0,50,false);else notes::stop();
            motion::Sample wire={},unpacked={};
            unsigned size=unsigned(motion::capture(wire,101)),len=size;
            if(!text)assert(size==819+(n>9?(n-9)*40:0));
            assert(unpacked.unpack(wire,len)&&len==unpacked.bytes());
            assert(unpacked.count==n&&unpacked.stamp==101);
            assert(text?unpacked.glyphCount>0:unpacked.glyphCount==0);
            for(unsigned i=0;i<n;i++){
                assert(unpacked.fish[i].kind==care::data.tank[i].species);
                assert((unpacked.fish[2+i/8].reserved&(1u<<(i%8)))!=0);
            }
            len=size-1;assert(!unpacked.unpack(wire,len)||len!=unpacked.bytes());
            len=size;wire.count=25;
            assert(!unpacked.unpack(wire,len));
        }
    }
    notes::stop();
}
int main(int argc,char **argv){
    assert(argc==2);
    FILE *f=fopen(argv[1],"rb");
    assert(f&&fread(atlas,sizeof(atlas),1,f)==1);fclose(f);
    themes::assets=atlas;
    migration<care::SaveV1>("pets",care::formatV1);
    migration<care::SaveV2>("pets2",care::formatV2);
    nv.clear();assert(boot());
    notes::init(&book,notes::defaults(),43,0);
    pond::init(base,103,night);pond::autoPlay=false;
    packets();
    for(unsigned mask=0,n=0;n<1200;n++){
        mask=(mask*1664525u+1013904223u)&0xffffff;
        assert(pond::selectElements(mask)&&care::elementMask()==mask&&care::valid(care::data));
        for(int j=0;j<care::data.count;++j)assert(pond::group[j].id==care::data.tank[j].id);
    }
    assert(!pond::selectElements(0x1000000));
    assert(pond::selectElements(0xffffff)&&saveTank()&&boot()&&care::data.count==24);
    pond::syncPets();
    for(int bg=0;bg<pond::sceneCount;bg++)if(!pond::retiredScene(bg)){
        pond::setScene(bg);pond::fade=1;
        for(pond::style=0;pond::style<pond::styleCount;pond::style++)pond::frame(pixels,.03f);
    }
    pond::style=0;
    pond::start(pond::FISHING);
    for(int i=0;i<120&&pond::biting<0;i++)pond::step(.02f);
    assert(pond::biting>=0);
    const int bit=1<<pond::group[pond::biting].kind;
    assert(pond::selectElements(bit)&&pond::biting==0);
    assert(pond::selectElements(0)&&pond::action==pond::CRUISE&&pond::biting<0);
    pond::autoPlay=true;
    for(int i=0;i<2000;i++)pond::step(.02f);
    assert(!pond::school.count&&care::data.count==0);
    assert(pond::selectElements(1u<<23));
    pond::visit(false);
    assert(!pond::school.count);
    assert(pond::selectElements(1u<<3));
    pond::visit(false);
    assert(pond::school.count&&pond::school.kind==3);
    assert(pond::selectElements(1u<<14)&&!pond::school.count);
    pond::visit(true); // 手动召唤一群，常驻勾选不变
    assert(pond::school.count>=11&&care::elementMask()==(1u<<14));
    puts("PASS S3 24 elements, empty/all, 1200 changes, two NVS migrations, 50 pose packets, 243 renders and hook retargeting");
}
