#pragma once
#ifndef WORLDLIVE
#include "skydata.h"
static_assert(sizeof(skyFigures)/sizeof(*skyFigures)==SkySet::size,"sky count");
// 只解码当前 228 × 44 的 4 位透明度蒙版，颜色随画风改变。
static void drawSkyCaption(unsigned id,int y,int style){
    static uint8_t *mask=(uint8_t*)ps_malloc(228*44/2);
    static int loaded=-1;
    if(!mask||id>88)return;
    if(int(id)!=loaded){
        loaded=-1;
        if(!sceneStorage::inflateInto(skyData+skyOffsets[id],skyOffsets[id+1]-skyOffsets[id],
                                      mask,228*44/2,true))return;
        loaded=int(id);
    }
#else
static uint8_t mask[228*44/2];
static void drawSkyCaption(unsigned id,int y,int style){
#endif
    const uint16_t accents[]={rgb(130,210,255),rgb(255,204,103),rgb(104,250,211)};
    for(int j=0;j<44;j++){
        const uint16_t color=id==88?(j<21?65535:accents[style]):
            j<16?65535:j<30?accents[style]:rgb(229,239,255);
        auto *dst=canvas+(y-22+j)*W+6;
        auto *src=mask+j*114;
        for(int x=0;x<228;x+=2){
            unsigned pair=*src++;
            if(!pair)continue;
            if(pair&15)dst[x]=mix565(dst[x],color,(pair&15)*17);
            if(pair>>4)dst[x+1]=mix565(dst[x+1],color,(pair>>4)*17);
        }
    }
}
