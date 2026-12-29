#pragma once
// 在 packages 中包含。FX01 紧跟规则表，未使用扩展的场景没有任何尾部字节。
// 每个描述符为精灵序号、播放模式、关键帧数、发射器标志，随后为关键帧和可选发射器。
inline unsigned fxStride(const uint8_t *fx){return 4+fx[2]*8+fx[3]*20;}

inline bool sceneEffects(const uint8_t *sprites,const uint8_t *p,unsigned bytes,SceneInfo &info){
    info.fxCount=0;
    if(!bytes)return true;
    if(bytes<5||memcmp(p,"FX01",4)||!p[4]||p[4]>64)return false;
    unsigned count=p[4],next=0,particles=0,pixels=0;
    p+=5;bytes-=5;
    for(unsigned i=0;i<count;i++){
        if(bytes<4||p[0]<next||p[0]>=info.sprites||p[1]>2||p[2]==1||p[2]>16||
           p[3]>1||(!p[2]&&(p[1]||!p[3]))||bytes<fxStride(p))return false;
        next=p[0]+1;
        const uint8_t *key=p+4;
        for(unsigned k=0;k<p[2];k++,key+=8){
            const unsigned ms=u16(key);
            const int dx=int16_t(u16(key+2)),dy=int16_t(u16(key+4));
            if((k?ms<=u16(key-8):ms!=0)||ms>60000||dx< -512||dx>512||
               dy< -512||dy>512||key[7]>5)return false;
        }
        if(p[3]){
            const auto *s=sprites+30*p[0];
            const unsigned w=u16(s+4),h=u16(s+6),life=u16(key+2);
            const int vx=int16_t(u16(key+8)),vy=int16_t(u16(key+10)),g=int16_t(u16(key+16));
            if(!key[0]||key[0]>64||key[1]>1||life<100||life>10000||key[6]>240||key[7]>240||
               vx< -512||vx>512||vy< -512||vy>512||u16(key+12)>512||u16(key+14)>512||
               g< -1024||g>1024||u16(key+18)>life||w>32||h>32)return false;
            particles+=key[0];
            pixels+=key[0]*w*h;
            if(particles>128||pixels>49152)return false;
        }
        unsigned width=fxStride(p);
        bytes-=width;p+=width;
    }
    if(bytes)return false;
    info.fxCount=uint8_t(count);
    return true;
}
