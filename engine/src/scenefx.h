#pragma once
// 在 scene3 中包含。通过设备时间或动作时间直接求值，跳帧、切页和浏览器重连时无需追帧。
namespace fx {
inline int ease(unsigned kind,int u){
    // 0..1024 的定点比例。最后一个关键帧直接取值，不进入插值。
    switch(kind){
    case 1:return 0; // 保持
    case 2:return u*u/1024;
    case 3:return u*(2048-u)/1024;
    case 4:return u<512?u*u/512:1024-(1024-u)*(1024-u)/512;
    case 5:return u*u*(3072-2*u)/1048576;
    default:return u;
    }
}
// 将最小位移 -512 平移到非负区间，再按最近整数取整。
inline int mix(int a,int b,int u){return (a*(1024-u)+b*u+512*1024+512)/1024-512;}

inline int keyframe(const uint8_t *track,unsigned age,int &x,int &y){
    using packages::u16;
    const uint8_t *a=track+4,*last=a+8*(track[2]-1);
    const unsigned end=u16(last);
    if(track[1]==1)age%=end;
    if(track[1]==2){
        age%=end*2;
        if(age>end)age=2*end-age;
    }
    if(age>=end){
        x+=int16_t(u16(last+2));y+=int16_t(u16(last+4));
        return last[6];
    }
    while(age>=u16(a+8))a+=8;
    const auto *b=a+8;
    int u=ease(a[7],int((age-u16(a))*1024/(u16(b)-u16(a))));
    x+=mix(int16_t(u16(a+2)),int16_t(u16(b+2)),u);
    y+=mix(int16_t(u16(a+4)),int16_t(u16(b+4)),u);
    return mix(a[6],b[6],u);
}

inline uint16_t blend565(uint16_t dst,uint16_t src,int alpha){
    const unsigned a=unsigned(alpha),b=255-a;
#ifndef __wasm__
    // 两个 16 位通道并行算红蓝。每通道分子 <= 16192，(n+1+(n>>8))>>8 精确等于 n/255。
    // 位移前屏蔽高通道的低字节，保持原有 RGB565 舍入。
    const unsigned d=((unsigned(dst)&0xf800u)<<5)|(dst&31u);
    const unsigned s=((unsigned(src)&0xf800u)<<5)|(src&31u);
    const unsigned rb=d*b+s*a+0x007f007fu;
    const unsigned t=rb+0x00010001u+((rb>>8)&0x00ff00ffu);
    const unsigned g=((dst>>5)&63u)*b+((src>>5)&63u)*a+127u;
    return uint16_t(((t>>13)&0xf800u)|(((g+1+(g>>8))>>3)&0x07e0u)|((t>>8)&31u));
#else
    unsigned r=((dst>>11)*b+(src>>11)*a+127)/255;
    unsigned g=(((dst>>5)&63)*b+((src>>5)&63)*a+127)/255;
    unsigned blue=((dst&31)*b+(src&31)*a+127)/255;
    return uint16_t((r<<11)|(g<<5)|blue);
#endif
}

inline int scatter(uint32_t &state,unsigned radius){
    state=state*1664525u+1013904223u;
    return int(((state>>16)*(2*radius+1))>>16)-int(radius);
}

inline void emit(const uint8_t *p,const uint8_t *track,const uint16_t *atlas,uint16_t *dst,
                 unsigned age,unsigned duration){
    using packages::u16;
    const auto *e=track+4+8*track[2];
    const unsigned count=e[0],life=u16(e+2),fade=u16(e+18);
    // stream 按编号错开发射，burst 在起始时刻同时发射一次。
    if(e[1]&&age>=life)return;
    for(unsigned i=0;i<count;i++){
        const unsigned start=e[1]?0:i*life/count;
        if(age<start)continue;
        const unsigned cycle=(age-start)/life;
        const int dt=int((age-start)%life);
        const unsigned born=age-unsigned(dt);
        uint32_t random=u16(e+4)+(i+1)*0x9e3779b9u+cycle*0x85ebca6bu;
        int x,y;
        spritePosition(p,born,duration,x,y);
        int alpha=track[2]?keyframe(track,born,x,y):255;
        if(fade&&life-unsigned(dt)<fade)alpha=alpha*int(life-dt)/int(fade);
        if(!alpha)continue;
        // 发射点取出生时的轨迹位置，已发出的粒子不会随发射器整体平移。
        x+=scatter(random,e[6]);y+=scatter(random,e[7]);
        int vx=int16_t(u16(e+8))+scatter(random,u16(e+12));
        int vy=int16_t(u16(e+10))+scatter(random,u16(e+14));
        int gravity=int16_t(u16(e+16));
        x+=vx*dt/1000;
        // 先除以 100，保证最大寿命 10 秒、加速度 1024 时也不溢出 int32。
        y+=vy*dt/1000+(gravity*dt/100)*dt/20000;
        blitSprite<true>(p,atlas,dst,x,y,unsigned(dt),alpha);
    }
}
} // namespace fx
