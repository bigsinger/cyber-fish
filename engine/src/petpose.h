#pragma once
#include <stdint.h>
#include <math.h>

// S3 图集与 C3 分行版共用姿态、进食与划水帧索引。
namespace petatlas {
static constexpr uint8_t hdFirst[]={0,8,16,24,32,40,58,61,79,82,88,94,100,118,124};
struct Pose {
    int pixel, hd, next, fraction;
    float pulse;
};
inline float unit(float n){return n-floorf(n);}
inline Pose selectPose(int k,float phase,float meal){
    static constexpr uint8_t stroke[]={0,0,0,0,0,14,0,22,0,0,0,0,18,0};
    static constexpr uint8_t feeding[]={0,0,0,0,0,26,0,27,0,28,29,30,31,32};
    static constexpr float rate[]={1.52f,1.52f,1.4f,1.12f,1.12f,.76f,1.48f,.72f,.84f,.36f,.52f,.88f,.88f,.64f};
    const float beat=unit(phase*(rate[k]*.159154943f));
    const float wave=beat<.5f ? 4*beat : 4-4*beat;
    int root=k*3;
    float frame=wave,pulse=0;
    int hd=hdFirst[k], count=3;
    bool eating=meal>=0 && meal<1;
    if(eating && feeding[k]){
        root=3*feeding[k];hd+=stroke[k]?15:3;
        frame=meal*2;
    }else if(k<5){
        root+=int(wave+.5f);
        count=8;frame=beat*8;
    }else if(stroke[k]){
        const float rest=k==5?.53f:.16f;
        if(beat>=rest){
            root=3*stroke[k];hd+=3;count=12;
            frame=11.f*(beat-rest)/(1.f-rest);
        }else frame=wave;
    }else if(k==9 && !eating){
        frame=beat<.65f?0:(beat<.825f?beat-.65f:1-beat)*11.42857f;
    }else if(k==6 && eating)frame=meal>.15f && meal<.8f?2.f:0.f;
    else if(k==8 || k==11){
        const float t=eating?meal:beat;
        float u=t<.28f?t/.28f:(1.f-t)/.72f;
        pulse=u*u*(3.f-2.f*u);
        frame=2*pulse;
    }
    int n=int(frame),next=(n+1)%count;
    if(n>=count)n=0;
    int f=int(frame+.5f);
    if(f>=count)f=0;
    if(k>=5)root+=f;
    return {root,hd+n,hd+next,int((frame-floorf(frame))*256),pulse};
}

struct Scale { uint8_t cx,cy,span; };
static constexpr Scale pixelMetrics[]={
    {19,9,30},{19,9,30},{19,9,30},{19,9,30},{20,10,27},
    {17,10,30},{16,10,31},{16,11,29},{16,10,27},{16,12,27},
    {16,10,27},{16,10,31},{16,10,30},{17,10,30}
};
}
