#pragma once
#include "voicecommands_default.h"
#include "voiceintent.h"
#include "voicedelta.h"
#include <nvs.h>
#include <memory>

// NVS 与其他个人设置共享，只写相对默认表的差量。未启用语音的构建不包含本文件。
namespace voicecommands {
using namespace voiceintent;
static_assert(packages::slots<=slots && maxBytes==voicedelta::maxText,"voice command limits");
constexpr char key[]="voice-map";
static unsigned revision;
static Book *book;
static Catalog *catalog;
static bool custom=false,fallback=false;
static Book *allocate(){
    auto *mem=ps_malloc(sizeof(Book));
    return mem?new(mem)Book:nullptr;
}
using Bytes=std::unique_ptr<uint8_t,decltype(&free)>;
static bool init(Preferences &src){
    custom=fallback=false; ++revision;
    book=allocate();
    auto *mem=ps_malloc(sizeof(Catalog));
    if(!book||!mem){free(book);free(mem);book=nullptr;return false;}
    catalog=new(mem)Catalog{};
    catalog->current=slots;
    Error error{};
    size_t n=src.getBytesLength(key);
    if(n&&n<=voicedelta::maxEncoded){
        Bytes packed((uint8_t*)ps_malloc(n),free);
        custom=packed&&src.getBytes(key,packed.get(),n)==n&&
            voicedelta::decode(voiceDefaults,packed.get(),n,book->buf,sizeof book->buf)&&book->parse(book->buf,error);
    }
    fallback=n&&!custom;
    if(custom||book->parse(voiceDefaults,error))return true;
    free(book);book=nullptr;free(catalog);catalog=nullptr;return false;
}
static bool persist(const char *text){
    Preferences store;
    if(!store.begin("lagoon",false))return false;
    if(!*text)return !store.isKey(key)||store.remove(key);
    Bytes packed((uint8_t*)ps_malloc(voicedelta::maxEncoded),free);
    if(!packed)return false;
    size_t n=voicedelta::encode(voiceDefaults,text,packed.get(),voicedelta::maxEncoded);
    nvs_stats_t stats{};
    // 为 NVS 的换页和后续保存闹钟、玩法等设置预留空间。整项写成功后才更换内存表。
    if(!n||nvs_get_stats(nullptr,&stats)!=ESP_OK||stats.free_entries<192+(n+31)/32)return false;
    return store.putBytes(key,packed.get(),n)==n;
}
// 只在渲染线程、只在目录或当前玩法变化时读一次包。网页不持有任何活动包指针。
template<class Lock> static void sync(){
    static uint32_t serial;
    auto *db=packages::db;
    if(!catalog||!db||db->upload)return;
    const unsigned s=packages::selected;
    if(catalog->current==s&&serial==db->disk.serial)return;
    const auto *m=packages::meta();
    uint8_t *labels=nullptr;
    if(m){
        if(m->mode==packages::sceneMode){
            const auto &v=m->scene;
            unsigned offset=24+32*(v.backgrounds+v.styles+v.elements);
            if(offset+256<=v.program.bytes)labels=db->load(s,{v.program.pos+offset,256});
        }else if(m->policy.bytes>=272)labels=db->load(s,{m->policy.pos+16,256});
    }
    {
        Lock lock;
        memset(catalog,0,sizeof *catalog);
        ++revision;catalog->current=s;serial=db->disk.serial;
        for(unsigned i=0;i<packages::slots;i++)if(packages::has(i))
            memcpy(catalog->names[i],db->items[i].name,sizeof catalog->names[i]);
        if(labels)for(unsigned k=0;k<8;k++)if(packages::label(labels+k*32))
            memcpy(catalog->buttons[k],labels+k*32,32);
    }
    free(labels);
}
static Action resolve(const char *phrase){
    return book&&catalog?book->match(phrase,*catalog):Action{Ignore,-1};
}
static bool preview(const char *text,char *out,size_t n){
    auto a=resolve(text);
    switch(a.kind){
    case Theme:snprintf(out,n,"切换到%s",catalog->names[a.value]);break;
    case Effect:snprintf(out,n,"%s · 互动 %d · %s",catalog->title(),a.value+1,book->buttonName(*catalog,a.value));break;
    case Volume:
        if(a.value==101)snprintf(out,n,"恢复上次的非零音量");
        else snprintf(out,n,"音量 %d%%",a.value);
        break;
    case Brightness:snprintf(out,n,"亮度 %d%%%s",a.value,a.value?"":" · 黑屏");break;
    case Off:snprintf(out,n,"软关机 · 黑屏静音，按 BOOT 或网页恢复");break;
    default:snprintf(out,n,"未匹配唯一指令，请检查当前玩法或换一种说法。");break;
    }
    return a.kind!=Ignore;
}
} // namespace voicecommands
