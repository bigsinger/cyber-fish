#pragma once
// 在 boxgame 命名空间内包含。玩法槽位和原生渲染器分离，原版 box5 的编号保持不变。
static void rememberInteraction(unsigned slot,bool migrating=false){
    using namespace packages;
    auto &p=settings->play[slot];
    auto before=p;
    const auto &c=notes::config;
    p.notes=c.mask;p.interval=c.minutes;p.direction=c.direction;
    p.autoText=c.enabled;p.mixText=c.shuffle;
    const auto &d=decor();
    p.fire=d.mask;p.fest=data.fest;
    static_assert(sizeof(Prop)==3&&placementLimit==9,"portable decoration coordinates");
    auto &tail=packages::record->tail[slot];
    const auto oldTail=tail;
    // 无旧玩法档案时，保留新包刚在 bind 中放好的公共点缀。
    if(!migrating||!p.num){
        p.num=d.num;
        memset(p.props,0,sizeof(p.props));
        tail={};
        for(unsigned i=0;i<p.num;++i)memcpy(propAt(slot,i),d.props+i,sizeof(Prop));
    }
    Progress *progress=migrating?nullptr:&packages::queue[slot];
    if(progress){
        progress->saved=true;progress->textLeft=notes::remaining;
        progress->seed=c.seed;progress->round=c.round;
        progress->cursor=c.cursor;progress->epoch=c.epoch;
    }
#ifdef CYBERBOX_SPEAKER
    rememberAudio(p,progress);
#endif
    if(memcmp(&before,&p,sizeof(p))||memcmp(&oldTail,&tail,sizeof(tail)))packages::dirty();
}
static void useInteraction(unsigned slot,bool boot=false){
    using namespace packages;
    const bool active=has(slot);
    useBadge(active&&refs()[4]);
    const Interaction off={};
    const auto &p=active?settings->play[slot]:off;
    const Progress *progress=active&&packages::queue[slot].saved?&packages::queue[slot]:nullptr;
    auto &d=decor();
    d={};d.mask=p.fire&choices(Fireworks);d.extra=d.mask!=0;
    data.fest=p.fest<=5?p.fest:0;
    uint64_t seen=0;
    for(unsigned i=0;i<p.num&&i<placementLimit;++i){
        const auto *a=propAt(slot,i);
        if(a[0]>=propCount||!hasDecoration(a[0])||(seen&(uint64_t(1)<<a[0])))continue;
        seen|=uint64_t(1)<<a[0];
        d.props[d.num++]=placed(a[0],a[1],a[2]);
    }
    // 只继承资源库的版本号。切换主题时停止点播，分别记住各自的定时进度。
    notes::stop();
    auto &c=notes::config;
    const bool keep=boot&&c.mask==p.notes&&c.shuffle==p.mixText&&
                    (!(p.notes&notes::followBit)||notes::theme==notes::baseGroups+data.mode);
    notes::theme=notes::baseGroups+(data.mode==Scene?0:data.mode);
    c.mask=data.mode==Scene?p.notes&~notes::followBit:p.notes;c.minutes=notes::interval(p.interval)?p.interval:5;
    c.enabled=!!p.autoText;c.shuffle=!!p.mixText;c.direction=p.direction<=4?p.direction:4;
    if(progress&&progress->epoch==c.epoch){
        c.cursor=progress->cursor;c.seed=progress->seed;c.round=progress->round;
    }else if(!keep){
        c.cursor=c.round=0;c.seed=notes::rand32(notes::randomState);
    }
    notes::last=millis();
    notes::remaining=progress?progress->textLeft:notes::duration();
    notes::rebuild();
#ifdef CYBERBOX_SPEAKER
    useAudio(p,progress);
#endif
}
// 分类删除后会前移编号。若目录已更新、配置尚未来得及写入，开机按原分类名重建手选位。
static void catalogLinks(bool restore){
    using namespace packages;
    if(notes::book){
        static_assert(notes::groups-notes::presetGroups==6,"folder identities");
        auto &lib=notes::book->library;
        uint32_t tags[6]={};
        for(unsigned i=notes::presetGroups;i<lib.folders;++i)
            tags[i-notes::presetGroups]=crc32(0,lib.names[i],strlen(lib.names[i]))|1u;
        if(restore){
            auto relink=[&](uint32_t &mask){
                uint32_t next=mask&(((1u<<notes::presetGroups)-1u)|notes::followBit);
                for(unsigned k=0;k<6;k++)if(mask&(1u<<(notes::presetGroups+k))){
                    for(unsigned j=0;j<6;j++)if(tags[j]&&tags[j]==settings->folders[k]){
                        next|=1u<<(notes::presetGroups+j);break;
                    }
                }
                if(next!=mask){mask=next;packages::dirty();}
            };
            for(unsigned i=0;i<slots;++i){
                relink(settings->play[i].notes);relink(settings->row[i].refs[0]);
                uint32_t own=owned(i,false);
                relink(own);ownerLinks(i,false,own);
            }
        }
        memcpy(settings->folders,tags,sizeof(tags));
    }
    for(unsigned k=0;k<decorCount;k++){
        const auto &picture=db->disk.picture[k];
        uint32_t tag=picture.name[0]?u32(picture.checksum):0;
        if(restore&&tag!=settings->pictures[k])unlinkDecoration(decorFirst+k);
        settings->pictures[k]=tag;
    }
#ifdef CYBERBOX_SPEAKER
    checkAudio(restore);
#endif
}
static void rememberPackage(bool migrating=false){
    using namespace packages;
    if(!settings||!has(selected))return;
    if(!migrating)rememberInteraction(selected);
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
        if(data.mode==Scene)scene3::remember(s);
    }
    if(memcmp(&s,&before,sizeof(s)))packages::dirty();
}
static void useProfile(unsigned slot){
    using namespace packages;
    if(!settings||!has(slot))return;
    const auto &s=settings->row[slot];
    elementink::active=packages::record->palette[slot];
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
    if(data.mode==Scene){
        const auto &spec=scene3::spec();
        g={};g.bg=s.bg<spec.backgrounds?s.bg:0;g.style=s.style<spec.styles?s.style:0;
        g.extra=!!s.extra;g.mask=s.mask&((1u<<spec.elements)-1);
        clockAt[Scene]=0;effectAt[Scene]=-100;action[Scene]=-1;nextAuto[Scene]=3;
        scene3::enter(slot);
        return;
    }
    g.bg=validBackground(s.bg)?s.bg:backgroundAt(0);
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
#ifdef CYBER_PLAY_ABI
    if(!modules::prepare(slot))return false;
#endif
    rememberPackage();
    const int old=data.mode;
    if(old==Scene)scene3::player.release();
    selected=slot;data.mode=meta()?meta()->mode:0;
    elementink::active={};
    resetEffects();resetShow();clear();quiz=false;lit=-1;
    if(settings){
        settings->selected=slot;
        if(has(slot))useProfile(slot);
        useInteraction(slot);
        packages::dirty();
    }
    if(data.mode==Space)starAt=t()+packages::interval(12);
    if(data.mode==old||slot>=9){action[data.mode]=-1;effectAt[data.mode]=-100;}
    nextAuto[data.mode]=t()+3;
    beginEffects();
    resetTour(millis());change();pond::showcase=0;
    return true;
}
static void mountPackages(Preferences &store,bool nv){
    using namespace packages;
    if(!art||art->size>0xa0000||!packages::mount()){
        Serial.println("CBP2-S3: resource area unavailable");data.mode=Fish;data.tour=0;
        notes::setMode(0);return;
    }
    auto *session=(Session*)ps_calloc(1,sizeof(Session));
    if(!session){data.mode=Fish;data.tour=0;db->ready=false;notes::setMode(0);return;}
    packages::record=&session->stored;
    settings=&packages::record->base;packages::queue=session->queue;
    const size_t bytes=nv?store.getBytesLength("cbp2"):0;
    elementink::active={};
    const bool validSettings=(bytes==sizeof(StoredSettings)||bytes==ownerBytes||bytes==propsBytes||bytes==sizeof(Settings)||bytes==legacyBytes)&&
        store.getBytes("cbp2",packages::record,bytes)==bytes&&settings->magic==signature;
    const bool migrate=!validSettings||bytes==legacyBytes;
    if(!validSettings){
        *packages::record={};settings->magic=signature;settings->selected=data.mode;
    }
    const uint8_t maxSaved=bytes>=propsBytes?placementLimit:3;
    for(auto &p:settings->play)if(p.num>maxSaved)p.num=maxSaved;
    // 早期迁移曾将同一套全局列表抄给所有主题。只在首次升级整理跨
    // 多个主题重复、没有开启轮播也没有单独指定互动引用的旧清单。
    if(!migrate){
        unsigned inheritedText=0,inheritedAudio=0;
        for(unsigned i=0;i<slots;++i){
            const auto &p=settings->play[i];
            if(!has(i)||(p.reserved&playlistVersion))continue;
            unsigned texts=0,sounds=0;
            for(unsigned j=0;j<slots;++j)if(has(j)&&!(settings->play[j].reserved&playlistVersion)){
                texts+=settings->play[j].notes==p.notes;
                sounds+=settings->play[j].sounds==p.sounds;
            }
            auto *r=settings->row[i].refs;
            if(texts>=3&&!p.autoText&&!r[0])inheritedText|=1u<<i;
            if(sounds>=3&&!p.timer&&!r[1]&&!r[3])inheritedAudio|=1u<<i;
        }
        for(unsigned i=0;i<slots;++i){
            if(inheritedText&(1u<<i))settings->play[i].notes=0;
            if(inheritedAudio&(1u<<i))settings->play[i].sounds=0;
        }
    }
    // 旧存档中的原生选择、农田、星座和鱼缸按原值迁移；自定义玩法只继承渲染器。
    unsigned old=data.mode;
    for(unsigned i=0;i<slots;++i)if(has(i)){
        bool prior=settings->row[i].key!=0;
        packages::bind(i);
        // box5 的对应槽位有可能属于同一引擎的自定义包，只导入尚未迁移的原生行。
        if(i<9&&!prior){
            data.mode=selected=i;rememberPackage(true);
        }
        // 2.0 各玩法共用一套定时和点缀。仅在首次升级给已安装玩法各复制一份。
        if(migrate){
            const auto preset=settings->play[i];
            rememberInteraction(i,true);
            auto &p=settings->play[i];
            if(!p.sounds||((p.sounds&2047u)==2047u)){
                p.sounds=preset.sounds;p.reserved=preset.reserved;
            }
            if(!p.notes||(p.notes==4&&!p.autoText))p.notes=preset.notes;
            if(p.notes&notes::followBit)
                p.notes=(p.notes&~(notes::followBit|notes::themeBits))|
                        (1u<<(notes::baseGroups+db->items[i].mode%9));
        }
    }
    for(unsigned s=0;s<slots;s++)if(!has(s)){
        packages::record->owners[s]=0;packages::record->palette[s]={};
    }
    catalogLinks(!migrate);
    for(uint8_t i=0;i<propCount;++i)if(!hasDecoration(i))unlinkDecoration(i);
    data.mode=old;
    selected=has(settings->selected)?settings->selected:nextSlot(none);
#ifdef CYBER_PLAY_ABI
    if(!modules::prepare(selected)){
        // 初次从 3.3 迁移时旧鱼缸还没有签名模块。保留选中项，允许从网页原位更新。
        Serial.println("CBM1: install the matching module in the console");
        if(selected!=0&&has(0)&&modules::prepare(0))selected=0;
        else if(!has(selected))selected=none;
    }
#endif
    if(has(selected)){
        data.mode=meta()->mode;
        // 即使两个玩法共用同一渲染器，配置也要服从同一条已提交的 cbp2 记录。
        // 切换后突然掉电时，box5 有可能仍是前一个实例。
        if(validSettings||old!=data.mode)useProfile(selected);
        else if(backgroundMask()&&!validBackground(view().bg))changeBg(backgroundAt(0));
    }else{data.mode=Fish;data.tour=0;}
    settings->selected=selected;
    useInteraction(selected,true);
    if(migrate)packages::dirty();
}
// 仅重建各主题的互动设置及默认引用，不改动玩法存档、用户音频和语录库。
static void resetInteractionDefaults(){
    using namespace packages;
    if(!settings)return;
    resetEffects();
    for(unsigned s=0;s<slots;++s){
        auto &p=settings->play[s];
        p={};p.minutes=p.interval=5;p.direction=4;
        packages::record->tail[s]={};packages::queue[s]={};
        auto &profile=settings->row[s];
        memset(profile.refs,0,sizeof(profile.refs));
        if(!has(s))continue;
        const Meta &m=db->items[s];
        if(!m.resources.empty())defaultRefs(s,m.resources);
        initPlaylist(s);
    }
    useInteraction(selected);
    notes::dirty=true;
    beginEffects();packages::dirty();change();::changed();
}
static bool savePackages(Preferences &store,uint32_t now,bool checkpoint=false){
    using namespace packages;
    if(!settings)return true;
    // 跟随原生存档节拍，避免因农作物逐帧成长而频繁写入整份 NVS。
    // 槽位与各包参数同一笔提交，掉电不会在两个同渲染器玩法间串档。
    if(!checkpoint&&(!saveAt||int32_t(now-saveAt)<0))return true;
    rememberPackage();
    if(!saveAt)return true;
    catalogLinks(false);
    saveAt=0;
    size_t bytes=sizeof(Settings);
    for(const auto &p:settings->play)if(p.num>3){bytes=propsBytes;break;}
    for(auto bits:packages::record->owners)if(bits){bytes=ownerBytes;break;}
    // 旧档保持原始长度。第一次给非鱼缸元素配色后，才原子追加每槽 33 字节的表。
    for(const auto &table:packages::record->palette)if(!table.empty()){bytes=sizeof(StoredSettings);break;}
    if(store.putBytes("cbp2",packages::record,bytes)==bytes)return true;
    saveAt=(now+60000u)|1u;return false;
}
static void packageChanged(unsigned slot,bool replaced){
    using namespace packages;
    if(has(slot))packages::bind(slot);
    else if(slot<slots&&packages::record){
        packages::record->owners[slot]=0;packages::record->palette[slot]={};
    }
    if(!has(selected)){
        unsigned next=nextSlot(none);
        if(next==none)data.tour=0;
        activate(next,true);
    }else if(slot==selected
#ifdef CYBER_PLAY_ABI
             ||(slot<Scene&&slot==data.mode&&!meta()->play.bytes)
#endif
    ){
        // 旧自定义场景借用同类型的官方模块，更新提供方时也要同步。
        // 资源更新保持已有用户选择，弃用已解压的旧底图和上一版本的互动图。
#ifdef CYBER_PLAY_ABI
        if(!modules::prepare(selected))return;
#endif
        forgetWorld();resetEffects();useBadge(refs()[4]!=0);resetShow();
        if(data.mode==Scene){
            rememberPackage();useProfile(selected);resetTour(millis());
        }else if(data.mode==Pets||data.mode==Faith){
            if(!validBackground(view().bg))changeBg(backgroundAt(0));
            rememberPackage();resetTour(millis());
        }
        change();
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
