#pragma once
// 主循环处理上一帧启动的互动，网页、机身键与定时事件共用同一个触发点。
namespace packages {
static void unlinkDecoration(uint8_t id){
    if(id>=boxgame::propCount)return;
    unlink(2,id,false);
    if(boxgame::lit==id)boxgame::lit=-1;
    auto &d=boxgame::decor();
    for(unsigned i=0;i<d.num;++i)if(d.props[i].k==id){
        boxgame::dropProp(id);
        --d.num;
        for(;i<d.num;++i)d.props[i]=d.props[i+1];
        d.props[d.num]={};
        boxgame::change();break;
    }
}
#ifdef CYBERBOX_SPEAKER
static uint8_t *clip=nullptr;
static unsigned availableSceneSounds(){return boxSound::sceneAvailable();}
static void unlinkSceneSound(unsigned id){
    if(!settings||id<31||id>=34)return;
    for(unsigned i=0;i<slots;++i){
        auto &p=settings->play[i];
        const unsigned bit=1u<<(id-31);
        if(p.reserved&bit){
            p.reserved&=~bit;
            if(!p.sounds&&!(p.reserved&7u)&&!settings->row[i].refs[3])p.timer=0;
            if(queue[i].lastSound==int(id))queue[i].lastSound=-1;
            dirty();
        }
    }
}
static void rememberAudio(Interaction &p,Progress *q){
    const auto &a=boxSound::plan;
    p.sounds=a.mask;p.minutes=a.minutes;p.reserved=playlistVersion|soundDefaultsSet|(a.layers&7u);
    p.speaker=a.enabled;p.timer=a.timer;p.mixSound=a.shuffle;p.linked=a.linked;
    if(q){q->soundElapsed=boxSound::track>=0?0:millis()-a.start;q->lastSound=a.last;}
}
static void useAudio(const Interaction &p,const Progress *q){
    using namespace boxSound;
    // 不能把换玩法当作按键停铃，闹钟和未到时的重响都独立于玩法。
    if(!audibleAlarm()&&(running||speakerDriver::playing()||track>=0))stopAudio();
    Program next;
    next.volume=plan.volume;
    next.mask=p.sounds&visible();
    next.layers=(p.reserved&availableSceneSounds())|(refs()[3]?8u:0u);
    next.minutes=p.minutes<=1440?p.minutes:5;
    next.enabled=p.speaker&&speakerDriver::enable();
    next.timer=next.enabled&&p.timer&&next.playlist();
    next.linked=next.enabled&&p.linked;
    next.shuffle=p.mixSound;
    next.start=millis()-(q?q->soundElapsed:0u);
    if(q&&q->lastSound>=0&&q->lastSound<int(boxSound::count+4))next.last=q->lastSound;
    if(!next.enabled&&plan.enabled&&!audibleAlarm())speakerDriver::disable();
    plan=next;resetOrder(plan.last);
}
static unsigned availableSounds(){
    static_assert(boxSound::Custom==11,"REF1 sound IDs");
    return boxSound::visible();
}
static void checkAudio(bool restore){
    static_assert(boxFiles::slots==20,"audio identities");
    unsigned available=boxSound::visible();
    for(unsigned k=0;k<boxFiles::slots;++k){
        unsigned flag=1u<<(boxSound::Custom+k);
        uint32_t tag=available&flag?boxFiles::entry(k).check:0;
        if(restore&&settings->uploads[k]!=tag)available&=~flag;
        settings->uploads[k]=tag;
    }
    if(restore)for(unsigned i=0;i<slots;++i){
        auto &p=settings->play[i];
        if(owned(i,true)&~available){ownerLinks(i,true,owned(i,true)&available);dirty();}
        auto &mask=settings->row[i].refs[1];
        if((mask|p.sounds)&~available){
            mask&=available;p.sounds&=available;
            if(!p.sounds&&!(p.reserved&7u)&&!settings->row[i].refs[3])p.timer=0;
            dirty();
        }
    }
}
static void releaseAudio(){
    if(clip&&!speakerDriver::playing()&&speakerDriver::releasedFile(clip)){
        free(clip);clip=nullptr;
    }
}
static bool playLocal(bool byTimer){
    using namespace boxSound;
    if(!meta()||!meta()->sound.bytes||speakerDriver::playing())return false;
    releaseAudio();
    if(clip)return false;
    const auto &f=meta()->sound;
    clip=db->load(selected,f);
    if(clip&&speakerDriver::play(clip,f.bytes/2,plan.volume,presetSample)){
        track=34;timed=byTimer;return true;
    }
    free(clip);clip=nullptr;return false;
}
#endif
static void dispatch(){
#ifdef CYBERBOX_SPEAKER
    releaseAudio();
#endif
    if(!cue.pending)return;
    cue.pending=false;
    // 这里只处理画面和提示，自动剧情绝不进入扬声器通路。
    visual();
}
static bool manage(unsigned op,unsigned slot,uint32_t seq){
    if(!db||!db->ready||db->upload||db->disk.serial!=seq)return false;
    if(!op)return has(slot)&&boxgame::activate(slot);
    if(op==1){
        if(!db->remove(slot))return false;
        if(slot<slots)boxgame::packageChanged(slot,false);
        return true;
    }
    if(op==2&&db->rollback(slot)){boxgame::packageChanged(slot,true);return true;}
    if(op>=3&&op<=5)return manageDecoration(op,slot,seq);
    return false;
}
} // namespace packages
