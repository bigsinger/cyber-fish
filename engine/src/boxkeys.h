#pragma once

// BOOT 的单击顺序跟随控制台两排互动按钮。只在 RAM 中记录每种玩法的下一项。
namespace boxKeys {
constexpr remote::Op fish[]={
    remote::FEED,remote::CAST,remote::VISIT,remote::MEET,
    remote::SCARE,remote::HEARTS,remote::WHALE,remote::TREASURE
};
constexpr unsigned slots=sizeof(fish)/sizeof(fish[0]);

inline bool available(unsigned mode,unsigned slot){
#ifdef CYBER_PLAY_ABI
    return mode==boxgame::Fish||mode==boxgame::Scene||boxgame::modules::call(playabi::Available,slot)>0;
#else
    // 只有一个星座时，切换上一个、下一个和随机都不会改变画面。
    if(mode==boxgame::Space&&slot<3)return boxgame::skyMultiple();
    if(mode!=boxgame::Farm||slot>=4)return true;
    // 农场的网页命令即使没有适合的地块也会应答成功，按键要跳过空操作。
    for(const auto &plot:boxgame::data.plots){
        if(!slot&&!plot.crop)return true;
        if((slot==1||slot==2)&&plot.crop&&plot.age<100)return true;
        if(slot==3&&plot.crop&&plot.age==100)return true;
    }
    return false;
#endif
}

inline bool perform(unsigned mode,unsigned slot){
    remote::Request q={};
    if(mode==boxgame::Fish)q.op=fish[slot];
    else {q.op=remote::BOX_CMD;q.a=6;q.b=slot;}
    // 与手动点击网页共用校验和声效。鱼缸忙碌、没有可钓的鱼等情况不会发声。
    return applyControl(q)==remote::ACCEPT;
}

struct Cycle {
    uint8_t next[10]={};
    void single(){
        const unsigned mode=boxgame::data.mode;
        for(unsigned skip=0;skip<slots;++skip){
            const unsigned slot=(next[mode]+skip)%slots;
            if(available(mode,slot)&&perform(mode,slot)){
                next[mode]=(slot+1)%slots;
                return;
            }
        }
    }
    void twice()const{
        // 双击是第二项的固定快捷键，不影响单击轮换。
        perform(boxgame::data.mode,1);
    }
};
} // namespace boxKeys
