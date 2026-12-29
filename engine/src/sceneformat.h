#pragma once
// 本文件在 packages 中包含。读头部和各项都按字节处理，ZIP 内的文件没有对齐保证。
constexpr uint8_t sceneMode=9;
// 现有签名玩法的网页预览以旧版公共 WASM 为基准，保持其布局和字节不变。
#if !defined(__wasm__) || !defined(WORLD_MODE) || defined(SCENE_EXTENSIONS)
#define SCENE_EXTENDED_DRAW 1
#endif
struct SceneInfo {
    File program,atlas,script;
    uint8_t backgrounds,styles,elements,sprites,rules,click,automatic,fxCount;
#ifdef SCENE_EXTENDED_DRAW
    uint16_t extension;
    uint8_t features;
#endif
    unsigned names()const{return backgrounds+styles+elements+8+3;}
    unsigned offset()const{return 24+32*names();}
};
#include "scenefxformat.h"
inline bool label(const uint8_t *s,unsigned length=32){
    unsigned n=0;
    while(n<length&&s[n]){
        if(s[n]=='&'||s[n]=='"')return false;
        n++;
    }
    if(!n||n==length||length>160)return false;
    for(unsigned k=n;k<length;k++)if(s[k])return false;
    uint8_t text[162]={'"'};memcpy(text+1,s,n);text[n+1]='"';
    Reader r{text,text+n+2};char dest[160];
    return r.str(dest,sizeof(dest))&&r.p==r.end;
}
inline bool sceneDefinition(const uint8_t *p,unsigned size,SceneInfo &info){
    if(size<24||size>8192||memcmp(p,"SCN3",4)||!p[4]||p[4]>6||!p[5]||p[5]>3||
       !p[6]||p[6]>16||p[7]!=8||!p[8]||p[8]>160||p[9]>64||(p[10]!=255&&p[10]>=8))return false;
    info.backgrounds=p[4];info.styles=p[5];info.elements=p[6];
    info.sprites=p[8];info.rules=p[9];info.click=p[10];info.automatic=p[11];
    const unsigned base=info.offset()+30*info.sprites+8*info.rules;
    if(base>size)return false;
    for(unsigned i=0;i<info.names();i++)if(!label(p+24+32*i))return false;
    p+=info.offset();
    const uint8_t *sprites=p;
    for(int i=0;i<info.sprites;i++,p+=30){
        unsigned w=u16(p+4),h=u16(p+6);
        if(!w||!h||w>240||h>240||!p[12]||p[12]>16||u16(p)+w*p[12]>512||u16(p+2)+h>512||
           (p[13]!=255&&p[13]>=info.elements)||(p[14]!=255&&p[14]>=12)||p[15]>p[16]||
           (p[17]!=255&&p[17]>7)||(p[18]>>info.backgrounds)||(p[19]>>info.styles)||
           p[20]>5||(p[20]==5&&p[17]==255)||u16(p+26)<100||u16(p+26)>60000||
           u16(p+28)<40||u16(p+28)>60000)return false;
        const unsigned fields[]={8,10,22,24};
        for(unsigned at:fields)if(int16_t(u16(p+at))< -512||int16_t(u16(p+at))>512)return false;
    }
    for(int i=0;i<info.rules;i++,p+=8)
        if(p[0]>10||(p[1]!=255&&p[1]>=12)||p[2]>p[3]||p[4]>=12||p[5]>3||!p[7]||p[7]>100)return false;
#ifdef SCENE_EXTENDED_DRAW
    info.extension=info.features=0;
    if(size-base>=4&&!memcmp(p,"SCX1",4)){
        if(size-base<10||!p[4]||p[4]>3)return false;
        unsigned n=10;
        if(p[4]&2){
            const unsigned vertices=p[5],faces=p[6];
            if(vertices<4||vertices>16||faces<4||faces>12||(p[7]!=255&&p[7]>=info.elements)||
               p[8]>239||p[9]>239)return false;
            n+=vertices*3+faces*4+2*info.styles*(faces+1);
            if(n>size-base)return false;
            const uint8_t *q=p+10;
            for(unsigned k=0;k<3*vertices;k++)if(*q++>128)return false;
            for(unsigned i=0;i<faces;++i,q+=4){
                unsigned used=0;
                for(unsigned j=0;j<4;++j){
                    if(j==3&&q[j]==255)break;
                    if(q[j]>=vertices||(used&(1u<<q[j])))return false;
                    used|=1u<<q[j];
                }
            }
        }else if(p[5]||p[6]||p[7]!=255||p[8]||p[9])return false;
        info.extension=n;info.features=p[4];
        return sceneEffects(sprites,p+n,size-base-n,info);
    }
#endif
    return sceneEffects(sprites,p,size-base,info);
}
