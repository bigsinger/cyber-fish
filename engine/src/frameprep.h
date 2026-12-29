#pragma once
#include <stdint.h>
#include <string.h>

// 运行帧分别持有自己的一份只读底图。帧在显示任务中时，渲染任务
// 即使切换玩法或替换解码槽，也不会触及这份底图。DMA 只读取片内转换块。
namespace frameprep {
struct Plate {
    uint16_t *copy;
    int id;                // 负数为场景解码代号，0 无副本，1 黑色，2 以上为静态鱼缸底图
    int clean,requested;   // 上帧成功恢复的内容，本帧请求恢复的内容
    void begin(){requested=0;}
    bool black(){requested=1;return clean==1;}
    bool water(int scene,const uint16_t *src,unsigned bytes){
        return prepare(scene+2,src,bytes);
    }
    bool prepare(int key,const uint16_t *src,unsigned bytes){
        if(!copy)return false;
        requested=key;
        if(id!=requested){
            memcpy(copy,src,bytes);
            id=requested;
            return false;
        }
        return clean==requested;
    }
    void restore(uint16_t *dst,unsigned offset,unsigned count)const{
        if(requested==1)memset(dst,0,2*count);
        else if(requested)memcpy(dst,copy+offset,2*count);
    }
    void finish(bool ok){clean=ok?requested:0;}
};
// 只有渲染任务访问这个指针。跨任务传递的始终是 Packet 中的值。
static Plate *current;
}
