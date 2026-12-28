#pragma once
// 在 boxgame 命名空间内包含。玩法槽位和原生渲染器分离，原版 box5 的编号保持不变。
static void rememberPackage(){
    using namespace packages;
    if(!settings||!has(selected))return;
    auto &s=settings->row[selected];
    Profile before=s;
    const auto &g=view();
    if(data.mode==Fish){
        s.mask=care::elementMask();s.bg=pond::scene;s.style=pond::style;s.extra=care::data.aerator;
    }else{
        s.mask=g.mask;s.bg=g.bg;s.style=g.style;s.extra=g.extra;
        if(data.mode==Space){s.high[0]=current.high[0];s.high[1]=current.high[1];s.star=data.star;}
        if(data.mode==Farm){s.harvest=data.harvest;memcpy(s.fields,data.plots,sizeof(s.fields));}
        if(data.mode==Pets)s.harvest=data.pats[0];
    }
    if(memcmp(&s,&before,sizeof(s)))packages::dirty();
}
static void useProfile(unsigned slot){
    using namespace packages;
    if(!settings||!has(slot))return;
    const auto &s=settings->row[slot];
    auto &g=view();
    if(!data.mode){
        if(s.bg<pond::sceneCount&&s.style<pond::styleCount){
            if(s.bg==pond::scene&&s.style==pond::style&&s.extra==uint8_t(care::data.aerator)&&s.mask==care::elementMask())return;
            if(s.bg!=pond::scene)pond::setScene(s.bg);
            pond::style=s.style;care::data.aerator=s.extra;
            if(care::elementMask()!=s.mask)pond::selectElements(s.mask);
            ::changed();
        }
        return;
    }
    if(s.bg<scenes[data.mode])g.bg=s.bg;
    if(s.style<3)g.style=s.style;
    g.extra=!!s.extra;
    if(data.mode==Space){
        data.star=s.star<SkySet::size?s.star:0;
        skyUpdate(SkySet{{s.mask,s.high[0],s.high[1]&0xffffff}});
    }else if(validSet(data.mode,s.mask))g.mask=s.mask;
    if(data.mode==Farm){
        data.harvest=s.harvest;memcpy(data.plots,s.fields,sizeof(s.fields));
        for(auto &p:data.plots)if(p.crop>6||p.age>100||(p.crop&&!(g.mask&(1u<<(p.crop-1)))))p={};
        memset(water,0,sizeof(water));
    }
    if(data.mode==Pets)data.pats[0]=s.harvest;
}
static bool activate(unsigned slot,bool reset=false){
    using namespace packages;
    if(!has(slot)&&slot!=none)return false;
    if(slot==selected&&!reset)return true;
    rememberPackage();
    const int old=data.mode;
    selected=slot;data.mode=meta()?meta()->mode:0;
    resetEffects();resetShow();clear();quiz=false;lit=-1;
    if(settings){
        settings->selected=slot;
        if(has(slot))useProfile(slot);
        packages::dirty();
    }
    if(data.mode==Space)starAt=t()+12;
    if(data.mode==old||slot>=9){action[data.mode]=-1;effectAt[data.mode]=-100;}
    nextAuto[data.mode]=t()+3;
    notes::setMode(data.mode);beginEffects();
    resetTour(millis());change();pond::showcase=0;
    return true;
}
static void mountPackages(Preferences &store,bool nv){
    using namespace packages;
    if(!art||art->size>0xa0000||!packages::mount()){
        Serial.println("CBP2-S3: resource area unavailable");data.mode=Fish;data.tour=0;
        notes::setMode(0);return;
    }
    settings=(Settings*)ps_calloc(1,sizeof(Settings));
    if(!settings){data.mode=Fish;data.tour=0;db->ready=false;notes::setMode(0);return;}
    const bool validSettings=nv&&store.getBytesLength("cbp2")==sizeof(Settings)&&
        store.getBytes("cbp2",settings,sizeof(Settings))==sizeof(Settings)&&settings->magic==signature;
    if(!validSettings){
        *settings={};settings->magic=signature;settings->selected=data.mode;
    }
    // 旧存档中的原生选择、农田、星座和鱼缸按原值迁移；自定义玩法只继承渲染器。
    unsigned old=data.mode;
    for(unsigned i=0;i<slots;++i)if(has(i)){
        bool prior=settings->row[i].key!=0;
        packages::bind(i);
        // box5 的对应槽位有可能属于同一引擎的自定义包，只导入尚未迁移的原生行。
        if(i<9&&!prior){
            data.mode=selected=i;rememberPackage();
        }
    }
    data.mode=old;
    selected=has(settings->selected)?settings->selected:nextSlot(none);
    if(has(selected)){
        data.mode=meta()->mode;
        // 即使两个玩法共用同一渲染器，配置也要服从同一条已提交的 cbp2 记录。
        // 切换后突然掉电时，box5 有可能仍是前一个实例。
        if(validSettings||old!=data.mode)useProfile(selected);
    }else{data.mode=Fish;data.tour=0;}
    settings->selected=selected;
    notes::setMode(data.mode);
    if(!validSettings)packages::dirty();
}
static bool savePackages(Preferences &store,uint32_t now,bool checkpoint=false){
    using namespace packages;
    if(!settings)return true;
    // 跟随原生存档节拍，避免因农作物逐帧成长而频繁写入整份 NVS。
    // 槽位与各包参数同一笔提交，掉电不会在两个同渲染器玩法间串档。
    if(!checkpoint&&(!saveAt||int32_t(now-saveAt)<0))return true;
    rememberPackage();
    if(!saveAt)return true;
    saveAt=0;
    if(store.putBytes("cbp2",settings,sizeof(Settings))==sizeof(Settings))return true;
    saveAt=(now+60000u)|1u;return false;
}
static void packageChanged(unsigned slot,bool replaced){
    using namespace packages;
    if(has(slot))packages::bind(slot);
    if(!has(selected)){
        unsigned next=nextSlot(none);
        if(next==none)data.tour=0;
        activate(next,true);
    }else if(slot==selected){
        // 资源更新保持已有用户选择，弃用已解压的旧底图和上一版本的互动图。
        forgetWorld();resetEffects();resetShow();change();
    }else if(!replaced&&has(slot)&&slot<9){
        // 新装同一渲染器时不影响当前播放。
        packages::dirty();
    }
    packages::dirty();
}
static void fishSignal(){
    using namespace packages;
    static bool was[5]={};
    const bool now[]={pond::action==pond::FEED,pond::action==pond::FISHING,
        pond::school.count!=0,pond::pair.type!=0,ascii::whale>=0};
    constexpr int op[]={0,1,2,3,6};
    for(unsigned i=0;i<5;++i){
        if(now[i]&&!was[i]&&(!remaining(millis())||millis()-cue.start>320))trigger(op[i]);
        was[i]=now[i];
    }
    if(remaining(millis())&&millis()-cue.start>850){
        for(unsigned i=0;i<5;i++)if(cue.action==op[i]&&!now[i])cue.duration=0;
    }
}
