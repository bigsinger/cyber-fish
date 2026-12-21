#pragma once
#include "notestore.h"
#include <new>

namespace notes {
static_assert(notestore::slots==capacity&&notestore::maxBytes==maxBytes,"note storage layout");
static bool settingsOK=true;
inline void begin(Preferences &prefs,bool hasNvs){
    void *space=ps_malloc(sizeof(Book));
    if(!space){settingsOK=false;return;}
    Config c=defaults();
    if(hasNvs&&prefs.getBytesLength("tips1")==sizeof(c)){
        Config stored;
        if(prefs.getBytes("tips1",&stored,sizeof(stored))==sizeof(stored)&&valid(stored))c=stored;
    }
    init(new(space)Book{},c,esp_random(),millis());
    if(!notestore::begin())return;
    writable=true;
    for(unsigned i=0;i<capacity;i++){
        auto &e=book->custom[i];
        int n=notestore::read(i,e.raw);
        if(n<0||(n>0&&!check(e.raw,n))){
            e.raw[0]=0;writable=false;
        }
    }
    reconcile();
}
inline void persist(Preferences &prefs,bool hasNvs){
    if(!dirty)return;
    dirty=false;
    settingsOK=hasNvs&&prefs.putBytes("tips1",&config,sizeof(config))==sizeof(config);
}
inline remote::Reply edit(const remote::Request &q){
    using namespace remote;
    if(!writable)return NOTE_READONLY;
    bool moveItem=q.op==NOTE_MOVE;
    if((moveItem?q.c:q.b)!=revision)return NOTE_STALE;
    const bool append=q.op==NOTE_TEXT&&q.a==capacity;
    if(append&&size>=capacity)return FULL;
    if((!append&&q.a>=size)||(moveItem&&q.b>=size))return NOTE_STALE;
    if(xSemaphoreTake(libraryLock,pdMS_TO_TICKS(500))!=pdTRUE)return remote::BUSY;
    bool ok=true;
    if(moveItem)notes::move(q.a,q.b);
    else{
        const unsigned slot=config.order[append?size:q.a];
        const uint8_t *raw=q.op==NOTE_TEXT?q.body+5:nullptr;
        const unsigned len=raw?q.c:0;
        ok=notestore::write(slot,raw,len);
        if(ok)update(q.a,raw,len);
    }
    xSemaphoreGive(libraryLock);
    return ok?ACCEPT:NO_SAVE;
}
inline remote::Reply handle(const remote::Request &q){
    using namespace remote;
    if(!book)return NO_SAVE;
    switch(q.op){
        case NOTE_FOLDER:choose(q.a);break;
        case NOTE_DIR:config.direction=q.a;dirty=true;break;
        case NOTE_AUTO:enable(q.a!=0);break;
        case NOTE_STOP:stop();break;
        case NOTE_PLAY:
            if(!q.a&&q.c!=revision)return NOTE_STALE;
            if(!play(q.a,q.b,millis(),false))return NOTE_EMPTY;
            break;
        case NOTE_TEXT:case NOTE_MOVE:case NOTE_DELETE:return edit(q);
        default:return INVALID;
    }
    return ACCEPT;
}
} // namespace notes
