// scene_pixels.py 通过标准输入传入解压后的资源和抓帧条件，输出连续 RGB565LE。
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
namespace packages {
#include "scenereader.h"
#include "sceneformat.h"
}
static unsigned esp_random(){return 0;} // 只绘制快照，不调度事件
#include "scenecore.h"
#include "paneltone.h"

static void readBytes(void *p,size_t n){
    if(fread(p,1,n,stdin)!=n)exit(2);
}

int main(){
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    static uint8_t program[8192];
    static uint16_t atlas[512*512],base[6][240*240],pixels[240*240];
    unsigned length,count;
    readBytes(&length,4);
    readBytes(&count,4);
    if(length>sizeof(program))return 3;
    readBytes(program,length);
    packages::SceneInfo info={};
    if(!packages::sceneDefinition(program,length,info))return 4;
    readBytes(atlas,sizeof(atlas));
    readBytes(base,sizeof(base[0])*info.backgrounds);
    scene3::Player player;
    player.program=program;player.atlas=atlas;player.info=&info;
    while(count--){
        uint32_t args[9];
        uint8_t vars[12];
        readBytes(args,sizeof(args));
        readBytes(vars,sizeof(vars));
        unsigned bg=args[0],style=args[1],brightness=args[7];
        if(bg>=info.backgrounds||style>=info.styles||brightness>100)return 5;
        memcpy(pixels,base[bg],sizeof(pixels));
        player.ms=args[3];
        for(unsigned k=0;k<12;k++)player.vars[k]=vars[k];
        player.sprites(pixels,args[2],bg,style,int32_t(args[4]),args[5],args[6]);
        panel::Tone tone;
        if(args[8]){tone.prepare(100,false);tone.reflected<240>(pixels,pixels,240);}
        if(brightness<100){tone.prepare(brightness,false);tone.copy(pixels,pixels,240*240);}
        if(fwrite(pixels,1,sizeof(pixels),stdout)!=sizeof(pixels))return 6;
    }
}
