#pragma once
// 主循环处理上一帧启动的互动，网页、机身键与定时事件共用同一个触发点。
namespace packages {
#ifdef CYBERBOX_SPEAKER
static uint8_t *clip=nullptr;
static bool localTurn;
static void releaseAudio(){
    if(clip&&!speakerDriver::playing()&&speakerDriver::releasedFile(clip)){
        free(clip);clip=nullptr;
    }
}
static void playReference(){
    using namespace boxSound;
    if(!plan.enabled||running||isRinging()||quiet::state.mute||speakerDriver::playing())return;
    uint32_t mask=refs()[1]&visible();
    if(refs()[3]&&meta()&&meta()->sound.bytes&&!clip&&(!mask||(localTurn=!localTurn))){
        const auto &f=meta()->sound;
        clip=db->load(selected,f);
        if(clip&&speakerDriver::play(clip,f.bytes/2,plan.volume,presetSample)){
            track=34;timed=false;return;
        }
        free(clip);clip=nullptr;
    }
    int id=rotate(1,mask);
    if(id>=0)start(id,false);
}
#endif
static void dispatch(){
#ifdef CYBERBOX_SPEAKER
    releaseAudio();
#endif
    if(!cue.pending)return;
    cue.pending=false;
    visual();
#ifdef CYBERBOX_SPEAKER
    playReference();
#endif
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
    return false;
}
} // namespace packages
