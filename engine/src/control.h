#pragma once
#include <stdlib.h>
#include <ctype.h>
#if defined(CYBERBOX_S3)
#include "quiet.h"
#endif

#ifdef CYBERBOX_SPEAKER
#include "alarmplan.h"
#endif

namespace remote {
// Commands refer to permanent pet IDs, never the current grid position.
enum Op {FEED,CAST,VISIT,MEET,SCENE,STYLE,AUTO,AIR,ROTATE,MIRROR,BRIGHT,LOCK,ADD,NAME,REACT,STORE,TAKE,RELEASE,CLASSIC,WHALE,SCARE,NAP,HEARTS,TREASURE,TAP,DESIGN,CLOCK,CYCLE,STYLE_CYCLE,SCENE_MIN,STYLE_MIN,DEMO,ADMIT,WIDGET,SETTIME,NOTE_AUTO,NOTE_MASK,NOTE_DIR,NOTE_PLAY,NOTE_STOP,NOTE_REMOVE,NOTE_SHUFFLE,NOTE_MINUTES,NOTE_STEP,NOTE_RUN,SYNC,
#ifdef CYBERBOX_S3
BOX_CMD,NOTE_FOLLOW,QUIET_CMD,SCREEN_MODE,PACK_OP,PACK_UPLOAD,REF_CMD,RESTORE_DEFAULTS,
#ifdef CYBERBOX_XIAOZHI_154
PRISM,REFLECT,
#ifdef CYBERBOX_SPEAKER
SOUND_CMD,SOUND_UPLOAD,ALARM_CMD,
#endif
#endif
#endif
NOTE_TEXT};
#ifdef FISH_8266
// 兼容旧 HTTP 适配器的防护检查，解析器不会生成这些命令。
constexpr auto PLACE=static_cast<Op>(NOTE_TEXT+1),FORGET_PLACE=static_cast<Op>(NOTE_TEXT+2);
#endif
enum Reply {ACCEPT,BUSY,VISITING,NEED_FISH,INVALID,FULL,EMPTY,NEED_PAIR,NO_SAVE,NOTE_STALE,NOTE_EMPTY,NOTE_READONLY};
struct Request {uint32_t id;Op op;uint32_t a,b,c;char name[33];
#ifdef CYBERBOX_S3
    uint32_t revision;
    bool versioned;
    bool privateEdit;
#ifdef CYBERBOX_SPEAKER
    bool alarmNamed,alarmRadioSet;
    uint32_t alarmRadio;
    alarmPlan::Extra alarmExtra;
#endif
    uint8_t scope; // 0 兼容旧控制台，其他值为调用时的主题槽位 + 1。
#endif
    uint8_t *body;};

static bool parse(char *body,Request &q){
#ifdef CYBERBOX_S3
    q.scope=0;q.versioned=false;q.privateEdit=false;
    if(*body=='@'){
        if(!isdigit((unsigned char)body[1]))return false;
        char *end=nullptr;
        unsigned long slot=strtoul(body+1,&end,10);
        if(slot>15)return false;
        if(*end==':'){
            q.versioned=true;q.revision=0;++end;
            if(!isdigit((unsigned char)*end))return false;
            while(isdigit((unsigned char)*end)){
                unsigned digit=*end++-'0';
                if(q.revision>(UINT32_MAX-digit)/10u)return false;
                q.revision=q.revision*10u+digit;
            }
        }
        if(*end!='\n')return false;
        q.scope=uint8_t(slot+1);body=end+1;
    }
#endif
    const char *names[]={"feed","cast","visit","meet","scene","style","auto","air","rotate","mirror","bright","lock","add","name","react","store","take","release","classic","whale","scare","nap","hearts","treasure","tap","design","clock","cycle","styleCycle","sceneMinutes","styleMinutes","demo","admit","widget","settime","noteauto","notemask","notedir","noteplay","notestop","noteremove","noteshuffle","noteminutes","notestep","noterun","sync"};
#ifdef CYBERBOX_S3
#ifdef CYBERBOX_XIAOZHI_154
    if(!strcmp(body,"reflect\n0")||!strcmp(body,"reflect\n1")){
        q.op=REFLECT;q.a=body[8]-'0';return true;
    }
#ifdef CYBERBOX_SPEAKER
    if(!strncmp(body,"alarm\n",6)){
        q.op=ALARM_CMD;
        return alarmPlan::parse(body+6,q,&q.alarmExtra);
    }
    if(!strncmp(body,"sound\n",6)){
        if(!isdigit((unsigned char)body[6]))return false;
        char *end=nullptr;
        unsigned long op=strtoul(body+6,&end,10);
        if(op>20||*end!='\n'||!isdigit((unsigned char)end[1]))return false;
        unsigned long v=strtoul(end+1,&end,10);
        if(*end||v>0x7fffffffu)return false;
        q.op=SOUND_CMD;q.a=op;q.b=v;return true;
    }
#endif
    if(!strncmp(body,"prism\n",6)){
        if(body[6]<'0'||body[6]>'3'||body[7])return false;
        q.op=PRISM;q.a=body[6]-'0';return true;
    }
#endif
    if(!strcmp(body,"restoreDefaults\nconfirm")){
        q.op=RESTORE_DEFAULTS;return true;
    }
    if(!strncmp(body,"bundle\n",7)||!strncmp(body,"refs\n",5)){
        q.op=body[0]=='b'?PACK_OP:REF_CMD;
        const char *p=body+(q.op==PACK_OP?7:5);
        for(int i=0;i<3;i++){
            if(!isdigit((unsigned char)*p))return false;
            char *end=nullptr;
            unsigned long long value=strtoull(p,&end,10);
            if(value>0xffffffffu||*end!=(i<2?'\n':'\0'))return false;
            (i==0?q.a:i==1?q.b:q.c)=uint32_t(value);
            p=end+1;
        }
        return true;
    }
    if(!strcmp(body,"notefollow\n0")||!strcmp(body,"notefollow\n1")){
        q.op=NOTE_FOLLOW;q.a=body[11]-'0';return true;
    }
#endif
#if defined(CYBERBOX_S3)
    if(!strncmp(body,"screenMode\n",11)){
        if(body[11]<'0'||body[11]>'2'||body[12])return false;
        q.op=SCREEN_MODE;q.a=body[11]-'0';return true;
    }
    if(!strncmp(body,"quiet\n",6)){
        q.op=QUIET_CMD;
        return quiet::parse(body+6,q);
    }
    if(!strncmp(body,"box\n",4)){
        q.op=BOX_CMD;
        const char *p=body+4;
        for(int i=0;i<3;i++){
            if(!isdigit((unsigned char)*p))return false;
            char *end=nullptr;
            unsigned long n=strtoul(p,&end,10);
            if(n>0xffffff||*end!=(i<2?'\n':'\0'))return false;
            (i==0?q.a:i==1?q.b:q.c)=n;p=end+1;
        }
        return q.a<=15;
    }
#endif
    static_assert(sizeof(names)/sizeof(names[0])==SYNC+1,"incomplete control table");
    char *next=strchr(body,'\n');if(next)*next++=0;
    int i=0;
    while(i<=int(SYNC)&&strcmp(body,names[i]))i++;
    if(i>int(SYNC))return false;
    q.op=Op(i);
    if(q.op==NOTE_STOP||q.op<=MEET||(q.op>=CLASSIC&&q.op<=TREASURE))return !next;
    const bool triple=q.op==ADMIT||q.op==NOTE_PLAY;
    const bool two=q.op==ADD||q.op==WIDGET||q.op==SETTIME||q.op==NOTE_MASK||q.op==NOTE_REMOVE;
    for(int field=0;field<(triple?3:two?2:1);field++){
        if(!next||!*next||!isdigit((unsigned char)*next))return false;
        char *end=nullptr;
        uint32_t val=strtoul(next,&end,10);
        if(*end && *end!='\n')return false;
        next=*end?end+1:nullptr;
        (field==0?q.a:field==1?q.b:q.c)=val;
    }
#ifdef CYBERBOX_S3
    // notemask 的可选末行 1 表示直接手选，包括退出跟随。旧请求仍只调整通用项。
    if(q.op==NOTE_MASK){
        if(next&&strcmp(next,"1"))return false;
        q.c=next?1:0;next=nullptr;
    }
#endif
    if(q.op==ADD||q.op==NAME||q.op==ADMIT){
        if(next){
            if(strlen(next)>32 || !care::validName(next))return false;
            strcpy(q.name,next);
        }
    }else if(next)return false;
    if(q.op==NOTE_AUTO||q.op==NOTE_SHUFFLE||q.op==NOTE_STEP)return q.a<=1;
    if(q.op==NOTE_MASK)return q.a<(1u<<notes::groups);
    if(q.op==NOTE_DIR)return q.a<=4;
    if(q.op==NOTE_PLAY)return q.a<notes::groups&&q.b<notes::perGroup;
    if(q.op==NOTE_REMOVE)return q.a>=notes::presetGroups&&q.a<notes::groups;
    if(q.op==NOTE_MINUTES)return notes::interval(q.a);
    if(q.op==NOTE_RUN)return q.a==1;
    if(q.op==WIDGET)return widgets::supported(q.a)&&q.b<=7;
    if(q.op==SETTIME)return q.a>=1577836800&&q.a<2147397247U&&q.b<=1560;
#if defined(FISH_C3)
    if(q.op==SCENE)return q.a<pond::sceneCount&&pond::supportsScene(q.a);
    if(q.op==STYLE)return q.a<pond::styleCount&&pond::supportsStyle(q.a);
    if((q.op==ADD||q.op==ADMIT)&&q.a>=pond::speciesCountC3)return false;
#else
    if(q.op==SCENE)return q.a<pond::sceneCount&&!pond::retiredScene(q.a);
    if(q.op==STYLE)return q.a<pond::styleCount;
#endif
    if(q.op==ROTATE)return q.a<=3;
    if(q.op==TAP)return q.a<W;
    if(q.op==DESIGN)return q.a<=256;
    if(q.op==SCENE_MIN||q.op==STYLE_MIN)return pond::Rotation::valid(q.a);
    if(q.op==CLOCK||q.op==CYCLE||q.op==STYLE_CYCLE||q.op==DEMO)return q.a<=1;
    if(q.op==SYNC)return q.a<86400;
    if(q.op==AUTO||q.op==AIR||q.op==MIRROR||q.op==LOCK)return q.a<=1;
#if defined(CYBERBOX_S3)
    if(q.op==BRIGHT)return q.a<=100;
#else
    if(q.op==BRIGHT)return q.a>=20&&q.a<=100;
#endif
    if(q.op==ADD||q.op==ADMIT)return q.a<care::speciesCount && q.b<care::colorCount &&
                                    (q.op==ADD || (q.c>0 && q.c!=UINT32_MAX));
    return q.a>0 && q.a!=UINT32_MAX;
}
} // namespace remote
