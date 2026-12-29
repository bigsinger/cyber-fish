// 在主机上对照固件两种读法。输出包含解码入口读取的图片、声音、星表、文本和字模。
#undef NDEBUG
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifdef CYBER_S3_BANK
#define CYBER_BANK_TEST 1
static uint32_t esp_rom_crc32_le(uint32_t crc,const uint8_t *p,unsigned n){
    crc=~crc;
    while(n--){
        crc^=*p++;
        for(int i=0;i<8;++i)crc=(crc>>1)^((crc&1)?0xedb88320u:0);
    }
    return ~crc;
}
#include "resource_map.h"
#endif

#include "notes.h"
#include "packedart.h"
#include "meadowpets.h"
#include "webdata.h"
#ifdef TEST_SPEAKER
#include "sounddata.h"
#endif
namespace boxgame {
#include "skydata.h"
}

#ifdef CYBER_S3_BANK
#include "resource_bindings.h"
static void load(){
    assert(!webdata::files[1].data&&!meadowpets::drawings&&!packedArt::gzip);
    assert(!notepresets::alphabet&&!boxgame::skyData);
    assert(!resource_bindings::attach());
    alignas(16) static uint8_t bank[resource_map::capacity];
    auto file=fopen("resources.bin","rb");
    assert(file);
    unsigned n=unsigned(fread(bank,1,sizeof bank,file));
    assert(n>32&&fgetc(file)==EOF&&!ferror(file));
    fclose(file);
    assert(!resource_map::attach(bank+1,n-1));
    assert(!resource_map::attach(bank,n-1));
    assert(resource_map::attach(bank,n)&&resource_bindings::attach());
}
#endif

static FILE *out;
static void bytes(const void *p,unsigned n){
    assert(p&&fwrite(&n,1,sizeof n,out)==sizeof n);
    assert(fwrite(p,1,n,out)==n);
}
int main(int argc,char **argv){
    assert(argc==2);
#ifdef CYBER_S3_BANK
    load();
#endif
    out=fopen(argv[1],"wb");
    assert(out);
    for(const auto &f:webdata::files){
        bytes(f.url,strlen(f.url));
        bytes(f.data,f.size);
    }
    assert(webdata::files[1].data==webdata::f1&&webdata::files[2].data==webdata::f2);
    assert(webdata::files[3].data==webdata::f3&&webdata::files[4].data==webdata::f4);
    assert(webdata::files[6].data==webdata::f6);
    bytes(meadowpets::drawings,20*32*sizeof(meadowpets::Row));
    for(const auto &s:boxgame::skyFigures){
        bytes(s.dots+0,s.count*3);
        bytes(s.paths,strlen(s.paths));
    }
    bytes(boxgame::skyData,boxgame::skyOffsets[89]);
#ifdef CYBER_S3_BANK
    bytes(packedArt::gzip,packedArt::gzipBytes);
#else
    bytes(packedArt::gzip,sizeof(packedArt::gzip));
#endif
    notes::Book memory{};
    notes::init(&memory,notes::defaults(),12345,0);
    unsigned total=0;
    for(unsigned f=1;f<notes::presetGroups;++f)for(unsigned i=0;i<notes::count(f);++i){
        const char *text=notes::text(f,i);
        bytes(text,strlen(text)+1);
        assert(notes::play(f,i,123,false));
        auto &m=notepresets::groups[f-1][i];
        assert(!strcmp(m.text,text));
        bytes(m.glyphs,2*m.count);
        bytes(memory.glyphs,m.count*sizeof(noteart::Glyph));
        ++total;
    }
    assert(total==144);
#ifdef TEST_SPEAKER
    for(const auto &clip:soundArt::clips){
#ifdef CYBER_S3_BANK
        bytes(soundArt::pcm[&clip-soundArt::clips],clip.frames*2);
#else
        bytes(soundArt::data+clip.offset,clip.frames*2);
#endif
    }
#endif
    assert(!fclose(out));
}
