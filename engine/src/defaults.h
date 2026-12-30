#pragma once
// 仅在设备主循环收到明确确认命令后调用。重置偏好，保留存档、闹钟和硬件校正。
static remote::Reply restorePreferences(){
    if(!hasNvs||!packages::settings||!packages::record||!packages::has(packages::selected)||
       !notes::book||!notes::writable||!boxgame::writable)return remote::NO_SAVE;
#ifdef CYBERBOX_SPEAKER
    if(boxSound::isRinging()||boxFiles::upload)return remote::BUSY;
    boxSound::stop(false);
    boxSound::command(boxSound::Volume,25);
    boxSound::hidden=boxSound::sceneHidden=0;
    boxPower::enabled=false;
#endif
    boxgame::rememberPackage();
    // 同一槽仍保留经验、农田、收获和 Lua 状态。专属内容回到全局库，不丢文件。
    for(unsigned i=0;i<packages::slots;i++){
        packages::record->owners[i]=0;packages::record->palette[i]={};
        if(!packages::has(i))continue;
        auto &row=packages::settings->row[i];
        const auto &m=packages::db->items[i];
        row.style=m.mode==boxgame::Fireworks?1:0;
        row.mask=m.elements;row.bg=0;row.extra=1;
        switch(m.mode){
            case boxgame::Fish:
                row.bg=19;row.style=4;row.mask=0x19d;row.extra=0;break;
            case boxgame::Fireworks:row.mask=0x7fcf;break;
            case boxgame::Farm:row.mask=boxgame::choices(boxgame::Farm);break;
            case boxgame::Pets:row.mask=0xc3;break;
            case boxgame::Market:row.mask=0x5c7;break;
            case boxgame::Faith:row.mask=9;break;
            case boxgame::Space:
                row.mask=row.high[0]=0xffffffffu;row.high[1]=0xffffff;row.star=12;break;
        }
    }
    const uint32_t now=millis();
    pond::showcase=0;pond::autoPlay=true;pond::brightness=100;
    pond::rotationPlan=pond::Rotation{};
    ascii::cycle=pond::rotationPlan.styles=true;ascii::design=0;
    quiet::manual=quiet::Normal;
    const auto offset=widgets::config.offset;
    widgets::config=widgets::defaults;widgets::config.offset=offset;
    boxgame::data.tour=1;
    boxgame::forgetWorld();boxgame::clear();boxgame::resetShow();
    boxgame::useProfile(packages::selected);
    boxgame::resetInteractionDefaults();
    boxgame::resetTour(now);
    notes::persist(prefs,hasNvs);
    bool ok=boxgame::savePackages(prefs,now,true);
    boxgame::saveAfter=saveAt=now;
    persistLayout(now);
    ok=boxgame::persist(prefs,now)&&ok&&notes::settingsOK&&remote::saved;
    if(!ok)remote::saved=false;
    return ok?remote::ACCEPT:remote::NO_SAVE;
}
