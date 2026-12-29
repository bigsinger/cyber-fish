#pragma once
// 仅 WORLDLIVE 使用。浏览器只接收 SCN3 绘图数据与当前变量，不运行脚本或规则。
namespace packages {
#ifdef __wasm__
// freestanding 构建没有 libc，场景解析器只用此函数比较四字节魔数。
inline int memcmp(const uint8_t *a,const char *b,unsigned n){
    for(unsigned i=0;i<n;++i)if(a[i]!=uint8_t(b[i]))return 1;
    return 0;
}
#endif
#include "scenereader.h"
#include "sceneformat.h"
}
#ifdef __wasm__
namespace scene3 {
// 与 lroundf 的半值向外取整一致，不引入额外的 WASM 导入。
inline int lroundf(float value){
    const int base=int(value);
    const float rest=value-base;
    return base+(rest>=.5f)-(rest<=-.5f);
}
}
#endif
#include "scenesprites.h"

namespace scene3 {
static uint8_t program[8192],records[160*30];
static uint16_t sheet[512*512];
static packages::SceneInfo info;
static SceneFrame snapshot;
static bool ready;

OUT(sceneProgram) void *sceneProgram(){return program;}
OUT(sceneAtlas) void *sceneAtlas(){return sheet;}
OUT(defineScene) int defineScene(unsigned length){
    ready=false;
    info={};
    packages::SceneInfo next={};
    if(length>sizeof(program)||!packages::sceneDefinition(program,length,next))return 0;
    // 隔离 JS 可写的暂存区。新包分段写入时不会破坏上次校验过的坐标。
    memcpy(records,program+next.offset(),next.sprites*30);
    info=next;
    return 1;
}
static bool setFrame(const uint8_t *p,unsigned ms){
    memcpy(&snapshot,p,sizeof(snapshot));
    ready=info.sprites&&snapshot.magic==sceneLiveTag&&snapshot.slot<16&&snapshot.ms==ms&&
          snapshot.elapsed<=snapshot.duration&&snapshot.duration<=60000;
    return ready;
}
static void draw(unsigned bg,unsigned style,unsigned mask,int op,float age){
    if(!ready||bg>=info.backgrounds||style>=info.styles)return;
    // age 由 JS 用双精度计算：快照中的 elapsed 加上自采样以来的时间。
    // 两者相减保留整毫秒精度，避免设备运行数小时后的绝对秒数舍入误差。
    const int clock=age>=-1.f&&age<120.f?int(lroundf(age*1000.f)):snapshot.duration;
    const unsigned elapsed=clock>0?unsigned(clock):0;
    const unsigned ms=snapshot.ms+uint32_t(clock-snapshot.elapsed);
    drawSprites(records,info.sprites,sheet,snapshot.vars,ms,frame,mask,bg,style,op,
                elapsed,snapshot.duration);
}
} // namespace scene3
