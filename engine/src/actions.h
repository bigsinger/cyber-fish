#pragma once
#ifdef FISH_8266
// 早期移植版保留独立的时钟适配器。
namespace clockservice = weather;
#endif
static void changeScene(int id) {
    pond::setScene(id);pond::rotationPlan.sceneAt=millis();changed();
}
// 所有平台均在动画主循环内执行。外层负责传输和上传缓冲的生命周期。
static remote::Reply applyControl(const remote::Request &q) {
    remote::Reply reply=remote::ACCEPT;
#ifdef CYBERBOX_S3
    if(q.scope&&q.scope!=packages::selected+1)return remote::INVALID;
    if(q.versioned&&(!packages::db||q.revision!=packages::db->disk.serial))return remote::INVALID;
    if(boxgame::data.tour&&(q.op==remote::CYCLE||q.op==remote::STYLE_CYCLE)&&!q.a)return remote::INVALID;
#elif defined(CYBERBOX_C3)
    if(c3modes::data.tour&&(q.op==remote::CYCLE||q.op==remote::STYLE_CYCLE)&&!q.a)return remote::INVALID;
#endif
    bool edit=false,ok=true;
    auto &d=care::data;
    if(q.op<remote::NOTE_AUTO && q.op!=remote::SETTIME && q.op!=remote::DEMO)pond::showcase=0;
    switch(q.op){
#if defined(CYBERBOX_S3) || defined(CYBERBOX_C3)
        case remote::SCREEN_MODE:
            if(q.a>quiet::Off)return remote::INVALID;
            if(quiet::manual!=q.a){quiet::manual=q.a;changed();}
            break;
        case remote::QUIET_CMD:
            ok=quiet::apply(q);
            if(ok&&quiet::modified)changed();
            break;
        case remote::BOX_CMD:
#ifdef CYBERBOX_C3
            if(!c3modes::command(q.a,q.b,q.c))reply=remote::INVALID;
#else
            if(!boxgame::command(q.a,q.b,q.c))reply=remote::INVALID;
#endif
            else pond::showcase=0;
            break;
#endif
#ifdef CYBERBOX_S3
        case remote::PACK_UPLOAD:return remote::INVALID;
        case remote::PACK_OP:ok=packages::manage(q.a,q.b,q.c);break;
        case remote::REF_CMD:
            if(q.b==0&&(!notes::book||q.c>>notes::book->library.folders))return remote::INVALID;
#ifdef CYBERBOX_SPEAKER
            if(q.b==1&&(q.c&~boxSound::visible()))return remote::INVALID;
#else
            if(q.b==1||q.b==3)return remote::INVALID;
#endif
            ok=packages::assign(q.a,q.b,q.c);break;
        case remote::NOTE_FOLLOW:
            if(boxgame::data.mode==boxgame::Scene)return remote::INVALID;
            // 继续走统一留言处理器
#endif
        case remote::NOTE_AUTO:case remote::NOTE_MASK:case remote::NOTE_DIR:case remote::NOTE_PLAY:
        case remote::NOTE_STOP:case remote::NOTE_REMOVE:case remote::NOTE_TEXT:case remote::NOTE_RUN:
        case remote::NOTE_SHUFFLE:case remote::NOTE_MINUTES:case remote::NOTE_STEP:
            reply=notes::handle(q);
#ifdef CYBERBOX_S3
            if(reply==remote::ACCEPT&&(notes::dirty||q.op==remote::NOTE_TEXT||q.op==remote::NOTE_REMOVE))packages::dirty();
            if(reply==remote::ACCEPT&&q.op==remote::NOTE_REMOVE)packages::unlink(0,q.a,true);
#endif
            if(notes::dirty){
                notes::persist(prefs,hasNvs);
                if(!notes::settingsOK&&reply==remote::ACCEPT)reply=remote::NO_SAVE;
            }
            break;
        case remote::DEMO:pond::showcase=q.a?pond::demoDuration:0;break;
#ifdef CYBERBOX_S3
        case remote::ADMIT:case remote::ADD:case remote::TAKE:case remote::STORE:case remote::RELEASE:
            return remote::INVALID;
#else
        case remote::ADMIT:
            if(pond::action!=pond::CRUISE){reply=remote::BUSY;break;}
            if(d.stored>=care::boxLimit){reply=remote::FULL;break;}
            edit=ok=care::admit(q.c,q.a,q.b,q.name);
            break;
#endif
        case remote::FEED:case remote::CAST:case remote::TAP:
#ifdef CYBERBOX_S3
            // 布置时点到预览空白处，已有投喂/钓鱼就给出水波反馈。
            // 不抢占当前动作，不再触发一轮投喂及其声音、提示语和进度。
            if(q.op==remote::TAP&&pond::action!=pond::CRUISE){
                pond::ripple(pond::mirror?239-q.a:q.a,14);
                return remote::ACCEPT;
            }
#endif
            if(pond::action!=pond::CRUISE)reply=remote::BUSY;
            else if(!d.count)reply=remote::EMPTY;
            else if(q.op==remote::CAST&&!pond::canCast())reply=remote::NEED_FISH;
            else {
                if(q.op==remote::TAP)pond::feedX=pond::mirror?239-q.a:q.a;
                pond::start(q.op==remote::CAST?pond::FISHING:pond::FEED);
            }
            break;
        case remote::CLASSIC:
            changeScene(19);pond::style=4;ascii::design=0;pond::rotationPlan.styleAt=millis();
            break;
        case remote::HEARTS:pond::heartsLeft=pond::durationFx;break;
        case remote::TREASURE:pond::treasureLeft=pond::durationFx;break;
        case remote::WHALE:ascii::whale=0;break;
        case remote::SCARE:
            if(pond::action!=pond::CRUISE)reply=remote::BUSY;
            else if(!d.count)reply=remote::EMPTY;
            else pond::scare();
            break;
        case remote::NAP:
            if(!pond::nap())reply=pond::canCast()?remote::BUSY:remote::NEED_FISH;
            break;
        case remote::DESIGN:
            ascii::design=q.a;pond::style=4;pond::rotationPlan.styleAt=millis();
            changed();break;
        case remote::CLOCK:widgets::select(widgets::Clock,q.a?7:6);changed();break;
        case remote::WIDGET:
            if(!widgets::select(q.a,q.b)){reply=remote::INVALID;break;}
            changed();break;
        case remote::SETTIME:{
            const int offset=int(q.b)-720;
            const bool different=offset!=widgets::config.offset;
            if(!clockservice::clock(q.a,offset)){reply=remote::INVALID;break;}
            if(different)changed();
            break;
        }
        case remote::CYCLE:ascii::cycle=q.a;pond::rotationPlan.sceneAt=millis();changed();break;
        case remote::STYLE_CYCLE:pond::rotationPlan.styles=q.a;pond::rotationPlan.styleAt=millis();changed();break;
        case remote::SCENE_MIN:pond::rotationPlan.sceneMinutes=q.a;pond::rotationPlan.sceneAt=millis();changed();break;
        case remote::STYLE_MIN:pond::rotationPlan.styleMinutes=q.a;pond::rotationPlan.styleAt=millis();changed();break;
        case remote::SYNC:
            ascii::timeOfDay=q.a;
            break;
        case remote::VISIT:
            if(pond::school.count)reply=remote::VISITING;
            else pond::visit();
            break;
        case remote::MEET:
            if(!pond::encounter())reply=d.count<2?remote::NEED_PAIR:remote::BUSY;
            break;
        case remote::SCENE:changeScene(q.a);break;
        case remote::STYLE:pond::style=q.a;pond::rotationPlan.styleAt=millis();changed();break;
        case remote::AUTO:pond::autoPlay=q.a;changed();break;
        case remote::AIR:d.aerator=q.a;changed();break;
        case remote::ROTATE:rotation=(q.a+2)%4;changed();break;
        case remote::MIRROR:pond::mirror=q.a;changed();break;
        case remote::BRIGHT:
#if defined(CYBERBOX_S3) || defined(CYBERBOX_C3)
            // 0 和黑屏共用状态。保留最后的正亮度供恢复、预览与找回地址使用。
            if(q.a>100)return remote::INVALID;
            quiet::manual=q.a?quiet::Normal:quiet::Off;
            if(q.a)
#endif
            pond::brightness=q.a;
            changed();break;
#ifdef CYBERBOX_XIAOZHI_154
        case remote::REFLECT:panel::reflect=q.a;changed();break;
#ifdef CYBERBOX_SPEAKER
        case remote::SOUND_UPLOAD:return remote::INVALID; // 上传由主循环分块处理
        case remote::ALARM_CMD:ok=boxSound::alarmCommand(q.a,q.b,q.c);break;
        case remote::SOUND_CMD:
            ok=boxSound::command(q.a,q.b);
            if(ok&&q.a==9)packages::unlink(1,q.b,false);
            break;
#endif
        case remote::PRISM:panel::prism=q.a;changed();break;
#endif
        case remote::LOCK:
            lan::locked=q.a;lan::reveal();changed();break;
        case remote::NAME:ok=care::rename(q.a,q.name);if(ok)changed();break;
        case remote::REACT:
            ok=care::react(q.a);
            if(ok){auto &f=pond::group[care::slot(q.a)];f.reaction=.96f;f.boost=.62f;changed();}
            break;
#ifndef CYBERBOX_S3
        case remote::ADD:case remote::TAKE:case remote::STORE:case remote::RELEASE:
            if(pond::action!=pond::CRUISE){reply=remote::BUSY;break;}
            if(((q.op==remote::ADD||q.op==remote::TAKE)&&d.count>=care::tankLimit)||
                (q.op==remote::STORE&&d.stored>=care::boxLimit)){reply=remote::FULL;break;}
            ok=q.op==remote::ADD?care::add(q.a,q.b,q.name):q.op==remote::TAKE?care::retrieve(q.a):
               q.op==remote::STORE?care::store(q.a):care::release(q.a);
            edit=ok;break;
#endif
    }
#ifdef CYBERBOX_S3
    if(!boxgame::data.mode&&reply==remote::ACCEPT&&(q.op==remote::SCENE||q.op==remote::STYLE||
       q.op==remote::CLASSIC||q.op==remote::DESIGN))boxgame::resetTour(millis());
#elif defined(CYBERBOX_C3)
    if(!c3modes::mode&&reply==remote::ACCEPT&&(q.op==remote::SCENE||q.op==remote::STYLE||
       q.op==remote::CLASSIC||q.op==remote::DESIGN))c3modes::resetTour(millis());
#endif
    if(!ok)reply=remote::INVALID;
#ifdef CYBERBOX_S3
    if(reply==remote::ACCEPT&&!boxgame::data.mode){
        constexpr remote::Op mapped[]={remote::FEED,remote::CAST,remote::VISIT,remote::MEET,
            remote::SCARE,remote::HEARTS,remote::WHALE,remote::TREASURE};
        for(unsigned i=0;i<8;++i)if(q.op==mapped[i]||(q.op==remote::TAP&&!i))packages::trigger(i);
    }
#endif
#ifdef CYBERBOX_SPEAKER
    if(reply==remote::ACCEPT&&!packages::refs()[1]&&!packages::refs()[3]){
        if(q.op==remote::BOX_CMD)boxSound::game(q.a,boxgame::action[boxgame::data.mode]);
        else if(q.op==remote::TREASURE)boxSound::event(boxSound::Meteor);
        else if(q.op<=remote::MEET||q.op==remote::TAP||q.op==remote::HEARTS||q.op==remote::WHALE||
                q.op==remote::SCARE||q.op==remote::REACT)boxSound::event(boxSound::Bubbles);
    }
#endif
    if(edit){pond::syncPets();changed();}
    return reply;
}
#ifdef CYBERBOX_C3
// 单击按当前玩法轮流互动，双击执行第二项，不推进单击游标。
namespace boxKeys {
struct Cycle {
    uint8_t next[c3modes::Slots]={};
    static bool perform(unsigned slot){
        constexpr remote::Op fish[]={remote::FEED,remote::CAST,remote::VISIT,remote::MEET,
            remote::SCARE,remote::HEARTS,remote::WHALE,remote::TREASURE};
        remote::Request q={};
        if(c3modes::mode==c3modes::Fish)q.op=fish[slot];
        else {q.op=remote::BOX_CMD;q.a=5;q.b=slot;}
        return applyControl(q)==remote::ACCEPT;
    }
    void single(){
        auto &cursor=next[c3modes::mode];
        for(unsigned i=0;i<8;i++){
            const unsigned slot=(cursor+i)%8;
            if(perform(slot)){cursor=(slot+1)%8;return;}
        }
    }
    void twice()const{perform(1);}
};
}
#endif
