#pragma once
#include "scenecore.h"
namespace scene3 {
static Player player;
static const packages::SceneInfo &spec(){return packages::meta()->scene;}
static void enter(unsigned slot){
    player.release();
    if(!packages::has(slot)||packages::db->items[slot].mode!=packages::sceneMode)return;
    auto &db=*packages::db;
    const auto &v=db.items[slot].scene;
    player.info=&v;
    player.fault=2;
    player.program=db.load(slot,v.program);
    packages::SceneInfo checked{};
    if(!player.program||!packages::sceneDefinition(player.program,v.program.bytes,checked)||
       checked.features!=v.features||checked.extension!=v.extension||checked.fxCount!=v.fxCount||checked.sprites!=v.sprites||checked.rules!=v.rules||checked.backgrounds!=v.backgrounds||
       checked.styles!=v.styles||checked.elements!=v.elements)return;
    auto *z=db.load(slot,v.atlas);
    if(!z)return;
    player.atlas=(uint16_t*)sceneStorage::decode(z,v.atlas.bytes,524288,true);
    free(z);
    if(!player.atlas)return;
#ifdef CYBER_SCENE_SPANS
    spans.prepare(player.program+v.offset(),player.atlas,v);
#endif
    auto &profile=packages::settings->row[slot];
    for(unsigned k=0;k<12;k++)player.vars[k]=profile.fields[12]==3?profile.fields[k]:player.program[12+k];
    player.fault=0;
#ifdef CYBER_SCENE_LUA
    if(v.script.bytes){
        auto *src=db.load(slot,v.script);
        if(!src||!player.script.begin(src,v.script.bytes))player.fault=1;
        free(src);
    }
#endif
    player.emit(9,120,120);
}
static void remember(packages::Profile &profile){
    if(!player.info||player.fault==2)return;
    for(unsigned i=0;i<12;i++)profile.fields[i]=uint8_t(player.vars[i]);
    profile.fields[12]=3;
}
// 全部上传在 HTTP 线程串行处理。渲染线程只在快照中传递变量，不传正在使用的 Lua 或图集指针。
template<class Json> static void controls(Json &j,unsigned slot,const uint8_t *values){
    if(!packages::has(slot))return;
    const auto &m=packages::db->items[slot];
    if(m.mode!=packages::sceneMode)return;
    const auto v=m.scene;
    auto *labels=packages::db->load(slot,{v.program.pos+24,32*v.names()});
    if(!labels)return;
    const char *keys[]={"bg","style","elements","actions","labels"};
    unsigned n[]={v.backgrounds,v.styles,v.elements,8,3};
    j.append("\"scene\":{\"fault\":%u,\"features\":%u,\"values\":[%u,%u,%u]",unsigned(values[3]),unsigned(v.features),
             unsigned(values[0]),unsigned(values[1]),unsigned(values[2]));
    unsigned k=0;
    for(unsigned i=0;i<5;i++){
        j.append(",\"%s\":[",keys[i]);
        for(unsigned b=0;b<n[i];b++,k++){
            auto *s=labels+32*k;
            if(b)j.append(",");
            j.string(packages::label(s)?(const char*)s:"?");
        }
        j.append("]");
    }
    j.append("},");
    free(labels);
}
// PLY3 以原生动画为积木，由包提供互动文案、触摸路由和自动事件参数。
template<class Json> static void nativeControls(Json &j,unsigned slot){
    if(!packages::has(slot))return;
    const auto &m=packages::db->items[slot];
    if(!m.policy.bytes)return;
    auto *text=packages::db->load(slot,{m.policy.pos+16,448});
    if(!text)return;
    j.append("\"policy\":{\"actions\":[");
    for(unsigned k=0;k<10;k++){
        if(k==8)j.append("],\"extra\":");
        else if(k==9)j.append(",\"hint\":");
        else if(k)j.append(",");
        auto *s=text+32*k;
        j.string(packages::label(s,k==9?160:32)?(const char*)s:"?");
    }
    j.append("},");free(text);
}
} // namespace scene3
