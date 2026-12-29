#pragma once
#include <math.h>
#if defined(CONFIG_IDF_TARGET_ESP32S3) && defined(__XTENSA__)
#define CYBER_SCENE_SPANS
#endif
#include "scenesprites.h"

// SCN3 只在切换或安装时解析一次。逐帧处理固定长度的整型记录，Lua 不接触帧缓冲。
namespace scene3 {
struct Player {
    uint8_t *program=nullptr;
    uint16_t *atlas=nullptr;
    const packages::SceneInfo *info=nullptr;
    unsigned fault=0;
    uint32_t ms=0,second=0,lastSave=0;
    int vars[12]={};
#ifdef CYBER_SCENE_LUA
    Script script;
    int lastWall=-1;
#endif
    void release(){
#ifdef CYBER_SCENE_SPANS
        spans.reset();
#endif
#ifdef CYBER_SCENE_LUA
        script.close();lastWall=-1;
#endif
        free(program);program=nullptr;
        free(atlas);atlas=nullptr;
        memset(vars,0,sizeof(vars));info=nullptr;fault=0;ms=second=lastSave=0;
    }
    int emit(unsigned event,int x,int y){
        if(!program||!info||fault==2)return -1;
        int feedback=-1;
        const uint8_t *r=program+info->offset()+info->sprites*30;
        for(unsigned i=0;i<info->rules;i++,r+=8){
            if(r[0]!=event||(r[1]!=255&&(vars[r[1]]<r[2]||vars[r[1]]>r[3]))||
               (r[7]<100&&esp_random()%100>=r[7]))continue;
            int &v=vars[r[4]];
            if(!r[5])v=r[6];
            if(r[5]==1){v+=r[6];if(v>255)v=255;}
            if(r[5]==2){v-=r[6];if(v<0)v=0;}
            if(r[5]==3)v=esp_random()%(unsigned(r[6])+1);
        }
#ifdef CYBER_SCENE_LUA
        if(info->script.bytes&&!fault&&!script.run(event,x,y,int(ms/1000),vars,&feedback,ms,info->features&1?&wall:nullptr)){
            script.close();fault=1;
        }
#endif
        return feedback;
    }
    void advance(unsigned dt){
        ms+=dt;
#ifdef CYBER_SCENE_LUA
        if(info&&(info->features&1)){
            const int stamp=wall.year?((wall.day*24+wall.hour)*60+wall.minute)*60+wall.second:-1;
            if(stamp!=lastWall||stamp>=0){
                if(stamp!=lastWall){
                    ms=(second+1)*1000+wall.phase;lastWall=stamp;
                    second=ms/1000;emit(8,120,120);
                }else ms=second*1000+wall.phase;
                return;
            }
        }
#endif
        if(ms/1000!=second){second=ms/1000;emit(8,120,120);}
    }
    void sprites(uint16_t *dst,unsigned mask,unsigned bg,unsigned style,int op,unsigned elapsed,unsigned duration)const{
        if(!program||!atlas||!info||fault==2)return;
        drawSprites(program+info->offset(),*info,atlas,vars,ms,dst,mask,bg,style,op,elapsed,duration);
    }
};
} // namespace scene3
